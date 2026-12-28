#include "client.h"
#include "../mqtt/mqtt.h"
#include "../util/net.h"
#include "../util/logger.h"

#include <string.h>
#include <stdlib.h>

#define HOST_IP "127.0.0.1"
#define HOST_PORT 1883

#define MQTT_PROTOCOL_LEVEL 4
#define MQTT_CLEANSESSION_FLAG true
#define MQTT_WILL_FLAG false
#define MQTT_PASSWORD_FLAG false
#define MQTT_USER_NAME_FLAG false
#define MQTT_KEEP_ALIVE 60

static mqtt_connect_packet create_connect_packet() {
    mqtt_connect_packet packet;

    memset(&packet, 0, sizeof(packet));

    packet.protocol_name.length = 4;
    packet.protocol_name.data = "MQTT";
    packet.protocol_level = MQTT_PROTOCOL_LEVEL;
    packet.clean_session = MQTT_CLEANSESSION_FLAG;
    packet.will_flag = MQTT_WILL_FLAG;
    packet.password_flag = MQTT_PASSWORD_FLAG;
    packet.user_name_flag = MQTT_USER_NAME_FLAG;
    packet.keep_alive = MQTT_KEEP_ALIVE;

    packet.client_identifier.length = 5;
    packet.client_identifier.data = "12345";
    packet.will_topic.length = 0;
    packet.will_message.length = 0;
    packet.will_message.data = NULL;
    packet.user_name.length = 0;
    packet.user_name.data = NULL;
    packet.password.length = 0;
    packet.password.data = NULL;

    return packet; 
}

static int mqtt_client_handle_packet(mqtt_control_packet* packet) {
    return 0;
}

// mqtt/に移す予定
static int send_packet(int sockfd, mqtt_control_packet* packet) {
    mqtt_encode_result result = mqtt_encode_packet(packet);


    switch (result.status) {
        case MQTT_ENCODE_SUCCESS: {
            net_send_all(sockfd, result.buffer, result.size);
            break;
        }
        default: {
            break;
        }
    }
    return 0;
}

// mqtt/に移す予定
// 返り値はenumにする
static mqtt_recv_packet_status recv_packet(int sockfd, mqtt_control_packet* packet) {
    uint8_t buf[5];
    mqtt_decode_result* dresult = (mqtt_decode_result *)malloc(sizeof(mqtt_decode_result));
    if (!dresult) {
        errorf("malloc failed\n");
        return MALLOC_FAILUR;
    }
    
    net_result nresult = net_recv(sockfd, buf, RECV_BUFFER_SIZE);

    while (1) {
        nresult = net_recv(sockfd, buf, RECV_BUFFER_SIZE);

        switch (nresult.status) {
            case NET_SUCCESS: {
                dresult = mqtt_decode_packet()
                break;
            }
            case NET_INTERRUPTED: {
                continue;
                break;
            }
            default: {
                break;
            }
        }
    }

}

mqtt_client* mqtt_client_init() {
    mqtt_client* client = (mqtt_client *)malloc(sizeof(mqtt_client));
    client->connection.sockfd = 0;
    return client;
}

int mqtt_client_connect(mqtt_client* client) {
   client->connection.sockfd = net_connect(HOST_IP, HOST_PORT);
    if(client->connection.sockfd < 0) {
        errorf("net_connect failed");
        return -1;
    }

    mqtt_control_packet *packet = (mqtt_control_packet *)malloc(sizeof(mqtt_control_packet));
    if(!packet) {
        errorf("malloc failed");
        return -1;
    }
    packet->type = MQTT_CONNECT;
    packet->u.connect = create_connect_packet();

    if(!send_packet(client->connection.sockfd, packet)) {
        errorf("send_packet failed");
        return -1;
    }

// TODO packetを受け取って成功かどうか判断する

    return 0;
}

int mqtt_client_destroy(mqtt_client* client) {
    close(client->connection.sockfd);
    free(client);
    return 0;
}
