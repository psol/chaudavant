# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #6 : la prise exécute-t-elle ses tâches sans serveur de temps ?
cmake_minimum_required(VERSION 3.22)
# La liaison Bluetooth est celle du ticket #5.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../plug_ble/components")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(plug_schedule)
