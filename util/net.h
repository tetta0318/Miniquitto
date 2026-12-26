#pragma once
#include <stddef.h>
#include <stdint.h>

// recv_allの正常な終了(接続は切られてる)
#define NET_CLOSED 1

// for bloker
int net_listen(uint16_t port);
int net_accept(int listen_fd);

// for client
int net_connect(const char *host, uint16_t port);

// util
int net_send_all(int sockfd, const uint8_t *data, size_t len);
int net_recv_all(int sockfd, uint8_t *buf, size_t len);
int net_close(int sockfd);

