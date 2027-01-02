# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "slot_dialog.c" "slot_command.c"
                       INCLUDE_DIRS "include"
                       REQUIRES slot_entry
                       PRIV_REQUIRES console main_loop network_entry)
