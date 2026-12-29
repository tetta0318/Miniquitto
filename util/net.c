#include "net.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "logger.h"

#ifdef MSG_NOSIGNAL
#define NET_SEND_FLAGS MSG_NOSIGNAL
#else
#define NET_SEND_FLAGS 0
#endif

static int net_set_io_mode(int fd, net_io_mode mode) {
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0) {
        int err = errno;
        errorf("fcntl(F_GETFL) failed (%d): %s", err, strerror(err));
        return -1;
    }

    switch (mode) {
        case NET_IO_BLOCKING: {
            flags &= ~O_NONBLOCK;
            break;
        }
        case NET_IO_NONBLOCKING: {
            flags |= O_NONBLOCK;
            break;
        }
        default: {
            errorf("invalid net_io_mode: %d", (int)mode);
            return -1;
        }
    }

    if (fcntl(fd, F_SETFL, flags) < 0) {
        int err = errno;
        errorf("fcntl(F_SETFL) failed (%d): %s", err, strerror(err));
        return -1;
    }

    return 0;
}

static int net_disable_sigpipe(int fd) {
#if defined(MSG_NOSIGNAL)
    (void)fd;
#elif defined(SO_NOSIGPIPE)
    int opt = 1;
    if (setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &opt, sizeof(opt)) < 0) {
        int err = errno;
        errorf("setsockopt(SO_NOSIGPIPE) failed (%d): %s", err, strerror(err));
        return -1;
    }
#endif
    return 0;
}

int net_listen(uint16_t port, net_io_mode mode) {
    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        int err = errno;
        errorf("socket failed (%d): %s", err, strerror(err));
        return -1;
    }

    int opt = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        int err = errno;
        errorf("setsockopt(SO_REUSEADDR) failed (%d): %s", err, strerror(err));
        close(sockfd);
        return -1;
    }

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port),
        .sin_addr.s_addr = htonl(INADDR_ANY)
    };
    if (bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        int err = errno;
        errorf("bind failed on port %u (%d): %s", (unsigned)port, err, strerror(err));
        close(sockfd);
        return -1;
    }

    if (listen(sockfd, SOMAXCONN) < 0) {
        int err = errno;
        errorf("listen failed on port %u (%d): %s", (unsigned)port, err, strerror(err));
        close(sockfd);
        return -1;
    }

    if (net_set_io_mode(sockfd, mode) < 0) {
        close(sockfd);
        return -1;
    }

    return sockfd;
}

int net_accept(int fd, net_io_mode mode) {
    if (fd < 0) {
        errorf("invalid fd: %d", fd);
        return -1;
    }

    struct sockaddr_in addr = {0};
    socklen_t addr_len = sizeof(struct sockaddr_in);
    int new_sockfd = accept(fd, (struct sockaddr*)&addr, &addr_len);
    if (new_sockfd < 0) {
        int err = errno;
        if (err == EAGAIN || err == EWOULDBLOCK || err == EINTR || err == ECONNABORTED) return -1;
        errorf("accept failed (%d): %s", err, strerror(err));
        return -1;
    }

    if (net_set_io_mode(new_sockfd, mode) < 0 || net_disable_sigpipe(new_sockfd) < 0) {
        close(new_sockfd);
        return -1;
    }

    char ip[INET_ADDRSTRLEN];
    if (inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof(ip)) != NULL) {
        infof("client accepted: %s, port: %u", ip, ntohs(addr.sin_port));
    } else {
        int err = errno;
        errorf("inet_ntop failed (%d): %s", err, strerror(err));
        infof("client accepted: unknown, port: %u", ntohs(addr.sin_port));
    }

    return new_sockfd;
}

