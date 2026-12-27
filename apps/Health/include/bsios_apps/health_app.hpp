// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "foundationclean/foundationclean.hpp"
#include <array>
#include <filesystem>

namespace bsios_apps {

class HealthApp {
public:
    HealthApp(std::filesystem::path container_dir, bsios::HardwareHAL& hal);
    void log_steps(int delta);
    int steps() const noexcept { return steps_; }
    float bpm() const noexcept { return current_bpm_; }
    void render(float width, float height);

private:
    foundationclean::UserDefaultsClean prefs_;
    bsios::HardwareHAL& hal_;
    int steps_ = 6420;
    int daily_goal_ = 10000;
    float current_bpm_ = 72.0f;
    std::array<float, 48> bpm_history_{};
};

} // namespace bsios_apps
