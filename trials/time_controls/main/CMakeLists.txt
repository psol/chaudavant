# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c" "canvas.c" "gesture.c"
                       PRIV_REQUIRES m5paper esp_driver_gpio esp_timer)
