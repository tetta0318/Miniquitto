#include "broker.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/poll.h>
#include <sys/socket.h>
#include "../util/logger.h"
#include "../util/net.h"
#include "broker_internal.h"

static int mqtt_broker_listen_nonblocking(uint16_t port) {  // TODO: move to util/net
    int fd = net_listen(port);
    if (fd < 0) return -1;
    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        net_close(fd);
        return -1;
    }
    return fd;
}

static void mqtt_broker_close_connection(mqtt_broker* broker, size_t index) {
    mqtt_connection* connection = &broker->connections[index];
    net_close(broker->fds[index + 1].fd);
    free(connection->client_identifier.data);
    free(connection->send_buffer);
    *connection = (mqtt_connection){0};
    broker->fds[index + 1] = (struct pollfd){.fd = -1};
}

static void mqtt_broker_accept_connection(mqtt_broker* broker) {
    int fd = net_accept(broker->fds[0].fd);
    if (fd < 0) return;

    int flags = fcntl(fd, F_GETFL);
    if (flags < 0 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        net_close(fd);
        return;
    }

    for (size_t i = 1; i <= MQTT_BROKER_MAX_CLIENTS; i++) {
        if (broker->fds[i].fd != -1) continue;
        broker->fds[i] = (struct pollfd){.fd = fd, .events = POLLIN};
        return;
    }

    warnf("Client limit reached (%d)", MQTT_BROKER_MAX_CLIENTS);
    net_close(fd);
}

static bool mqtt_broker_queue_response(mqtt_broker* broker, size_t index, const mqtt_control_packet* packet, bool close_after_send) {
    mqtt_encode_result result = mqtt_encode_packet(packet);
    if (result.status != MQTT_ENCODE_SUCCESS) return false;

    mqtt_connection* connection = &broker->connections[index];
    connection->send_buffer = result.buffer;
    connection->send_size = result.size;
    connection->send_offset = 0;
    connection->close_after_send = close_after_send;
    broker->fds[index + 1].events = POLLOUT;
    return true;
}

static bool mqtt_broker_send_connack(mqtt_broker* broker, size_t index, uint8_t code) {
    mqtt_control_packet response = {
        .type = MQTT_CONNACK,
        .u.connack = {.session_present = false, .connect_return_code = code}
    };
    return mqtt_broker_queue_response(broker, index, &response, code != 0);
}

static bool mqtt_broker_handle_connect(mqtt_broker* broker, size_t index, mqtt_connect_packet* packet) {
    mqtt_connection* connection = &broker->connections[index];
    if (connection->connected) return false;

    if (packet->client_identifier.length == 0)
        return mqtt_broker_send_connack(broker, index, 2);  // empty client identifier will be rejected for now
    if (!packet->clean_session || packet->will_flag || packet->user_name_flag || packet->password_flag)
        return mqtt_broker_send_connack(broker, index, 3);  // TODO: this

    // Disconnect the previous connection if its Client Identifier is reused.
    mqtt_string id = packet->client_identifier;
    for (size_t i = 0; i < MQTT_BROKER_MAX_CLIENTS; i++) {
        if (i == index || broker->fds[i + 1].fd == -1) continue;
        mqtt_connection* other = &broker->connections[i];
        if (other->connected && other->client_identifier.length == id.length && memcmp(other->client_identifier.data, id.data, id.length) == 0) mqtt_broker_close_connection(broker, i);
    }

    // Transfer ownership from the decoded packet to the client.
    connection->client_identifier = id;
    packet->client_identifier = (mqtt_string){0};
    connection->connected = true;
    return mqtt_broker_send_connack(broker, index, 0);
}

static bool mqtt_broker_handle_packet(mqtt_broker* broker, size_t index, mqtt_control_packet* packet) {
    mqtt_connection* connection = &broker->connections[index];
    if (!connection->connected && packet->type != MQTT_CONNECT) return false;

    switch (packet->type) {
        case MQTT_CONNECT:
            return mqtt_broker_handle_connect(broker, index, &packet->u.connect);
        case MQTT_PINGREQ: {
            mqtt_control_packet response = {.type = MQTT_PINGRESP};
            return mqtt_broker_queue_response(broker, index, &response, false);
        }
        case MQTT_DISCONNECT:
            return false;
        default:
            return false;
    }
}

