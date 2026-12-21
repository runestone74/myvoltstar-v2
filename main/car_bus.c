#include "car_bus.h"

#include <stdio.h>
#include "app_state.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "power_adc.h"
#include "sdkconfig.h"
#include "stn_uart.h"
#include "swcan_twai.h"

static const char *TAG = "car_bus";
static SemaphoreHandle_t s_bus_mtx;

esp_err_t car_bus_init(void)
{
    s_bus_mtx = xSemaphoreCreateMutex();
#if CONFIG_VOLT_BUS_SWCAN_TWAI
    esp_err_t err = swcan_twai_init();
#else
    esp_err_t err = stn_uart_init();
#endif
    app_state_t *s = app_state_lock();
    s->bus_ok = (err == ESP_OK);
    app_state_unlock();
    return err;
}

void car_bus_refresh_telemetry(void)
{
    int v12 = power_adc_read_battery_mv();
#if CONFIG_VOLT_BUS_STN_UART
    if (v12 < 0) v12 = stn_uart_read_v12_mv();
#endif
    app_state_t *s = app_state_lock();
    if (v12 > 0) s->v12_mv = v12;
    app_state_unlock();
}

esp_err_t car_bus_execute(volt_cmd_t cmd)
{
    if (cmd == VOLT_CMD_STATUS) {
        car_bus_refresh_telemetry();
        return ESP_OK;
    }
    if (!volt_cmd_is_vehicle_action(cmd)) return ESP_ERR_INVALID_ARG;
    if (xSemaphoreTake(s_bus_mtx, pdMS_TO_TICKS(100)) != pdTRUE) return ESP_ERR_TIMEOUT;

#if CONFIG_VOLT_BUS_SWCAN_TWAI
    esp_err_t err = swcan_twai_execute(cmd);
#else
    esp_err_t err = stn_uart_execute(cmd);
#endif
    xSemaphoreGive(s_bus_mtx);

    app_state_t *s = app_state_lock();
    s->bus_ok = (err == ESP_OK);
    snprintf(s->last_cmd, sizeof(s->last_cmd), "%s", volt_cmd_name(cmd));
    if (err == ESP_OK) {
        if (cmd == VOLT_CMD_LOCK) s->door = 'L';
        else if (cmd == VOLT_CMD_UNLOCK || cmd == VOLT_CMD_DRIVER) s->door = 'U';
        else if (cmd == VOLT_CMD_PRECOND) { s->door = 'L'; s->precond = 1; }
        else if (cmd == VOLT_CMD_STOP) s->precond = 0;
    }
    app_state_unlock();
    ESP_LOGI(TAG, "cmd %s -> %s", volt_cmd_name(cmd), esp_err_to_name(err));
    return err;
}

void car_bus_sleep(void)
{
#if CONFIG_VOLT_BUS_SWCAN_TWAI
    swcan_twai_sleep();
#endif
}
