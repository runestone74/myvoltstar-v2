#include "volt_mqtt.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static const volt_ha_entity_t s_entities[] = {
    /* Buttons */
    {"button", "lock",    "Lock Doors",         "lock",    NULL, NULL, NULL, "mdi:car-door-lock"},
    {"button", "unlock",  "Unlock All Doors",   "unlock",  NULL, NULL, NULL, "mdi:car-door-lock-open"},
    {"button", "driver",  "Unlock Driver Door", "driver",  NULL, NULL, NULL, "mdi:car-door"},
    {"button", "hatch",   "Open Rear Hatch",    "hatch",   NULL, NULL, NULL, "mdi:car-back"},
    {"button", "precond", "Start Precondition", "precond", NULL, NULL, NULL, "mdi:air-conditioner"},
    {"button", "stop",    "Stop Precondition",  "stop",    NULL, NULL, NULL, "mdi:fan-off"},
    {"button", "status",  "Request Status",     "status",  NULL, NULL, NULL, "mdi:refresh"},
    /* Sensors */
    {"sensor", "v12_v",     "12V Battery",   NULL, "{{ value_json.v12_v }}",     "V",  "voltage", "mdi:car-battery"},
    {"sensor", "soc_pct",   "HV Battery SoC",NULL, "{{ value_json.soc_pct }}",   "%",  "battery", "mdi:battery-high"},
    {"sensor", "bus",       "Car Bus",       NULL, "{{ value_json.bus }}",       NULL, NULL,      "mdi:car-connected"},
    {"sensor", "last_cmd",  "Last Command",  NULL, "{{ value_json.last_cmd }}",  NULL, NULL,      "mdi:console-line"},
    {"sensor", "transport", "Transport",     NULL, "{{ value_json.transport }}", NULL, NULL,      "mdi:radio-tower"},
};

const volt_ha_entity_t *volt_mqtt_ha_entities(size_t *out_count)
{
    if (out_count) *out_count = sizeof(s_entities) / sizeof(s_entities[0]);
    return s_entities;
}

bool volt_mqtt_valid_device_id(const char *device_id)
{
    if (!device_id || !device_id[0]) return false;
    size_t len = 0;
    for (const char *p = device_id; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '-' && *p != '_') return false;
        len++;
        if (len > 32) return false;
    }
    return true;
}

