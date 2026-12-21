#include "app_state.h"

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"

static SemaphoreHandle_t s_mtx;
static app_state_t s_state = {
    .v12_mv = -1,
    .soc_pct = -1,
    .charging = -1,
    .door = '?',
    .precond = -1,
    .bus_ok = false,
    .rssi_dbm = 0,
    .last_cmd = "none"
};

void app_state_init(void)
{
    s_mtx = xSemaphoreCreateMutex();
}

app_state_t *app_state_lock(void)
{
    xSemaphoreTake(s_mtx, portMAX_DELAY);
    return &s_state;
}

void app_state_unlock(void)
{
    xSemaphoreGive(s_mtx);
}

const char *app_transport_name(void)
{
#if CONFIG_VOLT_TRANSPORT_LTE_MQTT
    return "lte_mqtt";
#elif CONFIG_VOLT_TRANSPORT_MESHTASTIC_UART
    return "meshtastic_uart";
#else
    return "wifi_mqtt";
#endif
}

void app_state_snapshot_mesh(volt_mesh_status_t *out)
{
    app_state_t *s = app_state_lock();
    out->soc_pct = s->soc_pct;
    out->v12_mv = s->v12_mv;
    out->charging = s->charging;
    out->door = s->door;
    out->precond = s->precond;
    out->bus_ok = s->bus_ok;
    app_state_unlock();
}

void app_state_snapshot_mqtt(volt_mqtt_state_t *out, char *last_cmd_buf, size_t last_cmd_cap)
{
    app_state_t *s = app_state_lock();
    out->v12_mv = s->v12_mv;
    out->soc_pct = s->soc_pct;
    out->charging = s->charging;
    out->door = s->door;
    out->precond = s->precond;
    out->bus_ok = s->bus_ok;
    out->rssi_dbm = s->rssi_dbm;
    snprintf(last_cmd_buf, last_cmd_cap, "%s", s->last_cmd);
    out->last_cmd = last_cmd_buf;
    out->transport = app_transport_name();
    app_state_unlock();
}
