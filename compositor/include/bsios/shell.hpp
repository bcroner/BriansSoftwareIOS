// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace bsios {

struct TouchPoint {
    uint32_t id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float pressure = 1.0f;
    enum class Phase { Began, Moved, Ended, Cancelled } phase = Phase::Began;
};

struct AppIcon {
    std::string bundle_id;
    std::string display_name;
    uint32_t accent_rgba;
    uint32_t grid_page;
    uint8_t row;
    uint8_t col;
    bool in_dock;
};

enum class SystemOverlay {
    None,
    LockScreen,
    HomeScreen,
    AppSwitcher,
    ControlCenter,
    NotificationCenter
};

class TouchCompositor {
public:
    TouchCompositor(uint32_t width, uint32_t height, float scale_factor, HardwareHAL& hal);

    void register_app(const AppIcon& app);
    void dispatch_touch(const TouchPoint& point);
    void tick(double dt_seconds);

    void unlock_device();
    void lock_device();
    void launch_app(const std::string& bundle_id);
    void go_home();
    void toggle_control_center();

    SystemOverlay active_overlay() const noexcept { return overlay_; }
    const std::string& foreground_bundle_id() const noexcept { return active_bundle_id_; }
    const std::vector<AppIcon>& apps() const noexcept { return installed_apps_; }
    HardwareHAL& hal() noexcept { return hal_; }

    float lock_drag_offset() const noexcept { return lock_drag_offset_; }
    float cc_pull_progress() const noexcept { return cc_pull_progress_; }

private:
    uint32_t width_;
    uint32_t height_;
    float scale_;
    HardwareHAL& hal_;

    SystemOverlay overlay_ = SystemOverlay::LockScreen;
    std::string active_bundle_id_;
    std::vector<AppIcon> installed_apps_;

    bool tracking_touch_ = false;
    float gesture_start_x_ = 0.0f;
    float gesture_start_y_ = 0.0f;
    float lock_drag_offset_ = 0.0f;
    float cc_pull_progress_ = 0.0f;
};

} // namespace bsios
