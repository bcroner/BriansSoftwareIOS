// SPDX-License-Identifier: AGPL-3.0-or-later
#include "uikitclean/uikitclean.hpp"
#include "imgui.h"
#include <cstdio>

namespace uikitclean {

void TableView::render(float width, float height) {
    ImGui::BeginChild("##TableViewScroll", ImVec2(width - 24.0f, height - 110.0f), true);
    for (size_t i = 0; i < rows_.size(); ++i) {
        const auto& row = rows_[i];
        ImGui::PushID(static_cast<int>(i));

        char label[256];
        if (row.secondary_text.empty()) {
            std::snprintf(label, sizeof(label), "%s %s", row.is_directory ? "[DIR]" : "[FILE]", row.primary_text.c_str());
        } else {
            std::snprintf(label, sizeof(label), "%s %s  —  %s",
                          row.is_directory ? "[DIR]" : "[FILE]",
                          row.primary_text.c_str(),
                          row.secondary_text.c_str());
        }

        if (ImGui::Selectable(label, false, 0, ImVec2(0.0f, 28.0f))) {
            if (row.on_select) {
                row.on_select();
            }
        }
        ImGui::Separator();
        ImGui::PopID();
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
