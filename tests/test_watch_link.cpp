// SPDX-License-Identifier: AGPL-3.0-or-later
// The phone's side of the watch link, checked against a real UDP socket.
#include "bsios/headless_ui.hpp"
#include "bsios_apps/health_app.hpp"
#include "check.hpp"
#include "watch_link.hpp"

#include <arpa/inet.h>
#include <cstdlib>
#include <ctime>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

using namespace bsnet;

namespace {
struct FakeWatch {
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    int port = 0;
    explicit FakeWatch(int want = 0) {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = htons(static_cast<uint16_t>(want));
        socklen_t len = sizeof(a);
        CHECK(bind(fd, reinterpret_cast<sockaddr*>(&a), len) == 0);
        getsockname(fd, reinterpret_cast<sockaddr*>(&a), &len);
        port = ntohs(a.sin_port);
    }
    ~FakeWatch() { close(fd); }
    std::string address() const { return "127.0.0.1:" + std::to_string(port); }
    std::string next(int wait_ms = 1000) {
        pollfd p{fd, POLLIN, 0};
        char buf[2048];
        if (poll(&p, 1, wait_ms) <= 0) return "";
        ssize_t n = recv(fd, buf, sizeof(buf), 0);
        return std::string(buf, n > 0 ? static_cast<size_t>(n) : 0);
    }
};

WatchLink::Settings on(const std::string& address) { return {true, address, true, true}; }
} // namespace

TEST(watch_datagrams) {
    CHECK_EQ(watch_notification("Messages", "Lunch | noon?\nok"), "Messages|Lunch | noon? ok");
    CHECK_EQ(watch_notification("a|b", "c"), "a/b|c");
    CHECK_EQ(watch_notification("@HR", "72"), " @HR|72"); // text must not become a command
    CHECK_EQ(watch_time(1798700000, -480), "@TIME|1798700000|-480");
    CHECK_EQ(watch_heart_rate(72), "@HR|72");
    CHECK_EQ(watch_activity(480, 26, 11), "@ACT|480|26|11");
    std::string accents;
    for (int i = 0; i < 300; ++i) accents += "\xC3\xA9";
    std::string d = watch_notification("t", accents);
    CHECK(d.size() <= 240 && d.size() % 2 == 0); // "t|" and whole 2-byte characters
}

TEST(watch_addresses) {
    uint32_t ip = 0;
    uint16_t port = 0;
    CHECK(parse_watch_address(" 10.0.2.2 ", ip, port));
    CHECK_EQ(ip, 0x0A000202u);
    CHECK_EQ(port, 5555);
    CHECK(parse_watch_address("1.2.3.4:80", ip, port) && port == 80);
    for (const char* bad : {"", " ", "watch", "1.2.3", "1.2.3.4:", "1.2.3.4:0", "1.2.3.4:99999", "1.2.3.4:x", "0.0.0.0", "1.2.3.4:5:6"}) {
        if (parse_watch_address(bad, ip, port)) report_failure(__FILE__, __LINE__, std::string("accepted ") + bad);
    }
}

TEST(watch_link_sends_only_when_on) {
    TempDir t;
    FakeWatch w;
    WatchLink link;
    link.load(t.path / "watch.json", w.address());
    link.set_activity(100, 10, 1);
    link.notify("No", "not yet");
    link.update(0.1);
    CHECK_EQ(w.next(50), "");

    link.apply(on(w.address()));
    link.notify("Messages", "Hi");
    link.heart_rate(72);
    link.update(0.1);
    CHECK(w.next().starts_with("@TIME|"));
    CHECK_EQ(w.next(), "@ACT|100|10|1");
    CHECK_EQ(w.next(), "Messages|Hi");
    CHECK_EQ(w.next(), "@HR|72");
    link.set_activity(100, 10, 1); // unchanged
    link.update(0.2);
    CHECK_EQ(w.next(50), "");
    CHECK(!link.failing());
    CHECK_EQ(link.sent(), size_t{4});

    auto s = link.settings();
    s.notifications = s.health = false;
    link.apply(s);
    link.notify("Private", "x");
    link.heart_rate(80);
    link.set_activity(200, 10, 1);
    link.update(0.1);
    CHECK_EQ(w.next(50), "");

    link.set_online(false);
    link.sync_time();
    link.update(0.1);
    CHECK_EQ(w.next(50), "");
    link.set_online(true);
    link.update(0.1);
    CHECK(w.next().starts_with("@TIME|"));
    link.update(601.0);
    CHECK(w.next().starts_with("@TIME|"));

    WatchLink again; // settings survive a restart
    again.load(t.path / "watch.json", "9.9.9.9");
    CHECK(again.settings().enabled && !again.settings().health);
    CHECK_EQ(again.settings().address, w.address());
}

TEST(watch_link_notices_nothing_is_listening) {
    TempDir t;
    std::string address;
    int port = 0;
    {
        FakeWatch gone;
        address = gone.address();
        port = gone.port;
    }
    WatchLink link;
    link.load(t.path / "watch.json", "");
    link.apply(on("nonsense"));
    CHECK(link.status().starts_with("Enter the watch"));
    link.apply(on(address));
    link.update(0.0);
    usleep(20000);
    link.update(0.2);
    CHECK(link.failing());

    // It recovers by itself once the watch is there.
    FakeWatch w(port);
    link.update(16.0);
    usleep(20000);
    link.update(0.2);
    CHECK(!link.failing());
    CHECK(w.next().starts_with("@TIME|"));
}

TEST(phone_ui_drives_the_watch) {
    TempDir t;
    FakeWatch w;
    bsios::SimulatorHAL hal;
    mediaclean::AudioBackend audio;
    bsios::SystemUI::Config c;
    c.sandbox_root = t.path / "sandbox_root";
    c.backups_dir = t.path / "backups";
    c.watch_address = w.address();
    c.default_time_zone = "PST8PDT,M3.2.0,M11.1.0";
    const char* old = std::getenv("TZ");
    std::string saved = old ? old : "";
    {
        bsios::HeadlessUI h(c, hal, audio);
        h.step(2);
        h.swipe(196, 700, 196, 300);
        h.ui().compositor().post_notification("x", "Before", "the watch was connected");
        h.step(2);
        h.ui().compositor().launch_app("com.brianssoftware.watch");
        h.step(4);
        h.tap(35, 130); // the "Connect to my watch" box
        h.step(2);
        CHECK(h.ui().watch().settings().enabled);
        std::string time = w.next();
        CHECK(time.starts_with("@TIME|") && (time.ends_with("|-480") || time.ends_with("|-420")));

        h.ui().compositor().post_notification("x", "One", "1");
        h.ui().compositor().post_notification("x", "Two", "2");
        h.step(2);
        CHECK_EQ(w.next(), "One|1"); // in order, and nothing from before
        CHECK_EQ(w.next(), "Two|2");
        auto* health = dynamic_cast<bsios_apps::HealthApp*>(h.ui().app("com.brianssoftware.health"));
        health->log_heart_rate(64);
        health->log_activity({50, 5, 1});
        h.step(2);
        CHECK_EQ(w.next(), "@HR|64");
        CHECK_EQ(w.next(), "@ACT|50|5|1");
        CHECK_EQ(w.next(50), "");
    }
    if (old) setenv("TZ", saved.c_str(), 1);
    else unsetenv("TZ");
    tzset();
}
