#pragma once

#include "../mqtt/mqtt.h"

#include <stdint.h>
#include <unistd.h>

#define RECV_BUFFER_SIZE 4096

typedef struct {
    int sockfd;
    bool connected;
    uint8_t recv_buffer[RECV_BUFFER_SIZE];
    size_t recv_buffer_size;
} mqtt_client_connection;

typedef struct {
    mqtt_client_connection connection;

    // TODO clientが持っておかなきゃいけないものをはっきりさせる
    mqtt_string identifier;
} mqtt_client;

typedef enum {
    RECV_PACKET_SUCCESS = 0,
    RECV_PACKET_FAILURE,
    RECV_PACKET_WOULD_BLOCK,
    RECV_PACKET_NET_CLOSED
} mqtt_recv_packet_status;

mqtt_client* mqtt_client_init();
int mqtt_client_connect(mqtt_client* client);
void mqtt_client_loop();
int mqtt_client_destroy(mqtt_client* client);
