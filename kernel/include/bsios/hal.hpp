// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>

namespace bsios {

struct DeviceTelemetry {
    float battery_percent = 94.0f;
    bool is_charging = false;
    bool wifi_enabled = true;
    bool bluetooth_enabled = true;
    bool airplane_mode = false;
    float brightness = 0.80f;
    float volume = 0.65f;
    std::string carrier_name = "BriansCell 5G";
    int signal_bars = 4;
};

class HardwareHAL {
public:
    virtual ~HardwareHAL() = default;
    virtual DeviceTelemetry& telemetry() noexcept = 0;
    virtual const DeviceTelemetry& telemetry() const noexcept = 0;
    virtual void trigger_haptic(uint8_t intensity) = 0;
    virtual uint64_t uptime_ms() const noexcept = 0;
};

class SimulatorHAL final : public HardwareHAL {
public:
    SimulatorHAL();
    DeviceTelemetry& telemetry() noexcept override { return telemetry_; }
    const DeviceTelemetry& telemetry() const noexcept override { return telemetry_; }
    void trigger_haptic(uint8_t intensity) override;
    uint64_t uptime_ms() const noexcept override;

private:
    DeviceTelemetry telemetry_{};
    uint64_t start_epoch_ms_ = 0;
};

} // namespace bsios
