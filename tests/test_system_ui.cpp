// SPDX-License-Identifier: AGPL-3.0-or-later
// Drives the real UI through the software renderer with simulated touches.
#include "bsios/headless_ui.hpp"
#include "bsios/screen_tour.hpp"
#include "bsios_apps/clock_app.hpp"
#include "bsios_apps/notes_app.hpp"
#include "bsios_apps/terminal_app.hpp"
#include "check.hpp"
#include "foundationclean/backup.hpp"

#include <cstring>
#include <string>

using namespace bsios;

namespace {
int g_launch, g_render, g_stop;
bool g_ui_ok;
const foundationclean::BsAppDescriptor kProbe = {
    2, "org.test.probe", "Probe", 0xFF00FF00, true,
    [](const foundationclean::BsAppHostContext*) { ++g_launch; },
    [](const foundationclean::BsAppHostContext* c) {
        ++g_render;
        g_ui_ok = c->ui != nullptr;
        c->ui->heading("Probe");
        c->ui->text("hello");
        c->ui->button("Press");
    },
    [](const foundationclean::BsAppHostContext*) { ++g_stop; }};

struct Phone {
    TempDir dir;
    SimulatorHAL hal;
    mediaclean::AudioBackend audio;
    HeadlessUI h;
    static SystemUI::Config config(const TempDir& d) {
        SystemUI::Config c;
        c.sandbox_root = d.path / "sandbox_root";
        c.backups_dir = d.path / "backups";
        c.builtin_plugins = {&kProbe};
        c.on_screen_keyboard = true;
        return c;
    }
    Phone() : h(config(dir), hal, audio) {
        h.step(2);
        h.swipe(196, 700, 196, 300);
    }
    TouchCompositor& c() { return h.ui().compositor(); }
    template <class T>
    T* app(const char* id) { return dynamic_cast<T*>(h.ui().app(std::string("com.brianssoftware.") + id)); }
    void open(const std::string& id) {
        c().launch_app(id.find('.') == std::string::npos ? "com.brianssoftware." + id : id);
        h.step(4);
    }
    void type(const std::string& text) {
        const float top = h.ui().keyboard().top(), gap = 5.0f, row = (OnScreenKeyboard::kHeight - gap) / 4.0f;
        struct R { const char* keys; float x0, x1; };
        const R rows[] = {{"qwertyuiop", 4, 389}, {"asdfghjkl", 22, 371}, {"zxcvbnm", 59, 334}};
        for (char ch : text) {
            if (ch == ' ') h.tap(210, top + gap + row * 3.5f);
            else if (ch == '\n') h.tap(346, top + gap + row * 3.5f);
            else if (ch == '\b') h.tap(364, top + gap + row * 2.5f);
            else for (int r = 0; r < 3; ++r) {
                if (const char* p = std::strchr(rows[r].keys, ch)) {
                    float w = (rows[r].x1 - rows[r].x0 + gap) / static_cast<float>(std::strlen(rows[r].keys));
                    h.tap(rows[r].x0 + w * (static_cast<float>(p - rows[r].keys) + 0.45f), top + gap + row * (static_cast<float>(r) + 0.45f));
                }
            }
        }
    }
};
} // namespace

TEST(touch_opens_apps_and_home_bar_closes_them) {
    Phone p;
    CHECK(!p.c().locked());
    p.h.tap(152, 103);
    CHECK_EQ(p.c().foreground_bundle_id(), "com.brianssoftware.terminal");
    p.h.tap(196, 840);
    CHECK(p.c().active_overlay() == SystemOverlay::HomeScreen);
    p.h.swipe(330, 480, 60, 480);
    CHECK_EQ(p.c().current_page(), 1u);
}

TEST(terminal_with_the_on_screen_keyboard) {
    Phone p;
    p.open("terminal");
    CHECK(!p.h.ui().keyboard().visible());
    p.h.tap(100, 797);
    p.h.step(3);
    CHECK(p.h.ui().keyboard().visible());
    auto* term = p.app<bsios_apps::TerminalApp>("terminal");
    p.type("mkx\bdir keepsake\n");
    for (int i = 0; i < 2000 && term->busy(); ++i) p.h.step(1);
    CHECK(term->output().find("$ mkdir keepsake") != std::string::npos);
    CHECK(std::filesystem::is_directory(term->cwd() / "keepsake"));
    p.h.step(5);
    CHECK(p.h.ui().keyboard().visible()); // stays ready for the next command
    p.type("ls\n");
    for (int i = 0; i < 2000 && term->busy(); ++i) p.h.step(1);
    p.h.step(5);
    CHECK(term->output().find("$ ls\nkeepsake\n") != std::string::npos);
}

TEST(terminal_keeps_focus_after_builtin_commands) {
    Phone p;
    p.open("terminal");
    p.h.tap(100, 797);
    p.h.step(3);
    auto* term = p.app<bsios_apps::TerminalApp>("terminal");
    p.type("uptime\n");
    CHECK(p.h.ui().keyboard().visible());
    p.type("battery\n");
    p.type("cd\n");
    CHECK(term->output().find("$ uptime\nup ") != std::string::npos);
    CHECK(term->output().find("$ battery\n94%\n$ cd\n") != std::string::npos);
}

