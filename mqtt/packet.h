#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MQTT_MAX_REMAINING_LENGTH 0xFFFFFFF

typedef struct {
    uint16_t length;
    char* data;
} mqtt_string;

typedef struct {
    uint16_t length;
    uint8_t* data;
} mqtt_binary;

typedef struct {
    mqtt_string topic_filter;
    uint8_t requested_qos;
} mqtt_subscription_request;

typedef enum : uint8_t {
    MQTT_CONNECT = 1,
    MQTT_CONNACK = 2,
    MQTT_PUBLISH = 3,
    MQTT_PUBACK = 4,
    MQTT_PUBREC = 5,
    MQTT_PUBREL = 6,
    MQTT_PUBCOMP = 7,
    MQTT_SUBSCRIBE = 8,
    MQTT_SUBACK = 9,
    MQTT_UNSUBSCRIBE = 10,
    MQTT_UNSUBACK = 11,
    MQTT_PINGREQ = 12,
    MQTT_PINGRESP = 13,
    MQTT_DISCONNECT = 14
} mqtt_control_packet_type;  // MQTT Control Packet Type : refer to Table 2.1

typedef struct {
    mqtt_control_packet_type type;
    uint8_t flags;              // Flags specific to each MQTT Control Packet Type : refer to Table 2.2
    uint32_t remaining_length;  // The number of bytes remaining within the current packet : refer to 2.2.3
} mqtt_fixed_header;

typedef struct {
    // Variable header
    mqtt_string protocol_name;
    uint8_t protocol_level;
    bool clean_session;
    bool will_flag;
    uint8_t will_qos;
    bool will_retain;
    bool password_flag;
    bool user_name_flag;
    uint16_t keep_alive;

    // Payload
    mqtt_string client_identifier;
    mqtt_string will_topic;
    mqtt_binary will_message;
    mqtt_string user_name;
    mqtt_binary password;
} mqtt_connect_packet;  // MQTT CONNECT Packet : refer to 3.1

typedef struct {
    // Variable header
    bool session_present;
    uint8_t connect_return_code;
} mqtt_connack_packet;  // MQTT CONNACK Packet : refer to 3.2

typedef struct {
    // Fixed header
    bool dup;
    uint8_t qos;
    bool retain;

    // Variable header
    mqtt_string topic_name;
    uint16_t packet_identifier;

    // Payload
    size_t payload_length;
    uint8_t* payload;
} mqtt_publish_packet;  // MQTT PUBLISH Packet : refer to 3.3

typedef struct {
    // Variable header
    uint16_t packet_identifier;
} mqtt_puback_packet;  // MQTT PUBACK Packet : refer to 3.4

typedef struct {
    // Variable header
    uint16_t packet_identifier;
} mqtt_pubrec_packet;  // MQTT PUBREC Packet : refer to 3.5

typedef struct {
    // Variable header
    uint16_t packet_identifier;
} mqtt_pubrel_packet;  // MQTT PUBREL Packet : refer to 3.6

typedef struct {
    // Variable header
    uint16_t packet_identifier;
} mqtt_pubcomp_packet;  // MQTT PUBCOMP Packet : refer to 3.7

typedef struct {
    // Variable header
    uint16_t packet_identifier;

    // Payload
    size_t subscription_count;
    mqtt_subscription_request* subscriptions;
} mqtt_subscribe_packet;  // MQTT SUBSCRIBE Packet : refer to 3.8

typedef struct {
    // Variable header
    uint16_t packet_identifier;

    // Payload
    size_t return_code_count;
    uint8_t* return_codes;
} mqtt_suback_packet;  // MQTT SUBACK Packet : refer to 3.9

typedef struct {
    // Variable header
    uint16_t packet_identifier;

    // Payload
    size_t topic_filter_count;
    mqtt_string* topic_filters;
} mqtt_unsubscribe_packet;  // MQTT UNSUBSCRIBE Packet : refer to 3.10

typedef struct {
    // Variable header
    uint16_t packet_identifier;
} mqtt_unsuback_packet;  // MQTT UNSUBACK Packet : refer to 3.11

typedef struct {
    mqtt_control_packet_type type;
    union {
        mqtt_connect_packet connect;
        mqtt_connack_packet connack;
        mqtt_publish_packet publish;
        mqtt_puback_packet puback;
        mqtt_pubrec_packet pubrec;
        mqtt_pubrel_packet pubrel;
        mqtt_pubcomp_packet pubcomp;
        mqtt_subscribe_packet subscribe;
        mqtt_suback_packet suback;
        mqtt_unsubscribe_packet unsubscribe;
        mqtt_unsuback_packet unsuback;
    } u;
} mqtt_control_packet;