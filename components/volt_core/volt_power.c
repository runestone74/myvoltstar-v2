#include "volt_power.h"

uint32_t volt_power_adc_to_battery_mv(uint32_t adc_mv, uint32_t divider_x1000)
{
    if (divider_x1000 == 0) return 0;
    return (uint32_t)(((uint64_t)adc_mv * (uint64_t)divider_x1000 + 500u) / 1000u);
}

volt_power_state_t volt_power_eval(int v12_mv, const volt_power_cfg_t *cfg, bool currently_low)
{
    if (v12_mv <= 0) return VOLT_POWER_UNKNOWN;
    int sleep_mv = (cfg && cfg->sleep_mv > 0) ? cfg->sleep_mv : VOLT_POWER_DEFAULT_SLEEP_MV;
    int wake_mv  = (cfg && cfg->wake_mv > sleep_mv) ? cfg->wake_mv : (sleep_mv + 400);

    if (currently_low) {
        return (v12_mv >= wake_mv) ? VOLT_POWER_NORMAL : VOLT_POWER_LOW_SLEEP;
    }
    return (v12_mv < sleep_mv) ? VOLT_POWER_LOW_SLEEP : VOLT_POWER_NORMAL;
}
