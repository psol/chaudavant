# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c" "trial.c"
                       PRIV_REQUIRES plug_link m5paper nvs_flash esp_timer esp_driver_gpio)
