#include "prov_portal.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "portal";
static volt_config_t s_cfg;

static void url_decode(char *dst, size_t cap, const char *src, size_t slen)
{
    size_t j = 0;
    for (size_t i = 0; i < slen && j + 1 < cap; i++) {
        if (src[i] == '+') {
            dst[j++] = ' ';
        } else if (src[i] == '%' && i + 2 < slen &&
                   isxdigit((unsigned char)src[i + 1]) && isxdigit((unsigned char)src[i + 2])) {
            char hex[3] = {src[i + 1], src[i + 2], 0};
            dst[j++] = (char)strtol(hex, NULL, 16);
            i += 2;
        } else {
            dst[j++] = src[i];
        }
    }
    dst[j] = '\0';
}

static void parse_field(const char *body, const char *key, char *dst, size_t cap)
{
    size_t klen = strlen(key);
    const char *p = body;
    while (*p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            const char *v = p + klen + 1;
            const char *end = strchr(v, '&');
            size_t vlen = end ? (size_t)(end - v) : strlen(v);
            url_decode(dst, cap, v, vlen);
            return;
        }
        const char *amp = strchr(p, '&');
        if (!amp) break;
        p = amp + 1;
    }
}

static esp_err_t get_root(httpd_req_t *req)
{
    static const char *html =
        "<!doctype html><html><head><meta charset=utf-8>"
        "<meta name=viewport content='width=device-width,initial-scale=1'>"
        "<title>VOLT-REMOTE-SETUP</title></head><body>"
        "<h2>MyVoltStar v2 Setup</h2>"
        "<form method=POST action=/save>"
        "Device ID:<br><input name=dev_id value='volt-01'><br>"
        "4G LTE APN:<br><input name=apn placeholder='internet'><br>"
        "Wi-Fi SSID:<br><input name=w_ssid placeholder='HomeWiFi'><br>"
        "Wi-Fi Password:<br><input name=w_pass type=password><br>"
        "MQTT URI (TLS):<br><input name=m_uri placeholder='mqtts://mqtt.example.com:8883'><br>"
        "MQTT User:<br><input name=m_user><br>"
        "MQTT Password:<br><input name=m_pass type=password><br>"
        "Meshtastic PIN:<br><input name=pin placeholder='4821'><br><br>"
        "<button type=submit>Save &amp; Reboot</button>"
        "</form></body></html>";
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_sendstr(req, html);
}

static esp_err_t post_save(httpd_req_t *req)
{
    char body[512] = {0};
    int len = req->content_len < (int)sizeof(body) - 1 ? req->content_len : (int)sizeof(body) - 1;
    if (len > 0) httpd_req_recv(req, body, (size_t)len);

    parse_field(body, "dev_id", s_cfg.device_id, sizeof(s_cfg.device_id));
    parse_field(body, "apn", s_cfg.apn, sizeof(s_cfg.apn));
    parse_field(body, "w_ssid", s_cfg.wifi_ssid, sizeof(s_cfg.wifi_ssid));
    parse_field(body, "w_pass", s_cfg.wifi_pass, sizeof(s_cfg.wifi_pass));
    parse_field(body, "m_uri", s_cfg.mqtt_uri, sizeof(s_cfg.mqtt_uri));
    parse_field(body, "m_user", s_cfg.mqtt_user, sizeof(s_cfg.mqtt_user));
    parse_field(body, "m_pass", s_cfg.mqtt_pass, sizeof(s_cfg.mqtt_pass));
    parse_field(body, "pin", s_cfg.mesh_pin, sizeof(s_cfg.mesh_pin));
    config_store_save(&s_cfg);

    httpd_resp_sendstr(req, "Saved. Rebooting...");
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_restart();
    return ESP_OK;
}

void prov_portal_run(const volt_config_t *current_cfg)
{
    s_cfg = *current_cfg;
    esp_netif_create_default_wifi_ap();
    wifi_init_config_t icfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&icfg));

    wifi_config_t ap = {
        .ap = {
            .ssid = "VOLT-REMOTE-SETUP",
            .ssid_len = 17,
            .channel = 1,
            .max_connection = 4,
            .authmode = WIFI_AUTH_OPEN
        }
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());

    httpd_config_t hcfg = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t srv = NULL;
    if (httpd_start(&srv, &hcfg) == ESP_OK) {
        httpd_uri_t u_get = {.uri = "/", .method = HTTP_GET, .handler = get_root};
        httpd_uri_t u_post = {.uri = "/save", .method = HTTP_POST, .handler = post_save};
        httpd_register_uri_handler(srv, &u_get);
        httpd_register_uri_handler(srv, &u_post);
    }
    ESP_LOGI(TAG, "Setup AP 'VOLT-REMOTE-SETUP' active at http://192.168.4.1/");
    for (;;) vTaskDelay(pdMS_TO_TICKS(1000));
}
