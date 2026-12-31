// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/shell.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace bsios {

TouchCompositor::TouchCompositor(uint32_t width, uint32_t height, float scale_factor, HardwareHAL& hal)
    : width_(width), height_(height), scale_(scale_factor), hal_(hal) {}

bool TouchCompositor::register_app(const AppIcon& app) {
    if (find_app(app.bundle_id)) return false;
    installed_apps_.push_back(app);
    return true;
}

bool TouchCompositor::register_app_auto(AppIcon app, uint32_t page) {
    app.in_dock = false; // the dock's four slots belong to the system apps
    for (;; ++page) {
        for (uint8_t row = 0; row < kGridRows; ++row) {
            for (uint8_t col = 0; col < kGridCols; ++col) {
                bool taken = std::any_of(installed_apps_.begin(), installed_apps_.end(), [&](const AppIcon& a) {
                    return !a.in_dock && a.grid_page == page && a.row == row && a.col == col;
                });
                if (taken) continue;
                app.grid_page = page;
                app.row = row;
                app.col = col;
                return register_app(app);
            }
        }
    }
}

const AppIcon* TouchCompositor::find_app(const std::string& bundle_id) const noexcept {
    for (const auto& app : installed_apps_) {
        if (app.bundle_id == bundle_id) return &app;
    }
    return nullptr;
}

SystemOverlay TouchCompositor::base_overlay() const noexcept {
    if (locked_) return SystemOverlay::LockScreen;
    return active_bundle_id_.empty() ? SystemOverlay::HomeScreen : SystemOverlay::None;
}

void TouchCompositor::set_airplane_mode(bool on) {
    auto& t = hal_.telemetry();
    if (on && !t.airplane_mode) {
        radios_before_airplane_[0] = t.wifi_enabled;
        radios_before_airplane_[1] = t.bluetooth_enabled;
        t.wifi_enabled = t.bluetooth_enabled = false;
    } else if (!on && t.airplane_mode) {
        t.wifi_enabled = radios_before_airplane_[0];
        t.bluetooth_enabled = radios_before_airplane_[1];
    }
    t.airplane_mode = on;
}

uint32_t TouchCompositor::total_pages() const noexcept {
    uint32_t max_page = 0;
    for (const auto& app : installed_apps_) {
        if (!app.in_dock && app.grid_page > max_page) {
            max_page = app.grid_page;
        }
    }
    return max_page + 1;
}

void TouchCompositor::set_page(uint32_t page) {
    uint32_t max_p = total_pages() - 1;
    current_page_ = std::min(page, max_p);
}

void TouchCompositor::next_page() {
    if (current_page_ + 1 < total_pages()) {
        ++current_page_;
        hal_.trigger_haptic(1);
    }
}

void TouchCompositor::prev_page() {
    if (current_page_ > 0) {
        --current_page_;
        hal_.trigger_haptic(1);
    }
}

void TouchCompositor::unlock_device() {
    locked_ = false;
    overlay_ = base_overlay();
    if (!pending_launch_.empty()) launch_app(std::exchange(pending_launch_, std::string{}));
    lock_drag_offset_ = 0.0f;
    hal_.trigger_haptic(1);
}

void TouchCompositor::lock_device() {
    locked_ = true;
    pending_launch_.clear();
    tracking_touch_ = false;
    overlay_ = SystemOverlay::LockScreen;
    lock_drag_offset_ = 0.0f;
    cc_pull_progress_ = 0.0f;
}

void TouchCompositor::launch_app(const std::string& bundle_id) {
    if (!find_app(bundle_id)) return;
    if (locked_) {
        pending_launch_ = bundle_id;
        overlay_ = SystemOverlay::LockScreen;
        return;
    }
    active_bundle_id_ = bundle_id;
    overlay_ = SystemOverlay::None;
    cc_pull_progress_ = 0.0f;

    recent_bundles_.erase(std::remove(recent_bundles_.begin(), recent_bundles_.end(), bundle_id), recent_bundles_.end());
    recent_bundles_.insert(recent_bundles_.begin(), bundle_id);
    if (recent_bundles_.size() > 8) {
        recent_bundles_.resize(8);
    }
    hal_.trigger_haptic(1);
}

void TouchCompositor::go_home() {
    if (locked_) {
        overlay_ = SystemOverlay::LockScreen;
        return;
    }
    active_bundle_id_.clear();
    overlay_ = SystemOverlay::HomeScreen;
    cc_pull_progress_ = 0.0f;
    hal_.trigger_haptic(1);
}

void TouchCompositor::toggle_control_center() {
    if (overlay_ == SystemOverlay::ControlCenter) {
        overlay_ = base_overlay();
        cc_pull_progress_ = 0.0f;
    } else if (!locked_) {
        overlay_ = SystemOverlay::ControlCenter;
        cc_pull_progress_ = 1.0f;
    }
}

