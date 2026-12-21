#include "stn_uart.h"

#include "sdkconfig.h"

#if CONFIG_VOLT_BUS_STN_UART
#include <string.h>
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "stn";
static bool s_ready;

static esp_err_t stn_tx_rx(const char *cmd, char *resp, size_t cap, int wait_ms)
{
    uart_flush_input(CONFIG_VOLT_STN_UART_PORT);
    uart_write_bytes(CONFIG_VOLT_STN_UART_PORT, cmd, strlen(cmd));
    uart_write_bytes(CONFIG_VOLT_STN_UART_PORT, "\r", 1);

    if (wait_ms > 0) vTaskDelay(pdMS_TO_TICKS(wait_ms));
    int n = uart_read_bytes(CONFIG_VOLT_STN_UART_PORT, resp, cap - 1, pdMS_TO_TICKS(300));
    if (n < 0) n = 0;
    resp[n] = '\0';
    return ESP_OK;
}

esp_err_t stn_uart_init(void)
{
    uart_config_t cfg = {
        .baud_rate = CONFIG_VOLT_STN_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    esp_err_t err = uart_driver_install(CONFIG_VOLT_STN_UART_PORT, 1024, 512, 0, NULL, 0);
    if (err != ESP_OK) return err;
    err = uart_param_config(CONFIG_VOLT_STN_UART_PORT, &cfg);
    if (err != ESP_OK) return err;
    err = uart_set_pin(CONFIG_VOLT_STN_UART_PORT, CONFIG_VOLT_STN_TX_GPIO,
                       CONFIG_VOLT_STN_RX_GPIO, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) return err;
    s_ready = true;
    ESP_LOGI(TAG, "STN1170/2120 UART%d ready (TX=%d RX=%d baud=%d)",
             CONFIG_VOLT_STN_UART_PORT, CONFIG_VOLT_STN_TX_GPIO,
             CONFIG_VOLT_STN_RX_GPIO, CONFIG_VOLT_STN_BAUD);
    return ESP_OK;
}

esp_err_t stn_uart_execute(volt_cmd_t cmd)
{
    if (!s_ready) return ESP_ERR_INVALID_STATE;
    volt_stn_step_t steps[40];
    size_t n = volt_stn_build_command(cmd, steps, 40);
    if (n == 0) return ESP_ERR_INVALID_ARG;

    ESP_LOGI(TAG, "Executing STN sequence for %s (%u steps)", volt_cmd_name(cmd), (unsigned)n);
    char resp[128];
    for (size_t i = 0; i < n; i++) {
        stn_tx_rx(steps[i].cmd, resp, sizeof(resp), steps[i].delay_after_ms);
        volt_stn_resp_t r = volt_stn_parse_response(resp);
        if (r == VOLT_STN_BUS_ERROR) {
            ESP_LOGE(TAG, "STN bus error on '%s': %s", steps[i].cmd, resp);
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}

int stn_uart_read_v12_mv(void)
{
    if (!s_ready) return -1;
    char resp[64];
    stn_tx_rx("ATRV", resp, sizeof(resp), 150);
    int mv = -1;
    return volt_stn_parse_atrv_mv(resp, &mv) ? mv : -1;
}

#else

esp_err_t stn_uart_init(void) { return ESP_ERR_NOT_SUPPORTED; }
esp_err_t stn_uart_execute(volt_cmd_t cmd) { (void)cmd; return ESP_ERR_NOT_SUPPORTED; }
int stn_uart_read_v12_mv(void) { return -1; }

#endif
