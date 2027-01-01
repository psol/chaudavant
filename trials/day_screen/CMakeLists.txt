# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #34 : l'écran du jour, avec les composants du produit, une prise et une horloge simulées.
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
set(EXTRA_COMPONENT_DIRS "../../components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Changer ce numéro à chaque livraison : sans commit, la version tirée de Git ne change pas.
set(PROJECT_VER "day-4")
project(day_screen)
