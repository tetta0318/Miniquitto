#include "decoder.h"
#include <stdlib.h>
#include <string.h>
#include "packet.h"
#include "validator.h"

static uint8_t mqtt_decode_byte(mqtt_decoder* decoder) {
    if (decoder->status != MQTT_DECODE_SUCCESS) return 0;
    if (decoder->cursor >= decoder->size) {
        decoder->status = MQTT_DECODE_INCOMPLETE;
        return 0;
    }
    return decoder->buffer[decoder->cursor++];
}

static uint16_t mqtt_decode_integer(mqtt_decoder* decoder) {
    uint8_t msb = mqtt_decode_byte(decoder);
    uint8_t lsb = mqtt_decode_byte(decoder);
    return ((uint16_t)msb << 8) | lsb;
}

static mqtt_string mqtt_decode_string(mqtt_decoder* decoder) {
    mqtt_string string = (mqtt_string){0};

    string.length = mqtt_decode_integer(decoder);
    if (decoder->status != MQTT_DECODE_SUCCESS) return string;
    if (decoder->cursor + string.length > decoder->size) {
        decoder->status = MQTT_DECODE_MALFORMED;
        return string;
    }

    if (string.length == 0) return string;

    string.data = malloc(sizeof(char) * string.length);
    if (string.data == NULL) {
        decoder->status = MQTT_DECODE_OUT_OF_MEMORY;
        return string;
    }
    memcpy(string.data, decoder->buffer + decoder->cursor, string.length);

    if (mqtt_validate_string(string)) decoder->status = MQTT_DECODE_MALFORMED;

    decoder->cursor += string.length;
    return string;
}

static mqtt_binary mqtt_decode_binary(mqtt_decoder* decoder) {
    mqtt_binary binary = (mqtt_binary){0};

    binary.length = mqtt_decode_integer(decoder);
    if (decoder->status != MQTT_DECODE_SUCCESS) return binary;
    if (decoder->cursor + binary.length > decoder->size) {
        decoder->status = MQTT_DECODE_MALFORMED;
        return binary;
    }

    if (binary.length == 0) return binary;
    binary.data = malloc(sizeof(char) * binary.length);
    if (binary.data == NULL) {
        decoder->status = MQTT_DECODE_OUT_OF_MEMORY;
        return binary;
    }
    memcpy(binary.data, decoder->buffer + decoder->cursor, binary.length);
    decoder->cursor += binary.length;
    return binary;
}

static uint32_t mqtt_decode_remaining_length(mqtt_decoder* decoder) {
    uint32_t length = 0;
    for (int i = 0; i < 4; i++) {
        uint8_t byte = mqtt_decode_byte(decoder);
        length |= (uint32_t)(byte & 0x7F) << (7 * i);
        if (!(byte & 0x80)) return length;
    }
    decoder->status = MQTT_DECODE_MALFORMED;
    return 0;
}

static uint16_t mqtt_decode_packet_identifier(mqtt_decoder* decoder) {
    uint16_t packet_identifier = mqtt_decode_integer(decoder);

    if (decoder->status == MQTT_DECODE_SUCCESS && packet_identifier == 0) decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-2.3.1-1]

    return packet_identifier;
}

static mqtt_string mqtt_decode_topic_name(mqtt_decoder* decoder) {
    mqtt_string topic_name = mqtt_decode_string(decoder);
    if (decoder->status == MQTT_DECODE_SUCCESS && mqtt_validate_topic_name(topic_name)) decoder->status = MQTT_DECODE_MALFORMED;
    return topic_name;
}

static mqtt_string mqtt_decode_topic_filter(mqtt_decoder* decoder) {
    mqtt_string topic_filter = mqtt_decode_string(decoder);
    if (decoder->status == MQTT_DECODE_SUCCESS && mqtt_validate_topic_filter(topic_filter)) decoder->status = MQTT_DECODE_MALFORMED;
    return topic_filter;
}

