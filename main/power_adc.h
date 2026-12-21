#ifndef POWER_ADC_H
#define POWER_ADC_H

#include "esp_err.h"

esp_err_t power_adc_init(void);
int power_adc_read_battery_mv(void);

#endif
