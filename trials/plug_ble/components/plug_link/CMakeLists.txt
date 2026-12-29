# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "plug_link.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES bt nvs_flash)