static mqtt_fixed_header mqtt_decode_fixed_header(mqtt_decoder* decoder) {
    uint8_t byte = mqtt_decode_byte(decoder);
    mqtt_control_packet_type type = byte >> 4;
    uint8_t flags = byte & 0xF;
    uint32_t remaining_length = mqtt_decode_remaining_length(decoder);

    if (decoder->status != MQTT_DECODE_SUCCESS) return (mqtt_fixed_header){0};
    if (decoder->cursor + remaining_length > decoder->size) {
        decoder->status = MQTT_DECODE_INCOMPLETE;
        return (mqtt_fixed_header){.remaining_length = remaining_length};
    }

    decoder->size = decoder->cursor + remaining_length;  // to prevent reading over remaining length

    switch (type) {
        case MQTT_CONNECT: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_CONNACK: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_PUBLISH: {
            // flags will be validated in mqtt_decode_publish_packet()
            break;
        }
        case MQTT_PUBACK: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_PUBREC: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_PUBREL: {
            if (flags != 0x02) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_PUBCOMP: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_SUBSCRIBE: {
            if (flags != 0x02) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_SUBACK: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_UNSUBSCRIBE: {
            if (flags != 0x02) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_UNSUBACK: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_PINGREQ: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_PINGRESP: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        case MQTT_DISCONNECT: {
            if (flags != 0x00) decoder->status = MQTT_DECODE_MALFORMED;
            break;
        }
        default: {
            decoder->status = MQTT_DECODE_MALFORMED;
        }
    }

    return (mqtt_fixed_header){
        .type = type,
        .flags = flags,
        .remaining_length = remaining_length
    };
}

static mqtt_connect_packet mqtt_decode_connect_packet(mqtt_decoder* decoder) {
    mqtt_connect_packet packet = (mqtt_connect_packet){0};

    // Variable header
    packet.protocol_name = mqtt_decode_string(decoder);
    packet.protocol_level = mqtt_decode_byte(decoder);
    uint8_t connect_flags = mqtt_decode_byte(decoder);
    packet.keep_alive = mqtt_decode_integer(decoder);

    if (decoder->status != MQTT_DECODE_SUCCESS) return packet;
    if (packet.protocol_name.length != 4 || memcmp(packet.protocol_name.data, "MQTT", 4)) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.1.2-1]
        return packet;
    }
    if (packet.protocol_level != 0x04) {
        decoder->status = MQTT_DECODE_UNACCEPTABLE_PROTOCOL_LEVEL;  // [MQTT-3.1.2-2]
        return packet;
    }
    if (connect_flags & 0x01) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.1.2-3]
        return packet;
    }

    packet.clean_session = connect_flags & 0x02;
    packet.will_flag = connect_flags & 0x04;
    packet.will_qos = (connect_flags & 0x18) >> 3;
    packet.will_retain = connect_flags & 0x20;
    packet.password_flag = connect_flags & 0x40;
    packet.user_name_flag = connect_flags & 0x80;

    if (!packet.will_flag && packet.will_qos != 0x00) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.1.2-13]
        return packet;
    }
    if (packet.will_flag && packet.will_qos == 0x03) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.1.2-14]
        return packet;
    }
    if (!packet.will_flag && packet.will_retain) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.1.2-15]
        return packet;
    }
    if (!packet.user_name_flag && packet.password_flag) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.1.2-22]
        return packet;
    }

    // Payload
    packet.client_identifier = mqtt_decode_string(decoder);
    if (packet.will_flag) {
        packet.will_topic = mqtt_decode_topic_name(decoder);
        packet.will_message = mqtt_decode_binary(decoder);
    }
    if (packet.user_name_flag) packet.user_name = mqtt_decode_string(decoder);
    if (packet.password_flag) packet.password = mqtt_decode_binary(decoder);

    return packet;
}

