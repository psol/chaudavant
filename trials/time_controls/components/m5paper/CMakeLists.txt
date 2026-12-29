# SPDX-License-Identifier: MPL-2.0
#
# Écran, toucher et police du firmware temporaire screen_speed, repris sans copie.
set(shared "../../../screen_speed/main")
idf_component_register(SRCS "${shared}/epd.c" "${shared}/text.c" "${shared}/touch.c"
                       INCLUDE_DIRS "${shared}"
                       PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_spi esp_timer
                                     nvs_flash)
