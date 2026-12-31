// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/calendar_app.hpp"
#include "bsios_apps/clock_app.hpp"
#include "bsios_apps/files_app.hpp"
#include "bsios_apps/health_app.hpp"
#include "bsios_apps/maps_app.hpp"
#include "bsios_apps/messages_app.hpp"
#include "bsios_apps/music_app.hpp"
#include "bsios_apps/notes_app.hpp"
#include "bsios_apps/phone_app.hpp"
#include "bsios_apps/safariclean_app.hpp"
#include "bsios_apps/terminal_app.hpp"
#include "bsios_apps/voice_memos_app.hpp"
#include "calculator_engine.hpp"
#include "check.hpp"
#include "foundationclean/foundationclean.hpp"

#include <cmath>
#include <unistd.h>

using namespace bsios_apps;
namespace fs = std::filesystem;

namespace {
const char* const kKernel = "com.brianssoftware.kernel.ipc";

std::string calc(std::initializer_list<const char*> keys) {
    calculator::Engine e;
    for (const char* k : keys) e.press(k);
    return e.display();
}
struct Bus : foundationclean::PortBus {
    Bus() { register_port(kKernel); }
};
} // namespace

TEST(calculator) {
    CHECK_EQ(calc({"2", "+", "3", "="}), "5");
    CHECK_EQ(calc({"2", "+", "3", "*", "4", "="}), "20"); // immediate execution
    CHECK_EQ(calc({"5", "+", "+"}), "5");                 // used to give 10
    CHECK_EQ(calc({"5", "+", "-", "2", "="}), "3");       // last operator wins
    CHECK_EQ(calc({"1", "/", "0", "="}), "Error");        // used to give 0
    CHECK_EQ(calc({"1", "/", "0", "=", "7"}), "Error");
    CHECK_EQ(calc({"1", "/", "0", "=", "C", "7"}), "7");
    CHECK_EQ(calc({"1", ".", "5", ".", "2", "+", ".", "5", "="}), "2.02");
    CHECK_EQ(calc({"2", "*", "3", "=", "=", "="}), "54");
    CHECK_EQ(calc({"0", "0", "7"}), "7");
    CHECK_EQ(calc({"9", "sqrt", "+", "1", "="}), "4");
    CHECK_EQ(calc({"9", "+/-", "sqrt"}), "Error");
    CHECK_EQ(calc({"5", "0", "%"}), "0.5");
    CHECK_EQ(calc({"0", "+/-"}), "0");
}

TEST(notes_are_never_truncated_or_misplaced) {
    TempDir t;
    NotesApp notes(t.path / "box");
    std::string big(20000, 'n'); // the old editor kept 4095 bytes and saved that back
    CHECK_EQ(notes.create_note("big", big), "big.txt");
    CHECK(notes.open_note("big.txt"));
    CHECK_EQ(notes.body().size(), size_t{20000});
    notes.create_note("../../../escape", "x");
    CHECK(!fs::exists(t.path / "escape.txt"));
    CHECK_EQ(notes.create_note("", "x"), "");
    CHECK(!notes.open_note("../big.txt"));
}

TEST(calendar_validates_and_persists) {
    TempDir t;
    {
        CalendarApp c(t.path);
        CHECK(c.add_event("2028-02-29", "Leap"));
        CHECK(c.add_event("2026-12-27", "Release\nparty"));
        for (const char* bad : {"2027-02-29", "2026-13-01", "2026-1-1", "today", "", "2026-12-27x"}) CHECK(!c.add_event(bad, "x"));
        CHECK(!c.add_event("2026-12-27", "  "));
    }
    CalendarApp c(t.path);
    CHECK_EQ(c.event_count(), size_t{2});
    CHECK_EQ(foundationclean::read_file(t.path / "Documents/events.txt").value_or(""), "2026-12-27  —  Release party\n2028-02-29  —  Leap\n");
}

TEST(clock_runs_in_real_time) {
    TempDir t;
    bsios::SimulatorHAL hal;
    Bus bus;
    ClockApp clock(t.path, hal, bus);
    clock.start_timer(10.0);
    clock.toggle_stopwatch();
    for (int i = 0; i < 9; ++i) clock.update(1.0);
    CHECK(std::abs(clock.timer_remaining() - 1.0) < 1e-9);
    CHECK(std::abs(clock.stopwatch_elapsed() - 9.0) < 1e-9);
    CHECK_EQ(bus.pending_count(kKernel), size_t{0});
    clock.update(2.0);
    clock.update(2.0);
    CHECK_EQ(bus.pending_count(kKernel), size_t{1}); // once
}

