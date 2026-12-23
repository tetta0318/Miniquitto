#ifndef HEADER_H_
#define HEADER_H_

#include <stddef.h>
#include <stdint.h>

#define MQTT_VERSION 0x04
#define MQTT_MAX_REMAINING_LENGTH 268435455  // 可変長4バイトで表せる上限

// メッセージタイプ
typedef enum {
  MQTT_CMD_CONNECT = 0x10,
  MQTT_CMD_CONNACK = 0x20,
  MQTT_CMD_PUBLISH = 0x30,
  MQTT_CMD_PUBACK = 0x40,
  MQTT_CMD_PUBREC = 0x50,
  MQTT_CMD_PUBREL = 0x60,
  MQTT_CMD_PUBCOMP = 0x70,
  MQTT_CMD_SUBSCRIBE = 0x80,
  MQTT_CMD_SUBACK = 0x90,
  MQTT_CMD_UNSUBSCRIBE = 0xA0,
  MQTT_CMD_UNSUBACK = 0xB0,
  MQTT_CMD_PINGREQ = 0xC0,
  MQTT_CMD_PINGRESP = 0xD0,
  MQTT_CMD_DISCONNECT = 0xE0,
} mqtt_message_type;

// 固定長ヘッダ
// remaining_lengthは構造体ではuint32_tで持ち、送受信時に可変長へ変換する
// PINGREQ PINGRESP DISCONNECT
typedef struct {
  uint8_t command;
  uint32_t remaining_length;
} mqtt_fix_header;

// CONNECT
typedef struct {
  mqtt_fix_header fheader;
  // 0 4 M Q T T
  uint8_t protocol_name[6];
  uint8_t protocol_level;
  uint8_t connect_flags;
  uint16_t keep_alive;
} mqtt_connect_header;

// CONNACK
typedef struct {
  mqtt_fix_header fheader;
  uint8_t ack_flags;
  uint8_t return_code;
} mqtt_connack_header;

// PUBLISH
typedef struct {
  mqtt_fix_header fheader;
  uint16_t topic_len;
  const char *topic;
  uint16_t packet_id;
} mqtt_publish_header;

// PUBACK PUBREC PUBREL PUBCOMP SUBSCRIBE SUBACK UNSUBSCRIBE UNSUBACK
typedef struct {
  mqtt_fix_header fheader;
  uint16_t packet_id;
} mqtt_packet_id_header;

int mqtt_encode_remaining_length(uint8_t *buf, size_t size, uint32_t len);
int mqtt_decode_remaining_length(const uint8_t *buf, size_t size, uint32_t *len);

int mqtt_encode_connect_header(uint8_t *buf, size_t size, const mqtt_connect_header *h);
int mqtt_decode_connect_header(const uint8_t *buf, size_t size, mqtt_connect_header *h);


#endif
