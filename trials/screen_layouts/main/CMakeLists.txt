# SPDX-License-Identifier: MPL-2.0
#
# Les gestes viennent du firmware temporaire time_controls, repris sans copie.
set(gestures "../../time_controls/main")
idf_component_register(SRCS "main.c" "view.c" "plan.c" "paint.c" "cat.c"
                            "../third_party/inter/font_inter.c" "../third_party/dm_sans/font_dm_sans.c"
                            "${gestures}/gesture.c"
                       INCLUDE_DIRS "." "${gestures}"
                       PRIV_REQUIRES actions m5paper esp_driver_gpio esp_timer)
