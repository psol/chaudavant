# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #7 : à quelle vitesse l'écran du M5Paper suit-il un geste ?
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(screen_speed)
