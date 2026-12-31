idf_component_register(SRCS "main.c" "net.c" "console.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES has_core mqtt nvs_flash esp_wifi esp_netif esp_event esp_timer
                                     console esp_driver_uart esp_driver_usb_serial_jtag)
