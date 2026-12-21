#ifndef MESH_UART_H
#define MESH_UART_H

#include "esp_err.h"

esp_err_t mesh_uart_start(const char *mesh_pin);
void mesh_uart_send_status(void);

#endif
