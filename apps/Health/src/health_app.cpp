// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/health_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <sstream>

namespace bsios_apps {

HealthApp::HealthApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal)
    : prefs_(std::move(container_dir) / "Library" / "Preferences" / "health_defaults.json"), hal_(hal) {
    day_ = prefs_.get_string("day");
    steps_ = static_cast<int>(std::clamp(prefs_.get_double("steps", 0.0), 0.0, 1e6));
    daily_goal_ = static_cast<int>(std::clamp(prefs_.get_double("daily_goal", 10000.0), 1000.0, 50000.0));
    std::istringstream in(prefs_.get_string("bpm_log"));
    for (float v; in >> v;) bpm_log_.push_back(v);
    roll_day();
}

void HealthApp::roll_day() {
    std::time_t now = std::time(nullptr);
    std::tm t{};
    localtime_r(&now, &t);
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &t);
    if (day_ == buf) return;
    if (!day_.empty()) steps_ = 0; // a new day; the first run just adopts today
    day_ = buf;
    prefs_.set_string("day", day_);
    prefs_.set_double("steps", steps_);
    prefs_.save();
}

void HealthApp::update(double) { roll_day(); }

void HealthApp::log_steps(int delta) {
    steps_ = std::clamp(steps_ + delta, 0, 1000000);
    prefs_.set_double("steps", steps_);
    prefs_.save();
    hal_.trigger_haptic(1);
}

void HealthApp::log_heart_rate(int bpm) {
    bpm_log_.push_back(static_cast<float>(std::clamp(bpm, 30, 220)));
    if (bpm_log_.size() > 48) bpm_log_.erase(bpm_log_.begin());
    std::string s;
    for (float v : bpm_log_) s += std::to_string(static_cast<int>(v)) + " ";
    prefs_.set_string("bpm_log", s);
    prefs_.save();
    hal_.trigger_haptic(1);
}

void HealthApp::render(float width, float height) {
    uikitclean::title_bar("Health", 0xFFFF375F);
    ImGui::Text("Steps today: %d of %d", steps_, daily_goal_);
    ImGui::SetCursorPosX(14.0f);
    ImGui::ProgressBar(std::min(1.0f, static_cast<float>(steps_) / static_cast<float>(daily_goal_)), ImVec2(width - 28.0f, 22.0f));
    ImGui::SetCursorPosX(14.0f);
    if (ImGui::Button("+500", ImVec2(80.0f, 32.0f))) log_steps(500);
    ImGui::SameLine();
    if (ImGui::Button("+2,000", ImVec2(80.0f, 32.0f))) log_steps(2000);
    ImGui::SameLine();
    if (ImGui::Button("-500", ImVec2(80.0f, 32.0f))) log_steps(-500);
    ImGui::SetCursorPosX(14.0f);
    ImGui::SetNextItemWidth(width - 110.0f);
    if (ImGui::SliderInt("Goal", &daily_goal_, 1000, 30000)) daily_goal_ = daily_goal_ / 500 * 500;
    if (ImGui::IsItemDeactivatedAfterEdit()) {
        prefs_.set_double("daily_goal", daily_goal_);
        prefs_.save();
    }

    ImGui::SetCursorPos(ImVec2(14.0f, 236.0f));
    ImGui::TextUnformatted("Heart rate log");
    ImGui::SetCursorPosX(14.0f);
    ImGui::SetNextItemWidth(width - 160.0f);
    ImGui::SliderInt("##Bpm", &bpm_entry_, 30, 220, "%d BPM");
    ImGui::SameLine();
    if (ImGui::Button("Log", ImVec2(80.0f, 0.0f))) log_heart_rate(bpm_entry_);
    ImGui::SetCursorPosX(14.0f);
    if (bpm_log_.empty()) {
        ImGui::TextDisabled("Nothing logged yet.");
    } else {
        ImGui::PlotLines("##BpmPlot", bpm_log_.data(), static_cast<int>(bpm_log_.size()), 0, "entries you logged", 30.0f, 220.0f,
                         ImVec2(width - 28.0f, std::max(80.0f, std::min(220.0f, height - 420.0f))));
    }
    ImGui::SetCursorPos(ImVec2(14.0f, height - 76.0f));
    ImGui::PushTextWrapPos(width - 14.0f);
    ImGui::TextDisabled("Manual entries only: this device has no motion or pulse sensor. Stored on the device. Not medical advice.");
    ImGui::PopTextWrapPos();
}

} // namespace bsios_apps
