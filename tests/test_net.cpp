// SPDX-License-Identifier: AGPL-3.0-or-later
#include "bsios_apps/safariclean_app.hpp"
#include "check.hpp"
#include "http_fetch.hpp"
#include "ios_net_bridge.h"

#include <arpa/inet.h>
#include <cstring>
#include <netinet/in.h>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

using namespace bsnet;

TEST(url_parsing) {
    Url u;
    CHECK(parse_url(" Example.COM/a?b#frag ", u));
    CHECK_EQ(u.str(), "https://example.com/a?b");
    CHECK(parse_url("http://h:8080", u));
    CHECK_EQ(u.str(), "http://h:8080/");
    CHECK(parse_url("http://h?q=1", u));
    CHECK_EQ(u.str(), "http://h/?q=1");
    for (const char* bad : {"", "   ", "file:///etc/passwd", "javascript:alert(1)", "http://", "http://-oProxy/", "http://a b/", "http://user:pw@h/", "http://h:/", "http://h:99999999/", "http://h\n/", "\"; rm -rf ~; \""}) {
        if (parse_url(bad, u)) report_failure(__FILE__, __LINE__, std::string("accepted ") + bad);
    }
}

TEST(http_response_parsing) {
    HttpResponse r;
    CHECK(parse_http_response("HTTP/1.0 302 Found\r\nX: y\r\nlocation:  /next\r\n\r\nbody\r\n\r\nmore", r));
    CHECK_EQ(r.status, 302);
    CHECK_EQ(r.location, "/next");
    CHECK_EQ(r.body, "body\r\n\r\nmore");
    CHECK(!parse_http_response("garbage", r));
    CHECK(!parse_http_response("HTTP/1.0 200", r));
    CHECK(!parse_http_response("HTTP/1.0 xx OK\r\n\r\n", r));
}

TEST(bridge_refuses_names_that_would_overflow_the_stack) {
    char ip[20];
    char body[64];
    // The bridge has no interface in tests, so these only prove nothing crashes.
    CHECK_EQ(ios_net_nslookup(std::string(5000, 'a').c_str(), ip), -1);
    CHECK_EQ(ios_net_http_get("example.com", ("/" + std::string(5000, 'a')).c_str(), body, sizeof(body)), -1);
}

TEST(fetch_over_real_sockets) {
    int s = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t len = sizeof(a);
    CHECK(bind(s, reinterpret_cast<sockaddr*>(&a), len) == 0 && listen(s, 4) == 0);
    getsockname(s, reinterpret_cast<sockaddr*>(&a), &len);
    std::thread server([s] {
        for (const char* reply : {"HTTP/1.0 200 OK\r\n\r\n<html><title>T</title><p>Hello", "HTTP/1.0 404 Nope\r\n\r\n"}) {
            int c = accept(s, nullptr, nullptr);
            char buf[2048];
            (void)!read(c, buf, sizeof(buf));
            (void)!write(c, reply, std::strlen(reply));
            close(c);
        }
    });
    std::string url = "http://127.0.0.1:" + std::to_string(ntohs(a.sin_port)) + "/";
    unsetenv("http_proxy");
    unsetenv("HTTP_PROXY");
    HttpFetch f;
    CHECK(f.start(url));
    while (!f.poll()) usleep(1000);
    bool have_curl = f.error().find("not installed") == std::string::npos;
    if (have_curl) {
        CHECK(f.ok());
        CHECK_EQ(bsios_apps::html_to_text(f.body()).title, "T");
        CHECK(f.start(url));
        while (!f.poll()) usleep(1000);
        CHECK(!f.ok() && !f.error().empty());
    }
    shutdown(s, SHUT_RDWR);
    if (have_curl) server.join();
    else server.detach();
    close(s);

    set_online(false);
    CHECK(!f.start(url));
    CHECK_EQ(f.error(), "Airplane Mode is on.");
    set_online(true);
}

TEST(html_to_text_keeps_reading_order) {
    auto p = bsios_apps::html_to_text(
        "<!DOCTYPE html><html><head><title> My\n Page </title><style>p{color:red}</style></head><body>"
        "<script>if (a < b) document.write('<p>no')</script><!-- <p>hidden</p> --><h1>Head</h1><p>One &amp; two&nbsp;&#8212; <b>three</b></p>"
        "<ul><li>x<li>y</ul><a class=q href='/go?a=1&amp;b=2'>Go <i>there</i></a></body></html>");
    CHECK_EQ(p.title, "My Page");
    CHECK(p.text.find("One & two \xE2\x80\x94 three") != std::string::npos);
    CHECK(p.text.find("no") == std::string::npos);
    CHECK(p.text.find("hidden") == std::string::npos);
    CHECK(p.text.find("\xE2\x80\xA2 x\n") != std::string::npos);
    CHECK_EQ(p.links.size(), size_t{1});
    if (!p.links.empty()) {
        CHECK_EQ(p.links[0].text, "Go there");
        CHECK_EQ(p.links[0].href, "/go?a=1&b=2");
    }
    CHECK_EQ(bsios_apps::html_to_text("plain < text").text, "plain < text");
    for (const char* odd : {"<html><", "<html><a", "<html><a href=", "<html><script>", "<html><!--", "<html>&#xFFFFFFFFF;&;&#;", "<html></"}) bsios_apps::html_to_text(odd);
}

TEST(link_resolution) {
    using bsios_apps::resolve_link;
    const std::string base = "https://h.com/a/b?q";
    CHECK_EQ(resolve_link(base, "c"), "https://h.com/a/c");
    CHECK_EQ(resolve_link(base, "/c"), "https://h.com/c");
    CHECK_EQ(resolve_link(base, "//x.org/c"), "https://x.org/c");
    CHECK_EQ(resolve_link(base, "?z"), "https://h.com/a/b?z");
    CHECK_EQ(resolve_link(base, "http://y.org"), "http://y.org/");
    CHECK_EQ(resolve_link(base, "javascript:x()"), "");
    CHECK_EQ(resolve_link(base, "mailto:a@b.c"), "");
    CHECK_EQ(resolve_link(base, "#top"), "");
}
