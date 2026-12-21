#ifndef VOLT_MQTT_H
#define VOLT_MQTT_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int v12_mv;           /* <0 if unknown */
    int soc_pct;          /* 0..100, or <0 if unknown */
    int charging;         /* 0, 1, or <0 if unknown */
    char door;            /* 'L', 'U', or '?' */
    int precond;          /* 0, 1, or <0 if unknown */
    bool bus_ok;
    const char *last_cmd;
    const char *transport;
    int rssi_dbm;         /* 0 if N/A */
} volt_mqtt_state_t;

typedef struct {
    const char *component;     /* "button" or "sensor" */
    const char *object_id;     /* e.g. "lock", "v12_v" */
    const char *name;          /* Friendly English name */
    const char *cmd_action;    /* Non-NULL for button */
    const char *val_tpl;       /* Non-NULL for sensor */
    const char *unit;          /* Optional unit_of_measurement */
    const char *device_class;  /* Optional HA device_class */
    const char *icon;          /* Optional mdi icon */
} volt_ha_entity_t;

/** Sanitizes device_id (alphanumeric, '-', '_') or returns false if empty/invalid. */
bool volt_mqtt_valid_device_id(const char *device_id);

/** Formats topic "myvoltstar/<device_id>/<suffix>". */
size_t volt_mqtt_topic(const char *device_id, const char *suffix, char *out, size_t cap);

/** Formats HA discovery topic "homeassistant/<component>/myvoltstar_<device_id>_<object_id>/config". */
size_t volt_mqtt_ha_discovery_topic(const char *device_id, const volt_ha_entity_t *ent,
                                    char *out, size_t cap);

/** Formats HA discovery JSON payload for one entity. */
size_t volt_mqtt_ha_discovery_payload(const char *device_id, const char *sw_version,
                                      const volt_ha_entity_t *ent, char *out, size_t cap);

/** Returns the static table of Home Assistant entities (7 buttons + 5 sensors). */
const volt_ha_entity_t *volt_mqtt_ha_entities(size_t *out_count);

/** Formats JSON state payload for myvoltstar/<device_id>/state. */
size_t volt_mqtt_format_state_json(const volt_mqtt_state_t *st, char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* VOLT_MQTT_H */
