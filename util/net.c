#include "net.h"
#include "../util/logger.h"

#include <string.h>
#include <stdint.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>

int net_listen(uint16_t port) {
    int sockfd;
    struct sockaddr_in serv = {0};

    if ((sockfd = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        errorf("socket");
        return -1;
    }

    serv.sin_family = AF_INET;
    serv.sin_port = htons(port);
    serv.sin_addr.s_addr = htonl(INADDR_ANY);
    if(bind(sockfd, (struct sockaddr *)&serv, sizeof(serv)) < 0) {
        errorf("bind faild (%d)%s", errno, strerror(errno));
        close(sockfd);
        return -1;
    }

    if(listen(sockfd, SOMAXCONN) < 0) {
        errorf("listen failed (%d)%s", errno, strerror(errno));
        close(sockfd);
        return -1;
    }
    return sockfd;
}

int net_accept(int listen_fd) {
    int new_sockfd;
    socklen_t sin_siz;
    struct sockaddr_in clnt = {0};
    sin_siz = sizeof(struct sockaddr_in);
    if((new_sockfd = accept(listen_fd, (struct sockaddr *)&clnt, &sin_siz)) < 0) {
        errorf("accept failed (%d)%s", errno, strerror(errno));
        return -1;
    }
    
    char ip[INET_ADDRSTRLEN];
    if(inet_ntop(AF_INET, &clnt.sin_addr, ip, sizeof(ip)) == NULL) {
        errorf("inet_ntop failed (%d)%s", errno, strerror(errno));
        close(new_sockfd);
        return -1;
    }
    infof("client accepted: %s, port: %u", ip, ntohs(clnt.sin_port));

    return new_sockfd;
}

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

int net_send_all(int sockfd, const uint8_t *data, size_t len) {
    size_t sent_len = 0;
    ssize_t n;
    while(sent_len < len) {
        n = send(sockfd, data + sent_len, len - sent_len, 0);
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

int net_recv_all(int sockfd, uint8_t *data, size_t len) {
    size_t recv_len = 0;
    ssize_t n;
    while (recv_len < len) {
        n = recv(sockfd, data + recv_len, len - recv_len, 0);
        if (n < 0) {
            // 割り込みで失敗
            if(errno == EINTR)
                continue;
            errorf("recv failed (%d)%s", errno, strerror(errno));
            return -1;
        }
        if (n == 0) {
            // 1バイトも受け取る前の切断は正常な切断
            if (recv_len == 0)
                return NET_CLOSED;
            errorf("connection closed while receiving (%zu/%zu bytes)", recv_len, len);
            return -1;
        }
        recv_len += n;
    }
    return 0;
}

int net_close(int sockfd) {
    if(close(sockfd) < 0) {
        errorf("socket close failed");
        return -1;
    }
    return 0;
}
