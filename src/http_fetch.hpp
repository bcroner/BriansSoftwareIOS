// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "foundationclean/child_process.hpp"
#include <string>

namespace bsnet {

struct Url {
    std::string scheme; // "http" or "https"
    std::string host;
    std::string port; // empty when default
    std::string path; // starts with '/'
    std::string str() const;
};

// Accepts "example.com/x" (https assumed). Refuses other schemes, embedded
// credentials, and control characters.
bool parse_url(const std::string& text, Url& out);

struct HttpResponse {
    int status = 0;
    std::string location;
    std::string body;
};
bool parse_http_response(const std::string& raw, HttpResponse& out);

enum class Transport {
    Curl,        // host's curl binary: HTTP and HTTPS
    BriansNet,   // BriansSoftwareNet over a raw Ethernet socket: HTTP on port 80
};
void set_transport(Transport t);
Transport transport();
// Airplane Mode: while offline, every request fails at once.
void set_online(bool online);

// One GET at a time, off the UI thread.
class HttpFetch {
public:
    bool start(const std::string& url, size_t max_bytes = 512 * 1024, double timeout_sec = 12.0);
    // True once, when the request finishes; then ok()/body()/error() are valid.
    bool poll();
    void cancel();
    bool running() const noexcept { return proc_.running(); }
    bool ok() const noexcept { return ok_; }
    const std::string& body() const noexcept { return body_; }
    const std::string& error() const noexcept { return error_; }

private:
    bool begin(const Url& url);
    foundationclean::ChildProcess proc_;
    Url url_;
    size_t max_bytes_ = 0;
    double timeout_ = 0.0;
    int redirects_ = 0;
    bool ok_ = false;
    std::string body_, error_;
};

} // namespace bsnet
