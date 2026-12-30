# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #11 : le Bluetooth essayé sur le Metro marche-t-il sur le M5Paper ?
cmake_minimum_required(VERSION 3.22)
# La liaison Bluetooth est celle du ticket #5, l'écran celui du ticket #7, repris sans copie.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../plug_ble/components"
                         "${CMAKE_CURRENT_LIST_DIR}/../time_controls/components")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(plug_paper)
