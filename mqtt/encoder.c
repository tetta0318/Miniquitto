#include "encoder.h"
#include <stdlib.h>
#include <string.h>
#include "packet.h"

static void mqtt_encode_byte(mqtt_encoder* encoder, uint8_t byte) {
    if (encoder->status != MQTT_ENCODE_SUCCESS) return;
    if (encoder->cursor >= encoder->size) {
        encoder->status = MQTT_ENCODE_INTERNAL_ERROR;
        return;
    }
    encoder->buffer[encoder->cursor++] = byte;
    return;
}

static void mqtt_encode_integer(mqtt_encoder* encoder, uint16_t integer) {
    mqtt_encode_byte(encoder, integer >> 8);
    mqtt_encode_byte(encoder, integer);
}

static void mqtt_encode_bytes(mqtt_encoder* encoder, const void* data, size_t length) {
    if (encoder->status != MQTT_ENCODE_SUCCESS) return;
    if (length == 0) return;
    if (length > encoder->size - encoder->cursor) {
        encoder->status = MQTT_ENCODE_INTERNAL_ERROR;
        return;
    }
    memcpy(encoder->buffer + encoder->cursor, data, length);
    encoder->cursor += length;
}

static void mqtt_encode_string(mqtt_encoder* encoder, mqtt_string string) {
    mqtt_encode_integer(encoder, string.length);
    mqtt_encode_bytes(encoder, string.data, string.length);
}

static void mqtt_encode_binary(mqtt_encoder* encoder, mqtt_binary binary) {
    mqtt_encode_integer(encoder, binary.length);
    mqtt_encode_bytes(encoder, binary.data, binary.length);
}

static void mqtt_encode_remaining_length(mqtt_encoder* encoder, size_t remaining_length) {
    if (remaining_length < 0x80) {
        mqtt_encode_byte(encoder, remaining_length);
    } else if (remaining_length < 0x4000) {
        mqtt_encode_byte(encoder, remaining_length | 0x80);
        mqtt_encode_byte(encoder, remaining_length >> 7);
    } else if (remaining_length < 0x200000) {
        mqtt_encode_byte(encoder, remaining_length | 0x80);
        mqtt_encode_byte(encoder, (remaining_length >> 7) | 0x80);
        mqtt_encode_byte(encoder, remaining_length >> 14);
    } else if (remaining_length < 0x10000000) {
        mqtt_encode_byte(encoder, remaining_length | 0x80);
        mqtt_encode_byte(encoder, (remaining_length >> 7) | 0x80);
        mqtt_encode_byte(encoder, (remaining_length >> 14) | 0x80);
        mqtt_encode_byte(encoder, remaining_length >> 21);
    } else {
        abort();
    }
}

static void mqtt_add_remaining_length(mqtt_encoder* encoder, size_t* remaining_length, size_t additional_length) {
    if (encoder->status != MQTT_ENCODE_SUCCESS) return;
    if (additional_length > MQTT_MAX_REMAINING_LENGTH - *remaining_length) {
        encoder->status = MQTT_ENCODE_PACKET_TOO_LARGE;
        return;
    }
    *remaining_length += additional_length;
}

