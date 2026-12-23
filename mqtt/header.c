#include "header.h"

// Remaining Lengthを可変長(1〜4バイト)でbufに書き込む
// 戻り値: 書き込んだバイト数、失敗時は-1
int mqtt_encode_remaining_length(uint8_t *buf, size_t size, uint32_t len) {
  if (len > MQTT_MAX_REMAINING_LENGTH) return -1;

  size_t n = 0;
  do {
    if (n >= size) return -1;
    uint8_t byte = len % 128;
    len /= 128;
    if (len > 0) byte |= 0x80;  // 続きあり
    buf[n++] = byte;
  } while (len > 0);

  return (int)n;
}

// bufから可変長のRemaining Lengthを読み取り、lenに格納する
// 戻り値: 読み取ったバイト数、失敗時(データ不足または不正な形式)は-1
int mqtt_decode_remaining_length(const uint8_t *buf, size_t size, uint32_t *len) {
  uint32_t value = 0;

  for (size_t i = 0; i < 4 && i < size; i++) {
    value |= (uint32_t)(buf[i] & 0x7F) << (7 * i);
    if ((buf[i] & 0x80) == 0) {
      *len = value;
      return (int)(i + 1);
    }
  }

  return -1;
}

// connect_header -> binary
int mqtt_encode_connect_header(uint8_t *buf, size_t size, const mqtt_connect_header *h) {
  int idx = 0;

  // 固定長
  if(size < 1) return -1;
  buf[idx++] = h->fheader.command;
  int n = mqtt_encode_remaining_length(buf + idx, size - idx, h->fheader.remaining_length);
  if (n < 0) return -1;
  idx += n;

  // 可変長
  if (size - idx < 10) return -1;
  for(int i = 0; i < 6; i++, idx++)
    buf[idx] = h->protocol_name[i];
  buf[idx++] = h->protocol_level;
  buf[idx++] = h->connect_flags;
  buf[idx++] = h->keep_alive >> 8;
  buf[idx++] = (uint8_t)h->keep_alive;

  return idx;
}

// binary -> connect_header
int mqtt_decode_connect_header(const uint8_t *buf, size_t size, mqtt_connect_header *h) {
  return 0;
}

int mqtt_encode_connack_header(uint8_t *buf, size_t size, const mqtt_connect_header *h) {
  return 0;
}

int mqtt_decode_connack_header(const uint8_t *buf, size_t size, mqtt_connect_header *h) {
  return 0;
}
