# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "app_state.c" "derived.c" "history.c" "transition.c" "view.c" "deadline.c"
                       INCLUDE_DIRS "include"
                       REQUIRES actions slots clock
                       PRIV_REQUIRES local_time)