static mqtt_connack_packet mqtt_decode_connack_packet(mqtt_decoder* decoder) {
    mqtt_connack_packet packet = (mqtt_connack_packet){0};

    // Variable header
    uint8_t connect_acknowledge_flags = mqtt_decode_byte(decoder);
    packet.connect_return_code = mqtt_decode_byte(decoder);

    if (decoder->status != MQTT_DECODE_SUCCESS) return packet;

    if (connect_acknowledge_flags & 0xFE) {
        decoder->status = MQTT_DECODE_MALFORMED;
        return packet;
    }
    packet.session_present = connect_acknowledge_flags;

    if (packet.connect_return_code != 0 && packet.session_present) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.2.2-4]
        return packet;
    }
    if (packet.connect_return_code > 5) {
        decoder->status = MQTT_DECODE_MALFORMED;
        return packet;
    }

    return packet;
}

static mqtt_publish_packet mqtt_decode_publish_packet(mqtt_decoder* decoder, const mqtt_fixed_header fixed_header) {
    mqtt_publish_packet packet = (mqtt_publish_packet){0};

    // Fixed header
    packet.dup = fixed_header.flags & 0x08;
    packet.qos = (fixed_header.flags & 0x06) >> 1;
    packet.retain = fixed_header.flags & 0x01;

    if (packet.qos == 0 && packet.dup) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.3.1-2]
        return packet;
    }
    if (packet.qos == 3) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.3.1-4]
        return packet;
    }

    // Variable header
    packet.topic_name = mqtt_decode_topic_name(decoder);
    if (packet.qos != 0) packet.packet_identifier = mqtt_decode_packet_identifier(decoder);

    if (decoder->status != MQTT_DECODE_SUCCESS) return packet;

    // Payload
    packet.payload_length = decoder->size - decoder->cursor;
    if (packet.payload_length != 0) {
        packet.payload = malloc(sizeof(uint8_t) * packet.payload_length);
        if (packet.payload == NULL) {
            decoder->status = MQTT_DECODE_OUT_OF_MEMORY;
            return packet;
        }
        memcpy(packet.payload, decoder->buffer + decoder->cursor, packet.payload_length);
        decoder->cursor = decoder->size;
    }

    return packet;
}

static mqtt_puback_packet mqtt_decode_puback_packet(mqtt_decoder* decoder) {
    mqtt_puback_packet packet = (mqtt_puback_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);

    return packet;
}

static mqtt_pubrec_packet mqtt_decode_pubrec_packet(mqtt_decoder* decoder) {
    mqtt_pubrec_packet packet = (mqtt_pubrec_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);

    return packet;
}

static mqtt_pubrel_packet mqtt_decode_pubrel_packet(mqtt_decoder* decoder) {
    mqtt_pubrel_packet packet = (mqtt_pubrel_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);

    return packet;
}

static mqtt_pubcomp_packet mqtt_decode_pubcomp_packet(mqtt_decoder* decoder) {
    mqtt_pubcomp_packet packet = (mqtt_pubcomp_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);

    return packet;
}

static mqtt_subscribe_packet mqtt_decode_subscribe_packet(mqtt_decoder* decoder) {
    mqtt_subscribe_packet packet = (mqtt_subscribe_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);
    if (decoder->status != MQTT_DECODE_SUCCESS) return packet;

    // Payload
    size_t cursor = decoder->cursor;
    while (decoder->cursor < decoder->size) {
        uint16_t length = mqtt_decode_integer(decoder);
        if (decoder->status != MQTT_DECODE_SUCCESS) return packet;
        decoder->cursor += length + 1;
        packet.subscription_count++;
    }

    if (packet.subscription_count == 0) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.8.3-3]
        return packet;
    }
    if (decoder->cursor != decoder->size) {
        decoder->status = MQTT_DECODE_MALFORMED;
        return packet;
    }

    decoder->cursor = cursor;

    packet.subscriptions = calloc(packet.subscription_count, sizeof(mqtt_subscription_request));
    if (packet.subscriptions == NULL) {
        decoder->status = MQTT_DECODE_OUT_OF_MEMORY;
        return packet;
    }

    for (size_t i = 0; i < packet.subscription_count; i++) {
        packet.subscriptions[i].topic_filter = mqtt_decode_topic_filter(decoder);
        packet.subscriptions[i].requested_qos = mqtt_decode_byte(decoder);

        if (decoder->status != MQTT_DECODE_SUCCESS) return packet;
        if (packet.subscriptions[i].requested_qos > 0x02) {
            decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.8.3-4]
            return packet;
        }
    }
    return packet;
}

