// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include "uikitclean/app.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class HealthApp final : public uikitclean::App {
public:
    HealthApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal);

    void log_steps(int delta);
    void log_heart_rate(int bpm);
    int steps() const noexcept { return steps_; }
    void update(double dt_seconds) override;
    void render(float width, float height) override;

private:
    void roll_day();

    foundationclean::UserDefaultsClean prefs_;
    bsios::HardwareHAL& hal_;
    std::string day_;
    int steps_ = 0;
    int daily_goal_ = 10000;
    int bpm_entry_ = 70;
    std::vector<float> bpm_log_;
};

} // namespace bsios_apps
