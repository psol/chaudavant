# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "paper.c" "paper_screen.c" "paper_touch.c" "paper_wheel.c" "it8951.c"
                            "panel_rows.c"
                       INCLUDE_DIRS "include"
                       REQUIRES paint esp_driver_gpio esp_driver_spi
                       PRIV_REQUIRES esp_driver_i2c esp_timer nvs_flash)