static size_t mqtt_calculate_remaining_length(mqtt_encoder* encoder, const mqtt_control_packet* packet) {
    size_t remaining_length = 0;

    switch (packet->type) {
        case MQTT_CONNECT: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 10);

            // Payload
            mqtt_add_remaining_length(encoder, &remaining_length, packet->u.connect.client_identifier.length + 2);
            if (packet->u.connect.will_flag) {
                mqtt_add_remaining_length(encoder, &remaining_length, packet->u.connect.will_topic.length + 2);
                mqtt_add_remaining_length(encoder, &remaining_length, packet->u.connect.will_message.length + 2);
            }
            if (packet->u.connect.user_name_flag) mqtt_add_remaining_length(encoder, &remaining_length, packet->u.connect.user_name.length + 2);
            if (packet->u.connect.password_flag) mqtt_add_remaining_length(encoder, &remaining_length, packet->u.connect.password.length + 2);
            break;
        }
        case MQTT_CONNACK: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);
            break;
        }
        case MQTT_PUBLISH: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, packet->u.publish.topic_name.length + 2);
            if (packet->u.publish.qos != 0) mqtt_add_remaining_length(encoder, &remaining_length, 2);

            // Payload
            mqtt_add_remaining_length(encoder, &remaining_length, packet->u.publish.payload_length);
            break;
        }
        case MQTT_PUBACK: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);
            break;
        }
        case MQTT_PUBREC: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);
            break;
        }
        case MQTT_PUBREL: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);
            break;
        }
        case MQTT_PUBCOMP: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);
            break;
        }
        case MQTT_SUBSCRIBE: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);

            // Payload
            for (size_t i = 0; i < packet->u.subscribe.subscription_count; i++) {
                mqtt_add_remaining_length(encoder, &remaining_length, packet->u.subscribe.subscriptions[i].topic_filter.length + 3);
            }
            break;
        }
        case MQTT_SUBACK: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);

            // Payload
            mqtt_add_remaining_length(encoder, &remaining_length, packet->u.suback.return_code_count);
            break;
        }
        case MQTT_UNSUBSCRIBE: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);

            // Payload
            for (size_t i = 0; i < packet->u.unsubscribe.topic_filter_count; i++) {
                mqtt_add_remaining_length(encoder, &remaining_length, packet->u.unsubscribe.topic_filters[i].length + 2);
            }
            break;
        }
        case MQTT_UNSUBACK: {
            // Variable header
            mqtt_add_remaining_length(encoder, &remaining_length, 2);
            break;
        }
        case MQTT_PINGREQ: {
            break;
        }
        case MQTT_PINGRESP: {
            break;
        }
        case MQTT_DISCONNECT: {
            break;
        }
        default: {
            abort();
        }
    }

    return remaining_length;
}

static size_t mqtt_calculate_fixed_header_size(size_t remaining_length) {
    if (remaining_length < 0x80) return 2;
    if (remaining_length < 0x4000) return 3;
    if (remaining_length < 0x200000) return 4;
    if (remaining_length < 0x10000000) return 5;
    abort();
}

static void mqtt_encode_fixed_header(mqtt_encoder* encoder, const mqtt_control_packet* packet, size_t remaining_length) {
    switch (packet->type) {
        case MQTT_CONNECT: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_CONNACK: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_PUBLISH: {
            mqtt_encode_byte(encoder, (packet->type << 4) | (packet->u.publish.dup << 3) | (packet->u.publish.qos << 1) | (packet->u.publish.retain));
            break;
        }
        case MQTT_PUBACK: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_PUBREC: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_PUBREL: {
            mqtt_encode_byte(encoder, (packet->type << 4) | 0x02);
            break;
        }
        case MQTT_PUBCOMP: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_SUBSCRIBE: {
            mqtt_encode_byte(encoder, (packet->type << 4) | 0x02);
            break;
        }
        case MQTT_SUBACK: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_UNSUBSCRIBE: {
            mqtt_encode_byte(encoder, (packet->type << 4) | 0x02);
            break;
        }
        case MQTT_UNSUBACK: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_PINGREQ: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_PINGRESP: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        case MQTT_DISCONNECT: {
            mqtt_encode_byte(encoder, packet->type << 4);
            break;
        }
        default: {
            abort();
        }
    }
    mqtt_encode_remaining_length(encoder, remaining_length);
}

