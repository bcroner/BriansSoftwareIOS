// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/hal.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>

#if defined(__linux__)
#include <sys/reboot.h>
#include <unistd.h>
#endif

namespace bsios {

namespace {

uint64_t now_ms() {
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

std::string read_word(const std::filesystem::path& p) {
    std::ifstream ifs(p);
    std::string v;
    ifs >> v;
    return v;
}

} // namespace

LinuxDeviceHAL::LinuxDeviceHAL(std::filesystem::path sysfs_root)
    : sysfs_(std::move(sysfs_root)), start_epoch_ms_(now_ms()) {
    telemetry_.carrier_name = "No SIM";
    telemetry_.signal_bars = 0;
    poll();
}

void LinuxDeviceHAL::poll() {
    telemetry_.has_battery = false;
    telemetry_.is_charging = false;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(sysfs_ / "class" / "power_supply", ec)) {
        if (read_word(e.path() / "type") != "Battery") continue;
        std::ifstream ifs(e.path() / "capacity");
        float v = 0.0f;
        if (!(ifs >> v)) continue;
        telemetry_.has_battery = true;
        telemetry_.battery_percent = std::clamp(v, 0.0f, 100.0f);
        std::string status = read_word(e.path() / "status");
        telemetry_.is_charging = status == "Charging" || status == "Full";
        break;
    }
    if (!telemetry_.has_battery) telemetry_.battery_percent = 100.0f; // mains-powered board or VM
}

bool LinuxDeviceHAL::apply_brightness() {
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(sysfs_ / "class" / "backlight", ec)) {
        std::ifstream max_file(e.path() / "max_brightness");
        long max_level = 0;
        if (!(max_file >> max_level) || max_level <= 0) continue;
        long level = std::lround(std::clamp(telemetry_.brightness, 0.0f, 1.0f) * static_cast<float>(max_level));
        std::ofstream out(e.path() / "brightness");
        out << std::max(1L, level); // never fully off: the user could not undo it
        out.flush();
        if (out) return true;
    }
    return false;
}

void LinuxDeviceHAL::trigger_haptic(uint8_t intensity) {
    const auto led = sysfs_ / "class" / "leds" / "vibrator";
    std::error_code ec;
    if (!std::filesystem::exists(led, ec)) return;
    std::ofstream(led / "trigger") << "transient";
    // `duration` makes the kernel stop the motor; writing only `brightness`
    // would leave it spinning.
    std::ofstream duration(led / "duration");
    if (!duration.is_open()) return;
    duration << (intensity > 1 ? 40 : 15);
    duration.close();
    std::ofstream(led / "activate") << (intensity > 0 ? 1 : 0);
}

uint64_t LinuxDeviceHAL::uptime_ms() const noexcept {
    return now_ms() - start_epoch_ms_;
}

bool LinuxDeviceHAL::request_power(PowerAction action) {
#if defined(__linux__)
    if (getpid() != 1) return false; // only the real init may do this
    sync();
    return reboot(action == PowerAction::Restart ? RB_AUTOBOOT : RB_POWER_OFF) == 0;
#else
    (void)action;
    return false;
#endif
}

} // namespace bsios
