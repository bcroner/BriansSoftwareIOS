// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/messages_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <sstream>

namespace bsios_apps {

namespace {
// The log is one "DIR|sender|text" record per line.
std::string one_line(std::string s, bool is_name) {
    for (char& c : s) {
        if (c == '\n' || c == '\r' || (is_name && c == '|')) c = ' ';
    }
    return s;
}
constexpr size_t kMaxHistory = 2000;
} // namespace

MessagesApp::MessagesApp(std::filesystem::path container_dir, foundationclean::PortBus& ipc_bus)
    : history_file_(std::move(container_dir) / "Documents" / "threads.log"), ipc_bus_(ipc_bus) {
    load_history();
}

void MessagesApp::load_history() {
    auto text = foundationclean::read_file(history_file_);
    if (!text) return;
    std::istringstream in(*text);
    for (std::string line; std::getline(in, line);) {
        size_t p1 = line.find('|');
        size_t p2 = p1 == std::string::npos ? p1 : line.find('|', p1 + 1);
        if (p2 == std::string::npos) continue;
        thread_.push_back({line.substr(p1 + 1, p2 - p1 - 1), line.substr(p2 + 1), line.compare(0, p1, "OUT") == 0});
    }
}

void MessagesApp::save_history() const {
    std::string out;
    for (const auto& b : thread_) out += std::string(b.outgoing ? "OUT|" : "IN|") + b.sender + "|" + b.text + "\n";
    foundationclean::write_file_atomic(history_file_, out);
}

void MessagesApp::send_message(const std::string& recipient, const std::string& text) {
    std::string body = one_line(text, false);
    if (body.find_first_not_of(' ') == std::string::npos) return;
    std::string to = one_line(recipient, true);
    if (to.empty()) to = "Unknown";
    thread_.push_back({"Me", body, true});
    thread_.push_back({to, "Echo (loopback): " + body, false});
    if (thread_.size() > kMaxHistory) thread_.erase(thread_.begin(), thread_.end() - kMaxHistory);
    save_history();
    scroll_to_end_ = true;
    ipc_bus_.send_text("com.brianssoftware.messages", "com.brianssoftware.kernel.ipc", "message.sent", to + ": " + body);
}

void MessagesApp::render(float width, float height) {
    uikitclean::title_bar("Messages", 0xFF30D158);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("To:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(width - 60.0f);
    uikitclean::input_text("##Recipient", recipient_, "Name");
    ImGui::SetCursorPosX(14.0f);
    ImGui::TextDisabled("Loopback only. No network messaging service yet.");

    ImGui::SetCursorPos(ImVec2(14.0f, 146.0f));
    ImGui::BeginChild("##ChatScroll", ImVec2(width - 28.0f, height - 146.0f - 78.0f));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float inner = ImGui::GetContentRegionAvail().x, max_w = inner * 0.74f;
    for (const auto& b : thread_) {
        ImVec2 sz = ImGui::CalcTextSize(b.text.c_str(), nullptr, false, max_w);
        ImVec2 box(sz.x + 20.0f, sz.y + 12.0f);
        ImVec2 at = ImGui::GetCursorScreenPos();
        if (b.outgoing) at.x += inner - box.x;
        dl->AddRectFilled(at, ImVec2(at.x + box.x, at.y + box.y), b.outgoing ? IM_COL32(10, 120, 245, 255) : IM_COL32(58, 60, 68, 255), 13.0f);
        dl->AddText(nullptr, 0.0f, ImVec2(at.x + 10.0f, at.y + 6.0f), IM_COL32_WHITE, b.text.c_str(), nullptr, max_w);
        ImGui::Dummy(ImVec2(inner, box.y + 2.0f));
    }
    if (thread_.empty()) ImGui::TextDisabled("No messages.");
    if (scroll_to_end_) {
        ImGui::SetScrollHereY(1.0f);
        scroll_to_end_ = false;
    }
    ImGui::EndChild();

    ImGui::SetCursorPos(ImVec2(14.0f, height - 68.0f));
    ImGui::SetNextItemWidth(width - 104.0f);
    bool submit = uikitclean::input_text("##MsgInput", compose_, "Message", true);
    if (submit) ImGui::SetKeyboardFocusHere(-1); // ready for the next line
    ImGui::SameLine();
    if (ImGui::Button("Send", ImVec2(68.0f, 0.0f)) || submit) {
        send_message(recipient_, compose_);
        compose_.clear();
    }
}

} // namespace bsios_apps
