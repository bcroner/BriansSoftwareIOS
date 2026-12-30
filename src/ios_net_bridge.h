#ifndef IOS_NET_BRIDGE_H
#define IOS_NET_BRIDGE_H

#include <stdint.h>

void ios_net_bridge_init(void);
void ios_net_bridge_poll(void);
int  ios_net_nslookup(const char *hostname, char *out_ip_str);
int  ios_net_http_get(const char *host, const char *path, char *out_body, int max_body);

#endif
