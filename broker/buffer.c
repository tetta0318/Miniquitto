#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "broker_internal.h"

void mqtt_init_receive_buffer(mqtt_receive_buffer* buffer) {
    buffer->data = buffer->local;
    buffer->begin = 0;
    buffer->end = 0;
    buffer->capacity = MQTT_RECEIVE_BUFFER_LOCAL_SIZE;
}

bool mqtt_reserve_receive_buffer(mqtt_receive_buffer* buffer, size_t additional) {
    if (additional <= buffer->capacity - buffer->end) return true;

    size_t size = buffer->end - buffer->begin;

    if (additional <= buffer->capacity - size) {
        memmove(buffer->data, buffer->data + buffer->begin, size);
        buffer->begin = 0;
        buffer->end = size;
        return true;
    }

    if (additional > SIZE_MAX - size) return false;

    size_t capacity = size + additional;
    uint8_t* data = malloc(capacity);
    if (data == NULL) return false;

    memcpy(data, buffer->data + buffer->begin, size);
    if (buffer->data != buffer->local) free(buffer->data);

    buffer->data = data;
    buffer->begin = 0;
    buffer->end = size;
    buffer->capacity = capacity;
    return true;
}

void mqtt_consume_receive_buffer(mqtt_receive_buffer* buffer, size_t size) {
    assert(size <= buffer->end - buffer->begin);
    buffer->begin += size;
    if (buffer->begin == buffer->end) mqtt_free_receive_buffer(buffer);
}

void mqtt_free_receive_buffer(mqtt_receive_buffer* buffer) {
    if (buffer->data != buffer->local) free(buffer->data);
    mqtt_init_receive_buffer(buffer);
}