TEST(alarms_fire_once_and_persist) {
    TempDir t;
    bsios::SimulatorHAL hal;
    Bus bus;
    {
        ClockApp clock(t.path, hal, bus);
        clock.add_alarm({"Tea | cake", 15, 30, true});
        clock.add_alarm({"Off", 15, 30, false});
    }
    ClockApp clock(t.path, hal, bus);
    CHECK_EQ(clock.alarms().size(), size_t{5}); // three defaults and two
    std::tm tm{};
    tm.tm_yday = 10;
    tm.tm_hour = 15;
    tm.tm_min = 29;
    clock.check_alarms(tm);
    CHECK_EQ(bus.pending_count(kKernel), size_t{0});
    tm.tm_min = 30;
    for (int i = 0; i < 5; ++i) clock.check_alarms(tm);
    CHECK_EQ(bus.pending_count(kKernel), size_t{1});
    auto msg = bus.receive(kKernel);
    CHECK_EQ(std::string(msg->payload.begin(), msg->payload.end()), "Tea | cake");
    tm.tm_yday = 11;
    clock.check_alarms(tm);
    CHECK_EQ(bus.pending_count(kKernel), size_t{1}); // next day again
}

TEST(world_clock_follows_daylight_saving) {
    const char* la = "PST8PDT,M3.2.0,M11.1.0";
    CHECK_EQ(local_time_in(1767225600, la).tm_hour, 16);          // 2026-01-01 00:00 UTC, PST
    CHECK_EQ(local_time_in(1782864000, la).tm_hour, 17);          // 2026-07-01 00:00 UTC, PDT
    CHECK_EQ(local_time_in(1782864000, "GMT0BST,M3.5.0/1,M10.5.0").tm_hour, 1);
    CHECK_EQ(local_time_in(1782864000, "JST-9").tm_hour, 9);
}

TEST(messages_survive_separators) {
    TempDir t;
    Bus bus;
    {
        MessagesApp m(t.path, bus);
        m.send_message("A|B", "x | y\nz");
        m.send_message("A", "   ");
    }
    MessagesApp m(t.path, bus);
    CHECK_EQ(m.thread().size(), size_t{2});
    CHECK_EQ(m.thread()[0].text, "x | y z");
    CHECK(m.thread()[0].outgoing);
    CHECK_EQ(m.thread()[1].sender, "A B");
}

TEST(music_position_and_track_changes) {
    bsios::SimulatorHAL hal;
    Bus bus;
    mediaclean::AudioBackend silent;
    MusicApp m(hal, bus, silent);
    m.update(5.0);
    CHECK_EQ(m.position(), 0.0);
    m.play_pause();
    m.update(5.0);
    CHECK_EQ(m.position(), 5.0);
    m.update(1000.0);
    CHECK_EQ(m.current(), size_t{1});
    m.prev_track();
    m.prev_track();
    CHECK_EQ(m.current(), size_t{2});
}

TEST(voice_memos_never_overwrite) {
    TempDir t;
    bsios::SimulatorHAL hal;
    Bus bus;
    mediaclean::AudioBackend silent;
    VoiceMemosApp v(t.path, hal, bus, silent);
    fs::create_directories(t.path / "Documents");
    for (int i = 0; i < 3; ++i) { v.start_recording(); v.stop_recording(); }
    CHECK(v.status().find("test tone") != std::string::npos);
    fs::remove(t.path / "Documents/Memo_001.wav");
    auto before = fs::last_write_time(t.path / "Documents/Memo_003.wav");
    v.start_recording();
    v.stop_recording(); // the old numbering wrote Memo_003 again
    CHECK(fs::exists(t.path / "Documents/Memo_001.wav"));
    CHECK(fs::last_write_time(t.path / "Documents/Memo_003.wav") == before);
    CHECK_EQ(v.memo_count(), size_t{3});
}

