# SPDX-License-Identifier: MPL-2.0
# Le suivi par le WiFi de la maison est celui de plug_schedule.
set(network_dir "../../plug_schedule/main")
idf_component_register(SRCS "main.c" "plug_http.c" "${network_dir}/network.c"
                       INCLUDE_DIRS "." "${network_dir}"
                       PRIV_REQUIRES plug_link console nvs_flash esp_wifi esp_netif esp_event
                                     esp_http_client esp_http_server esp_timer)
