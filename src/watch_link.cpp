// SPDX-License-Identifier: AGPL-3.0-or-later
#include "watch_link.hpp"
#include "foundationclean/foundationclean.hpp"
#include "http_fetch.hpp"
#include "ios_net_bridge.h"

#include <algorithm>
#include <arpa/inet.h>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace bsnet {

namespace {
constexpr uint16_t kWatchPort = 5555;
constexpr size_t kMaxDatagram = 240; // the watch reads at most 255 bytes
constexpr size_t kMaxQueue = 16;     // the watch keeps 8 notifications
constexpr double kTimeEverySec = 600.0;
constexpr double kRetrySec = 15.0; // while the watch does not answer

int utc_offset_minutes(std::time_t now) {
    std::tm t{};
    localtime_r(&now, &t);
    return static_cast<int>(t.tm_gmtoff / 60);
}
} // namespace

std::string watch_notification(const std::string& title, const std::string& body) {
    std::string t = title;
    std::replace(t.begin(), t.end(), '|', '/');
    std::string d = t + "|" + body;
    if (!d.empty() && d[0] == '@') d.insert(0, " "); // "@HR|..." would be a command
    std::replace_if(d.begin(), d.end(), [](unsigned char c) { return c < 0x20; }, ' ');
    if (d.size() > kMaxDatagram) {
        size_t n = kMaxDatagram;
        while (n > 0 && (static_cast<unsigned char>(d[n]) & 0xC0) == 0x80) --n; // not inside a UTF-8 character
        d.resize(n);
    }
    return d;
}

std::string watch_time(int64_t unix_utc, int offset_minutes) { return "@TIME|" + std::to_string(unix_utc) + "|" + std::to_string(offset_minutes); }
std::string watch_heart_rate(int bpm) { return "@HR|" + std::to_string(bpm); }
std::string watch_activity(int kcal, int exercise_min, int stand_hours) {
    return "@ACT|" + std::to_string(kcal) + "|" + std::to_string(exercise_min) + "|" + std::to_string(stand_hours);
}

bool parse_watch_address(const std::string& text, uint32_t& ip, uint16_t& port) {
    size_t b = text.find_first_not_of(' ');
    if (b == std::string::npos) return false;
    std::string s = text.substr(b, text.find_last_not_of(' ') - b + 1);
    long p = kWatchPort;
    if (size_t colon = s.find(':'); colon != std::string::npos) {
        std::string digits = s.substr(colon + 1);
        if (digits.empty() || digits.size() > 5 || !std::all_of(digits.begin(), digits.end(), [](unsigned char c) { return std::isdigit(c); })) return false;
        p = std::stol(digits);
        s.resize(colon);
    }
    in_addr a{};
    if (p < 1 || p > 65535 || inet_pton(AF_INET, s.c_str(), &a) != 1 || a.s_addr == 0) return false;
    ip = ntohl(a.s_addr);
    port = static_cast<uint16_t>(p);
    return true;
}

WatchLink::~WatchLink() { close_socket(); }

void WatchLink::close_socket() {
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
    check_refused_ = false;
}

void WatchLink::load(const std::filesystem::path& file, const std::string& default_address) {
    file_ = file;
    foundationclean::UserDefaultsClean p(file_);
    settings_.enabled = p.get_bool("enabled", false);
    settings_.address = p.get_string("address");
    if (settings_.address.empty()) settings_.address = default_address;
    settings_.notifications = p.get_bool("notifications", true);
    settings_.health = p.get_bool("health", true);
    greet();
}

void WatchLink::apply(const Settings& s) {
    bool reconnect = s.enabled != settings_.enabled || s.address != settings_.address;
    bool share_health = s.health && !settings_.health;
    settings_ = s;
    foundationclean::UserDefaultsClean p(file_);
    p.set_bool("enabled", s.enabled);
    p.set_string("address", s.address);
    p.set_bool("notifications", s.notifications);
    p.set_bool("health", s.health);
    p.save();
    if (reconnect) greet();
    else if (share_health && (activity_[0] || activity_[1] || activity_[2])) queue(watch_activity(activity_[0], activity_[1], activity_[2]));
}

// First contact: the time, and today's activity if there is any. An all-zero
// total is not sent, because it would erase workouts logged on the watch.
void WatchLink::greet() {
    proc_.cancel();
    close_socket();
    queue_.clear();
    in_flight_ = 0;
    sent_ = 0;
    error_.clear();
    address_ok_ = parse_watch_address(settings_.address, ip_, port_);
    if (!open()) return;
    hello();
}

void WatchLink::hello() {
    sync_time();
    if (settings_.health && (activity_[0] || activity_[1] || activity_[2])) queue(watch_activity(activity_[0], activity_[1], activity_[2]));
}

void WatchLink::set_online(bool online) {
    if (online == online_) return;
    online_ = online;
    greet();
}

void WatchLink::queue(std::string datagram) {
    if (!open()) return;
    if (queue_.size() >= kMaxQueue) queue_.erase(queue_.begin());
    queue_.push_back(std::move(datagram));
}

