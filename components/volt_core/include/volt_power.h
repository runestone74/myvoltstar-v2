#ifndef VOLT_POWER_H
#define VOLT_POWER_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Default 47 kOhm / 10 kOhm voltage divider ratio * 1000 = (47 + 10) / 10 * 1000 = 5700. */
#define VOLT_POWER_DEFAULT_DIVIDER_X1000  5700u
#define VOLT_POWER_DEFAULT_SLEEP_MV       11800
#define VOLT_POWER_DEFAULT_WAKE_MV        12200

typedef struct {
    int sleep_mv;   /* Enter low-battery deep sleep below this threshold */
    int wake_mv;    /* Exit low-battery guard at or above this threshold */
} volt_power_cfg_t;

typedef enum {
    VOLT_POWER_NORMAL = 0,
    VOLT_POWER_LOW_SLEEP,
    VOLT_POWER_UNKNOWN
} volt_power_state_t;

/** Converts an ADC pin voltage (mV) to 12 V automotive battery voltage (mV). */
uint32_t volt_power_adc_to_battery_mv(uint32_t adc_mv, uint32_t divider_x1000);

/**
 * Evaluates 12 V battery health with hysteresis so an always-on OBD-II port
 * never drains the auxiliary battery.
 */
volt_power_state_t volt_power_eval(int v12_mv, const volt_power_cfg_t *cfg, bool currently_low);

#ifdef __cplusplus
}
#endif

#endif /* VOLT_POWER_H */
