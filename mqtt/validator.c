#include "validator.h"

int mqtt_validate_string(const mqtt_string string) {
    for (uint16_t i = 0; i < string.length; i++) {
        const uint8_t c = string.data[i];
        if (0x01 <= c && c <= 0x7F) {
            continue;
        } else if (0xC2 <= c && c <= 0xDF) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0x80 <= c2 && c2 <= 0xBF) continue;
        } else if (c == 0xE0) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0xA0 <= c2 && c2 <= 0xBF) {
                if (i + 1 == string.length) return 1;
                const uint8_t c3 = string.data[++i];
                if (0x80 <= c3 && c3 <= 0xBF) continue;
            }
        } else if (0xE1 <= c && c <= 0xEC) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0x80 <= c2 && c2 <= 0xBF) {
                if (i + 1 == string.length) return 1;
                const uint8_t c3 = string.data[++i];
                if (0x80 <= c3 && c3 <= 0xBF) continue;
            }
        } else if (c == 0xED) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0x80 <= c2 && c2 <= 0x9F) {
                if (i + 1 == string.length) return 1;
                const uint8_t c3 = string.data[++i];
                if (0x80 <= c3 && c3 <= 0xBF) continue;
            }
        } else if (0xEE <= c && c <= 0xEF) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0x80 <= c2 && c2 <= 0xBF) {
                if (i + 1 == string.length) return 1;
                const uint8_t c3 = string.data[++i];
                if (0x80 <= c3 && c3 <= 0xBF) continue;
            }
        } else if (c == 0xF0) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0x90 <= c2 && c2 <= 0xBF) {
                if (i + 1 == string.length) return 1;
                const uint8_t c3 = string.data[++i];
                if (0x80 <= c3 && c3 <= 0xBF) {
                    if (i + 1 == string.length) return 1;
                    const uint8_t c4 = string.data[++i];
                    if (0x80 <= c4 && c4 <= 0xBF) continue;
                }
            }
        } else if (0xF1 <= c && c <= 0xF3) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0x80 <= c2 && c2 <= 0xBF) {
                if (i + 1 == string.length) return 1;
                const uint8_t c3 = string.data[++i];
                if (0x80 <= c3 && c3 <= 0xBF) {
                    if (i + 1 == string.length) return 1;
                    const uint8_t c4 = string.data[++i];
                    if (0x80 <= c4 && c4 <= 0xBF) continue;
                }
            }
        } else if (c == 0xF4) {
            if (i + 1 == string.length) return 1;
            const uint8_t c2 = string.data[++i];
            if (0x80 <= c2 && c2 <= 0x8F) {
                if (i + 1 == string.length) return 1;
                const uint8_t c3 = string.data[++i];
                if (0x80 <= c3 && c3 <= 0xBF) {
                    if (i + 1 == string.length) return 1;
                    const uint8_t c4 = string.data[++i];
                    if (0x80 <= c4 && c4 <= 0xBF) continue;
                }
            }
        }
        return 1;
    }
    return 0;
}

int mqtt_validate_topic_name(const mqtt_string topic_name) {
    if (topic_name.length == 0) return 1;
    for (uint16_t i = 0; i < topic_name.length; i++) {
        if (topic_name.data[i] == '#') return 1;
        if (topic_name.data[i] == '+') return 1;
    }
    return 0;
}

int mqtt_validate_topic_filter(const mqtt_string topic_filter) {
    if (topic_filter.length == 0) return 1;
    for (uint16_t i = 0; i < topic_filter.length; i++) {
        if (topic_filter.data[i] == '#') {  // [MQTT-4.7.1-2]
            if (i != 0 && topic_filter.data[i - 1] != '/') return 1;
            if (i != topic_filter.length - 1) return 1;
        }
        if (topic_filter.data[i] == '+') {  // [MQTT-4.7.1-3]
            if (i != 0 && topic_filter.data[i - 1] != '/') return 1;
            if (i != topic_filter.length - 1 && topic_filter.data[i + 1] != '/') return 1;
        }
    }
    return 0;
}