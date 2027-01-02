# SPDX-License-Identifier: MPL-2.0
idf_component_register(SRCS "main_loop.c" "loop.c" "journal_note.c"
                       INCLUDE_DIRS "include"
                       REQUIRES actions app journal network screen
                       PRIV_REQUIRES clock freertos local_time)
