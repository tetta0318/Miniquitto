#pragma once
#include "packet.h"

int mqtt_validate_string(const mqtt_string string);
int mqtt_validate_topic_name(const mqtt_string topic_name);
int mqtt_validate_topic_filter(const mqtt_string topic_filter);