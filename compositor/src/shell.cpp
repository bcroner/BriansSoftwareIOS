// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/shell.hpp"
#include <algorithm>

namespace bsios {

TouchCompositor::TouchCompositor(uint32_t width, uint32_t height, float scale_factor, HardwareHAL& hal)
    : width_(width), height_(height), scale_(scale_factor), hal_(hal) {}

void TouchCompositor::register_app(const AppIcon& app) {
    installed_apps_.push_back(app);
}

void TouchCompositor::unlock_device() {
    overlay_ = active_bundle_id_.empty() ? SystemOverlay::HomeScreen : SystemOverlay::None;
    lock_drag_offset_ = 0.0f;
    hal_.trigger_haptic(1);
}

void TouchCompositor::lock_device() {
    overlay_ = SystemOverlay::LockScreen;
    lock_drag_offset_ = 0.0f;
    cc_pull_progress_ = 0.0f;
}

void TouchCompositor::launch_app(const std::string& bundle_id) {
    active_bundle_id_ = bundle_id;
    overlay_ = SystemOverlay::None;
    cc_pull_progress_ = 0.0f;
    hal_.trigger_haptic(1);
}

void TouchCompositor::go_home() {
    active_bundle_id_.clear();
    overlay_ = SystemOverlay::HomeScreen;
    cc_pull_progress_ = 0.0f;
    hal_.trigger_haptic(1);
}

void TouchCompositor::toggle_control_center() {
    if (overlay_ == SystemOverlay::ControlCenter) {
        overlay_ = active_bundle_id_.empty() ? SystemOverlay::HomeScreen : SystemOverlay::None;
        cc_pull_progress_ = 0.0f;
    } else if (overlay_ != SystemOverlay::LockScreen) {
        overlay_ = SystemOverlay::ControlCenter;
        cc_pull_progress_ = 1.0f;
    }
}

void TouchCompositor::dispatch_touch(const TouchPoint& point) {
    if (point.phase == TouchPoint::Phase::Began) {
        tracking_touch_ = true;
        gesture_start_x_ = point.x;
        gesture_start_y_ = point.y;
    } else if (point.phase == TouchPoint::Phase::Moved && tracking_touch_) {
        float dy = point.y - gesture_start_y_;
        if (overlay_ == SystemOverlay::LockScreen && dy < 0.0f) {
            lock_drag_offset_ = -dy;
        } else if (gesture_start_y_ < 48.0f && gesture_start_x_ > width_ * 0.55f && dy > 0.0f) {
            cc_pull_progress_ = std::clamp(dy / 180.0f, 0.0f, 1.0f);
            if (cc_pull_progress_ > 0.35f) {
                overlay_ = SystemOverlay::ControlCenter;
            }
        }
    } else if (point.phase == TouchPoint::Phase::Ended || point.phase == TouchPoint::Phase::Cancelled) {
        if (tracking_touch_) {
            float dy = point.y - gesture_start_y_;
            if (overlay_ == SystemOverlay::LockScreen && dy < -110.0f) {
                unlock_device();
            } else if (gesture_start_y_ > height_ - 44.0f && dy < -75.0f && overlay_ != SystemOverlay::LockScreen) {
                go_home();
            }
        }
        tracking_touch_ = false;
        lock_drag_offset_ = 0.0f;
    }
}

void TouchCompositor::tick(double /*dt_seconds*/) {}

} // namespace bsios
