# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #8 : quelle présentation convient le mieux sur le M5Paper ?
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
set(EXTRA_COMPONENT_DIRS "../time_controls/components" "../../components/actions")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Changer ce numéro à chaque livraison : sans commit, la version tirée de Git ne change pas.
set(PROJECT_VER "queue-2")
project(screen_layouts)
