// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "bsios/hal.hpp"
#include "bsios/on_screen_keyboard.hpp"
#include "bsios/shell.hpp"
#include "foundationclean/foundationclean.hpp"
#include "foundationclean/plugin_loader.hpp"
#include "mediaclean/audio.hpp"
#include "uikitclean/app.hpp"
#include "watch_link.hpp"

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct ImGuiWindow;

namespace bsios {

constexpr float kScreenWidth = 393.0f;
constexpr float kScreenHeight = 852.0f;

// The whole phone: shell, overlays, built-in apps and plugins. Hosts (the SDL
// simulator, the ARM64 init, the tests) own the ImGui context and call:
//
//   ui.pointer(...)            for input
//   ImGui::NewFrame(); ui.frame(dt); ImGui::Render();
class SystemUI {
public:
    struct Config {
        std::filesystem::path sandbox_root;
        std::filesystem::path backups_dir;
        std::filesystem::path applications_dir; // empty: no dynamic plugins
        std::vector<const foundationclean::BsAppDescriptor*> builtin_plugins;
        bool on_screen_keyboard = false; // default until the user changes it
        std::string watch_address;       // default for the Watch app
        std::string default_time_zone;   // POSIX TZ, empty: host's own
    };

    SystemUI(Config config, HardwareHAL& hal, mediaclean::AudioBackend& audio);
    ~SystemUI();

    // Fonts and colours. Call once per ImGui context, before the first frame.
    static void apply_theme();

    // Logical coordinates (393 x 852). Returns true when the event belongs to
    // the on-screen keyboard and must not reach ImGui.
    bool pointer(TouchPoint::Phase phase, float x, float y);
    // The hardware power key: locks, or wakes the lock screen.
    void power_key() { compositor_.lock_device(); }

    void frame(double dt_seconds);

    TouchCompositor& compositor() noexcept { return compositor_; }
    foundationclean::DynamicBsAppLoader& plugins() noexcept { return plugins_; }
    foundationclean::PortBus& bus() noexcept { return bus_; }
    uikitclean::App* app(const std::string& bundle_id) const;
    bsnet::WatchLink& watch() noexcept { return watch_; }
    OnScreenKeyboard& keyboard() noexcept { return keyboard_; }

    // Rebuilds every app from what is on disk (after a restore).
    void reload();

private:
    friend class SettingsApp;
    friend class OpenStoreApp;

    void create_apps();
    void load_settings();
    void save_settings();
    void sync_plugins();
    void run_plugin_lifecycle(bool shutting_down);
    foundationclean::BsAppHostContext plugin_context(const foundationclean::LoadedBsApp& p, std::string& container, float h) const;
    void pump_ipc();
    void apply_time_zone();
    void update_watch(double dt);
    void touch_scroll();

    void draw_status_bar();
    void draw_lock_screen();
    void draw_home();
    void draw_app(float height);
    void draw_app_switcher();
    void draw_control_center();
    void draw_notification_center();
    void draw_spotlight();
    void draw_banner();
    void draw_home_indicator();

    Config config_;
    HardwareHAL& hal_;
    mediaclean::AudioBackend& audio_;
    foundationclean::SandboxedBundleLoader sandbox_;
    foundationclean::DynamicBsAppLoader plugins_;
    foundationclean::PortBus bus_;
    std::unique_ptr<foundationclean::UserDefaultsClean> defaults_;
    TouchCompositor compositor_;
    std::map<std::string, std::unique_ptr<uikitclean::App>> apps_;
    OnScreenKeyboard keyboard_;
    bsnet::WatchLink watch_;
    uint64_t last_watch_notification_ = 0;

    std::string shown_app_;
    std::string spotlight_query_;
    bool spotlight_focused_ = false;
    std::string pending_restore_;
    std::string time_zone_;
    std::optional<std::string> host_time_zone_; // TZ as the host had it
    bool keyboard_enabled_ = false;
    bool backlight_ = false;
    float applied_brightness_ = -1.0f;
    double since_poll_ = 0.0;
    bool settings_dirty_ = false;

    ImGuiWindow* scroll_window_ = nullptr;
    bool scrolling_ = false;
};

} // namespace bsios
