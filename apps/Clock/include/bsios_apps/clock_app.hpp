// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include "uikitclean/app.hpp"
#include <ctime>
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

struct AlarmItem {
    std::string label;
    int hour = 0;
    int minute = 0;
    bool enabled = false;
};

// Broken-down time in a POSIX TZ rule such as "PST8PDT,M3.2.0,M11.1.0", which
// needs no tzdata on the device. UI thread only (it swaps the TZ variable).
std::tm local_time_in(std::time_t t, const char* posix_tz);

class ClockApp final : public uikitclean::App {
public:
    ClockApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus);

    void start_timer(double seconds);
    double timer_remaining() const noexcept { return timer_remaining_sec_; }
    void toggle_stopwatch() noexcept { sw_running_ = !sw_running_; }
    double stopwatch_elapsed() const noexcept { return sw_elapsed_sec_; }
    void add_alarm(const AlarmItem& alarm);
    const std::vector<AlarmItem>& alarms() const noexcept { return alarms_; }
    // Fires alarms for the minute `local` falls in. Called by update().
    void check_alarms(const std::tm& local);

    void update(double dt_seconds) override;
    void render(float width, float height) override;

private:
    void load();
    void save() const;

    std::filesystem::path alarms_file_;
    bsios::HardwareHAL& hal_;
    foundationclean::PortBus& ipc_bus_;
    std::vector<AlarmItem> alarms_;
    int last_alarm_minute_ = -1;
    std::string new_label_;
    int new_hour_ = 7, new_minute_ = 0;
    bool sw_running_ = false;
    double sw_elapsed_sec_ = 0.0;
    std::vector<double> sw_laps_;
    bool timer_running_ = false;
    double timer_remaining_sec_ = 0.0;
};

} // namespace bsios_apps
