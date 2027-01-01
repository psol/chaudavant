# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "plug_dialog.c" "plug_command.c"
                       INCLUDE_DIRS "include"
                       REQUIRES actions plug
                       PRIV_REQUIRES console main_loop network_entry plug_task)
