// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/hal.hpp"
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace bsios {

namespace {

uint64_t now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

float read_sysfs_battery() {
    const char* paths[] = {
        "/sys/class/power_supply/battery/capacity",
        "/sys/class/power_supply/BAT0/capacity"
    };
    for (const char* p : paths) {
        std::ifstream ifs(p);
        float val = 0.0f;
        if (ifs >> val) {
            return val;
        }
    }
    return 100.0f;
}

} // namespace

SimulatorHAL::SimulatorHAL() : start_epoch_ms_(now_ms()) {
    telemetry_.battery_percent = read_sysfs_battery();
    telemetry_.carrier_name = "BriansPhone ARM64";
}

void SimulatorHAL::trigger_haptic(uint8_t intensity) {
    std::ofstream ofs("/sys/class/leds/vibrator/brightness");
    if (ofs.is_open()) {
        ofs << (intensity > 0 ? 255 : 0);
    }
}

uint64_t SimulatorHAL::uptime_ms() const noexcept {
    return now_ms() - start_epoch_ms_;
}

} // namespace bsios
