// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/terminal_app.hpp"
#include "foundationclean/foundationclean.hpp"
#include "imgui.h"
#include "ios_net_bridge.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <utility>
#include <sys/utsname.h>
#include <unistd.h>

namespace bsios_apps {

namespace {
constexpr size_t kMaxScrollback = 256 * 1024;

bool has_shell() { return access("/bin/sh", X_OK) == 0; }
} // namespace

std::vector<std::string> split_command(const std::string& line) {
    std::vector<std::string> out;
    std::string cur;
    char quote = 0;
    bool in_word = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quote) {
            if (c == quote) quote = 0;
            else if (c == '\\' && quote == '"' && i + 1 < line.size()) cur += line[++i];
            else cur += c;
        } else if (c == '\'' || c == '"') {
            quote = c;
            in_word = true;
        } else if (c == '\\' && i + 1 < line.size()) {
            cur += line[++i];
            in_word = true;
        } else if (c == ' ' || c == '\t') {
            if (in_word) out.push_back(std::exchange(cur, {}));
            in_word = false;
        } else {
            cur += c;
            in_word = true;
        }
    }
    if (in_word) out.push_back(cur);
    return out;
}

TerminalApp::TerminalApp(bsios::HardwareHAL& hal, std::filesystem::path start_dir) : hal_(hal), home_(std::move(start_dir)), cwd_(home_) {
    print("BriansSoftwareiOS " BSIOS_VERSION " shell. Type 'help'.\n");
}

void TerminalApp::print(const std::string& text) {
    // Terminal control codes would show up as boxes; drop them.
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == 0x1B) {
            if (i + 1 < text.size() && text[i + 1] == '[') {
                i += 2;
                while (i < text.size() && (text[i] < '@' || text[i] > '~')) ++i;
            }
            continue;
        }
        if (c >= 0x20 || c == '\n' || c == '\t') scrollback_ += text[i];
    }
    if (scrollback_.size() > kMaxScrollback) {
        size_t cut = scrollback_.find('\n', scrollback_.size() - kMaxScrollback * 3 / 4);
        scrollback_.erase(0, cut == std::string::npos ? scrollback_.size() / 4 : cut + 1);
    }
    scroll_to_end_ = true;
}

bool TerminalApp::builtin(const std::vector<std::string>& a) {
    namespace fs = std::filesystem;
    const std::string& c = a[0];
    const std::string arg = a.size() > 1 ? a[1] : "";
    auto path = [&](const std::string& p) {
        if (p.empty()) return cwd_;
        if (p[0] == '~') return p.size() > 2 ? home_ / p.substr(2) : home_;
        return (cwd_ / p).lexically_normal();
    };
    std::error_code ec;

    if (c == "help") {
        print("help clear pwd cd ls cat echo mkdir touch rm mv date uname uptime battery net nslookup reboot poweroff\n");
        print(has_shell() ? "Other commands run in /bin/sh.\n" : "This image has no /bin/sh, so only these commands exist.\n");
    } else if (c == "clear") {
        scrollback_.clear();
    } else if (c == "pwd") {
        print(cwd_.string() + "\n");
    } else if (c == "cd") {
        fs::path to = arg.empty() ? home_ : fs::canonical(path(arg), ec);
        if (ec || !fs::is_directory(to, ec)) print("cd: no such directory: " + arg + "\n");
        else cwd_ = to;
    } else if (c == "uptime") {
        print("up " + std::to_string(hal_.uptime_ms() / 1000) + " s\n");
    } else if (c == "battery") {
        const auto& t = hal_.telemetry();
        print(t.has_battery ? std::to_string(static_cast<int>(t.battery_percent)) + "%" + (t.is_charging ? " (charging)" : "") + "\n" : "no battery\n");
    } else if (c == "reboot" || c == "poweroff") {
        if (!hal_.request_power(c == "reboot" ? bsios::PowerAction::Restart : bsios::PowerAction::PowerOff)) print(c + ": not available here\n");
    } else if (c == "net" || c == "nslookup") {
        if (c == "nslookup" && arg.empty()) {
            print("usage: nslookup <name>\n");
            return true;
        }
        if (getpid() != 1) {
            if (c == "net") { print("net: only on the ARM64 device image\n"); return true; }
            return false; // the host's own nslookup
        }
        bool ok = proc_.start_function([arg](int fd) {
            char line[256];
            int n;
            if (ios_net_bridge_init() != 0) {
                n = std::snprintf(line, sizeof(line), "no network interface\n");
            } else if (arg.empty()) {
                char d[200];
                ios_net_describe(d, sizeof(d));
                n = std::snprintf(line, sizeof(line), "%s\n", d);
            } else {
                char ip[20];
                bool found = ios_net_nslookup(arg.c_str(), ip) == 0;
                n = std::snprintf(line, sizeof(line), "%.180s%s%s\n", arg.c_str(), found ? " is " : ": not found", found ? ip : "");
            }
            return write(fd, line, static_cast<size_t>(n)) == n ? 0 : 1;
        }, 15.0, 4096);
        shown_ = 0;
        if (!ok) print(c + ": could not start\n");
    } else if (!has_shell()) {
        // A minimal userland for the device image.
        if (c == "ls") {
            std::vector<std::string> names;
            for (const auto& e : fs::directory_iterator(path(arg == "-l" || arg == "-a" ? "" : arg), ec)) {
                std::error_code ec2;
                names.push_back(e.path().filename().string() + (e.is_directory(ec2) ? "/" : ""));
            }
            if (ec) print("ls: " + ec.message() + "\n");
            std::sort(names.begin(), names.end());
            for (const auto& n : names) print(n + "\n");
        } else if (c == "cat") {
            // Not read_file(): /proc and /sys files report a size of zero.
            FILE* f = std::fopen(path(arg).c_str(), "rb");
            std::string text(64 * 1024, '\0');
            size_t n = f ? std::fread(text.data(), 1, text.size(), f) : 0;
            if (f) std::fclose(f);
            text.resize(n);
            print(f ? text : "cat: cannot read " + arg + "\n");
            if (n > 0 && text.back() != '\n') print("\n");
        } else if (c == "echo") {
            for (size_t i = 1; i < a.size(); ++i) print((i > 1 ? " " : "") + a[i]);
            print("\n");
        } else if (c == "mkdir") {
            if (arg.empty() || (!fs::create_directories(path(arg), ec) && ec)) print("mkdir: failed\n");
        } else if (c == "touch") {
            FILE* f = arg.empty() ? nullptr : std::fopen(path(arg).c_str(), "ab");
            if (f) std::fclose(f);
            else print("touch: failed\n");
        } else if (c == "rm") {
            if (arg.empty() || !fs::remove(path(arg), ec)) print("rm: " + (ec ? ec.message() : std::string("no such file")) + "\n");
        } else if (c == "mv") {
            if (a.size() != 3) print("usage: mv <from> <to>\n");
            else if (fs::rename(path(a[1]), path(a[2]), ec); ec) print("mv: " + ec.message() + "\n");
        } else if (c == "date") {
            std::time_t now = std::time(nullptr);
            char buf[64];
            std::tm t{};
            localtime_r(&now, &t);
            std::strftime(buf, sizeof(buf), "%a %b %d %H:%M:%S %Z %Y\n", &t);
            print(buf);
        } else if (c == "uname") {
            utsname u{};
            uname(&u);
            print(std::string(u.sysname) + " " + u.release + " " + u.machine + "\n");
        } else {
            print(c + ": command not found\n");
        }
    } else {
        return false;
    }
    return true;
}

