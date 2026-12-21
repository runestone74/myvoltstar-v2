#ifndef APP_STATE_H
#define APP_STATE_H

#include <stdbool.h>
#include "volt_mesh.h"
#include "volt_mqtt.h"

typedef struct {
    int v12_mv;
    int soc_pct;
    int charging;
    char door;
    int precond;
    bool bus_ok;
    int rssi_dbm;
    char last_cmd[16];
} app_state_t;

void app_state_init(void);
app_state_t *app_state_lock(void);
void app_state_unlock(void);
void app_state_snapshot_mesh(volt_mesh_status_t *out);
void app_state_snapshot_mqtt(volt_mqtt_state_t *out, char *last_cmd_buf, size_t last_cmd_cap);
const char *app_transport_name(void);

#endif
