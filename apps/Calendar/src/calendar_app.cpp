// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/calendar_app.hpp"
#include "foundationclean/foundationclean.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <sstream>

namespace bsios_apps {

namespace {

const char* const kSeparator = "  —  "; // on-disk format since v1.1.0

bool valid_date(const std::string& s) {
    int y = 0, m = 0, d = 0, used = 0;
    if (s.size() != 10 || std::sscanf(s.c_str(), "%4d-%2d-%2d%n", &y, &m, &d, &used) != 3 || used != 10) return false;
    using namespace std::chrono;
    return y > 0 && m > 0 && d > 0 && year_month_day{year{y}, month{static_cast<unsigned>(m)}, day{static_cast<unsigned>(d)}}.ok();
}

std::string date_string(int y, int m, int d) {
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", y, m, d);
    return buf;
}

std::tm today() {
    std::time_t now = std::time(nullptr);
    std::tm t{};
    localtime_r(&now, &t);
    return t;
}

} // namespace

CalendarApp::CalendarApp(std::filesystem::path container_dir)
    : events_file_(std::move(container_dir) / "Documents" / "events.txt") {
    std::tm t = today();
    year_ = t.tm_year + 1900;
    month_ = t.tm_mon + 1;
    selected_ = date_string(year_, month_, t.tm_mday);
    load_events();
}

void CalendarApp::load_events() {
    auto text = foundationclean::read_file(events_file_);
    if (!text) return;
    std::istringstream in(*text);
    for (std::string line; std::getline(in, line);) {
        size_t sep = line.find(kSeparator);
        if (sep == 10 && valid_date(line.substr(0, 10))) events_.push_back({line.substr(0, 10), line.substr(sep + std::string(kSeparator).size())});
    }
}

void CalendarApp::save_events() const {
    std::string out;
    for (const auto& ev : events_) out += ev.date + kSeparator + ev.title + "\n";
    foundationclean::write_file_atomic(events_file_, out);
}

bool CalendarApp::add_event(const std::string& date_str, const std::string& title) {
    std::string t = title;
    std::replace(t.begin(), t.end(), '\n', ' ');
    if (!valid_date(date_str) || t.find_first_not_of(' ') == std::string::npos) return false;
    events_.push_back({date_str, t});
    std::stable_sort(events_.begin(), events_.end(), [](const Event& a, const Event& b) { return a.date < b.date; });
    save_events();
    return true;
}

void CalendarApp::render(float width, float height) {
    using namespace std::chrono;
    uikitclean::title_bar("Calendar", 0xFFFF453A);
    if (uikitclean::title_button("Today", width)) {
        std::tm t = today();
        year_ = t.tm_year + 1900;
        month_ = t.tm_mon + 1;
        selected_ = date_string(year_, month_, t.tm_mday);
    }

    auto step = [&](int d) {
        month_ += d;
        if (month_ < 1) { month_ = 12; --year_; }
        if (month_ > 12) { month_ = 1; ++year_; }
    };
    static const char* const kMonths[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    if (ImGui::Button("<", ImVec2(40.0f, 0.0f))) step(-1);
    ImGui::SameLine();
    if (ImGui::Button(">", ImVec2(40.0f, 0.0f))) step(1);
    ImGui::SameLine();
    ImGui::Text("%s %d", kMonths[month_ - 1], year_);

    const float cell = (width - 28.0f) / 7.0f, top = 128.0f, row_h = 36.0f;
    static const char* const kDays[] = {"S", "M", "T", "W", "T", "F", "S"};
    for (int i = 0; i < 7; ++i) {
        ImGui::SetCursorPos(ImVec2(14.0f + cell * static_cast<float>(i) + cell * 0.5f - 4.0f, top));
        ImGui::TextDisabled("%s", kDays[i]);
    }
    year_month_day first{year{year_}, month{static_cast<unsigned>(month_)}, day{1}};
    int lead = static_cast<int>(weekday{sys_days{first}}.c_encoding());
    int days = static_cast<int>(static_cast<unsigned>(year_month_day_last{first.year(), month_day_last{first.month()}}.day()));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (int d = 1; d <= days; ++d) {
        int slot = lead + d - 1;
        ImVec2 pos(14.0f + cell * static_cast<float>(slot % 7), top + 22.0f + row_h * static_cast<float>(slot / 7));
        std::string date = date_string(year_, month_, d);
        ImGui::SetCursorPos(pos);
        ImGui::PushID(d);
        char label[16];
        std::snprintf(label, sizeof(label), "%d", d);
        ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.5f, 0.5f));
        if (ImGui::Selectable(label, date == selected_, 0, ImVec2(cell - 4.0f, row_h - 6.0f))) selected_ = date;
        ImGui::PopStyleVar();
        ImGui::PopID();
        if (std::any_of(events_.begin(), events_.end(), [&](const Event& e) { return e.date == date; })) {
            ImVec2 w = ImGui::GetWindowPos();
            dl->AddCircleFilled(ImVec2(w.x + pos.x + cell * 0.5f - 2.0f, w.y + pos.y + row_h - 8.0f), 2.5f, IM_COL32(255, 69, 58, 255));
        }
    }

    const float list_top = top + 22.0f + row_h * 6.0f + 8.0f;
    ImGui::SetCursorPos(ImVec2(14.0f, list_top));
    ImGui::SetNextItemWidth(width - 100.0f);
    std::string hint = "New event on " + selected_;
    bool enter = uikitclean::input_text("##EvTitle", title_, hint.c_str(), true);
    ImGui::SameLine();
    if ((ImGui::Button("Add", ImVec2(64.0f, 0.0f)) || enter) && add_event(selected_, title_)) title_.clear();

    ImGui::SetCursorPos(ImVec2(14.0f, list_top + 36.0f));
    ImGui::BeginChild("##CalEvents", ImVec2(width - 28.0f, height - list_top - 70.0f), ImGuiChildFlags_Borders);
    int remove = -1;
    if (events_.empty()) ImGui::TextDisabled("No events yet.");
    for (size_t i = 0; i < events_.size(); ++i) {
        ImGui::PushID(static_cast<int>(i));
        if (ImGui::SmallButton("x")) remove = static_cast<int>(i);
        ImGui::SameLine();
        ImGui::TextColored(events_[i].date == selected_ ? ImVec4(1.0f, 0.45f, 0.40f, 1.0f) : ImVec4(0.6f, 0.65f, 0.72f, 1.0f), "%s", events_[i].date.c_str());
        ImGui::SameLine();
        ImGui::TextWrapped("%s", events_[i].title.c_str());
        ImGui::PopID();
    }
    if (remove >= 0) {
        events_.erase(events_.begin() + remove);
        save_events();
    }
    ImGui::EndChild();
}

} // namespace bsios_apps
