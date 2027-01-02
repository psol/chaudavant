# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "screen.c" "targets.c" "ring.c" "lanes.c" "slots_around.c" "week.c" "center.c" "band.c"
                            "button.c" "sheet.c"
                            "logo.c" "dial.c" "dial_image.c"
                       INCLUDE_DIRS "include"
                       REQUIRES actions app paint
                       PRIV_REQUIRES local_time)
