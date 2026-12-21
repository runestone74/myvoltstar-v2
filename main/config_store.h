#ifndef CONFIG_STORE_H
#define CONFIG_STORE_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    char device_id[33];
    char apn[64];
    char wifi_ssid[33];
    char wifi_pass[65];
    char mqtt_uri[128];
    char mqtt_user[64];
    char mqtt_pass[64];
    char mesh_pin[16];
    uint32_t status_interval_s;
} volt_config_t;

esp_err_t config_store_load(volt_config_t *cfg);
esp_err_t config_store_save(const volt_config_t *cfg);
bool config_store_is_ready(const volt_config_t *cfg);

#endif
