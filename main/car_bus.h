#ifndef CAR_BUS_H
#define CAR_BUS_H

#include "esp_err.h"
#include "volt_gmlan.h"

esp_err_t car_bus_init(void);
esp_err_t car_bus_execute(volt_cmd_t cmd);
void car_bus_refresh_telemetry(void);
void car_bus_sleep(void);

#endif
