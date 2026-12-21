#include "mesh_uart.h"

#include "sdkconfig.h"

#if CONFIG_VOLT_TRANSPORT_MESHTASTIC_UART
#include <stdio.h>
#include <string.h>
#include "app_state.h"
#include "car_bus.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "volt_mesh.h"

static const char *TAG = "mesh";
static char s_pin[16];

static void mesh_write_line(const char *line)
{
    if (!line || !line[0]) return;
    uart_write_bytes(CONFIG_VOLT_MESH_UART_PORT, line, strlen(line));
    uart_write_bytes(CONFIG_VOLT_MESH_UART_PORT, "\n", 1);
    ESP_LOGI(TAG, "TX: %s", line);
}

void mesh_uart_send_status(void)
{
    volt_mesh_status_t st;
    app_state_snapshot_mesh(&st);
    char line[VOLT_MESH_MAX_LINE];
    if (volt_mesh_format_status(&st, line, sizeof(line)) > 0) {
        mesh_write_line(line);
    }
}

static void handle_line(const char *line)
{
    volt_mesh_cmd_t parsed;
    volt_mesh_err_t perr = volt_mesh_parse_command(line, s_pin, &parsed);
    if (perr == VOLT_MESH_IGNORED) return;

    char ack[VOLT_MESH_MAX_LINE];
    if (perr != VOLT_MESH_OK) {
        if (volt_mesh_format_ack(parsed.raw_cmd, perr, ack, sizeof(ack)) > 0) {
            mesh_write_line(ack);
        }
        return;
    }

    if (parsed.cmd == VOLT_CMD_SLEEP) {
        if (volt_mesh_format_ack("sleep", VOLT_MESH_OK, ack, sizeof(ack)) > 0) mesh_write_line(ack);
        car_bus_sleep();
        vTaskDelay(pdMS_TO_TICKS(200));
        esp_deep_sleep(300ULL * 1000000ULL);
    }

    esp_err_t err = car_bus_execute(parsed.cmd);
    volt_mesh_err_t aerr = VOLT_MESH_OK;
    if (err == ESP_ERR_TIMEOUT) aerr = VOLT_MESH_ERR_BUSY;
    else if (err != ESP_OK) aerr = VOLT_MESH_ERR_BUS;

    if (volt_mesh_format_ack(volt_cmd_name(parsed.cmd), aerr, ack, sizeof(ack)) > 0) {
        mesh_write_line(ack);
    }
    mesh_uart_send_status();
}

static void mesh_rx_task(void *arg)
{
    (void)arg;
    char line[128];
    size_t pos = 0;
    uint8_t ch = 0;
    for (;;) {
        int n = uart_read_bytes(CONFIG_VOLT_MESH_UART_PORT, &ch, 1, pdMS_TO_TICKS(500));
        if (n <= 0) continue;
        if (ch == '\r' || ch == '\n') {
            if (pos > 0) {
                line[pos] = '\0';
                ESP_LOGI(TAG, "RX: %s", line);
                handle_line(line);
                pos = 0;
            }
        } else if (pos + 1 < sizeof(line)) {
            line[pos++] = (char)ch;
        }
    }
}

esp_err_t mesh_uart_start(const char *mesh_pin)
{
    snprintf(s_pin, sizeof(s_pin), "%s", mesh_pin ? mesh_pin : "");
    uart_config_t cfg = {
        .baud_rate = CONFIG_VOLT_MESH_BAUD,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT
    };
    ESP_ERROR_CHECK(uart_driver_install(CONFIG_VOLT_MESH_UART_PORT, 1024, 512, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(CONFIG_VOLT_MESH_UART_PORT, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(CONFIG_VOLT_MESH_UART_PORT, CONFIG_VOLT_MESH_TX_GPIO,
                                 CONFIG_VOLT_MESH_RX_GPIO, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
    xTaskCreate(mesh_rx_task, "mesh_rx", 4096, NULL, 5, NULL);
    ESP_LOGI(TAG, "Meshtastic UART%d started (TX=%d RX=%d baud=%d)",
             CONFIG_VOLT_MESH_UART_PORT, CONFIG_VOLT_MESH_TX_GPIO,
             CONFIG_VOLT_MESH_RX_GPIO, CONFIG_VOLT_MESH_BAUD);
    return ESP_OK;
}

#else

esp_err_t mesh_uart_start(const char *mesh_pin)
{
    (void)mesh_pin;
    return ESP_ERR_NOT_SUPPORTED;
}
void mesh_uart_send_status(void) {}

#endif
