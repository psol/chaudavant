# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "slots.c" "program.c" "schedule.c" "plug_record.c" "plug_check.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES local_time)
