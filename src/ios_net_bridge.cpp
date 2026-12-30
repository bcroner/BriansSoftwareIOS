#include "ios_net_bridge.h"
#include "bs_net.h"
#include <cstdio>

#if defined(BSIOS_ARM64_BAREMETAL)
extern "C" {
#include "virtio_net.h"
void uart_puts(const char *s);
}
#else
static int sim_send_frame(const void *frame, uint32_t len) {
    (void)frame;
    return (int)len;
}
static int sim_recv_frame(void *out_buf, uint32_t max_len) {
    (void)out_buf;
    (void)max_len;
    return 0;
}
static void sim_get_mac(uint8_t mac[6]) {
    uint8_t def[6] = {0x52, 0x54, 0x00, 0x10, 0x20, 0x30};
    for (int i = 0; i < 6; i++) mac[i] = def[i];
}
static void sim_log(const char *msg) {
    std::fputs(msg, stdout);
}
#endif

void ios_net_bridge_init(void) {
#if defined(BSIOS_ARM64_BAREMETAL)
    if (virtio_net_init() == 0) {
        bs_net_nic_ops_t ops = {
            .send_frame = virtio_net_send,
            .recv_frame = virtio_net_recv,
            .get_mac    = virtio_net_get_mac,
            .log        = uart_puts
        };
        bs_net_init(&ops);
    }
#else
    bs_net_nic_ops_t ops = {
        .send_frame = sim_send_frame,
        .recv_frame = sim_recv_frame,
        .get_mac    = sim_get_mac,
        .log        = sim_log
    };
    bs_net_init(&ops);
#endif
}

void ios_net_bridge_poll(void) {
    bs_net_poll();
}

int ios_net_nslookup(const char *hostname, char *out_ip_str) {
    uint32_t ip = 0;
    if (bs_net_dns_lookup(hostname, &ip) != 0) return -1;
    bs_net_format_ip(ip, out_ip_str);
    return 0;
}

int ios_net_http_get(const char *host, const char *path, char *out_body, int max_body) {
    return bs_net_http_get(host, path, out_body, max_body);
}
