# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "journal.c" "journal_event.c" "journal_files.c"
                       INCLUDE_DIRS "include"
                       REQUIRES slots esp_driver_gpio esp_driver_spi
                       PRIV_REQUIRES local_time fatfs esp_driver_sdspi sdmmc esp_timer)
