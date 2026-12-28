// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/calendar_app.hpp"
#include "imgui.h"
#include <cstdio>
#include <fstream>

namespace bsios_apps {

CalendarApp::CalendarApp(std::filesystem::path container_dir)
    : events_file_(std::move(container_dir) / "Documents" / "events.txt") {
    std::error_code ec;
    std::filesystem::create_directories(events_file_.parent_path(), ec);
    std::snprintf(date_buf_.data(), date_buf_.size(), "2026-12-27");
    load_events();
    if (events_.empty()) {
        add_event("2026-12-27", "BriansSoftwareiOS v1.1.0 Release");
    }
}

void CalendarApp::load_events() {
    std::ifstream ifs(events_file_);
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty()) events_.push_back(line);
    }
}

void CalendarApp::save_events() const {
    std::ofstream ofs(events_file_, std::ios::trunc);
    for (const auto& ev : events_) {
        ofs << ev << "\n";
    }
}

void CalendarApp::add_event(const std::string& date_str, const std::string& title) {
    if (title.empty()) return;
    events_.push_back(date_str + "  —  " + title);
    save_events();
}

void CalendarApp::render(float width, float height) {
    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.30f, 0.25f, 1.0f), "Calendar (%zu Events)", events_.size());
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(14.0f, 86.0f));
    ImGui::PushItemWidth(110.0f);
    ImGui::InputText("##EvDate", date_buf_.data(), date_buf_.size());
    ImGui::PopItemWidth();
    ImGui::SameLine();
    ImGui::PushItemWidth(width - 196.0f);
    ImGui::InputText("##EvTitle", title_buf_.data(), title_buf_.size());
    ImGui::PopItemWidth();
    ImGui::SameLine();
    if (ImGui::Button("Add", ImVec2(52.0f, 0.0f))) {
        add_event(date_buf_.data(), title_buf_.data());
        title_buf_[0] = '\0';
    }

    ImGui::SetCursorPos(ImVec2(14.0f, 124.0f));
    ImGui::BeginChild("##CalEvents", ImVec2(width - 28.0f, height - 164.0f), true);
    for (const auto& ev : events_) {
        ImGui::BulletText("%s", ev.c_str());
        ImGui::Separator();
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