size_t volt_mqtt_topic(const char *device_id, const char *suffix, char *out, size_t cap)
{
    if (!volt_mqtt_valid_device_id(device_id) || !suffix || !suffix[0] || !out || cap == 0) return 0;
    int n = snprintf(out, cap, "myvoltstar/%s/%s", device_id, suffix);
    if (n < 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

size_t volt_mqtt_ha_discovery_topic(const char *device_id, const volt_ha_entity_t *ent,
                                    char *out, size_t cap)
{
    if (!volt_mqtt_valid_device_id(device_id) || !ent || !out || cap == 0) return 0;
    int n = snprintf(out, cap, "homeassistant/%s/myvoltstar_%s_%s/config",
                     ent->component, device_id, ent->object_id);
    if (n < 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

size_t volt_mqtt_ha_discovery_payload(const char *device_id, const char *sw_version,
                                      const volt_ha_entity_t *ent, char *out, size_t cap)
{
    if (!volt_mqtt_valid_device_id(device_id) || !ent || !out || cap == 0) return 0;
    const char *ver = (sw_version && sw_version[0]) ? sw_version : "2.0.0";

    char avail_t[96], state_t[96], cmd_t[96];
    if (!volt_mqtt_topic(device_id, "availability", avail_t, sizeof(avail_t))) return 0;
    if (!volt_mqtt_topic(device_id, "state", state_t, sizeof(state_t))) return 0;

    int n = 0;
    if (ent->cmd_action) {
        char suf[48];
        snprintf(suf, sizeof(suf), "cmd/%s", ent->cmd_action);
        if (!volt_mqtt_topic(device_id, suf, cmd_t, sizeof(cmd_t))) return 0;
        n = snprintf(out, cap,
            "{\"name\":\"%s\",\"unique_id\":\"myvoltstar_%s_%s\","
            "\"cmd_t\":\"%s\",\"pl_prs\":\"PRESS\","
            "\"avty_t\":\"%s\",\"pl_avail\":\"online\",\"pl_not_avail\":\"offline\","
            "\"ic\":\"%s\","
            "\"dev\":{\"ids\":[\"myvoltstar_%s\"],\"name\":\"MyVoltStar (%s)\","
            "\"mf\":\"MyVoltStar\",\"mdl\":\"Volt/Ampera Gen 1 OBD\",\"sw\":\"%s\"}}",
            ent->name, device_id, ent->object_id, cmd_t, avail_t,
            ent->icon ? ent->icon : "mdi:car", device_id, device_id, ver);
    } else {
        char opt[128] = "";
        size_t pos = 0;
        if (ent->unit) {
            int w = snprintf(opt + pos, sizeof(opt) - pos, "\"unit_of_meas\":\"%s\",", ent->unit);
            if (w > 0 && pos + (size_t)w < sizeof(opt)) pos += (size_t)w;
        }
        if (ent->device_class) {
            int w = snprintf(opt + pos, sizeof(opt) - pos, "\"dev_cla\":\"%s\",", ent->device_class);
            if (w > 0 && pos + (size_t)w < sizeof(opt)) pos += (size_t)w;
        }
        n = snprintf(out, cap,
            "{\"name\":\"%s\",\"unique_id\":\"myvoltstar_%s_%s\","
            "\"stat_t\":\"%s\",\"val_tpl\":\"%s\",%s"
            "\"avty_t\":\"%s\",\"pl_avail\":\"online\",\"pl_not_avail\":\"offline\","
            "\"ic\":\"%s\","
            "\"dev\":{\"ids\":[\"myvoltstar_%s\"],\"name\":\"MyVoltStar (%s)\","
            "\"mf\":\"MyVoltStar\",\"mdl\":\"Volt/Ampera Gen 1 OBD\",\"sw\":\"%s\"}}",
            ent->name, device_id, ent->object_id, state_t,
            ent->val_tpl ? ent->val_tpl : "", opt, avail_t,
            ent->icon ? ent->icon : "mdi:car", device_id, device_id, ver);
    }
    if (n < 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}

size_t volt_mqtt_format_state_json(const volt_mqtt_state_t *st, char *out, size_t cap)
{
    if (!st || !out || cap == 0) return 0;

    char v12_mv_s[16], v12_v_s[16], soc_s[16], chg_s[16], pre_s[16];
    if (st->v12_mv >= 0) {
        snprintf(v12_mv_s, sizeof(v12_mv_s), "%d", st->v12_mv);
        snprintf(v12_v_s, sizeof(v12_v_s), "%d.%02d", st->v12_mv / 1000, (st->v12_mv % 1000) / 10);
    } else {
        snprintf(v12_mv_s, sizeof(v12_mv_s), "null");
        snprintf(v12_v_s, sizeof(v12_v_s), "null");
    }
    if (st->soc_pct >= 0 && st->soc_pct <= 100) snprintf(soc_s, sizeof(soc_s), "%d", st->soc_pct);
    else snprintf(soc_s, sizeof(soc_s), "null");

    if (st->charging == 0) snprintf(chg_s, sizeof(chg_s), "false");
    else if (st->charging == 1) snprintf(chg_s, sizeof(chg_s), "true");
    else snprintf(chg_s, sizeof(chg_s), "null");

    if (st->precond == 0) snprintf(pre_s, sizeof(pre_s), "false");
    else if (st->precond == 1) snprintf(pre_s, sizeof(pre_s), "true");
    else snprintf(pre_s, sizeof(pre_s), "null");

    const char *door_s = "unknown";
    if (st->door == 'L') door_s = "locked";
    else if (st->door == 'U') door_s = "unlocked";

    const char *last_s = (st->last_cmd && st->last_cmd[0]) ? st->last_cmd : "none";
    const char *tr_s = (st->transport && st->transport[0]) ? st->transport : "unknown";

    int n = snprintf(out, cap,
        "{\"v12_mv\":%s,\"v12_v\":%s,\"soc_pct\":%s,\"charging\":%s,"
        "\"doors\":\"%s\",\"precond\":%s,\"bus\":\"%s\","
        "\"last_cmd\":\"%s\",\"transport\":\"%s\",\"rssi_dbm\":%d}",
        v12_mv_s, v12_v_s, soc_s, chg_s, door_s, pre_s,
        st->bus_ok ? "ok" : "err", last_s, tr_s, st->rssi_dbm);
    if (n < 0 || (size_t)n >= cap) return 0;
    return (size_t)n;
}
