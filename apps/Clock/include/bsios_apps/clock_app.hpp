// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include <string>
#include <vector>

namespace bsios_apps {

struct AlarmItem {
    std::string label;
    int hour;
    int minute;
    bool enabled;
};

class ClockApp {
public:
    ClockApp(bsios::HardwareHAL& hal, foundationclean::PortBus& ipc_bus);
    void start_timer(double seconds);
    double timer_remaining() const noexcept { return timer_remaining_sec_; }
    void render(float width, float height);

private:
    bsios::HardwareHAL& hal_;
    foundationclean::PortBus& ipc_bus_;
    std::vector<AlarmItem> alarms_;

    bool sw_running_ = false;
    double sw_elapsed_sec_ = 0.0;
    std::vector<double> sw_laps_;

    bool timer_running_ = false;
    double timer_remaining_sec_ = 0.0;
};

} // namespace bsios_apps
