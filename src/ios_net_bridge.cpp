// SPDX-License-Identifier: AGPL-3.0-or-later
#include "ios_net_bridge.h"
#include "bs_net.h"
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>

#if defined(BSIOS_ARM64_BAREMETAL)
extern "C" {
#include "virtio_net.h"
void uart_puts(const char *s);
}
#elif defined(__linux__)
#include <arpa/inet.h>
#include <cerrno>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {

bool g_ready = false;

#if !defined(BSIOS_ARM64_BAREMETAL)
void log_stderr(const char *msg) { std::fputs(msg, stderr); }
#endif

#if !defined(BSIOS_ARM64_BAREMETAL) && defined(__linux__)

int g_sock = -1;
uint8_t g_mac[6];

int raw_send(const void *frame, uint32_t len) {
    ssize_t n = send(g_sock, frame, len, 0);
    return n < 0 ? -1 : static_cast<int>(n);
}

// Waits up to a millisecond so the stack's wait loops do not burn a core.
int raw_recv(void *out, uint32_t max_len) {
    pollfd pfd{g_sock, POLLIN, 0};
    if (poll(&pfd, 1, 1) <= 0) return 0;
    sockaddr_ll from{};
    socklen_t from_len = sizeof(from);
    ssize_t n = recvfrom(g_sock, out, max_len, MSG_DONTWAIT, reinterpret_cast<sockaddr *>(&from), &from_len);
    if (n <= 0 || from.sll_pkttype == PACKET_OUTGOING) return 0;
    return static_cast<int>(n);
}

uint32_t steady_ms() {
    using namespace std::chrono;
    return static_cast<uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

void raw_mac(uint8_t mac[6]) { std::memcpy(mac, g_mac, 6); }

bool open_first_ethernet() {
    if (g_sock >= 0) return true;
    int ctl = socket(AF_INET, SOCK_DGRAM, 0);
    if (ctl < 0) return false;
    bool ok = false;
    if (struct if_nameindex *ifs = if_nameindex()) {
        for (auto *i = ifs; i->if_index != 0 && !ok; ++i) {
            ifreq req{};
            std::snprintf(req.ifr_name, sizeof(req.ifr_name), "%s", i->if_name);
            if (ioctl(ctl, SIOCGIFHWADDR, &req) != 0 || req.ifr_hwaddr.sa_family != 1 /* ARPHRD_ETHER */) continue;
            std::memcpy(g_mac, req.ifr_hwaddr.sa_data, 6);
            if (ioctl(ctl, SIOCGIFFLAGS, &req) != 0) continue;
            if (!(req.ifr_flags & IFF_UP)) {
                req.ifr_flags = static_cast<short>(req.ifr_flags | IFF_UP);
                if (ioctl(ctl, SIOCSIFFLAGS, &req) != 0) continue;
                usleep(200 * 1000); // let the link come up before DHCP
            }
            int s = socket(AF_PACKET, SOCK_RAW | SOCK_CLOEXEC, htons(ETH_P_ALL));
            if (s < 0) continue;
            sockaddr_ll addr{};
            addr.sll_family = AF_PACKET;
            addr.sll_protocol = htons(ETH_P_ALL);
            addr.sll_ifindex = static_cast<int>(i->if_index);
            if (bind(s, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
                close(s);
                continue;
            }
            g_sock = s;
            ok = true;
        }
        if_freenameindex(ifs);
    }
    close(ctl);
    return ok;
}

#endif

// Refuses malformed names here, before a child process is spent on them.
bool hostname_ok(const char *h) {
    size_t total = std::strlen(h), label = 0;
    if (total == 0 || total > 200) return false;
    bool alpha = false;
    for (const char *p = h; *p; ++p) {
        if (*p == '.') {
            if (label == 0) return false;
            label = 0;
        } else {
            if (!std::isalnum(static_cast<unsigned char>(*p)) && *p != '-' && *p != '_') return false;
            if (++label > 63) return false;
            alpha |= !std::isdigit(static_cast<unsigned char>(*p));
        }
    }
    return alpha; // names only, no IP literals
}

} // namespace

int ios_net_bridge_init(void) {
    g_ready = false;
#if defined(BSIOS_ARM64_BAREMETAL)
    if (virtio_net_init() != 0) return -1;
    bs_net_nic_ops_t ops = {virtio_net_send, virtio_net_recv, virtio_net_get_mac, uart_puts, nullptr};
#elif defined(__linux__)
    if (!open_first_ethernet()) return -1;
    bs_net_nic_ops_t ops = {raw_send, raw_recv, raw_mac, log_stderr, steady_ms};
#else
    (void)log_stderr;
    return -1;
#endif
#if defined(BSIOS_ARM64_BAREMETAL) || defined(__linux__)
    bs_net_init(&ops);
    g_ready = true;
    return 0;
#endif
}

void ios_net_bridge_poll(void) {
    if (g_ready) bs_net_poll();
}

int ios_net_nslookup(const char *hostname, char *out_ip_str) {
    uint32_t ip = 0;
    if (!g_ready || !hostname_ok(hostname) || bs_net_dns_lookup(hostname, &ip) != 0) return -1;
    bs_net_format_ip(ip, out_ip_str);
    return 0;
}

int ios_net_http_get(const char *host, const char *path, char *out_body, int max_body) {
    if (!g_ready || max_body < 2 || !hostname_ok(host) || path[0] != '/' || std::strlen(path) > 200) return -1;
    for (const char *p = path; *p; ++p) {
        if (static_cast<unsigned char>(*p) <= 0x20 || static_cast<unsigned char>(*p) >= 0x7F) return -1;
    }
    return bs_net_http_get(host, path, out_body, max_body);
}

int ios_net_udp_send(uint32_t ip, uint16_t port, const void *data, int len) {
    return g_ready ? bs_net_udp_send(ip, 5555, port, data, len) : -1;
}

void ios_net_describe(char *out, int max) {
    out[0] = '\0';
    if (!g_ready) return;
    const bs_net_config_t *c = bs_net_get_config();
    char ip[20], gw[20], dns[20];
    bs_net_format_ip(c->local_ip, ip);
    bs_net_format_ip(c->gateway_ip, gw);
    bs_net_format_ip(c->dns_ip, dns);
    std::snprintf(out, static_cast<size_t>(max), "address %s%s, gateway %s, dns %s", ip, c->dhcp_bound ? " (DHCP)" : " (static fallback)", gw, dns);
}
