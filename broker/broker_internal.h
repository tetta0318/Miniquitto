#pragma once
#include <sys/poll.h>
#include "../mqtt/mqtt.h"

#define MQTT_BROKER_MAX_CLIENTS 64

typedef struct {
    bool connected;
    mqtt_string client_identifier;

    uint8_t recv_buffer[4096];
    size_t recv_size;

    uint8_t* send_buffer;
    size_t send_size;
    size_t send_offset;

    bool close_after_send;
} mqtt_connection;

typedef struct {
    struct pollfd fds[MQTT_BROKER_MAX_CLIENTS + 1];
    mqtt_connection connections[MQTT_BROKER_MAX_CLIENTS];
} mqtt_broker;
