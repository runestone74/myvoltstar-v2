#include <stdbool.h>
#include "app_state.h"
#include "car_bus.h"
#include "config_store.h"
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mesh_uart.h"
#include "modem_lte.h"
#include "mqtt_bridge.h"
#include "net_wifi.h"
#include "nvs_flash.h"
#include "power_adc.h"
#include "prov_portal.h"
#include "sdkconfig.h"
#include "volt_power.h"

static const char *TAG = "main";

static bool setup_button_held(void)
{
#if CONFIG_VOLT_SETUP_BUTTON_GPIO < 0
    return false;
#else
    gpio_reset_pin(CONFIG_VOLT_SETUP_BUTTON_GPIO);
    gpio_set_direction(CONFIG_VOLT_SETUP_BUTTON_GPIO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(CONFIG_VOLT_SETUP_BUTTON_GPIO, GPIO_PULLUP_ONLY);
    vTaskDelay(pdMS_TO_TICKS(50));
    return gpio_get_level(CONFIG_VOLT_SETUP_BUTTON_GPIO) == 0;
#endif
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    app_state_init();
    volt_config_t cfg;
    config_store_load(&cfg);

    if (setup_button_held() || !config_store_is_ready(&cfg)) {
        ESP_LOGW(TAG, "Entering VOLT-REMOTE-SETUP provisioning portal");
        prov_portal_run(&cfg);
        return;
    }

    power_adc_init();
    car_bus_init();
    car_bus_refresh_telemetry();

#if CONFIG_VOLT_TRANSPORT_MESHTASTIC_UART
    ESP_LOGI(TAG, "Transport: Meshtastic 3-wire UART (skipping LTE/Wi-Fi/MQTT)");
    mesh_uart_start(cfg.mesh_pin);
    mesh_uart_send_status();
#elif CONFIG_VOLT_TRANSPORT_LTE_MQTT
    ESP_LOGI(TAG, "Transport: 4G LTE Cat-1 + TLS MQTT");
    if (modem_lte_start(cfg.apn, 60000) == ESP_OK) {
        modem_lte_update_rssi();
        mqtt_bridge_start(&cfg);
    } else {
        ESP_LOGE(TAG, "4G LTE connect failed; sleeping 120 s before retry");
        modem_lte_power_off();
        esp_deep_sleep(120ULL * 1000000ULL);
    }
#else
    ESP_LOGI(TAG, "Transport: Wi-Fi + TLS MQTT");
    if (net_wifi_connect(cfg.wifi_ssid, cfg.wifi_pass, 30000) == ESP_OK) {
        mqtt_bridge_start(&cfg);
    } else {
        ESP_LOGE(TAG, "Wi-Fi connect failed; sleeping 60 s before retry");
        esp_deep_sleep(60ULL * 1000000ULL);
    }
#endif

    const volt_power_cfg_t pcfg = {
        .sleep_mv = CONFIG_VOLT_12V_SLEEP_MV,
        .wake_mv = CONFIG_VOLT_12V_WAKE_MV
    };
    bool low_12v = false;

    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(cfg.status_interval_s * 1000u));
        car_bus_refresh_telemetry();

        app_state_t *s = app_state_lock();
        int v12_mv = s->v12_mv;
        app_state_unlock();

        volt_power_state_t ps = volt_power_eval(v12_mv, &pcfg, low_12v);
        if (ps == VOLT_POWER_LOW_SLEEP) {
            low_12v = true;
            ESP_LOGW(TAG, "Low 12 V battery (%d mV < %d mV); entering deep sleep for 30 min",
                     v12_mv, pcfg.sleep_mv);
            car_bus_sleep();
#if CONFIG_VOLT_TRANSPORT_LTE_MQTT
            modem_lte_power_off();
#endif
            esp_deep_sleep(1800ULL * 1000000ULL);
        }
        low_12v = false;

#if CONFIG_VOLT_TRANSPORT_MESHTASTIC_UART
        mesh_uart_send_status();
#elif CONFIG_VOLT_TRANSPORT_LTE_MQTT
        modem_lte_update_rssi();
        mqtt_bridge_publish_state();
#else
        mqtt_bridge_publish_state();
#endif
    }
}