void TerminalApp::execute(const std::string& cmd) {
    if (busy()) return;
    auto args = split_command(cmd);
    if (args.empty()) return;
    if (history_.empty() || history_.back() != cmd) history_.push_back(cmd);
    print("$ " + cmd + "\n");
    if (builtin(args)) return;
    shown_ = 0;
    if (!proc_.start({"/bin/sh", "-c", cmd}, cwd_.string(), 600.0, 4 * 1024 * 1024)) print("could not start the shell\n");
}

void TerminalApp::update(double) {
    if (!proc_.running()) return;
    bool done = proc_.poll();
    if (proc_.output().size() > shown_) {
        print(proc_.output().substr(shown_));
        shown_ = proc_.output().size();
    }
    if (!done) return;
    if (!scrollback_.empty() && scrollback_.back() != '\n') print("\n");
    if (proc_.timed_out()) print("[stopped after 10 minutes]\n");
    else if (proc_.truncated()) print("[output limit reached]\n");
    else if (proc_.exit_code() != 0) print("[exit " + std::to_string(proc_.exit_code()) + "]\n");
}

void TerminalApp::render(float width, float height) {
    uikitclean::title_bar("Terminal", 0xFF4CD98A);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(8, 10, 12, 255));
    ImGui::BeginChild("##TermOutput", ImVec2(width - 28.0f, height - uikitclean::kContentY - 104.0f), ImGuiChildFlags_Borders);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(scrollback_.data(), scrollback_.data() + scrollback_.size());
    ImGui::PopTextWrapPos();
    if (scroll_to_end_) {
        ImGui::SetScrollHereY(1.0f);
        scroll_to_end_ = false;
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::SetCursorPos(ImVec2(14.0f, height - 94.0f));
    auto rel = cwd_.lexically_relative(home_);
    std::string shown = cwd_ == home_ ? "~" : (!rel.empty() && *rel.begin() != "..") ? "~/" + rel.string() : cwd_.string();
    if (shown.size() > 48) shown = "..." + shown.substr(shown.size() - 45);
    ImGui::TextDisabled("%s", shown.c_str());
    ImGui::SetCursorPos(ImVec2(14.0f, height - 68.0f));
    ImGui::SetNextItemWidth(width - 160.0f);
    bool submit = uikitclean::input_text("##TermInput", input_, "Command", true);
    if (submit) ImGui::SetKeyboardFocusHere(-1); // ready for the next line
    ImGui::SameLine();
    if (busy()) {
        if (ImGui::Button("Stop", ImVec2(116.0f, 0.0f))) {
            proc_.cancel();
            print("\n[stopped]\n");
        }
        return;
    }
    if (ImGui::Button("Run", ImVec2(58.0f, 0.0f)) || submit) {
        std::string cmd = std::exchange(input_, {});
        execute(cmd);
    }
    ImGui::SameLine(0.0f, 2.0f);
    if (ImGui::Button("Last", ImVec2(56.0f, 0.0f)) && !history_.empty()) input_ = history_.back();
}

} // namespace bsios_apps