void WatchLink::notify(const std::string& title, const std::string& body) {
    if (settings_.notifications) queue(watch_notification(title, body));
}
void WatchLink::heart_rate(int bpm) {
    if (settings_.health) queue(watch_heart_rate(bpm));
}
void WatchLink::set_activity(int kcal, int exercise_min, int stand_hours) {
    const int now[3] = {std::clamp(kcal, 0, 9999), std::clamp(exercise_min, 0, 1440), std::clamp(stand_hours, 0, 24)};
    if (std::equal(now, now + 3, activity_)) return;
    std::copy(now, now + 3, activity_);
    if (settings_.health) queue(watch_activity(now[0], now[1], now[2]));
}
void WatchLink::sync_time() {
    std::time_t now = std::time(nullptr);
    sent_offset_ = utc_offset_minutes(now);
    since_time_ = 0.0;
    queue(watch_time(now, sent_offset_));
}
bool WatchLink::send_test() {
    queue(watch_notification("BRIANSPHONE", "Your watch is connected."));
    return open();
}

void WatchLink::update(double dt) {
    if (!open()) return;
    since_time_ += dt;
    since_send_ += dt;
    if (failing() && queue_.empty() && !proc_.running() && since_send_ > kRetrySec) hello();
    else if (since_time_ > kTimeEverySec || utc_offset_minutes(std::time(nullptr)) != sent_offset_) sync_time();

    if (proc_.running() && proc_.poll()) {
        const int code = proc_.exit_code();
        error_ = proc_.timed_out() ? "Timed out." : code == 3 ? "No network interface." : code != 0 ? "No device answers at " + settings_.address + "." : "";
        if (error_.empty()) sent_ += in_flight_;
        in_flight_ = 0;
    }
    // A connected UDP socket learns this way that the other computer has
    // nothing on that port.
    if (check_refused_ && since_send_ > 0.1) {
        check_refused_ = false;
        int err = 0;
        socklen_t len = sizeof(err);
        getsockopt(fd_, SOL_SOCKET, SO_ERROR, &err, &len);
        error_ = err == 0 ? "" : err == ECONNREFUSED ? "Nothing is listening at " + settings_.address + ". Is the watch running?" : std::strerror(err);
        if (failing()) sent_ = 0;
    }
    if (!queue_.empty()) flush();
}

void WatchLink::flush() {
    if (transport() == Transport::BriansNet) flush_brians_net();
    else flush_socket();
}

void WatchLink::flush_socket() {
    if (fd_ < 0) {
        sockaddr_in to{};
        to.sin_family = AF_INET;
        to.sin_addr.s_addr = htonl(ip_);
        to.sin_port = htons(port_);
        fd_ = socket(AF_INET, SOCK_DGRAM, 0);
        if (fd_ < 0 || connect(fd_, reinterpret_cast<sockaddr*>(&to), sizeof(to)) != 0) {
            error_ = std::string("Cannot reach the watch: ") + std::strerror(errno) + ".";
            close_socket();
            queue_.clear();
            return;
        }
        fcntl(fd_, F_SETFD, FD_CLOEXEC);
        fcntl(fd_, F_SETFL, O_NONBLOCK);
    }
    for (const auto& d : queue_) {
        ssize_t n = send(fd_, d.data(), d.size(), 0);
        // An earlier datagram's refusal is reported by the next send, which
        // then did not happen: try that one again.
        if (n < 0 && errno == ECONNREFUSED) n = send(fd_, d.data(), d.size(), 0);
        if (n >= 0) ++sent_;
        else if (errno != ECONNREFUSED) error_ = std::string("Could not send: ") + std::strerror(errno) + ".";
    }
    queue_.clear();
    since_send_ = 0.0;
    check_refused_ = true;
}

// The device's kernel has no IP address of its own: BriansSoftwareNet owns the
// network card, and it blocks, so it runs in a child.
void WatchLink::flush_brians_net() {
    if (proc_.running()) return; // what is queued goes with the next one
    since_send_ = 0.0;
    auto batch = std::move(queue_);
    queue_.clear();
    in_flight_ = batch.size();
    bool started = proc_.start_function([batch, ip = ip_, port = port_](int) {
        if (ios_net_bridge_init() != 0) return 3;
        for (const auto& d : batch) {
            if (ios_net_udp_send(ip, port, d.data(), static_cast<int>(d.size())) < 0) return 4;
        }
        return 0;
    }, 20.0, 64);
    if (!started) {
        in_flight_ = 0;
        error_ = "Could not start the network worker.";
    }
}

std::string WatchLink::status() const {
    if (!settings_.enabled) return "Off.";
    if (!address_ok_) return "Enter the watch's address, like 192.168.1.20.";
    if (!online_) return "Paused: Airplane Mode is on.";
    if (!error_.empty()) return error_;
    if (sent_ == 0) return "Connecting...";
    return "On. " + std::to_string(sent_) + (sent_ == 1 ? " message" : " messages") + " sent to " + settings_.address + ".";
}

} // namespace bsnet
