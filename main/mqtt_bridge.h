#ifndef MQTT_BRIDGE_H
#define MQTT_BRIDGE_H

#include "config_store.h"
#include "esp_err.h"

esp_err_t mqtt_bridge_start(const volt_config_t *cfg);
void mqtt_bridge_publish_state(void);

#endif
