#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
    NET_IO_BLOCKING = 0,
    NET_IO_NONBLOCKING
} net_io_mode;

typedef enum {
    NET_SUCCESS,
    NET_WOULD_BLOCK,
    NET_INTERRUPTED,
    NET_CLOSED,
    NET_ERROR
} net_status;

typedef struct {
    net_status status;
    size_t bytes;
} net_result;

int net_listen(uint16_t port, net_io_mode mode);
int net_accept(int fd, net_io_mode mode);

int net_connect(const char* ip, uint16_t port);

net_result net_send(int fd, const uint8_t* buffer, size_t size);
net_result net_recv(int fd, uint8_t* buffer, size_t size);

int net_send_all(int fd, const uint8_t* data, size_t size);

int net_close(int fd);