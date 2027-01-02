# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire des tickets #34 à #37 : l'écran du jour, le cadran, l'enregistrement d'un changement et la feuille, avec les composants du produit, une prise et une horloge simulées.
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
set(EXTRA_COMPONENT_DIRS "../../components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Changer ce numéro à chaque livraison : sans commit, la version tirée de Git ne change pas.
set(PROJECT_VER "day-16")
project(day_screen)
