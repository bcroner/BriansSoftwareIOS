// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/child_process.hpp"
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace bsnet {

// One datagram each, in the format BriansSoftwareWatchOS reads on UDP 5555.
std::string watch_notification(const std::string& title, const std::string& body);
std::string watch_time(int64_t unix_utc, int offset_minutes);
std::string watch_heart_rate(int bpm);
std::string watch_activity(int kcal, int exercise_min, int stand_hours);

// "a.b.c.d" or "a.b.c.d:port" (default 5555). IPv4 in host byte order.
bool parse_watch_address(const std::string& text, uint32_t& ip, uint16_t& port);

// Sends the phone's notifications, clock and health data to a watch. Never
// blocks a frame. UDP has no replies here, so "sent" is not "received".
class WatchLink {
public:
    struct Settings {
        bool enabled = false;
        std::string address;
        bool notifications = true;
        bool health = true;
    };

    WatchLink() = default;
    ~WatchLink();
    WatchLink(const WatchLink&) = delete;
    WatchLink& operator=(const WatchLink&) = delete;

    // `default_address` is used until the user saves another.
    void load(const std::filesystem::path& file, const std::string& default_address);
    const Settings& settings() const noexcept { return settings_; }
    // Saves, and greets the watch again if the connection changed.
    void apply(const Settings& s);

    void set_online(bool online);
    void notify(const std::string& title, const std::string& body);
    void heart_rate(int bpm);
    // Call freely: sends only when the numbers change.
    void set_activity(int kcal, int exercise_min, int stand_hours);
    void sync_time();
    bool send_test();
    void update(double dt_seconds);

    size_t sent() const noexcept { return sent_; }
    bool failing() const noexcept { return !error_.empty(); }
    std::string status() const;

private:
    void greet(); // starts over
    void hello(); // tells the watch where things stand
    void queue(std::string datagram);
    void flush();
    void flush_socket();
    void flush_brians_net();
    void close_socket();
    bool open() const noexcept { return settings_.enabled && online_ && address_ok_; }

    Settings settings_;
    std::filesystem::path file_;
    bool online_ = true;
    bool address_ok_ = false;
    uint32_t ip_ = 0;
    uint16_t port_ = 0;

    std::vector<std::string> queue_;
    size_t in_flight_ = 0;                // sent by the running child
    foundationclean::ChildProcess proc_;  // BriansSoftwareNet transport
    int fd_ = -1;                         // socket transport
    double since_send_ = 0.0;
    bool check_refused_ = false;

    double since_time_ = 0.0;
    int sent_offset_ = 0;
    int activity_[3] = {0, 0, 0};
    size_t sent_ = 0;
    std::string error_;
};

} // namespace bsnet
