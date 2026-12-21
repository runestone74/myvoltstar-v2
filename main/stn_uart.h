#ifndef STN_UART_H
#define STN_UART_H

#include "esp_err.h"
#include "volt_gmlan.h"

esp_err_t stn_uart_init(void);
esp_err_t stn_uart_execute(volt_cmd_t cmd);
int stn_uart_read_v12_mv(void);

#endif