static bool mqtt_broker_process_buffer(mqtt_broker* broker, size_t index) {
    mqtt_connection* connection = &broker->connections[index];
    mqtt_decode_result result = mqtt_decode_packet(connection->recv_buffer, connection->recv_size);
    if (result.status == MQTT_DECODE_INCOMPLETE) return connection->recv_size < sizeof(connection->recv_buffer);
    if (result.status == MQTT_DECODE_UNACCEPTABLE_PROTOCOL_LEVEL && !connection->connected) return mqtt_broker_send_connack(broker, index, 1);
    if (result.status != MQTT_DECODE_SUCCESS) return false;

    connection->recv_size -= result.bytes_consumed;
    memmove(connection->recv_buffer, connection->recv_buffer + result.bytes_consumed, connection->recv_size);

    bool keep = mqtt_broker_handle_packet(broker, index, &result.packet);
    mqtt_free_packet(&result.packet);
    return keep;
}

static bool mqtt_broker_receive(mqtt_broker* broker, size_t index) {
    mqtt_connection* connection = &broker->connections[index];
    ssize_t n = recv(broker->fds[index + 1].fd, connection->recv_buffer + connection->recv_size, sizeof(connection->recv_buffer) - connection->recv_size, 0);
    if (n < 0) return errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK;
    if (n == 0) return false;

    connection->recv_size += n;
    return mqtt_broker_process_buffer(broker, index);
}

static bool mqtt_broker_send(mqtt_broker* broker, size_t index) {
    mqtt_connection* connection = &broker->connections[index];
    ssize_t n = send(broker->fds[index + 1].fd, connection->send_buffer + connection->send_offset, connection->send_size - connection->send_offset, 0);
    if (n < 0) return errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK;
    if (n == 0) return false;

    connection->send_offset += n;
    if (connection->send_offset < connection->send_size) return true;

    free(connection->send_buffer);
    connection->send_buffer = NULL;
    connection->send_size = 0;
    connection->send_offset = 0;
    if (connection->close_after_send) return false;

    broker->fds[index + 1].events = POLLIN;
    return mqtt_broker_process_buffer(broker, index);
}

int mqtt_broker_run(uint16_t port) {
    mqtt_broker broker = (mqtt_broker){0};

    for (size_t i = 0; i <= MQTT_BROKER_MAX_CLIENTS; i++) {
        broker.fds[i].fd = -1;
    }

    int listen_fd = mqtt_broker_listen_nonblocking(port);
    if (listen_fd < 0) return -1;
    broker.fds[0] = (struct pollfd){.fd = listen_fd, .events = POLLIN};

    infof("Listening on port %u", port);
    while (true) {
        if (poll(broker.fds, MQTT_BROKER_MAX_CLIENTS + 1, -1) < 0) {
            if (errno == EINTR) continue;
            break;
        }

        for (size_t i = 0; i < MQTT_BROKER_MAX_CLIENTS; i++) {
            struct pollfd* fd = &broker.fds[i + 1];
            if (fd->fd == -1 || fd->revents == 0) continue;

            bool keep = true;
            if (fd->revents & (POLLERR | POLLNVAL)) {
                keep = false;
            } else if (fd->events == POLLIN && (fd->revents & (POLLIN | POLLHUP))) {
                keep = mqtt_broker_receive(&broker, i);
            } else if (fd->events == POLLOUT && (fd->revents & POLLOUT)) {
                keep = mqtt_broker_send(&broker, i);
            } else if (fd->revents & POLLHUP) {
                keep = false;
            }

            if (!keep) mqtt_broker_close_connection(&broker, i);
        }

        if (broker.fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) break;
        if (broker.fds[0].revents & POLLIN) mqtt_broker_accept_connection(&broker);
    }

    for (size_t i = 0; i < MQTT_BROKER_MAX_CLIENTS; i++) {
        if (broker.fds[i + 1].fd != -1)
            mqtt_broker_close_connection(&broker, i);
    }

    net_close(listen_fd);

    return 0;
}