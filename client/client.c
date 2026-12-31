#include "client.h"
#include "../util/net.h"
#include "../util/logger.h"

#include <string.h>
#include <stdlib.h>

#define MQTT_PROTOCOL_LEVEL 4

#define MQTT_WILL_FLAG false

static int create_connect_packet(mqtt_client_connect_options options, mqtt_control_packet *rpacket) {
    mqtt_connect_packet packet;

    memset(&packet, 0, sizeof(packet));

    packet.protocol_name.length = 4;
    packet.protocol_name.data = "MQTT";
    packet.protocol_level = MQTT_PROTOCOL_LEVEL;
    packet.clean_session = options.clean_session;
    packet.will_flag = MQTT_WILL_FLAG;

    if (!options.user_name) {
        packet.user_name_flag = false;
    } else {
        packet.user_name_flag = true;
        packet.user_name.length = strlen(options.user_name);
        packet.user_name.data = (char *)options.user_name;
    }
    
    if (!options.password) {
        packet.password_flag = false;
    } else {
        packet.password_flag = true;
        packet.password.length = strlen(options.password);
        packet.password.data = (uint8_t *)options.password;
    }

    packet.keep_alive = options.keep_alive;

    if (!options.identifier) {
        errorf("please set identifier");
        return -1;
    }
    packet.client_identifier.length = strlen(options.identifier);
    packet.client_identifier.data = (char *)options.identifier;

    rpacket->u.connect = packet;
    return 0; 
}

static int mqtt_client_handle_packet(mqtt_control_packet* packet) {
    return 0;
}

// mqtt/に移す予定
static int send_packet(int sockfd, mqtt_control_packet packet) {
    mqtt_encode_result eresult = mqtt_encode_packet(&packet);
    int nresult;

    switch (eresult.status) {
        case MQTT_ENCODE_SUCCESS: {
            nresult = net_send_all(sockfd, eresult.buffer, eresult.size);
            free(eresult.buffer);
            if (nresult != 0) {
                errorf("net_send_all failed");
                return -1;
            }
            return 0;
        }
        case MQTT_ENCODE_INVALID_PACKET: {
            errorf("send_packet failed (invalid packet)");
            return -1;
        }
        case MQTT_ENCODE_PACKET_TOO_LARGE: {
            errorf("send_packet failed (packet too large)");
            return -1;
        }
        case MQTT_ENCODE_OUT_OF_MEMORY: {
            errorf("send_packet failed (out of memory)");
            return -1;
        }
        case MQTT_ENCODE_INTERNAL_ERROR: {
            errorf("send_packet failed (internal error)");
            return -1;
        }
    }
}

/* packetをbufferから復元する処理を切り分けるかも？ */
/*
static int take_buffered_packet(mqtt_client *client, mqtt_control_packet *packet) {
    return 0;     
}
*/

// mqtt/に移す予定
// 返り値はenumにする
static mqtt_recv_packet_status recv_packet(int sockfd, mqtt_client *client, mqtt_control_packet *packet) {
    net_result nresult;
    mqtt_decode_result dresult;

    // packetが完成するまでのwhile文
    while (1) {
        // bufferからdecode
        // 完成したらそこでreturn
        dresult = mqtt_decode_packet(client->connection.recv_buffer, 
                                     client->connection.recv_buffer_size);
        switch(dresult.status) {
            case MQTT_DECODE_SUCCESS: {
                *packet = dresult.packet;
                client->connection.recv_buffer_size -= dresult.bytes_consumed;
                memmove(client->connection.recv_buffer, &client->connection.recv_buffer[dresult.bytes_consumed], client->connection.recv_buffer_size);
                return RECV_PACKET_SUCCESS;
            } 
            case MQTT_DECODE_INCOMPLETE: {
                break;
            }
            case MQTT_DECODE_MALFORMED:
            case MQTT_DECODE_OUT_OF_MEMORY:
            case MQTT_DECODE_UNACCEPTABLE_PROTOCOL_LEVEL: {
                return RECV_PACKET_FAILURE;
            }
        }
        
        // 完成しなかったからとりあえず取りにいく
        size_t buf_size = client->connection.recv_buffer_size;
        if (buf_size == RECV_BUFFER_SIZE) 
            return RECV_PACKET_FAILURE;
        nresult = net_recv(sockfd, &client->connection.recv_buffer[buf_size], RECV_BUFFER_SIZE - buf_size);

        switch (nresult.status) {
            case NET_SUCCESS: {
                client->connection.recv_buffer_size += nresult.bytes;
                break;
            }
            case NET_INTERRUPTED: {
                continue;
            }
            case NET_WOULD_BLOCK: {
                return RECV_PACKET_WOULD_BLOCK;
            }
            case NET_CLOSED: {
                return RECV_PACKET_NET_CLOSED;
            }
            case NET_ERROR: {
                return RECV_PACKET_FAILURE;
            }
        }
    }
}

