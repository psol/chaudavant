# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire : de combien dérive l'horloge RTC externe du M5Paper ?
cmake_minimum_required(VERSION 3.22)
# L'écran est celui du ticket #7, repris sans copie.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../time_controls/components")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(rtc_drift)
