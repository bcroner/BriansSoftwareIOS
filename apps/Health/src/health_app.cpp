// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/health_app.hpp"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bsios_apps {

HealthApp::HealthApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal)
    : prefs_(std::move(container_dir) / "Library" / "Preferences" / "health_defaults.json"), hal_(hal) {
    steps_ = static_cast<int>(prefs_.get_double("steps", 6420.0));
    daily_goal_ = static_cast<int>(prefs_.get_double("daily_goal", 10000.0));
    for (size_t i = 0; i < bpm_history_.size(); ++i) {
        bpm_history_[i] = 68.0f + 8.0f * std::sin(static_cast<float>(i) * 0.35f);
    }
}

void HealthApp::log_steps(int delta) {
    steps_ = std::max(0, steps_ + delta);
    prefs_.set_double("steps", static_cast<double>(steps_));
    prefs_.save();
    hal_.trigger_haptic(1);
}

void HealthApp::render(float width, float height) {
    double t = static_cast<double>(hal_.uptime_ms()) / 1000.0;
    current_bpm_ = 72.0f + 6.0f * static_cast<float>(std::sin(t * 1.4));

    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.22f, 0.37f, 1.0f), "Health — Biometric & Activity Telemetry");
    ImGui::Separator();

    float progress = std::clamp(static_cast<float>(steps_) / static_cast<float>(std::max(1, daily_goal_)), 0.0f, 1.0f);

    ImGui::SetCursorPos(ImVec2(16.0f, 88.0f));
    ImGui::Text("Daily Steps: %d / %d", steps_, daily_goal_);
    ImGui::SetCursorPos(ImVec2(16.0f, 112.0f));
    ImGui::ProgressBar(progress, ImVec2(width - 32.0f, 22.0f));

    ImGui::SetCursorPos(ImVec2(16.0f, 144.0f));
    if (ImGui::Button("+500 Steps", ImVec2(110.0f, 30.0f))) {
        log_steps(500);
    }
    ImGui::SameLine();
    if (ImGui::Button("+2,000 Steps", ImVec2(120.0f, 30.0f))) {
        log_steps(2000);
    }

    ImGui::SetCursorPos(ImVec2(16.0f, 190.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.45f, 1.0f), "Heart Rate: %.0f BPM (Resting Normal)", current_bpm_);

    ImGui::SetCursorPos(ImVec2(16.0f, 216.0f));
    ImGui::PlotLines("##BpmPlot", bpm_history_.data(), static_cast<int>(bpm_history_.size()),
                     0, "60-Min BPM Trend", 50.0f, 110.0f, ImVec2(width - 32.0f, height - 310.0f));

    ImGui::SetCursorPos(ImVec2(16.0f, height - 80.0f));
    ImGui::TextDisabled("Stored locally in sandboxed Health container (AGPL-3.0)");
}

} // namespace bsios_apps
