#ifndef MODEM_LTE_H
#define MODEM_LTE_H

#include <stdbool.h>
#include "esp_err.h"

esp_err_t modem_lte_start(const char *apn, int timeout_ms);
bool modem_lte_connected(void);
void modem_lte_update_rssi(void);
void modem_lte_power_off(void);

#endif
