# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c" "fake_plug.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES console main_loop journal paper local_time esp_timer nvs_flash)
