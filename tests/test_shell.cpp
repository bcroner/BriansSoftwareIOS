// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/hal.hpp"
#include "bsios/shell.hpp"
#include "check.hpp"

#include <fstream>

using namespace bsios;
using Phase = TouchPoint::Phase;

namespace {
struct Fixture {
    SimulatorHAL hal;
    TouchCompositor c{393, 852, 3.0f, hal};
    Fixture() {
        c.register_app({"a", "A", 0, 0, 0, 0, false});
        c.register_app({"b", "B", 0, 1, 0, 0, false});
    }
    void swipe(float x0, float y0, float x1, float y1, double seconds = 0.1, Phase last = Phase::Ended) {
        c.dispatch_touch({0, x0, y0, 1, Phase::Began});
        c.tick(seconds);
        c.dispatch_touch({0, x1, y1, 1, Phase::Moved});
        c.dispatch_touch({0, x1, y1, 1, last});
    }
};
void put(const std::filesystem::path& p, const std::string& s) {
    std::filesystem::create_directories(p.parent_path());
    std::ofstream(p) << s;
}
std::string get(const std::filesystem::path& p) {
    std::ifstream f(p);
    std::string s;
    f >> s;
    return s;
}
} // namespace

TEST(lock_screen_guards_everything) {
    Fixture f;
    CHECK(f.c.locked());
    f.c.toggle_control_center();
    f.c.open_app_switcher();
    f.c.open_spotlight();
    f.c.go_home();
    CHECK(f.c.active_overlay() == SystemOverlay::LockScreen);
    f.c.open_notification_center(); // allowed, but closing it returns to the lock
    f.c.open_notification_center();
    CHECK(f.c.active_overlay() == SystemOverlay::LockScreen);
    f.c.launch_app("a"); // from a notification: waits for the unlock
    CHECK(f.c.active_overlay() == SystemOverlay::LockScreen);
    f.c.unlock_device();
    CHECK_EQ(f.c.foreground_bundle_id(), "a");
    f.c.lock_device();
    f.c.unlock_device();
    CHECK_EQ(f.c.foreground_bundle_id(), "a");
}

TEST(gestures) {
    Fixture f;
    f.swipe(200, 700, 200, 650);
    CHECK(f.c.locked()); // too short
    f.swipe(200, 700, 200, 400, 0.1, Phase::Cancelled);
    CHECK(f.c.locked()); // cancelled
    f.swipe(200, 700, 200, 400);
    CHECK(f.c.active_overlay() == SystemOverlay::HomeScreen);
    f.swipe(300, 400, 100, 400);
    CHECK_EQ(f.c.current_page(), 1u);
    f.swipe(300, 400, 100, 400);
    CHECK_EQ(f.c.current_page(), 1u); // no third page
    f.swipe(100, 400, 300, 400);
    CHECK_EQ(f.c.current_page(), 0u);
    f.swipe(300, 10, 300, 200);
    CHECK(f.c.active_overlay() == SystemOverlay::ControlCenter);
    f.c.toggle_control_center();
    f.swipe(100, 10, 100, 200);
    CHECK(f.c.active_overlay() == SystemOverlay::NotificationCenter);
    f.c.open_notification_center();
    f.swipe(200, 300, 200, 500);
    CHECK(f.c.active_overlay() == SystemOverlay::Spotlight);
    f.c.launch_app("a");
    f.swipe(200, 845, 200, 700);
    CHECK(f.c.active_overlay() == SystemOverlay::HomeScreen);
    f.c.launch_app("a");
    f.swipe(200, 845, 200, 700, 0.5); // held
    CHECK(f.c.active_overlay() == SystemOverlay::AppSwitcher);
}

TEST(app_registration_and_layout) {
    Fixture f;
    CHECK(!f.c.register_app({"a", "Again", 0, 0, 0, 0, false}));
    for (int i = 0; i < 40; ++i) f.c.register_app_auto({"auto" + std::to_string(i), "x", 0, 0, 0, 0, true}, 1);
    CHECK_EQ(f.c.apps().size(), size_t{42});
    for (const auto& a : f.c.apps()) {
        for (const auto& b : f.c.apps()) CHECK(&a == &b || a.grid_page != b.grid_page || a.row != b.row || a.col != b.col);
        CHECK(a.row < TouchCompositor::kGridRows && a.col < TouchCompositor::kGridCols);
    }
    CHECK_EQ(f.c.total_pages(), 3u);
    f.c.unlock_device();
    f.c.launch_app("no.such.app");
    CHECK(f.c.active_overlay() == SystemOverlay::HomeScreen);
}

TEST(recents_and_notifications_are_bounded) {
    Fixture f;
    f.c.unlock_device();
    for (int i = 0; i < 12; ++i) {
        f.c.register_app_auto({"r" + std::to_string(i), "x", 0, 0, 0, 0, false}, 0);
        f.c.launch_app("r" + std::to_string(i));
    }
    CHECK_EQ(f.c.recent_apps().size(), size_t{8});
    CHECK_EQ(f.c.recent_apps().front(), "r11");
    f.c.close_app_card("r11");
    CHECK(f.c.foreground_bundle_id().empty());
    for (int i = 0; i < 30; ++i) f.c.post_notification("a", "t", std::to_string(i));
    CHECK_EQ(f.c.notifications().size(), size_t{20});
    CHECK_EQ(f.c.active_banner()->body, "29");
    f.c.tick(10.0);
    CHECK(f.c.active_banner() == nullptr);
}

TEST(airplane_mode_remembers_radios) {
    Fixture f;
    auto& t = f.hal.telemetry();
    t.bluetooth_enabled = false;
    f.c.set_airplane_mode(true);
    f.c.set_airplane_mode(true);
    CHECK(!t.wifi_enabled && !t.bluetooth_enabled);
    f.c.set_airplane_mode(false);
    CHECK(t.wifi_enabled && !t.bluetooth_enabled);
}

TEST(device_hal_reads_sysfs) {
    TempDir t;
    LinuxDeviceHAL empty(t.path);
    CHECK(!empty.telemetry().has_battery);
    CHECK(!empty.apply_brightness());
    empty.trigger_haptic(2); // no motor: no effect
    CHECK(!empty.request_power(PowerAction::Restart)); // tests are not PID 1

    auto cls = t.path / "class";
    put(cls / "power_supply/ac/type", "Mains");
    put(cls / "power_supply/bms/type", "Battery");
    put(cls / "power_supply/bms/capacity", "41");
    put(cls / "power_supply/bms/status", "Charging");
    put(cls / "backlight/panel/max_brightness", "1023");
    put(cls / "backlight/panel/brightness", "7");
    put(cls / "leds/vibrator/duration", "0");
    put(cls / "leds/vibrator/activate", "0");
    LinuxDeviceHAL hal(t.path);
    CHECK_EQ(hal.telemetry().battery_percent, 41.0f);
    CHECK(hal.telemetry().is_charging);
    hal.telemetry().brightness = 0.5f;
    CHECK(hal.apply_brightness());
    CHECK_EQ(get(cls / "backlight/panel/brightness"), "512");
    hal.telemetry().brightness = 0.0f;
    hal.apply_brightness();
    CHECK_EQ(get(cls / "backlight/panel/brightness"), "1");
    hal.trigger_haptic(2);
    CHECK_EQ(get(cls / "leds/vibrator/duration"), "40");
    CHECK_EQ(get(cls / "leds/vibrator/activate"), "1");
}
