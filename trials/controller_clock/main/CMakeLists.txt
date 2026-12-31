# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c"
                       PRIV_REQUIRES clock network_entry local_time console nvs_flash
                                     esp_driver_i2c esp_driver_gpio esp_timer)
