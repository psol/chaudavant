# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "network.c" "network_failure.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES esp_wifi esp_netif esp_event esp_timer nvs_flash local_time)