mqtt_client* mqtt_client_init() {
    mqtt_client* client = (mqtt_client *)malloc(sizeof(mqtt_client));
    if (!client) {
        errorf("malloc failure");
        return NULL;
    }
    client->connection.sockfd = -1;
    client->connection.recv_buffer_size = 0;
    infof("client_init success");
    return client;
}

mqtt_client_connect_result mqtt_client_connect(mqtt_client* client, mqtt_client_connect_options options) {
    mqtt_client_connect_result result;
    result.session_present = false;
    
    infof("connecting...");

   client->connection.sockfd = net_connect(options.host, options.port);
    if(client->connection.sockfd < 0) {
        errorf("net_connect failed");
        result.status = MQTT_CLIENT_FAILURE;
        return result;
    }

    mqtt_control_packet packet, rpacket;
    packet.type = MQTT_CONNECT;
    if (create_connect_packet(options, &packet)) {
        result.status = MQTT_CLIENT_FAILURE;
        return result;
    }

    if(send_packet(client->connection.sockfd, packet)) {
        errorf("send_packet failed");
        result.status = MQTT_CLIENT_FAILURE;
        return result;
    }
    mqtt_recv_packet_status rstatus = recv_packet(client->connection.sockfd, client, &rpacket);
    
    switch (rstatus) {
        case RECV_PACKET_SUCCESS: {
            if (rpacket.type != MQTT_CONNACK) {
                mqtt_free_packet(&rpacket);
                result.status = MQTT_CLIENT_FAILURE;
                return result;
            }
            switch(rpacket.u.connack.connect_return_code) {
                case 0: {
                    infof("success");
                    result.status = MQTT_CLIENT_SUCCESS;
                    result.session_present = rpacket.u.connack.session_present;
                    return result;
                }
                case 1:
                case 2:
                case 3:
                case 4:
                case 5: {
                    infof("connect refused (%d)", rpacket.u.connack.connect_return_code);
                    result.status = rpacket.u.connack.connect_return_code;
                    return result;
                }
                default: {
                    infof("unknown connect return code %d", rpacket.u.connack.connect_return_code);
                    result.status = MQTT_CLIENT_FAILURE;
                    return result;
                }
            }
        }
        case RECV_PACKET_WOULD_BLOCK: {
            // 今後connackを切り出してノンブロッキング対応にする
            infof("would block");
            result.status = MQTT_CLIENT_WOULD_BLOCK;
            return result;
        }
        case RECV_PACKET_NET_CLOSED: {
            infof("connection closed");
            result.status = MQTT_CLIENT_FAILURE;
            return result;
        }
        case RECV_PACKET_FAILURE: {
            infof("connect failure");
            result.status = MQTT_CLIENT_FAILURE;
            return result;
        }
    }
}

mqtt_client_status mqtt_client_disconnect(mqtt_client* client) {
    mqtt_client_status status = MQTT_CLIENT_SUCCESS;
    mqtt_control_packet packet = {
        .type = MQTT_DISCONNECT
    };
    
    if (send_packet(client->connection.sockfd, packet)) {
        errorf("send_packet failed");
        status = MQTT_CLIENT_FAILURE;
    }
    
    close(client->connection.sockfd);
    client->connection.sockfd = -1;
    client->connection.recv_buffer_size = 0;
    infof("connection closed");
    return status;
}

int mqtt_client_destroy(mqtt_client* client) {
    if (client->connection.sockfd >= 0)
        mqtt_client_disconnect(client) ;
    free(client);
    infof("client destroy");
    return 0;
}
