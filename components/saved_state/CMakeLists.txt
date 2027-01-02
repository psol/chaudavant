# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "saved_state.c" "saved_state_store.c"
                       INCLUDE_DIRS "include"
                       REQUIRES app
                       PRIV_REQUIRES nvs_flash)
