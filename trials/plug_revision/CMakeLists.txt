# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #22 : compteur et syntaxe de la programmation de la prise.
cmake_minimum_required(VERSION 3.22)
# La liaison Bluetooth est celle du ticket #5, l'écran celui du ticket #7, repris sans copie.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../plug_ble/components"
                         "${CMAKE_CURRENT_LIST_DIR}/../time_controls/components")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(plug_revision)
