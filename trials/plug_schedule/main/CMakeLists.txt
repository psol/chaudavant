# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main.c" "network.c" "trial.c"
                       PRIV_REQUIRES plug_link console nvs_flash esp_timer esp_wifi esp_netif
                                     esp_event esp_http_server)
