// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "bsios/shell.hpp"
#include "foundationclean/plugin_loader.hpp"
#include <array>
#include <filesystem>

namespace bsios_apps {

class ActivityMonitorApp {
public:
    ActivityMonitorApp(
        bsios::HardwareHAL& hal,
        bsios::TouchCompositor& compositor,
        foundationclean::DynamicBsAppLoader& plugin_loader,
        std::filesystem::path sandbox_root);

    void render(float width, float height);

private:
    bsios::HardwareHAL& hal_;
    bsios::TouchCompositor& compositor_;
    foundationclean::DynamicBsAppLoader& plugin_loader_;
    std::filesystem::path sandbox_root_;
    std::array<float, 48> cpu_load_history_{};
    size_t sample_cursor_ = 0;
};

} // namespace bsios_apps
