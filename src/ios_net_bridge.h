// SPDX-License-Identifier: AGPL-3.0-or-later
#ifndef IOS_NET_BRIDGE_H
#define IOS_NET_BRIDGE_H

#include <stdint.h>

// Connects BriansSoftwareNet (deps/BriansSoftwareNet) to a network card.
//
// The stack busy-waits, so callers with a UI must run these in a child process
// (see http_fetch.hpp) rather than on the frame loop.

// Attaches to the first Ethernet interface on Linux (needs CAP_NET_RAW), or to
// a stub that never receives anything elsewhere. Runs DHCP.
// Returns 0 when a real interface was opened, -1 otherwise.
int  ios_net_bridge_init(void);
void ios_net_bridge_poll(void);
// Returns 0 and writes a dotted quad (needs 16 bytes), or -1.
int  ios_net_nslookup(const char *hostname, char *out_ip_str);
// Returns the byte count of the raw HTTP response, or < 0. Port 80 only.
int  ios_net_http_get(const char *host, const char *path, char *out_body, int max_body);
// `ip` in host byte order. Returns the byte count, or < 0.
int  ios_net_udp_send(uint32_t ip, uint16_t port, const void *data, int len);
// "ip gateway dns" of the current lease, or an empty string.
void ios_net_describe(char *out, int max);

#endif
