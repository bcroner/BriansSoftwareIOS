// SPDX-License-Identifier: AGPL-3.0-or-later
#include "http_fetch.hpp"
#include "ios_net_bridge.h"

#include <algorithm>
#include <cctype>
#include <unistd.h>
#include <vector>

namespace bsnet {

namespace {
Transport g_transport = Transport::Curl;
bool g_online = true;

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

bool write_all(int fd, const char* p, size_t n) {
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w <= 0) return false;
        p += w;
        n -= static_cast<size_t>(w);
    }
    return true;
}
} // namespace

void set_transport(Transport t) { g_transport = t; }
Transport transport() { return g_transport; }
void set_online(bool online) { g_online = online; }

std::string Url::str() const { return scheme + "://" + host + (port.empty() ? "" : ":" + port) + path; }

bool parse_url(const std::string& text, Url& out) {
    size_t b = text.find_first_not_of(" \t");
    if (b == std::string::npos) return false;
    std::string s = text.substr(b, text.find_last_not_of(" \t") - b + 1);
    if (s.size() > 2000) return false;
    for (unsigned char c : s) {
        if (c <= 0x20 || c == 0x7F) return false;
    }
    Url u;
    size_t sep = s.find("://");
    if (sep == std::string::npos) {
        u.scheme = "https";
    } else {
        u.scheme = lower(s.substr(0, sep));
        s = s.substr(sep + 3);
    }
    if (u.scheme != "http" && u.scheme != "https") return false;
    s = s.substr(0, s.find('#'));
    size_t slash = s.find_first_of("/?");
    std::string authority = s.substr(0, slash);
    u.path = slash == std::string::npos ? "/" : s.substr(slash);
    if (u.path[0] == '?') u.path = "/" + u.path;
    size_t colon = authority.find(':');
    u.host = lower(authority.substr(0, colon));
    if (colon != std::string::npos) u.port = authority.substr(colon + 1);
    if (u.host.empty() || u.host.front() == '-' || u.host.front() == '.') return false;
    if (!std::all_of(u.host.begin(), u.host.end(), [](unsigned char c) { return std::isalnum(c) || c == '.' || c == '-' || c == '_' || c >= 0x80; })) return false;
    if (colon != std::string::npos && (u.port.empty() || u.port.size() > 5 || !std::all_of(u.port.begin(), u.port.end(), [](unsigned char c) { return std::isdigit(c); }))) return false;
    out = u;
    return true;
}

bool parse_http_response(const std::string& raw, HttpResponse& out) {
    if (raw.compare(0, 5, "HTTP/") != 0) return false;
    size_t sp = raw.find(' ');
    if (sp == std::string::npos || sp + 4 > raw.size()) return false;
    int status = 0;
    for (size_t i = sp + 1; i < sp + 4; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(raw[i]))) return false;
        status = status * 10 + (raw[i] - '0');
    }
    size_t end = raw.find("\r\n\r\n");
    if (end == std::string::npos) return false;
    out = {};
    out.status = status;
    for (size_t at = raw.find("\r\n"); at < end;) {
        size_t next = raw.find("\r\n", at + 2);
        std::string line = raw.substr(at + 2, next - at - 2);
        size_t colon = line.find(':');
        if (colon != std::string::npos && lower(line.substr(0, colon)) == "location") {
            size_t v = line.find_first_not_of(" \t", colon + 1);
            if (v != std::string::npos) out.location = line.substr(v);
        }
        at = next;
    }
    out.body = raw.substr(end + 4);
    return true;
}

bool HttpFetch::start(const std::string& text, size_t max_bytes, double timeout_sec) {
    cancel();
    ok_ = false;
    body_.clear();
    error_.clear();
    redirects_ = 0;
    max_bytes_ = max_bytes;
    timeout_ = timeout_sec;
    Url url;
    if (!parse_url(text, url)) {
        error_ = "Not a valid http or https address.";
        return false;
    }
    if (!g_online) {
        error_ = "Airplane Mode is on.";
        return false;
    }
    return begin(url);
}

bool HttpFetch::begin(const Url& url) {
    url_ = url;
    bool started = false;
    if (g_transport == Transport::Curl) {
        std::vector<std::string> argv = {
            "curl", "-q", "-fsSL", "-g", "--proto", "=http,https", "--proto-redir", "=http,https", "--max-redirs", "5",
            "--max-time", std::to_string(static_cast<int>(timeout_)),
            "-A", "BriansSoftwareiOS/" BSIOS_VERSION " (+https://github.com/bcroner/BriansSoftwareiOS)",
            "--", url.str()};
        started = proc_.start(argv, "", timeout_ + 2.0, max_bytes_);
    } else {
        if (url.scheme == "https") {
            error_ = "HTTPS is not available on this device yet: BriansSoftwareNet has no TLS. Try an http:// address.";
            return false;
        }
        if (!url.port.empty() && url.port != "80") {
            error_ = "BriansSoftwareNet can only reach port 80.";
            return false;
        }
        size_t cap = max_bytes_ + 16 * 1024;
        started = proc_.start_function([url, cap](int fd) {
            if (ios_net_bridge_init() != 0) return 3;
            std::vector<char> buf(cap);
            int n = ios_net_http_get(url.host.c_str(), url.path.c_str(), buf.data(), static_cast<int>(buf.size()));
            if (n == -1) return 4;
            if (n <= 0) return 5;
            return write_all(fd, buf.data(), static_cast<size_t>(n)) ? 0 : 6;
        }, timeout_ + 8.0, cap);
    }
    if (!started) error_ = "Could not start the network worker.";
    return started;
}

bool HttpFetch::poll() {
    if (!proc_.poll()) return false;
    const std::string& out = proc_.output();
    int code = proc_.exit_code();
    if (proc_.timed_out()) {
        error_ = "Timed out waiting for " + url_.host + ".";
    } else if (g_transport == Transport::Curl) {
        ok_ = code == 0;
        if (ok_) body_ = out;
        else error_ = code == 127 ? "curl is not installed on this computer." : (out.empty() ? "Request failed." : out.substr(0, 400));
    } else if (code != 0) {
        error_ = code == 3 ? "No network interface." : code == 4 ? "Could not find " + url_.host + "." : "Could not connect to " + url_.host + ".";
    } else {
        HttpResponse r;
        if (!parse_http_response(out, r)) {
            error_ = "The server sent something that is not HTTP.";
        } else if (r.status >= 300 && r.status < 400 && !r.location.empty()) {
            Url next;
            std::string target = r.location[0] == '/' ? "http://" + url_.host + r.location : r.location;
            if (++redirects_ > 5) error_ = "Too many redirects.";
            else if (!parse_url(target, next)) error_ = "Bad redirect.";
            else if (begin(next)) return false; // still going
        } else if (r.status != 200) {
            error_ = "The server answered with status " + std::to_string(r.status) + ".";
        } else {
            ok_ = true;
            body_ = std::move(r.body);
        }
    }
    return true;
}

void HttpFetch::cancel() { proc_.cancel(); }

} // namespace bsnet