static mqtt_suback_packet mqtt_decode_suback_packet(mqtt_decoder* decoder) {
    mqtt_suback_packet packet = (mqtt_suback_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);
    if (decoder->status != MQTT_DECODE_SUCCESS) return packet;

    // Payload
    packet.return_code_count = decoder->size - decoder->cursor;
    if (packet.return_code_count == 0) {
        decoder->status = MQTT_DECODE_MALFORMED;
        return packet;
    }

    packet.return_codes = malloc(sizeof(uint8_t) * packet.return_code_count);
    if (packet.return_codes == NULL) {
        decoder->status = MQTT_DECODE_OUT_OF_MEMORY;
        return packet;
    }

    for (size_t i = 0; i < packet.return_code_count; i++) {
        packet.return_codes[i] = mqtt_decode_byte(decoder);

        if (decoder->status != MQTT_DECODE_SUCCESS) return packet;
        if (packet.return_codes[i] > 0x02 && packet.return_codes[i] != 0x80) {
            decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.9.3-2]
            return packet;
        }
    }
    return packet;
}

static mqtt_unsubscribe_packet mqtt_decode_unsubscribe_packet(mqtt_decoder* decoder) {
    mqtt_unsubscribe_packet packet = (mqtt_unsubscribe_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);
    if (decoder->status != MQTT_DECODE_SUCCESS) return packet;

    // Payload
    size_t cursor = decoder->cursor;
    while (decoder->cursor < decoder->size) {
        uint16_t length = mqtt_decode_integer(decoder);
        if (decoder->status != MQTT_DECODE_SUCCESS) return packet;
        decoder->cursor += length;
        packet.topic_filter_count++;
    }

    if (packet.topic_filter_count == 0) {
        decoder->status = MQTT_DECODE_MALFORMED;  // [MQTT-3.10.3-2]
        return packet;
    }
    if (decoder->cursor != decoder->size) {
        decoder->status = MQTT_DECODE_MALFORMED;
        return packet;
    }

    decoder->cursor = cursor;

    packet.topic_filters = calloc(packet.topic_filter_count, sizeof(mqtt_string));
    if (packet.topic_filters == NULL) {
        decoder->status = MQTT_DECODE_OUT_OF_MEMORY;
        return packet;
    }

    for (size_t i = 0; i < packet.topic_filter_count; i++) {
        packet.topic_filters[i] = mqtt_decode_topic_filter(decoder);
        if (decoder->status != MQTT_DECODE_SUCCESS) return packet;
    }
    return packet;
}

static mqtt_unsuback_packet mqtt_decode_unsuback_packet(mqtt_decoder* decoder) {
    mqtt_unsuback_packet packet = (mqtt_unsuback_packet){0};

    // Variable header
    packet.packet_identifier = mqtt_decode_packet_identifier(decoder);

    return packet;
}