void TouchCompositor::open_app_switcher() {
    if (overlay_ == SystemOverlay::AppSwitcher) {
        overlay_ = base_overlay();
    } else if (!locked_) {
        overlay_ = SystemOverlay::AppSwitcher;
        hal_.trigger_haptic(1);
    }
}

void TouchCompositor::close_app_card(const std::string& bundle_id) {
    recent_bundles_.erase(std::remove(recent_bundles_.begin(), recent_bundles_.end(), bundle_id), recent_bundles_.end());
    if (active_bundle_id_ == bundle_id) {
        active_bundle_id_.clear();
    }
    hal_.trigger_haptic(1);
}

void TouchCompositor::open_notification_center() {
    if (overlay_ == SystemOverlay::NotificationCenter) {
        overlay_ = base_overlay();
    } else {
        overlay_ = SystemOverlay::NotificationCenter;
    }
}

void TouchCompositor::open_spotlight() {
    if (overlay_ == SystemOverlay::Spotlight) {
        overlay_ = base_overlay();
    } else if (!locked_) {
        overlay_ = SystemOverlay::Spotlight;
        hal_.trigger_haptic(1);
    }
}

void TouchCompositor::post_notification(const std::string& source_bundle, const std::string& title, const std::string& body) {
    notifications_.insert(notifications_.begin(), SystemNotification{next_notif_id_++, source_bundle, title, body, 4.5});
    if (notifications_.size() > 20) {
        notifications_.resize(20);
    }
    hal_.trigger_haptic(1);
}

void TouchCompositor::dismiss_notification(uint64_t id) {
    notifications_.erase(
        std::remove_if(notifications_.begin(), notifications_.end(), [id](const auto& n) { return n.id == id; }),
        notifications_.end());
}

void TouchCompositor::clear_all_notifications() {
    notifications_.clear();
}

const SystemNotification* TouchCompositor::active_banner() const noexcept {
    for (const auto& n : notifications_) {
        if (n.remaining_banner_sec > 0.0) {
            return &n;
        }
    }
    return nullptr;
}

void TouchCompositor::dispatch_touch(const TouchPoint& point) {
    if (point.phase == TouchPoint::Phase::Began) {
        tracking_touch_ = true;
        touch_began_sec_ = elapsed_sec_;
        gesture_start_x_ = point.x;
        gesture_start_y_ = point.y;
    } else if (point.phase == TouchPoint::Phase::Moved && tracking_touch_) {
        float dy = point.y - gesture_start_y_;
        if (overlay_ == SystemOverlay::LockScreen && dy < 0.0f) {
            lock_drag_offset_ = -dy;
        } else if (gesture_start_y_ < 48.0f && dy > 45.0f && !locked_ &&
                   overlay_ != SystemOverlay::ControlCenter && overlay_ != SystemOverlay::NotificationCenter) {
            if (gesture_start_x_ > static_cast<float>(width_) * 0.55f) {
                cc_pull_progress_ = 1.0f;
                overlay_ = SystemOverlay::ControlCenter;
            } else {
                overlay_ = SystemOverlay::NotificationCenter;
            }
        }
    } else if (point.phase == TouchPoint::Phase::Ended || point.phase == TouchPoint::Phase::Cancelled) {
        if (tracking_touch_ && point.phase == TouchPoint::Phase::Ended) {
            float dx = point.x - gesture_start_x_;
            float dy = point.y - gesture_start_y_;
            double hold_duration = elapsed_sec_ - touch_began_sec_;
            if (overlay_ == SystemOverlay::LockScreen && dy < -110.0f) {
                unlock_device();
            } else if (gesture_start_y_ > static_cast<float>(height_) - 44.0f && dy < -75.0f && !locked_) {
                if (hold_duration >= 0.28) {
                    open_app_switcher();
                } else {
                    go_home();
                }
            } else if (overlay_ == SystemOverlay::HomeScreen && dy > 95.0f && gesture_start_y_ >= 60.0f) {
                open_spotlight();
            } else if (overlay_ == SystemOverlay::HomeScreen && std::abs(dx) > 70.0f && std::abs(dx) > std::abs(dy)) {
                if (dx < 0.0f) {
                    next_page();
                } else {
                    prev_page();
                }
            }
        }
        tracking_touch_ = false;
        lock_drag_offset_ = 0.0f;
    }
}

void TouchCompositor::tick(double dt_seconds) {
    elapsed_sec_ += dt_seconds;
    for (auto& n : notifications_) {
        if (n.remaining_banner_sec > 0.0) {
            n.remaining_banner_sec = std::max(0.0, n.remaining_banner_sec - dt_seconds);
        }
    }
}

} // namespace bsios
