# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "line_input.c" "network_dialog.c" "network_command.c"
                       INCLUDE_DIRS "include"
                       REQUIRES network
                       PRIV_REQUIRES console local_time)
