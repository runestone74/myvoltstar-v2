idf_component_register(
    SRCS "main.c" "app_state.c" "config_store.c" "power_adc.c"
         "swcan_twai.c" "stn_uart.c" "car_bus.c"
         "modem_lte.c" "net_wifi.c" "mqtt_bridge.c" "mesh_uart.c"
         "prov_portal.c"
    INCLUDE_DIRS "."
    REQUIRES volt_core nvs_flash esp_wifi esp_netif esp_event mqtt
             esp_http_server esp_adc driver esp_timer mbedtls lwip
)