static void mqtt_encode_body(mqtt_encoder* encoder, const mqtt_control_packet* packet) {
    switch (packet->type) {
        case MQTT_CONNECT: {
            // Variable header
            mqtt_encode_string(encoder, packet->u.connect.protocol_name);
            mqtt_encode_byte(encoder, packet->u.connect.protocol_level);
            mqtt_encode_byte(encoder, (packet->u.connect.user_name_flag << 7) | (packet->u.connect.password_flag << 6) | (packet->u.connect.will_retain << 5) | (packet->u.connect.will_qos << 3) | (packet->u.connect.will_flag << 2) | (packet->u.connect.clean_session << 1));
            mqtt_encode_integer(encoder, packet->u.connect.keep_alive);

            // Payload
            mqtt_encode_string(encoder, packet->u.connect.client_identifier);
            if (packet->u.connect.will_flag) {
                mqtt_encode_string(encoder, packet->u.connect.will_topic);
                mqtt_encode_binary(encoder, packet->u.connect.will_message);
            }
            if (packet->u.connect.user_name_flag) mqtt_encode_string(encoder, packet->u.connect.user_name);
            if (packet->u.connect.password_flag) mqtt_encode_binary(encoder, packet->u.connect.password);
            break;
        }
        case MQTT_CONNACK: {
            // Variable header
            mqtt_encode_byte(encoder, packet->u.connack.session_present);
            mqtt_encode_byte(encoder, packet->u.connack.connect_return_code);
            break;
        }
        case MQTT_PUBLISH: {
            // Variable header
            mqtt_encode_string(encoder, packet->u.publish.topic_name);
            if (packet->u.publish.qos != 0) mqtt_encode_integer(encoder, packet->u.publish.packet_identifier);

            // Payload
            mqtt_encode_bytes(encoder, packet->u.publish.payload, packet->u.publish.payload_length);
            break;
        }
        case MQTT_PUBACK: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.puback.packet_identifier);
            break;
        }
        case MQTT_PUBREC: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.pubrec.packet_identifier);
            break;
        }
        case MQTT_PUBREL: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.pubrel.packet_identifier);
            break;
        }
        case MQTT_PUBCOMP: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.pubcomp.packet_identifier);
            break;
        }
        case MQTT_SUBSCRIBE: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.subscribe.packet_identifier);

            // Payload
            for (size_t i = 0; i < packet->u.subscribe.subscription_count; i++) {
                mqtt_encode_string(encoder, packet->u.subscribe.subscriptions[i].topic_filter);
                mqtt_encode_byte(encoder, packet->u.subscribe.subscriptions[i].requested_qos);
            }
            break;
        }
        case MQTT_SUBACK: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.suback.packet_identifier);

            // Payload
            mqtt_encode_bytes(encoder, packet->u.suback.return_codes, packet->u.suback.return_code_count);
            break;
        }
        case MQTT_UNSUBSCRIBE: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.unsubscribe.packet_identifier);

            // Payload
            for (size_t i = 0; i < packet->u.unsubscribe.topic_filter_count; i++) {
                mqtt_encode_string(encoder, packet->u.unsubscribe.topic_filters[i]);
            }
            break;
        }
        case MQTT_UNSUBACK: {
            // Variable header
            mqtt_encode_integer(encoder, packet->u.unsuback.packet_identifier);
            break;
        }
        case MQTT_PINGREQ: {
            break;
        }
        case MQTT_PINGRESP: {
            break;
        }
        case MQTT_DISCONNECT: {
            break;
        }
        default: {
            abort();
        }
    }
}

mqtt_encode_result mqtt_encode_packet(const mqtt_control_packet* packet) {
    if (packet == NULL) return (mqtt_encode_result){.status = MQTT_ENCODE_INVALID_PACKET};
    if (packet->type == 0 || 15 <= packet->type) return (mqtt_encode_result){.status = MQTT_ENCODE_INVALID_PACKET};

    mqtt_encoder encoder = (mqtt_encoder){.status = MQTT_ENCODE_SUCCESS};

    size_t remaining_length = mqtt_calculate_remaining_length(&encoder, packet);
    if (encoder.status != MQTT_ENCODE_SUCCESS) return (mqtt_encode_result){.status = encoder.status};

    encoder.size = mqtt_calculate_fixed_header_size(remaining_length) + remaining_length;
    encoder.buffer = malloc(encoder.size);
    if (encoder.buffer == NULL) return (mqtt_encode_result){.status = MQTT_ENCODE_OUT_OF_MEMORY};

    mqtt_encode_fixed_header(&encoder, packet, remaining_length);
    mqtt_encode_body(&encoder, packet);

    if (encoder.status == MQTT_ENCODE_SUCCESS && encoder.cursor != encoder.size) encoder.status = MQTT_ENCODE_INTERNAL_ERROR;
    if (encoder.status != MQTT_ENCODE_SUCCESS) {
        free(encoder.buffer);
        return (mqtt_encode_result){.status = encoder.status};
    }

    return (mqtt_encode_result){
        .buffer = encoder.buffer,
        .size = encoder.size,
        .status = encoder.status
    };
}