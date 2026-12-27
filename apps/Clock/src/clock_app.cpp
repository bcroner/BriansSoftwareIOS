// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/clock_app.hpp"
#include "imgui.h"
#include <algorithm>
#include <cstdio>
#include <ctime>

namespace bsios_apps {

ClockApp::ClockApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus)
    : hal_(hal), ipc_bus_(ipc_bus) {
    alarms_ = {
        {"Wake Up — Anaheim", 7, 0, true},
        {"BriansSoftware Daily Sync", 9, 30, true},
        {"Evening Wind Down", 22, 0, false}
    };
}

void ClockApp::start_timer(double seconds) {
    timer_remaining_sec_ = std::max(1.0, seconds);
    timer_running_ = true;
    hal_.trigger_haptic(1);
}

void ClockApp::render(float width, float height) {
    if (sw_running_) {
        sw_elapsed_sec_ += 1.0 / 60.0;
    }
    if (timer_running_) {
        timer_remaining_sec_ -= 1.0 / 60.0;
        if (timer_remaining_sec_ <= 0.0) {
            timer_remaining_sec_ = 0.0;
            timer_running_ = false;
            hal_.trigger_haptic(2);
            ipc_bus_.send_text("com.brianssoftware.clock", "com.brianssoftware.kernel.ipc",
                               "clock.timer_done", "Countdown timer finished!");
        }
    }

    ImGui::SetCursorPos(ImVec2(14.0f, 52.0f));
    ImGui::TextColored(ImVec4(1.0f, 0.65f, 0.10f, 1.0f), "Clock — World, Alarms, Stopwatch & Timer");
    ImGui::Separator();

    ImGui::SetCursorPos(ImVec2(14.0f, 84.0f));
    if (ImGui::BeginTabBar("##ClockTabs")) {
        if (ImGui::BeginTabItem("World")) {
            std::time_t now = std::time(nullptr);
            std::tm utc = *std::gmtime(&now);
            int anaheim_h = (utc.tm_hour + 16) % 24;
            int ny_h = (utc.tm_hour + 19) % 24;
            int tokyo_h = (utc.tm_hour + 9) % 24;

            ImGui::Text("Anaheim, CA (PST):   %02d:%02d:%02d", anaheim_h, utc.tm_min, utc.tm_sec);
            ImGui::Separator();
            ImGui::Text("New York, NY (EST):  %02d:%02d:%02d", ny_h, utc.tm_min, utc.tm_sec);
            ImGui::Separator();
            ImGui::Text("London, UK (UTC):    %02d:%02d:%02d", utc.tm_hour, utc.tm_min, utc.tm_sec);
            ImGui::Separator();
            ImGui::Text("Tokyo, JP (JST):     %02d:%02d:%02d", tokyo_h, utc.tm_min, utc.tm_sec);
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Alarms")) {
            for (size_t i = 0; i < alarms_.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                char label[128];
                std::snprintf(label, sizeof(label), "%02d:%02d  —  %s",
                              alarms_[i].hour, alarms_[i].minute, alarms_[i].label.c_str());
                if (ImGui::Checkbox(label, &alarms_[i].enabled)) {
                    hal_.trigger_haptic(1);
                }
                ImGui::PopID();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Stopwatch")) {
            int mins = static_cast<int>(sw_elapsed_sec_) / 60;
            double secs = sw_elapsed_sec_ - mins * 60;
            ImGui::SetWindowFontScale(1.8f);
            ImGui::Text("%02d:%05.2f", mins, secs);
            ImGui::SetWindowFontScale(1.0f);

            if (ImGui::Button(sw_running_ ? "Stop" : "Start", ImVec2(90.0f, 32.0f))) {
                sw_running_ = !sw_running_;
                hal_.trigger_haptic(1);
            }
            ImGui::SameLine();
            if (ImGui::Button("Lap", ImVec2(80.0f, 32.0f)) && sw_running_) {
                sw_laps_.insert(sw_laps_.begin(), sw_elapsed_sec_);
            }
            ImGui::SameLine();
            if (ImGui::Button("Reset", ImVec2(80.0f, 32.0f))) {
                sw_running_ = false;
                sw_elapsed_sec_ = 0.0;
                sw_laps_.clear();
            }
            ImGui::Separator();
            for (size_t i = 0; i < sw_laps_.size(); ++i) {
                ImGui::BulletText("Lap %zu: %.2fs", sw_laps_.size() - i, sw_laps_[i]);
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Timer")) {
            int rem = static_cast<int>(timer_remaining_sec_ + 0.99);
            ImGui::SetWindowFontScale(1.8f);
            ImGui::Text("%02d:%02d", rem / 60, rem % 60);
            ImGui::SetWindowFontScale(1.0f);

            if (ImGui::Button("1 Min", ImVec2(78.0f, 30.0f))) start_timer(60.0);
            ImGui::SameLine();
            if (ImGui::Button("5 Min", ImVec2(78.0f, 30.0f))) start_timer(300.0);
            ImGui::SameLine();
            if (ImGui::Button("10 Sec", ImVec2(78.0f, 30.0f))) start_timer(10.0);
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(78.0f, 30.0f))) {
                timer_running_ = false;
                timer_remaining_sec_ = 0.0;
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    (void)width;
    (void)height;
}

} // namespace bsios_apps
