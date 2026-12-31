// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "bsios/shell.hpp"
#include "foundationclean/plugin_loader.hpp"
#include "uikitclean/app.hpp"
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace bsios_apps {

class ActivityMonitorApp final : public uikitclean::App {
public:
    ActivityMonitorApp(bsios::HardwareHAL& hal, bsios::TouchCompositor& compositor,
                       foundationclean::DynamicBsAppLoader& plugin_loader, std::filesystem::path sandbox_root);
    void update(double dt_seconds) override;
    void on_show() override { measure_containers(); }
    void render(float width, float height) override;

private:
    void measure_containers();

    bsios::HardwareHAL& hal_;
    bsios::TouchCompositor& compositor_;
    foundationclean::DynamicBsAppLoader& plugin_loader_;
    std::filesystem::path sandbox_root_;
    std::array<float, 60> cpu_history_{};
    size_t cursor_ = 0;
    double since_sample_ = 0.0, last_cpu_sec_ = 0.0;
    float memory_mb_ = 0.0f;
    struct Container { std::string id; uintmax_t bytes; };
    std::vector<Container> containers_;
};

} // namespace bsios_apps
