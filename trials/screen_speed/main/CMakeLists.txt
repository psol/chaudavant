# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c" "bench.c" "epd.c" "text.c" "touch.c" "trial.c"
                       PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_spi esp_timer nvs_flash)
