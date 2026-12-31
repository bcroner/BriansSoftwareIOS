// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/clock_app.hpp"
#include "imgui.h"
#include "uikitclean/widgets.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace bsios_apps {

std::tm local_time_in(std::time_t t, const char* posix_tz) {
    const char* old = std::getenv("TZ");
    std::string saved = old ? old : "";
    bool had = old != nullptr;
    setenv("TZ", posix_tz, 1);
    tzset();
    std::tm out{};
    localtime_r(&t, &out);
    if (had) setenv("TZ", saved.c_str(), 1);
    else unsetenv("TZ");
    tzset();
    return out;
}

ClockApp::ClockApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus)
    : alarms_file_(std::move(container_dir) / "Documents" / "alarms.txt"), hal_(hal), ipc_bus_(ipc_bus) {
    load();
}

void ClockApp::load() {
    auto text = foundationclean::read_file(alarms_file_);
    if (!text) {
        alarms_ = {{"Wake Up", 7, 0, false}, {"BriansSoftware Daily Sync", 9, 30, false}, {"Evening Wind Down", 22, 0, false}};
        return;
    }
    std::istringstream in(*text);
    for (std::string line; std::getline(in, line);) {
        int on = 0, h = 0, m = 0, used = 0;
        if (std::sscanf(line.c_str(), "%d|%d|%d|%n", &on, &h, &m, &used) == 3 && used > 0 && h >= 0 && h < 24 && m >= 0 && m < 60) {
            alarms_.push_back({line.substr(static_cast<size_t>(used)), h, m, on != 0});
        }
    }
}

void ClockApp::save() const {
    std::string out;
    for (const auto& a : alarms_) {
        out += std::to_string(a.enabled ? 1 : 0) + "|" + std::to_string(a.hour) + "|" + std::to_string(a.minute) + "|" + a.label + "\n";
    }
    foundationclean::write_file_atomic(alarms_file_, out);
}

void ClockApp::add_alarm(const AlarmItem& alarm) {
    AlarmItem a = alarm;
    if (a.label.empty()) a.label = "Alarm";
    std::replace(a.label.begin(), a.label.end(), '\n', ' ');
    a.hour = std::clamp(a.hour, 0, 23);
    a.minute = std::clamp(a.minute, 0, 59);
    alarms_.push_back(a);
    std::stable_sort(alarms_.begin(), alarms_.end(), [](const auto& x, const auto& y) { return x.hour * 60 + x.minute < y.hour * 60 + y.minute; });
    save();
}

void ClockApp::start_timer(double seconds) {
    timer_remaining_sec_ = std::max(1.0, seconds);
    timer_running_ = true;
    hal_.trigger_haptic(1);
}

void ClockApp::check_alarms(const std::tm& local) {
    int minute = local.tm_yday * 1440 + local.tm_hour * 60 + local.tm_min;
    if (minute == last_alarm_minute_) return;
    last_alarm_minute_ = minute;
    for (const auto& a : alarms_) {
        if (!a.enabled || a.hour != local.tm_hour || a.minute != local.tm_min) continue;
        hal_.trigger_haptic(2);
        ipc_bus_.send_text("com.brianssoftware.clock", "com.brianssoftware.kernel.ipc", "clock.alarm", a.label);
    }
}

void ClockApp::update(double dt) {
    if (sw_running_) sw_elapsed_sec_ += dt;
    if (timer_running_) {
        timer_remaining_sec_ -= dt;
        if (timer_remaining_sec_ <= 0.0) {
            timer_remaining_sec_ = 0.0;
            timer_running_ = false;
            hal_.trigger_haptic(2);
            ipc_bus_.send_text("com.brianssoftware.clock", "com.brianssoftware.kernel.ipc", "clock.timer_done", "Countdown timer finished");
        }
    }
    std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    check_alarms(local);
}

