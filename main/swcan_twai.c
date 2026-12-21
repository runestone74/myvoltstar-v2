#include "swcan_twai.h"

#include "sdkconfig.h"

#if CONFIG_VOLT_BUS_SWCAN_TWAI
#include <string.h>
#include "driver/gpio.h"
#include "driver/twai.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "swcan";
static bool s_started;

static void set_mode(volt_swcan_mode_t mode)
{
    int m0 = 0, m1 = 0;
    volt_swcan_mode_pins(mode, &m0, &m1);
    gpio_set_level(CONFIG_VOLT_SWCAN_M0_GPIO, m0);
    gpio_set_level(CONFIG_VOLT_SWCAN_M1_GPIO, m1);
    vTaskDelay(pdMS_TO_TICKS(5));
}

esp_err_t swcan_twai_init(void)
{
    gpio_reset_pin(CONFIG_VOLT_SWCAN_M0_GPIO);
    gpio_reset_pin(CONFIG_VOLT_SWCAN_M1_GPIO);
    gpio_set_direction(CONFIG_VOLT_SWCAN_M0_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_direction(CONFIG_VOLT_SWCAN_M1_GPIO, GPIO_MODE_OUTPUT);
    set_mode(VOLT_SWCAN_SLEEP);

    twai_general_config_t g_cfg = TWAI_GENERAL_CONFIG_DEFAULT(
        CONFIG_VOLT_TWAI_TX_GPIO, CONFIG_VOLT_TWAI_RX_GPIO, TWAI_MODE_NORMAL);
    g_cfg.tx_queue_len = 8;
    g_cfg.rx_queue_len = 16;

    /* 33.333 kbps GMLAN SW-CAN timing on 80 MHz APB clock:
     * 80,000,000 / (120 * (1 + 15 + 4)) = 33,333.33 bps (80% sample point) */
    twai_timing_config_t t_cfg = {
        .clk_src = TWAI_CLK_SRC_DEFAULT,
        .quanta_resolution_hz = 0,
        .brp = 120,
        .tseg_1 = 15,
        .tseg_2 = 4,
        .sjw = 3,
        .triple_sampling = false
    };
    twai_filter_config_t f_cfg = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    esp_err_t err = twai_driver_install(&g_cfg, &t_cfg, &f_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "twai_driver_install failed: %s", esp_err_to_name(err));
        return err;
    }
    err = twai_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "twai_start failed: %s", esp_err_to_name(err));
        return err;
    }
    s_started = true;
    ESP_LOGI(TAG, "SW-CAN TWAI 33.333 kbps ready (TX=%d RX=%d M0=%d M1=%d)",
             CONFIG_VOLT_TWAI_TX_GPIO, CONFIG_VOLT_TWAI_RX_GPIO,
             CONFIG_VOLT_SWCAN_M0_GPIO, CONFIG_VOLT_SWCAN_M1_GPIO);
    return ESP_OK;
}

static esp_err_t send_frame(const volt_can_frame_t *f)
{
    twai_message_t msg = {0};
    msg.identifier = f->id;
    msg.extd = f->extd ? 1 : 0;
    msg.data_length_code = f->dlc;
    memcpy(msg.data, f->data, f->dlc);
    esp_err_t err = twai_transmit(&msg, pdMS_TO_TICKS(500));
    if (err == ESP_OK && f->delay_after_ms > 0) {
        vTaskDelay(pdMS_TO_TICKS(f->delay_after_ms));
    }
    return err;
}

esp_err_t swcan_twai_execute(volt_cmd_t cmd)
{
    if (!s_started) return ESP_ERR_INVALID_STATE;
    if (!volt_cmd_is_vehicle_action(cmd)) return ESP_ERR_INVALID_ARG;

    volt_can_frame_t wu[VOLT_GMLAN_WAKEUP_MAX];
    size_t wu_n = volt_gmlan_build_wakeup(wu, VOLT_GMLAN_WAKEUP_MAX);
    volt_can_frame_t act[VOLT_GMLAN_ACTION_MAX];
    size_t act_n = volt_gmlan_build_action(cmd, act, VOLT_GMLAN_ACTION_MAX);
    if (wu_n == 0 || act_n == 0) return ESP_ERR_INVALID_ARG;

    ESP_LOGI(TAG, "HVWU wakeup + SW-CAN command: %s", volt_cmd_name(cmd));
    set_mode(VOLT_SWCAN_HVWU);
    esp_err_t err = ESP_OK;
    for (size_t i = 0; i < wu_n; i++) {
        err = send_frame(&wu[i]);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "wakeup frame %u failed: %s", (unsigned)i, esp_err_to_name(err));
            break;
        }
    }

    if (err == ESP_OK) {
        set_mode(VOLT_SWCAN_NORMAL);
        for (size_t i = 0; i < act_n; i++) {
            err = send_frame(&act[i]);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "action frame %u failed: %s", (unsigned)i, esp_err_to_name(err));
                break;
            }
        }
    }

    set_mode(VOLT_SWCAN_SLEEP);
    return err;
}

void swcan_twai_sleep(void)
{
    if (s_started) set_mode(VOLT_SWCAN_SLEEP);
}

#else

esp_err_t swcan_twai_init(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t swcan_twai_execute(volt_cmd_t cmd) { (void)cmd; return ESP_ERR_NOT_SUPPORTED; }
void swcan_twai_sleep(void) {}

#endif
