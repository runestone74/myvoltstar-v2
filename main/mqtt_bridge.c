#include "mqtt_bridge.h"

#include "sdkconfig.h"

#if CONFIG_VOLT_TRANSPORT_LTE_MQTT || CONFIG_VOLT_TRANSPORT_WIFI_MQTT
#include <stdio.h>
#include <string.h>
#include "app_state.h"
#include "car_bus.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "volt_gmlan.h"
#include "volt_mqtt.h"

static const char *TAG = "mqtt";
static esp_mqtt_client_handle_t s_client;
static char s_dev_id[33];

static void publish_ha_discovery(void)
{
    size_t count = 0;
    const volt_ha_entity_t *ents = volt_mqtt_ha_entities(&count);
    char topic[128], payload[768];
    for (size_t i = 0; i < count; i++) {
        if (volt_mqtt_ha_discovery_topic(s_dev_id, &ents[i], topic, sizeof(topic)) &&
            volt_mqtt_ha_discovery_payload(s_dev_id, "2.0.0", &ents[i], payload, sizeof(payload))) {
            esp_mqtt_client_publish(s_client, topic, payload, 0, 1, 1);
        }
    }
}

void mqtt_bridge_publish_state(void)
{
    if (!s_client) return;
    char topic[128], payload[384], last_cmd[16];
    volt_mqtt_state_t st;
    app_state_snapshot_mqtt(&st, last_cmd, sizeof(last_cmd));
    if (volt_mqtt_topic(s_dev_id, "state", topic, sizeof(topic)) &&
        volt_mqtt_format_state_json(&st, payload, sizeof(payload))) {
        esp_mqtt_client_publish(s_client, topic, payload, 0, 1, 1);
    }
}

static void on_mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg; (void)base;
    esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)data;
    if (id == MQTT_EVENT_CONNECTED) {
        ESP_LOGI(TAG, "MQTT connected");
        char avail_t[128], sub_t[128];
        if (volt_mqtt_topic(s_dev_id, "availability", avail_t, sizeof(avail_t))) {
            esp_mqtt_client_publish(s_client, avail_t, "online", 0, 1, 1);
        }
        if (volt_mqtt_topic(s_dev_id, "cmd/+", sub_t, sizeof(sub_t))) {
            esp_mqtt_client_subscribe(s_client, sub_t, 1);
        }
        publish_ha_discovery();
        mqtt_bridge_publish_state();
    } else if (id == MQTT_EVENT_DATA) {
        char topic[128] = {0};
        int tl = ev->topic_len < (int)sizeof(topic) - 1 ? ev->topic_len : (int)sizeof(topic) - 1;
        memcpy(topic, ev->topic, (size_t)tl);
        const char *slash = strrchr(topic, '/');
        if (!slash) return;
        volt_cmd_t cmd = volt_cmd_parse(slash + 1);
        if (cmd != VOLT_CMD_NONE) {
            esp_err_t err = car_bus_execute(cmd);
            char ack_t[128], ack_msg[64];
            if (volt_mqtt_topic(s_dev_id, "ack", ack_t, sizeof(ack_t))) {
                snprintf(ack_msg, sizeof(ack_msg), "%s:%s", volt_cmd_name(cmd),
                         err == ESP_OK ? "ok" : "err");
                esp_mqtt_client_publish(s_client, ack_t, ack_msg, 0, 1, 0);
            }
            mqtt_bridge_publish_state();
        }
    }
}

esp_err_t mqtt_bridge_start(const volt_config_t *cfg)
{
    snprintf(s_dev_id, sizeof(s_dev_id), "%s",
             volt_mqtt_valid_device_id(cfg->device_id) ? cfg->device_id : "volt-01");
    static char lwt_topic[128];
    volt_mqtt_topic(s_dev_id, "availability", lwt_topic, sizeof(lwt_topic));

    esp_mqtt_client_config_t mcfg = {
        .broker.address.uri = cfg->mqtt_uri,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.username = cfg->mqtt_user[0] ? cfg->mqtt_user : NULL,
        .credentials.authentication.password = cfg->mqtt_pass[0] ? cfg->mqtt_pass : NULL,
        .session.last_will = {
            .topic = lwt_topic,
            .msg = "offline",
            .qos = 1,
            .retain = 1
        },
    };
    s_client = esp_mqtt_client_init(&mcfg);
    if (!s_client) return ESP_FAIL;
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, on_mqtt_event, NULL);
    return esp_mqtt_client_start(s_client);
}

#else

esp_err_t mqtt_bridge_start(const volt_config_t *cfg)
{
    (void)cfg;
    return ESP_ERR_NOT_SUPPORTED;
}
void mqtt_bridge_publish_state(void) {}

#endif
