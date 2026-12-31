#include "broker.h"
#include "broker_internal.h"

int mqtt_broker_run(uint16_t port);

static bool mqtt_broker_poll(mqtt_broker* broker);

static void mqtt_broker_handle_events(mqtt_broker* broker, size_t index);