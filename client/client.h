#pragma once

#include <stdint.h>
#include <unistd.h>

#define RECV_BUFFER_SIZE 4096

typedef struct {
    int sockfd;

    size_t identifier_len;
    

    uint8_t recv_buffer[RECV_BUFFER_SIZE];
    size_t recv_buffer_size;
} mqtt_client_connection;

typedef struct {
    mqtt_client_connection connection;
} mqtt_client;

typedef enum {
    MALLOC_FAILUR,
} mqtt_recv_packet_status;

mqtt_client* mqtt_client_init();
int mqtt_client_connect(mqtt_client* client);

void mqtt_client_loop();
int mqtt_client_destroy(mqtt_client* client);
