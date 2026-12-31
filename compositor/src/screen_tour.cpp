// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios/screen_tour.hpp"
#include "bsios/headless_ui.hpp"
#include "bsios_apps/calendar_app.hpp"
#include "bsios_apps/camera_app.hpp"
#include "bsios_apps/messages_app.hpp"
#include "bsios_apps/voice_memos_app.hpp"

#include <cstdio>
#include <set>
#include <unistd.h>

namespace bsios {

namespace {
size_t distinct_colors(const mediaclean::Image& img) {
    return std::set<uint32_t>(img.pixels.begin(), img.pixels.end()).size();
}
} // namespace

bool run_screen_tour(const std::filesystem::path& applications_dir, const std::vector<const foundationclean::BsAppDescriptor*>& builtin_plugins,
                     const std::filesystem::path& out_dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path data = fs::temp_directory_path(ec) / ("bsios_tour_" + std::to_string(getpid()));
    if (ec) data = "/tmp/bsios_tour";
    if (!out_dir.empty()) fs::create_directories(out_dir, ec);

    bool ok = true;
    size_t screens = 0, plugins = 0;
    {
        SimulatorHAL hal;
        mediaclean::AudioBackend silent;
        SystemUI::Config cfg;
        cfg.sandbox_root = data / "sandbox_root";
        cfg.backups_dir = data / "backups";
        cfg.applications_dir = applications_dir;
        cfg.builtin_plugins = builtin_plugins;
        HeadlessUI h(cfg, hal, silent, out_dir.empty() ? 1.0f : 2.0f);
        auto& comp = h.ui().compositor();

        auto shot = [&](const std::string& name) {
            h.step(3);
            ++screens;
            if (distinct_colors(h.screen()) < 12) {
                std::fprintf(stderr, "[tour] %s drew nothing\n", name.c_str());
                ok = false;
            }
            if (!out_dir.empty() && !foundationclean::write_file_atomic(out_dir / (name + ".png"), mediaclean::encode_png(h.screen()))) {
                std::fprintf(stderr, "[tour] cannot write %s.png\n", name.c_str());
                ok = false;
            }
        };
        auto check = [&](bool cond, const char* what) {
            if (!cond) {
                std::fprintf(stderr, "[tour] FAILED: %s\n", what);
                ok = false;
            }
        };

        h.step(2);
        check(comp.locked(), "device starts locked");
        shot("00-lock");
        h.swipe(196, 700, 196, 300);
        check(!comp.locked(), "swipe up unlocks");
        shot("01-home");
        h.swipe(330, 480, 60, 480);
        check(comp.current_page() == 1, "swipe left turns the page");
        shot("02-home-page-2");

        // Some content, so screenshots are not empty.
        auto* messages = dynamic_cast<bsios_apps::MessagesApp*>(h.ui().app("com.brianssoftware.messages"));
        auto* camera = dynamic_cast<bsios_apps::CameraApp*>(h.ui().app("com.brianssoftware.camera"));
        auto* memos = dynamic_cast<bsios_apps::VoiceMemosApp*>(h.ui().app("com.brianssoftware.voicememos"));
        check(messages && camera && memos, "built-in apps exist");
        if (!ok) return false;
        messages->send_message("BriansPhone Mesh", "Is this thing on?");
        for (int i = 0; i < 4; ++i) {
            camera->update(1.3);
            check(!camera->capture_snapshot().empty(), "camera saves a photo");
        }
        memos->start_recording();
        memos->stop_recording();
        check(memos->memo_count() == 1, "voice memo is saved");
        h.step(1);

        const auto apps = comp.apps();
        for (const auto& app : apps) {
            comp.clear_all_notifications();
            // CI must not load OpenStreetMap's servers.
            comp.set_airplane_mode(app.bundle_id == "com.brianssoftware.maps");
            comp.launch_app(app.bundle_id);
            h.step(6);
            check(comp.foreground_bundle_id() == app.bundle_id, app.bundle_id.c_str());
            shot("app-" + app.bundle_id.substr(app.bundle_id.rfind('.') + 1));
        }
        plugins = h.ui().plugins().loaded_apps().size();
        check(plugins >= builtin_plugins.size(), "built-in plugins registered");

        comp.set_airplane_mode(false);
        comp.go_home();
        h.step(1);
        comp.open_app_switcher();
        shot("10-app-switcher");
        comp.go_home();
        comp.toggle_control_center();
        shot("11-control-center");
        comp.toggle_control_center();
        comp.post_notification("com.brianssoftware.messages", "Messages", "Notification banners stay on top.");
        shot("12-banner");
        comp.open_notification_center();
        shot("13-notifications");
        comp.open_notification_center();
        comp.open_spotlight();
        shot("14-spotlight");
    }
    fs::remove_all(data, ec);
    std::printf("[bsios %s] Screen tour %s: %zu screens, %zu plugins\n", BSIOS_VERSION, ok ? "passed" : "FAILED", screens, plugins);
    return ok;
}

} // namespace bsios
