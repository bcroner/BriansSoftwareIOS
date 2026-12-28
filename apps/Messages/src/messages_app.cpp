// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/messages_app.hpp"
#include "imgui.h"
#include <fstream>
#include <iterator>
#include <sstream>

namespace bsios_apps {

MessagesApp::MessagesApp(std::filesystem::path container_dir, foundationclean::PortBus& ipc_bus)
    : history_file_(std::move(container_dir) / "Documents" / "threads.log"), ipc_bus_(ipc_bus) {
    std::error_code ec;
    std::filesystem::create_directories(history_file_.parent_path(), ec);
    load_history();
    if (thread_.empty()) {
        thread_.push_back({"BriansPhone Mesh", "End-to-end clean-room messaging active.", false});
        save_history();
    }
}

void MessagesApp::load_history() {
    std::ifstream ifs(history_file_);
    if (!ifs.is_open()) return;
    std::string line;
    while (std::getline(ifs, line)) {
        size_t p1 = line.find('|');
        size_t p2 = line.find('|', p1 == std::string::npos ? 0 : p1 + 1);
        if (p1 == std::string::npos || p2 == std::string::npos) continue;
        bool out = (line.substr(0, p1) == "OUT");
        std::string sender = line.substr(p1 + 1, p2 - p1 - 1);
        std::string msg = line.substr(p2 + 1);
        thread_.push_back({sender, msg, out});
    }
}

void MessagesApp::save_history() const {
    std::ofstream ofs(history_file_, std::ios::trunc);
    if (!ofs.is_open()) return;
    for (const auto& b : thread_) {
        ofs << (b.outgoing ? "OUT" : "IN") << "|" << b.sender << "|" << b.text << "\n";
    }
}

void MessagesApp::send_message(const std::string& recipient, const std::string& text) {
    if (text.empty()) return;
    thread_.push_back({"Me", text, true});
    thread_.push_back({recipient, "Delivered via BriansSoftwareiOS PortBus.", false});
    save_history();
    ipc_bus_.send_text("com.brianssoftware.messages", "com.brianssoftware.kernel.ipc", "message.sent", text);
}

void MessagesApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(0.19f, 0.82f, 0.35f, 1.0f), "Messages");
    ImGui::SameLine();
    ImGui::PushItemWidth(width - 110.0f);
    ImGui::InputText("##Recipient", recipient_buf_, std::size(recipient_buf_));
    ImGui::PopItemWidth();
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(12.0f, 86.0f));
    ImGui::BeginChild("##ChatScroll", ImVec2(width - 24.0f, height - 168.0f), true);
    for (const auto& b : thread_) {
        if (b.outgoing) {
            ImGui::TextColored(ImVec4(0.35f, 0.78f, 1.0f, 1.0f), "You: %s", b.text.c_str());
        } else {
            ImGui::TextColored(ImVec4(0.30f, 0.90f, 0.45f, 1.0f), "%s: %s", b.sender.c_str(), b.text.c_str());
        }
    }
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();

    ImGui::SetCursorPos(ImVec2(12.0f, height - 72.0f));
    ImGui::PushItemWidth(width - 96.0f);
    bool submit = ImGui::InputText("##MsgInput", compose_buf_, std::size(compose_buf_), ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Send", ImVec2(66.0f, 0.0f)) || submit) {
        std::string msg(compose_buf_);
        compose_buf_[0] = '\0';
        send_message(recipient_buf_, msg);
    }
}

} // namespace bsios_apps
