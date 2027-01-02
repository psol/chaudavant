# SPDX-License-Identifier: MPL-2.0
if(IDF_TARGET STREQUAL "esp32")
    set(display_source "display_paper.c")
    set(display_components paper screen)
else()
    set(display_source "display_none.c")
endif()
idf_component_register(SRCS "main.c" "web.c" "${display_source}"
                       PRIV_REQUIRES app paint main_loop journal plug_task plug_entry network_entry saved_state slot_console clock local_time
                                     console esp_event esp_http_server esp_netif esp_wifi esp_timer nvs_flash ${display_components})
