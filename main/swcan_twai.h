#ifndef SWCAN_TWAI_H
#define SWCAN_TWAI_H

#include "esp_err.h"
#include "volt_gmlan.h"

esp_err_t swcan_twai_init(void);
esp_err_t swcan_twai_execute(volt_cmd_t cmd);
void swcan_twai_sleep(void);

#endif
