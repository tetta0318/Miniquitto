#include "net.h"
#include "../util/logger.h"

#include <string.h>
#include <stdint.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>

int net_connect(const char *host, uint16_t port) {
    int sockfd;
    struct sockaddr_in addr = {0};

    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        errorf("socket");
        return -1;
    }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if(inet_pton(AF_INET, host, &addr.sin_addr) != 1) {
        errorf("inet_pton failed host: %s", host);
        close(sockfd);
        return -1;
    }

    
    int ret = connect(sockfd, (struct sockaddr *)&addr, sizeof(addr));
    if(ret < 0) {
        errorf("connect failed (%d)%s", errno, strerror(errno));
        close(sockfd);
        return -1;
    }

    infof("connected host: %s, port: %u", host, port);
    return sockfd;
}

int net_send_all(int fd, const uint8_t *data, size_t len) {
    size_t sent_len = 0;
    ssize_t n;
    while(sent_len < len) {
        n = send(fd, data + sent_len, len - sent_len, 0);
        if(n < 0) {
            // 割り込みで失敗
            if(errno == EINTR)
                continue;
            errorf("send");
            return -1;
        }
        sent_len += n;
    }
    return 0;
}

int net_close(int fd) {
    if(close(fd) < 0) {
        errorf("socket close failed");
        return -1;
    }
    return 0;
}
