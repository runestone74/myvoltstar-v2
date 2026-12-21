#include "config_store.h"

#include <stdio.h>
#include <string.h>
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static void get_str(nvs_handle_t h, const char *key, char *dst, size_t cap, const char *def)
{
    size_t len = cap;
    if (nvs_get_str(h, key, dst, &len) != ESP_OK) {
        snprintf(dst, cap, "%s", def ? def : "");
    }
}

esp_err_t config_store_load(volt_config_t *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    snprintf(cfg->device_id, sizeof(cfg->device_id), "volt-01");
    cfg->status_interval_s = 300;

    nvs_handle_t h;
    esp_err_t err = nvs_open("voltcfg", NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) return ESP_OK;
    if (err != ESP_OK) return err;

    get_str(h, "dev_id", cfg->device_id, sizeof(cfg->device_id), "volt-01");
    get_str(h, "apn", cfg->apn, sizeof(cfg->apn), "");
    get_str(h, "w_ssid", cfg->wifi_ssid, sizeof(cfg->wifi_ssid), "");
    get_str(h, "w_pass", cfg->wifi_pass, sizeof(cfg->wifi_pass), "");
    get_str(h, "m_uri", cfg->mqtt_uri, sizeof(cfg->mqtt_uri), "");
    get_str(h, "m_user", cfg->mqtt_user, sizeof(cfg->mqtt_user), "");
    get_str(h, "m_pass", cfg->mqtt_pass, sizeof(cfg->mqtt_pass), "");
    get_str(h, "pin", cfg->mesh_pin, sizeof(cfg->mesh_pin), "");
    uint32_t iv = 300;
    if (nvs_get_u32(h, "iv_s", &iv) == ESP_OK && iv >= 30 && iv <= 86400) {
        cfg->status_interval_s = iv;
    }
    nvs_close(h);
    return ESP_OK;
}

esp_err_t config_store_save(const volt_config_t *cfg)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open("voltcfg", NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    nvs_set_str(h, "dev_id", cfg->device_id);
    nvs_set_str(h, "apn", cfg->apn);
    nvs_set_str(h, "w_ssid", cfg->wifi_ssid);
    nvs_set_str(h, "w_pass", cfg->wifi_pass);
    nvs_set_str(h, "m_uri", cfg->mqtt_uri);
    nvs_set_str(h, "m_user", cfg->mqtt_user);
    nvs_set_str(h, "m_pass", cfg->mqtt_pass);
    nvs_set_str(h, "pin", cfg->mesh_pin);
    nvs_set_u32(h, "iv_s", cfg->status_interval_s);
    err = nvs_commit(h);
    nvs_close(h);
    return err;
}

bool config_store_is_ready(const volt_config_t *cfg)
{
#if CONFIG_VOLT_TRANSPORT_MESHTASTIC_UART
    (void)cfg;
    return true;
#elif CONFIG_VOLT_TRANSPORT_LTE_MQTT
    return cfg->apn[0] != '\0' && cfg->mqtt_uri[0] != '\0';
#else
    return cfg->wifi_ssid[0] != '\0' && cfg->mqtt_uri[0] != '\0';
#endif
}
