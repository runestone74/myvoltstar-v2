#include "net_wifi.h"

#include "sdkconfig.h"

#if CONFIG_VOLT_TRANSPORT_WIFI_MQTT
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "wifi";
static EventGroupHandle_t s_ev;
#define BIT_GOT_IP BIT0

static void on_evt(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)data;
    if (base == WIFI_EVENT && (id == WIFI_EVENT_STA_START || id == WIFI_EVENT_STA_DISCONNECTED)) {
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ESP_LOGI(TAG, "Wi-Fi got IP");
        xEventGroupSetBits(s_ev, BIT_GOT_IP);
    }
}

esp_err_t net_wifi_connect(const char *ssid, const char *pass, int timeout_ms)
{
    s_ev = xEventGroupCreate();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t icfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&icfg));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_evt, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_evt, NULL));

    wifi_config_t wcfg = {0};
    strncpy((char *)wcfg.sta.ssid, ssid, sizeof(wcfg.sta.ssid) - 1);
    strncpy((char *)wcfg.sta.password, pass, sizeof(wcfg.sta.password) - 1);
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wcfg));
    ESP_ERROR_CHECK(esp_wifi_start());

    EventBits_t b = xEventGroupWaitBits(s_ev, BIT_GOT_IP, pdFALSE, pdFALSE, pdMS_TO_TICKS(timeout_ms));
    return (b & BIT_GOT_IP) ? ESP_OK : ESP_ERR_TIMEOUT;
}

#else

esp_err_t net_wifi_connect(const char *ssid, const char *pass, int timeout_ms)
{
    (void)ssid; (void)pass; (void)timeout_ms;
    return ESP_ERR_NOT_SUPPORTED;
}

#endif
