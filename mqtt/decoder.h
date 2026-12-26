#pragma once
#include "packet.h"

typedef enum {
    MQTT_DECODE_SUCCESS = 0,
    MQTT_DECODE_INCOMPLETE,
    MQTT_DECODE_MALFORMED,
    MQTT_DECODE_UNACCEPTABLE_PROTOCOL_LEVEL,
    MQTT_DECODE_OUT_OF_MEMORY
} mqtt_decode_status;

typedef struct {
    mqtt_decode_status status;
    mqtt_control_packet packet;
    size_t bytes_consumed;
} mqtt_decode_result;

typedef struct {
    const uint8_t* buffer;
    size_t size;
    size_t cursor;
    mqtt_decode_status status;
} mqtt_decoder;

mqtt_decode_result mqtt_decode_packet(const uint8_t* buffer, size_t size);
void mqtt_free_packet(mqtt_control_packet* packet);