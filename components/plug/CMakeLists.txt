# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "plug_commands.c" "plug_exchange.c" "provisioning.c"
                       INCLUDE_DIRS "include"
                       REQUIRES actions app slots clock journal
                       PRIV_REQUIRES local_time)
