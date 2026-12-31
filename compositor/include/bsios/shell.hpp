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

struct SystemNotification {
    uint64_t id = 0;
    std::string source_bundle;
    std::string title;
    std::string body;
    double remaining_banner_sec = 4.0;
};

enum class SystemOverlay {
    None,
    LockScreen,
    HomeScreen,
    AppSwitcher,
    ControlCenter,
    NotificationCenter,
    Spotlight
};

class TouchCompositor {
public:
    static constexpr uint8_t kGridCols = 4;
    static constexpr uint8_t kGridRows = 6;

    TouchCompositor(uint32_t width, uint32_t height, float scale_factor, HardwareHAL& hal);

    // False (and no change) when the bundle id is already installed.
    bool register_app(const AppIcon& app);
    // Places the icon in the first free home-screen cell at or after `page`.
    bool register_app_auto(AppIcon app, uint32_t page);
    const AppIcon* find_app(const std::string& bundle_id) const noexcept;
    void dispatch_touch(const TouchPoint& point);
    void tick(double dt_seconds);

    void unlock_device();
    void lock_device();
    void launch_app(const std::string& bundle_id);
    void go_home();
    void set_airplane_mode(bool on);
    void toggle_control_center();
    void open_app_switcher();
    void close_app_card(const std::string& bundle_id);
    void open_notification_center();
    void open_spotlight();
    void post_notification(const std::string& source_bundle, const std::string& title, const std::string& body);
    void dismiss_notification(uint64_t id);
    void clear_all_notifications();

    void set_page(uint32_t page);
    void next_page();
    void prev_page();
    uint32_t current_page() const noexcept { return current_page_; }
    uint32_t total_pages() const noexcept;

    SystemOverlay active_overlay() const noexcept { return overlay_; }
    const std::string& foreground_bundle_id() const noexcept { return active_bundle_id_; }
    const std::vector<AppIcon>& apps() const noexcept { return installed_apps_; }
    const std::vector<std::string>& recent_apps() const noexcept { return recent_bundles_; }
    const std::vector<SystemNotification>& notifications() const noexcept { return notifications_; }
    const SystemNotification* active_banner() const noexcept;
    HardwareHAL& hal() noexcept { return hal_; }

    float lock_drag_offset() const noexcept { return lock_drag_offset_; }
    bool locked() const noexcept { return locked_; }
    float cc_pull_progress() const noexcept { return cc_pull_progress_; }

private:
    SystemOverlay base_overlay() const noexcept;

    uint32_t width_;
    uint32_t height_;
    [[maybe_unused]] float scale_;
    HardwareHAL& hal_;

    SystemOverlay overlay_ = SystemOverlay::LockScreen;
    uint32_t current_page_ = 0;
    std::string active_bundle_id_;
    std::vector<AppIcon> installed_apps_;
    std::vector<std::string> recent_bundles_;
    std::vector<SystemNotification> notifications_;
    uint64_t next_notif_id_ = 1;

    bool locked_ = true;
    bool radios_before_airplane_[2] = {true, true};
    std::string pending_launch_; // app chosen while locked, opened on unlock
    bool tracking_touch_ = false;
    double touch_began_sec_ = 0.0;
    double elapsed_sec_ = 0.0;
    float gesture_start_x_ = 0.0f;
    float gesture_start_y_ = 0.0f;
    float lock_drag_offset_ = 0.0f;
    float cc_pull_progress_ = 0.0f;
};

} // namespace bsios
