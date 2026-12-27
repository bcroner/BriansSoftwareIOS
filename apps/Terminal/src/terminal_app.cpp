// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/terminal_app.hpp"
#include "imgui.h"
#include <array>
#include <cstdio>
#include <filesystem>

namespace bsios_apps {

TerminalApp::TerminalApp() {
    cwd_ = std::filesystem::current_path().string();
    scrollback_.push_back("BriansSoftwareIOS Clean-Room Shell v0.2.0 (AGPL-3.0)");
    scrollback_.push_back("Type 'help', 'uname -a', 'ls', or 'pwd'.");
}

void TerminalApp::execute(const std::string& cmd) {
    if (cmd.empty()) return;
    scrollback_.push_back("bsios$ " + cmd);

    if (cmd == "clear") {
        scrollback_.clear();
        return;
    }
    if (cmd == "help") {
        scrollback_.push_back("Built-ins: help, clear, pwd, plus POSIX host commands.");
        return;
    }

    std::string full_cmd = "cd \"" + cwd_ + "\" && " + cmd + " 2>&1";
    FILE* pipe = popen(full_cmd.c_str(), "r");
    if (!pipe) {
        scrollback_.push_back("[error] failed to spawn command");
        return;
    }

    std::array<char, 256> buffer{};
    std::string output;
    while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        output += buffer.data();
    }
    pclose(pipe);

    if (!output.empty()) {
        scrollback_.push_back(output);
    }
}

void TerminalApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(0.30f, 0.95f, 0.55f, 1.0f), "Terminal — %s", cwd_.c_str());
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(12.0f, 84.0f));
    ImGui::BeginChild("##TermOutput", ImVec2(width - 24.0f, height - 165.0f), true);
    for (const auto& line : scrollback_) {
        ImGui::TextWrapped("%s", line.c_str());
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();

    ImGui::SetCursorPos(ImVec2(12.0f, height - 72.0f));
    ImGui::PushItemWidth(width - 96.0f);
    bool submit = ImGui::InputText("##TermInput", input_buf_, sizeof(input_buf_), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Run", ImVec2(66.0f, 0.0f)) || submit) {
        std::string cmd(input_buf_);
        input_buf_[0] = '\0';
        execute(cmd);
    }
}

} // namespace bsios_apps
