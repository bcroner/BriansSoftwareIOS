// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/watch_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

namespace bsios_apps {

void WatchApp::render(float width, float height) {
    uikitclean::title_bar("Watch", 0xFF5AC8FA);
    ImGui::BeginChild("##Watch", ImVec2(width - 28.0f, height - uikitclean::kContentY - 36.0f));
    auto s = link_.settings();
    bool changed = false;

    ImGui::SeparatorText("Connection");
    changed |= ImGui::Checkbox("Connect to my watch", &s.enabled);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Address");
    ImGui::SameLine(90.0f);
    ImGui::SetNextItemWidth(-1.0f);
    uikitclean::input_text("##WatchAddress", address_, "192.168.1.20");
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        s.address = address_;
        changed = true;
    }
    ImGui::PushTextWrapPos(0.0f);
    ImGui::PushStyleColor(ImGuiCol_Text, !s.enabled ? ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)
                                         : link_.failing() ? ImVec4(1.0f, 0.45f, 0.40f, 1.0f)
                                                           : ImVec4(0.35f, 0.85f, 0.50f, 1.0f));
    ImGui::TextUnformatted(link_.status().c_str());
    ImGui::PopStyleColor();
    ImGui::PopTextWrapPos();

    ImGui::BeginDisabled(!s.enabled);
    if (ImGui::Button("Send a Test", ImVec2(150.0f, 34.0f))) link_.send_test();
    ImGui::SameLine();
    if (ImGui::Button("Sync Time Now", ImVec2(150.0f, 34.0f))) link_.sync_time();
    ImGui::EndDisabled();

    ImGui::SeparatorText("Share with the watch");
    changed |= ImGui::Checkbox("Notifications", &s.notifications);
    changed |= ImGui::Checkbox("Heart rate and activity from Health", &s.health);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("The time and time zone are always kept in step.");
    ImGui::Dummy(ImVec2(0.0f, 6.0f));
    ImGui::TextDisabled("Messages go over your local network without encryption, and the watch does not confirm them. Connect only on a network you trust.");
    ImGui::PopTextWrapPos();
    if (changed) link_.apply(s);
    ImGui::EndChild();
}

} // namespace bsios_apps
