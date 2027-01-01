# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c"
                       PRIV_REQUIRES m5paper nvs_flash esp_timer esp_adc esp_driver_gpio
                                     esp_driver_i2c esp_driver_uart)