mqtt_decode_result mqtt_decode_packet(const uint8_t* buffer, size_t size) {
    if (size < 2) return (mqtt_decode_result){.status = MQTT_DECODE_INCOMPLETE};

    mqtt_decoder decoder = (mqtt_decoder){
        .buffer = buffer,
        .size = size,
        .cursor = 0,
        .status = MQTT_DECODE_SUCCESS
    };

    mqtt_fixed_header fixed_header = mqtt_decode_fixed_header(&decoder);
    if (decoder.status == MQTT_DECODE_INCOMPLETE && fixed_header.remaining_length != 0) return (mqtt_decode_result){.status = MQTT_DECODE_INCOMPLETE, .packet_size = decoder.cursor + fixed_header.remaining_length};
    if (decoder.status != MQTT_DECODE_SUCCESS) return (mqtt_decode_result){.status = decoder.status};

    mqtt_control_packet packet = (mqtt_control_packet){.type = fixed_header.type};
    switch (packet.type) {
        case MQTT_CONNECT: {
            packet.u.connect = mqtt_decode_connect_packet(&decoder);
            break;
        }
        case MQTT_CONNACK: {
            packet.u.connack = mqtt_decode_connack_packet(&decoder);
            break;
        }
        case MQTT_PUBLISH: {
            packet.u.publish = mqtt_decode_publish_packet(&decoder, fixed_header);
            break;
        }
        case MQTT_PUBACK: {
            packet.u.puback = mqtt_decode_puback_packet(&decoder);
            break;
        }
        case MQTT_PUBREC: {
            packet.u.pubrec = mqtt_decode_pubrec_packet(&decoder);
            break;
        }
        case MQTT_PUBREL: {
            packet.u.pubrel = mqtt_decode_pubrel_packet(&decoder);
            break;
        }
        case MQTT_PUBCOMP: {
            packet.u.pubcomp = mqtt_decode_pubcomp_packet(&decoder);
            break;
        }
        case MQTT_SUBSCRIBE: {
            packet.u.subscribe = mqtt_decode_subscribe_packet(&decoder);
            break;
        }
        case MQTT_SUBACK: {
            packet.u.suback = mqtt_decode_suback_packet(&decoder);
            break;
        }
        case MQTT_UNSUBSCRIBE: {
            packet.u.unsubscribe = mqtt_decode_unsubscribe_packet(&decoder);
            break;
        }
        case MQTT_UNSUBACK: {
            packet.u.unsuback = mqtt_decode_unsuback_packet(&decoder);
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
            return (mqtt_decode_result){.status = MQTT_DECODE_MALFORMED};
        }
    }

    if (decoder.status == MQTT_DECODE_INCOMPLETE) decoder.status = MQTT_DECODE_MALFORMED;
    if (decoder.status == MQTT_DECODE_SUCCESS && decoder.cursor != decoder.size) decoder.status = MQTT_DECODE_MALFORMED;
    if (decoder.status != MQTT_DECODE_SUCCESS) {
        mqtt_free_packet(&packet);
        return (mqtt_decode_result){.status = decoder.status};
    }

    return (mqtt_decode_result){
        .status = decoder.status,
        .packet = packet,
        .packet_size = decoder.cursor
    };
}

void mqtt_free_packet(mqtt_control_packet* packet) {
    switch (packet->type) {
        case MQTT_CONNECT: {
            free(packet->u.connect.protocol_name.data);
            free(packet->u.connect.client_identifier.data);
            free(packet->u.connect.will_topic.data);
            free(packet->u.connect.will_message.data);
            free(packet->u.connect.user_name.data);
            free(packet->u.connect.password.data);
            break;
        }
        case MQTT_PUBLISH: {
            free(packet->u.publish.topic_name.data);
            free(packet->u.publish.payload);
            break;
        }
        case MQTT_SUBSCRIBE: {
            if (packet->u.subscribe.subscriptions != NULL) {
                for (size_t i = 0; i < packet->u.subscribe.subscription_count; i++) {
                    free(packet->u.subscribe.subscriptions[i].topic_filter.data);
                }
            }
            free(packet->u.subscribe.subscriptions);
            break;
        }
        case MQTT_SUBACK: {
            free(packet->u.suback.return_codes);
            break;
        }
        case MQTT_UNSUBSCRIBE: {
            if (packet->u.unsubscribe.topic_filters != NULL) {
                for (size_t i = 0; i < packet->u.unsubscribe.topic_filter_count; i++) {
                    free(packet->u.unsubscribe.topic_filters[i].data);
                }
            }
            free(packet->u.unsubscribe.topic_filters);
            break;
        }
        default:;
    }
}