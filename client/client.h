#pragma once

#include "../mqtt/mqtt.h"

#include <stdint.h>
#include <unistd.h>

#define RECV_BUFFER_SIZE 4096

typedef struct {
    const char *host;
    uint16_t port;
    uint16_t keep_alive;

    // int protocol_level;
    const char *identifier;
    const char *user_name;
    const char *password;
    
    bool clean_session;
} mqtt_client_connect_options;

typedef struct {
    int sockfd;
    uint8_t recv_buffer[RECV_BUFFER_SIZE];
    size_t recv_buffer_size;
} mqtt_client_connection;

typedef struct {
    mqtt_client_connection connection;

    // TODO clientが持っておかなきゃいけないものをはっきりさせる
    mqtt_string identifier;
} mqtt_client;

typedef enum {
    CONNECT_SUCCESS = 0,
    CONNECT_REFUSED_PROTOCOL_VERSION,
    CONNECT_REFUSED_IDENTIFIER,
    CONNECT_REFUSED_SERVER_UNAVAILABLE,
    CONNECT_REFUSED_AUTHENTICATE,
    CONNECT_REFUSED_NOT_AUTHORIZED,
    CONNECT_WOULD_BLOCK,
    CONNECT_FAILURE
} mqtt_client_connect_status;

typedef struct {
    mqtt_client_connect_status status;
    bool session_present;
} mqtt_client_connect_result;

// 後でclient.cに移すか別のheader作る
typedef enum {
    RECV_PACKET_SUCCESS = 0,
    RECV_PACKET_FAILURE,
    RECV_PACKET_WOULD_BLOCK,
    RECV_PACKET_NET_CLOSED
} mqtt_recv_packet_status;

mqtt_client* mqtt_client_init();
mqtt_client_connect_result mqtt_client_connect(mqtt_client* client, mqtt_client_connect_options);
void mqtt_client_loop();
int mqtt_client_destroy(mqtt_client* client);