void ClockApp::render(float width, float /*height*/) {
    uikitclean::title_bar("Clock", 0xFFFF9F0A);
    if (!ImGui::BeginTabBar("##ClockTabs")) return;

    if (ImGui::BeginTabItem("World")) {
        struct City { const char* name; const char* tz; };
        static constexpr City kCities[] = {
            {"Anaheim", "PST8PDT,M3.2.0,M11.1.0"},
            {"New York", "EST5EDT,M3.2.0,M11.1.0"},
            {"London", "GMT0BST,M3.5.0/1,M10.5.0"},
            {"Tokyo", "JST-9"},
        };
        std::time_t now = std::time(nullptr);
        for (const auto& c : kCities) {
            std::tm t = local_time_in(now, c.tz);
            char buf[32];
            std::strftime(buf, sizeof(buf), "%H:%M:%S  %a", &t);
            ImGui::SetCursorPosX(14.0f);
            ImGui::TextUnformatted(c.name);
            ImGui::SameLine(150.0f);
            ImGui::TextUnformatted(buf);
            ImGui::Separator();
        }
        ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("Alarms")) {
        int remove = -1;
        for (size_t i = 0; i < alarms_.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            char label[32];
            std::snprintf(label, sizeof(label), "%02d:%02d", alarms_[i].hour, alarms_[i].minute);
            ImGui::SetCursorPosX(14.0f);
            if (ImGui::Checkbox(label, &alarms_[i].enabled)) {
                hal_.trigger_haptic(1);
                save();
            }
            ImGui::SameLine(110.0f);
            ImGui::TextUnformatted(alarms_[i].label.c_str());
            ImGui::SameLine(width - 80.0f);
            if (ImGui::SmallButton("Delete")) remove = static_cast<int>(i);
            ImGui::PopID();
        }
        if (remove >= 0) {
            alarms_.erase(alarms_.begin() + remove);
            save();
        }
        ImGui::Separator();
        ImGui::SetCursorPosX(14.0f);
        ImGui::SetNextItemWidth(width - 100.0f);
        ImGui::SliderInt("Hour", &new_hour_, 0, 23, "%02d");
        ImGui::SetCursorPosX(14.0f);
        ImGui::SetNextItemWidth(width - 100.0f);
        ImGui::SliderInt("Minute", &new_minute_, 0, 59, "%02d");
        ImGui::SetCursorPosX(14.0f);
        ImGui::SetNextItemWidth(width - 130.0f);
        uikitclean::input_text("##AlarmLabel", new_label_, "Label");
        ImGui::SameLine();
        if (ImGui::Button("Add", ImVec2(84.0f, 0.0f))) {
            add_alarm({new_label_, new_hour_, new_minute_, true});
            new_label_.clear();
        }
        ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("Stopwatch")) {
        int mins = static_cast<int>(sw_elapsed_sec_) / 60;
        ImGui::SetCursorPosX(14.0f);
        ImGui::SetWindowFontScale(2.4f);
        ImGui::Text("%02d:%05.2f", mins, sw_elapsed_sec_ - mins * 60);
        ImGui::SetWindowFontScale(1.0f);
        ImGui::SetCursorPosX(14.0f);
        if (ImGui::Button(sw_running_ ? "Stop" : "Start", ImVec2(90.0f, 34.0f))) {
            toggle_stopwatch();
            hal_.trigger_haptic(1);
        }
        ImGui::SameLine();
        if (ImGui::Button("Lap", ImVec2(80.0f, 34.0f)) && sw_running_) sw_laps_.insert(sw_laps_.begin(), sw_elapsed_sec_);
        ImGui::SameLine();
        if (ImGui::Button("Reset", ImVec2(80.0f, 34.0f))) {
            sw_running_ = false;
            sw_elapsed_sec_ = 0.0;
            sw_laps_.clear();
        }
        for (size_t i = 0; i < sw_laps_.size(); ++i) {
            double prev = i + 1 < sw_laps_.size() ? sw_laps_[i + 1] : 0.0;
            ImGui::SetCursorPosX(14.0f);
            ImGui::Text("Lap %zu    %.2f s    (total %.2f s)", sw_laps_.size() - i, sw_laps_[i] - prev, sw_laps_[i]);
        }
        ImGui::EndTabItem();
    }

    if (ImGui::BeginTabItem("Timer")) {
        int rem = static_cast<int>(timer_remaining_sec_ + 0.99);
        ImGui::SetCursorPosX(14.0f);
        ImGui::SetWindowFontScale(2.4f);
        ImGui::Text("%02d:%02d", rem / 60, rem % 60);
        ImGui::SetWindowFontScale(1.0f);
        ImGui::SetCursorPosX(14.0f);
        struct Preset { const char* label; double sec; };
        for (const Preset& p : {Preset{"10 sec", 10}, Preset{"1 min", 60}, Preset{"5 min", 300}, Preset{"15 min", 900}}) {
            if (ImGui::Button(p.label, ImVec2(84.0f, 34.0f))) start_timer(p.sec);
            ImGui::SameLine();
        }
        ImGui::NewLine();
        ImGui::SetCursorPosX(14.0f);
        if (timer_remaining_sec_ > 0.0) {
            if (ImGui::Button(timer_running_ ? "Pause" : "Resume", ImVec2(110.0f, 34.0f))) timer_running_ = !timer_running_;
            ImGui::SameLine();
            if (ImGui::Button("Cancel", ImVec2(110.0f, 34.0f))) {
                timer_running_ = false;
                timer_remaining_sec_ = 0.0;
            }
        }
        ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
}

} // namespace bsios_apps
