#ifndef NET_WIFI_H
#define NET_WIFI_H

#include "esp_err.h"

esp_err_t net_wifi_connect(const char *ssid, const char *pass, int timeout_ms);

#endif
