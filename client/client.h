#pragma once

typedef struct {
    int sockfd;
} mqtt_client_t;

typedef enum {
    MALLOC_FAILUR
} mqtt_recv_packet_status;

mqtt_client_t* mqtt_client_init();
int mqtt_client_connect(mqtt_client_t* client);

void mqtt_client_loop();
int mqtt_client_destroy(mqtt_client_t* client);
