// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace bsios {

struct DeviceTelemetry {
    float battery_percent = 94.0f;
    bool has_battery = true;
    bool is_charging = false;
    bool wifi_enabled = true;
    bool bluetooth_enabled = true;
    bool airplane_mode = false;
    float brightness = 0.80f;
    float volume = 0.65f;
    std::string carrier_name = "BriansCell 5G";
    int signal_bars = 4;
};

enum class PowerAction { PowerOff, Restart };

class HardwareHAL {
public:
    virtual ~HardwareHAL() = default;
    DeviceTelemetry& telemetry() noexcept { return telemetry_; }
    const DeviceTelemetry& telemetry() const noexcept { return telemetry_; }

    virtual const char* device_name() const noexcept = 0;
    virtual void trigger_haptic(uint8_t intensity) = 0;
    virtual uint64_t uptime_ms() const noexcept = 0;
    // Re-reads sensors. Cheap enough to call every few seconds.
    virtual void poll() {}
    // Applies telemetry().brightness. False means there is no backlight to
    // drive, so the UI dims the picture itself.
    virtual bool apply_brightness() { return false; }
    // False when this host cannot change its own power state.
    virtual bool request_power(PowerAction) { return false; }

protected:
    DeviceTelemetry telemetry_{};
};

class SimulatorHAL final : public HardwareHAL {
public:
    SimulatorHAL();
    const char* device_name() const noexcept override { return "Desktop Simulator"; }
    void trigger_haptic(uint8_t intensity) override;
    uint64_t uptime_ms() const noexcept override;

private:
    uint64_t start_epoch_ms_ = 0;
};

// Linux sysfs-backed device. `sysfs_root` is a parameter so tests can point it
// at a fake tree.
class LinuxDeviceHAL final : public HardwareHAL {
public:
    explicit LinuxDeviceHAL(std::filesystem::path sysfs_root = "/sys");
    const char* device_name() const noexcept override { return "BriansPhone ARM64"; }
    void trigger_haptic(uint8_t intensity) override;
    uint64_t uptime_ms() const noexcept override;
    void poll() override;
    bool apply_brightness() override;
    bool request_power(PowerAction action) override;

private:
    std::filesystem::path sysfs_;
    uint64_t start_epoch_ms_ = 0;
};

} // namespace bsios