int net_connect(const char* ip, uint16_t port) {
    if (ip == NULL || ip[0] == '\0') {
        errorf("invalid ip");
        return -1;
    }

    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port = htons(port)
    };
    int n = inet_pton(AF_INET, ip, &addr.sin_addr);
    if (n == 0) {
        errorf("inet_pton failed: invalid IPv4 address '%s'", ip);
        return -1;
    }
    if (n < 0) {
        int err = errno;
        errorf("inet_pton failed (%d): %s", err, strerror(err));
        return -1;
    }

    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) {
        int err = errno;
        errorf("socket failed (%d): %s", err, strerror(err));
        return -1;
    }

    if (net_disable_sigpipe(sockfd) < 0) {
        close(sockfd);
        return -1;
    }

    if (connect(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        errorf("connect failed to %s:%u (%d): %s", ip, (unsigned)port, errno, strerror(errno));
        close(sockfd);
        return -1;
    }

    infof("connected host: %s, port: %u", ip, (unsigned)port);
    return sockfd;
}

net_result net_send(int fd, const uint8_t* buffer, size_t size) {
    if (fd < 0) {
        errorf("invalid fd: %d", fd);
        return (net_result){.status = NET_ERROR};
    }
    if (size == 0) return (net_result){.status = NET_SUCCESS};
    if (buffer == NULL) {
        errorf("invalid buffer: NULL");
        return (net_result){.status = NET_ERROR};
    }

    ssize_t n = send(fd, buffer, size, NET_SEND_FLAGS);
    if (n > 0) return (net_result){.status = NET_SUCCESS, .bytes = n};
    if (n == 0) return (net_result){.status = NET_ERROR};

    int err = errno;
    if (err == EAGAIN || err == EWOULDBLOCK) {
        return (net_result){.status = NET_WOULD_BLOCK};
    } else if (err == EINTR) {
        return (net_result){.status = NET_INTERRUPTED};
    } else if (err == EPIPE || err == ECONNRESET) {
        return (net_result){.status = NET_CLOSED};
    }

    errorf("send failed on fd %d (%d): %s", fd, err, strerror(err));
    return (net_result){.status = NET_ERROR};
}

net_result net_recv(int fd, uint8_t* buffer, size_t size) {
    if (fd < 0) {
        errorf("invalid fd: %d", fd);
        return (net_result){.status = NET_ERROR};
    }
    if (size == 0) return (net_result){.status = NET_SUCCESS};
    if (buffer == NULL) {
        errorf("invalid buffer: NULL");
        return (net_result){.status = NET_ERROR};
    }

    ssize_t n = recv(fd, buffer, size, 0);
    if (n > 0) {
        return (net_result){.status = NET_SUCCESS, .bytes = n};
    } else if (n == 0) {
        return (net_result){.status = NET_CLOSED};
    }

    int err = errno;
    if (err == EAGAIN || err == EWOULDBLOCK) {
        return (net_result){.status = NET_WOULD_BLOCK};
    } else if (err == EINTR) {
        return (net_result){.status = NET_INTERRUPTED};
    } else if (err == ECONNRESET) {
        return (net_result){.status = NET_CLOSED};
    }

    errorf("recv failed on fd %d (%d): %s", fd, err, strerror(err));
    return (net_result){.status = NET_ERROR};
}

int net_send_all(int fd, const uint8_t* buffer, size_t size) {
    if (fd < 0) {
        errorf("invalid fd: %d", fd);
        return -1;
    }
    if (size == 0) return 0;
    if (buffer == NULL) {
        errorf("invalid buffer: NULL");
        return -1;
    }

    size_t cursor = 0;
    while (cursor < size) {
        net_result result = net_send(fd, buffer + cursor, size - cursor);
        if (result.status == NET_SUCCESS) {
            cursor += result.bytes;
            continue;
        } else if (result.status == NET_INTERRUPTED) {
            continue;
        }
        return -1;
    }

    return 0;
}

int net_close(int fd) {
    if (close(fd) < 0) {
        int err = errno;
        errorf("close failed (%d): %s", err, strerror(err));
        return -1;
    }
    return 0;
}
