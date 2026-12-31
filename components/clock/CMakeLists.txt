# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "clock_check.c" "rtc_registers.c" "controller_clock.c"
                       INCLUDE_DIRS "include"
                       REQUIRES slots network esp_driver_i2c
                       PRIV_REQUIRES local_time log)
