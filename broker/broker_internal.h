#pragma once
#include <sys/poll.h>
#include "../mqtt/mqtt.h"

#define MQTT_RECEIVE_BUFFER_LOCAL_SIZE 64

typedef struct {
    uint8_t local[MQTT_RECEIVE_BUFFER_LOCAL_SIZE];
    uint8_t* data;
    size_t begin;
    size_t end;
    size_t capacity;
} mqtt_receive_buffer;

typedef struct {
    uint8_t* data;
    size_t size;
    size_t offset;
} mqtt_send_buffer;

typedef struct {
    bool connected;
    mqtt_string client_identifier;

    mqtt_receive_buffer receive_buffer;
    mqtt_send_buffer send_buffer;

    bool close_after_send;
} mqtt_connection;

typedef struct {
    struct pollfd* poll_fds;
    struct pollfd* client_fds;
    mqtt_connection* connections;

    size_t max_client_count;
    size_t client_count;
} mqtt_broker;

void mqtt_init_receive_buffer(mqtt_receive_buffer* buffer);
bool mqtt_reserve_receive_buffer(mqtt_receive_buffer* buffer, size_t additional);
void mqtt_consume_receive_buffer(mqtt_receive_buffer* buffer, size_t size);
void mqtt_free_receive_buffer(mqtt_receive_buffer* buffer);