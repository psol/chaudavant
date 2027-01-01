# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire des tickets #34 à #36 : l'écran du jour, le cadran et l'enregistrement d'un changement, avec les composants du produit, une prise et une horloge simulées.
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
set(EXTRA_COMPONENT_DIRS "../../components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Changer ce numéro à chaque livraison : sans commit, la version tirée de Git ne change pas.
set(PROJECT_VER "day-14")
project(day_screen)
