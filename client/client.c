#include "client.h"

#include <stdlib.h>
#include <unistd.h>

mqtt_client_t* mqtt_client_init() {
    mqtt_client_t* client = (mqtt_client_t *)malloc(sizeof(mqtt_client_t));
    client->sockfd = 0;
    return client;
}

int mqtt_client_destroy(mqtt_client_t* client) {
    close(client->sockfd);
    free(client);
    return 0;
}
