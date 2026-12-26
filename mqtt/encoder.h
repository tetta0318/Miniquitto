#pragma once
#include "packet.h"

typedef enum {
    MQTT_ENCODE_SUCCESS = 0,
    MQTT_ENCODE_INVALID_PACKET,
    MQTT_ENCODE_PACKET_TOO_LARGE,
    MQTT_ENCODE_OUT_OF_MEMORY,
    MQTT_ENCODE_INTERNAL_ERROR
} mqtt_encode_status;

typedef struct {
    mqtt_encode_status status;
    uint8_t* buffer;
    size_t size;
} mqtt_encode_result;

typedef struct {
    uint8_t* buffer;
    size_t size;
    size_t cursor;
    mqtt_encode_status status;
} mqtt_encoder;

mqtt_encode_result mqtt_encode_packet(const mqtt_control_packet* packet);