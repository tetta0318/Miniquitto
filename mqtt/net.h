#pragma once
#include <stddef.h>
#include <stdint.h>

int net_listen(uint16_t port);
int net_accept(int listen_fd);
int net_connect(const char *host, uint16_t port);
int net_send_all(int fd, const uint8_t *data, size_t len);
int net_recv_all(int fd, uint8_t *buf, size_t len);
int net_close(int fd);