TEST(typing_faster_than_the_field_refocuses) {
    Phone p;
    p.open("terminal");
    p.h.tap(100, 797);
    p.h.step(3);
    auto* term = p.app<bsios_apps::TerminalApp>("terminal");
    p.type("uptime");
    // Return and the next letters all arrive between two frames.
    const float top = p.h.ui().keyboard().top(), row = (OnScreenKeyboard::kHeight - 5.0f) / 4.0f;
    auto quick = [&](float x, float y) {
        CHECK(p.h.ui().pointer(TouchPoint::Phase::Began, x, y));
        CHECK(p.h.ui().pointer(TouchPoint::Phase::Ended, x, y));
    };
    quick(346, top + 5.0f + row * 3.5f);
    p.h.step(1);
    for (int letter : {9, 1}) quick(4.0f + 39.0f * (static_cast<float>(letter) + 0.45f), top + 5.0f + row * 0.45f); // p w
    p.h.step(6);
    p.type("d\n");
    CHECK(term->output().find("$ pwd\n") != std::string::npos);
    // With no field left to type into, it goes away on its own.
    p.open("activity");
    p.h.step(30);
    CHECK(!p.h.ui().keyboard().visible());
}

TEST(keyboard_types_into_notes) {
    Phone p;
    p.open("notes");
    p.h.tap(120, 420); // body
    p.h.step(3);
    CHECK(p.h.ui().keyboard().visible());
    p.type("hi there");
    auto* notes = p.app<bsios_apps::NotesApp>("notes");
    if (notes->body().find("hi there") == std::string::npos) report_failure(__FILE__, __LINE__, "body is: " + notes->body());
    p.h.tap(90, OnScreenKeyboard{}.top() + 190.0f); // Hide
    p.h.step(4);
    CHECK(!p.h.ui().keyboard().visible());
}

TEST(finger_drag_scrolls_without_pressing) {
    Phone p;
    p.open("files");
    p.h.step(3);
    auto before = p.h.screen().pixels;
    p.h.swipe(150, 600, 150, 250, 12);
    p.h.step(2);
    CHECK(p.h.screen().pixels != before);
    CHECK(p.c().active_overlay() == SystemOverlay::None);
    // The row under the finger was not opened: the title still says Files.
    std::vector<uint32_t> title_a(before.begin() + 393 * 50, before.begin() + 393 * 80);
    std::vector<uint32_t> title_b(p.h.screen().pixels.begin() + 393 * 50, p.h.screen().pixels.begin() + 393 * 80);
    CHECK(title_a == title_b);
}

TEST(plugins_get_a_full_lifecycle) {
    g_launch = g_render = g_stop = 0;
    {
        Phone p;
        CHECK_EQ(g_launch, 0);
        p.open("org.test.probe");
        CHECK_EQ(g_launch, 1);
        CHECK(g_render > 0 && g_ui_ok);
        p.c().go_home();
        p.h.step(3);
        CHECK_EQ(g_stop, 0); // still in the app switcher
        p.open("org.test.probe");
        CHECK_EQ(g_launch, 1);
        p.c().close_app_card("org.test.probe");
        p.h.step(3);
        CHECK_EQ(g_stop, 1);
        p.open("org.test.probe");
        CHECK_EQ(g_launch, 2);
    }
    CHECK_EQ(g_stop, 2); // shutdown terminates it
}

TEST(timer_finishes_while_another_app_is_open) {
    Phone p;
    p.app<bsios_apps::ClockApp>("clock")->start_timer(2.0);
    p.open("notes");
    p.h.step(4, 1.0);
    bool seen = false;
    for (const auto& n : p.c().notifications()) seen |= n.title == "Timer";
    CHECK(seen);
}

TEST(settings_persist_and_restore_brings_data_back) {
    TempDir dir;
    SimulatorHAL hal;
    mediaclean::AudioBackend audio;
    {
        HeadlessUI h(Phone::config(dir), hal, audio);
        h.step(2);
        h.ui().compositor().set_airplane_mode(true);
    }
    SimulatorHAL hal2;
    HeadlessUI h(Phone::config(dir), hal2, audio);
    h.step(2);
    CHECK(hal2.telemetry().airplane_mode && !hal2.telemetry().wifi_enabled);
    h.ui().compositor().set_airplane_mode(false);
    CHECK(hal2.telemetry().wifi_enabled); // the state from before airplane mode

    auto* notes = dynamic_cast<bsios_apps::NotesApp*>(h.ui().app("com.brianssoftware.notes"));
    notes->create_note("keep", "1");
    std::string name = foundationclean::create_backup(dir.path / "sandbox_root", dir.path / "backups");
    notes->create_note("later", "2");
    CHECK(foundationclean::restore_backup(dir.path / "sandbox_root", dir.path / "backups", name));
    h.ui().reload();
    h.step(3);
    notes = dynamic_cast<bsios_apps::NotesApp*>(h.ui().app("com.brianssoftware.notes"));
    CHECK_EQ(notes->notes().size(), size_t{2}); // Welcome and keep
}

TEST(static_screen_is_not_redrawn) {
    Phone p;
    p.open("files");
    p.h.step(30);
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 0.016f;
    SoftRenderer second;
    mediaclean::Image a;
    ImGui::NewFrame();
    p.h.ui().frame(0.016);
    ImGui::Render();
    CHECK(second.render(ImGui::GetDrawData(), a));
    CHECK(!second.render(ImGui::GetDrawData(), a));
}

TEST(screen_tour_with_builtin_plugins) {
    CHECK(run_screen_tour({}, {&kProbe}, {}));
}
