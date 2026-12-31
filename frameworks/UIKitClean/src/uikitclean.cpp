// SPDX-License-Identifier: AGPL-3.0-or-later
#include "uikitclean/uikitclean.hpp"
#include "imgui.h"

namespace uikitclean {

void TableView::render(float width, float height) {
    ImGui::BeginChild("##TableViewScroll", ImVec2(width - 28.0f, height - ImGui::GetCursorPosY() - 36.0f), ImGuiChildFlags_Borders);
    for (size_t i = 0; i < rows_.size(); ++i) {
        const auto& row = rows_[i];
        ImGui::PushID(static_cast<int>(i));
        ImVec2 at = ImGui::GetCursorScreenPos();
        const float w = ImGui::GetContentRegionAvail().x;
        bool hit = ImGui::Selectable("##row", false, 0, ImVec2(0.0f, 34.0f));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 ts = ImGui::CalcTextSize(row.secondary_text.c_str());
        const float ty = at.y + (34.0f - ts.y) * 0.5f;
        if (row.is_directory) {
            dl->AddRectFilled(ImVec2(at.x + 2.0f, at.y + 9.0f), ImVec2(at.x + 11.0f, at.y + 16.0f), IM_COL32(100, 181, 255, 150), 2.0f);
            dl->AddRectFilled(ImVec2(at.x + 2.0f, at.y + 12.0f), ImVec2(at.x + 20.0f, at.y + 25.0f), IM_COL32(100, 181, 255, 255), 2.5f);
        } else {
            dl->AddRect(ImVec2(at.x + 4.0f, at.y + 8.0f), ImVec2(at.x + 18.0f, at.y + 26.0f), IM_COL32(170, 176, 190, 255), 2.5f, 0, 1.5f);
        }
        dl->PushClipRect(at, ImVec2(at.x + w - ts.x - 12.0f, at.y + 34.0f), true);
        dl->AddText(ImVec2(at.x + 30.0f, ty), ImGui::GetColorU32(ImGuiCol_Text), row.primary_text.c_str());
        dl->PopClipRect();
        dl->AddText(ImVec2(at.x + w - ts.x - 4.0f, ty), ImGui::GetColorU32(ImGuiCol_TextDisabled), row.secondary_text.c_str());
        ImGui::PopID();
        if (hit && row.on_select) {
            auto action = row.on_select; // may replace rows_
            action();
            break;
        }
    }
    ImGui::EndChild();
}

void NavigationController::push(std::shared_ptr<View> view) {
    if (view) {
        stack_.push_back(std::move(view));
    }
}

void NavigationController::pop() {
    if (stack_.size() > 1) {
        stack_.pop_back();
    }
}

void NavigationController::pop_to_root() {
    while (stack_.size() > 1) {
        stack_.pop_back();
    }
}

void NavigationController::render(float width, float height) {
    if (stack_.empty()) return;

    auto current = stack_.back();
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    if (can_pop()) {
        if (ImGui::Button("< Back")) {
            pop();
            return;
        }
        ImGui::SameLine();
    }

    ImGui::TextColored(ImVec4(0.45f, 0.80f, 1.0f, 1.0f), "%s", current->title().c_str());
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(12.0f, 88.0f));
    current->render(width, height);
}

} // namespace uikitclean
