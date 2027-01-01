# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "plug_link.c" "plug_store.c" "plug_task.c"
                       INCLUDE_DIRS "include"
                       REQUIRES app plug
                       PRIV_REQUIRES bt nvs_flash freertos esp_timer clock local_time main_loop)