TEST(health_persists_and_clamps) {
    TempDir t;
    bsios::SimulatorHAL hal;
    foundationclean::PortBus bus;
    bus.register_port("com.brianssoftware.kernel.ipc");
    {
        HealthApp h(t.path, hal, bus);
        h.log_steps(500);
        h.log_steps(-9999);
        CHECK_EQ(h.steps(), 0);
        h.log_steps(700);
        h.log_activity({300, 20, 5});
        h.log_activity({-9999, 5, 99});
        h.log_heart_rate(999);
    }
    HealthApp h(t.path, hal, bus);
    CHECK_EQ(h.steps(), 700);
    CHECK_EQ(h.activity().kcal, 0);
    CHECK_EQ(h.activity().exercise_min, 25);
    CHECK_EQ(h.activity().stand_hours, 24);
    auto msg = bus.receive("com.brianssoftware.kernel.ipc");
    CHECK(msg && msg->topic == "health.heart_rate" && std::string(msg->payload.begin(), msg->payload.end()) == "220");
}

TEST(phone_accepts_only_numbers) {
    TempDir t;
    bsios::SimulatorHAL hal;
    PhoneApp p(t.path, hal);
    CHECK(p.dial("+1 (714) 555-0100"));
    CHECK(!p.dial(""));
    CHECK(!p.dial("***"));
    CHECK(!p.dial("call me"));
    CHECK_EQ(PhoneApp(t.path, hal).log().size(), size_t{1});
}

TEST(maps_tiles) {
    TempDir t;
    bsios::SimulatorHAL hal;
    MapsApp m(t.path, hal);
    m.set_coordinates(33.8366, -117.9143, 13);
    CHECK_EQ(m.tile_url(), "https://tile.openstreetmap.org/13/1412/3276.png");
    CHECK(std::abs(m.latitude() - 33.8366) < 1e-6 && std::abs(m.longitude() + 117.9143) < 1e-6);
    m.set_coordinates(95.0, 180.0, 40);
    CHECK_EQ(m.tile_url(), "https://tile.openstreetmap.org/19/524287/0.png");
    m.set_coordinates(-95.0, -500.0, 0);
    CHECK_EQ(m.tile_url(), "https://tile.openstreetmap.org/1/0/1.png");
}

TEST(files_stay_inside_root) {
    TempDir t;
    fs::create_directories(t.path / "root/sub");
    fs::create_directories(t.path / "secret");
    fs::create_directory_symlink(t.path / "secret", t.path / "root/link");
    FilesApp f(t.path / "root");
    f.open_directory(t.path / "root/sub");
    CHECK_EQ(f.current().filename().string(), "sub");
    for (auto bad : {t.path / "secret", t.path / "root/..", t.path / "root/link"}) {
        f.open_directory(bad);
        CHECK_EQ(f.current().filename().string(), "sub");
    }
}

TEST(safari_rejects_injection_and_keeps_bookmarks) {
    TempDir t;
    fs::path canary = t.path / "pwned";
    {
        SafariCleanApp s(t.path / "box");
        s.navigate("http://x/\"; touch " + canary.string() + "; \"");
        s.navigate("$(touch " + canary.string() + ")");
        CHECK(!s.loading());
        size_t n = s.bookmarks().size();
        s.add_bookmark("example.org/a");
        s.add_bookmark("https://example.org/a"); // same page
        s.add_bookmark("not a url");
        CHECK_EQ(s.bookmarks().size(), n + 1);
    }
    CHECK(!fs::exists(canary));
    SafariCleanApp s(t.path / "box");
    CHECK_EQ(s.bookmarks().back(), "https://example.org/a");
}

TEST(terminal_sessions) {
    CHECK_EQ(split_command("a  'b c' \"d\\\"e\" f\\ g ''").size(), size_t{5});
    TempDir t;
    fs::create_directories(t.path / "dir with space");
    bsios::SimulatorHAL hal;
    TerminalApp term(hal, t.path);
    auto finish = [&] { while (term.busy()) { term.update(0); usleep(1000); } };
    term.execute("cd 'dir with space'");
    CHECK_EQ(term.cwd().filename().string(), "dir with space");
    term.execute("pwd; echo A$((1+1))B; printf '\\033[31mred\\033[0m\\n'");
    finish();
    CHECK(term.output().find("dir with space\nA2B\nred\n") != std::string::npos);
    term.execute("cd /no/such/dir");
    CHECK_EQ(term.cwd().filename().string(), "dir with space");
    term.execute("exit 4");
    finish();
    CHECK(term.output().find("[exit 4]") != std::string::npos);
    term.execute("clear");
    CHECK_EQ(term.output(), "");
}
