# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #16 : le contrôleur se met-il à l'heure, et la garde-t-il ?
cmake_minimum_required(VERSION 3.22)
# Les composants du produit, sans copie.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../components")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(controller_clock)
