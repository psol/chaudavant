# SPDX-License-Identifier: MPL-2.0
set(sources "main.c")
if(IDF_TARGET STREQUAL "esp32")
    # M5Paper : le pilote d'essai de l'écran, qui partage le bus de la carte.
    list(APPEND sources "../../screen_speed/main/epd.c")
endif()
idf_component_register(SRCS ${sources}
                       INCLUDE_DIRS "." "../../screen_speed/main"
                       PRIV_REQUIRES journal local_time slots esp_timer joltwallet__littlefs esp_driver_gpio esp_driver_spi)
