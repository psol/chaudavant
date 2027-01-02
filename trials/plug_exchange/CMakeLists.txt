# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire des tickets #18 et #19 : les échanges avec la vraie prise et les composants du produit.
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
set(EXTRA_COMPONENT_DIRS "../../components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# Changer ce numéro à chaque livraison : sans commit, la version tirée de Git ne change pas.
set(PROJECT_VER "exchange-10")
project(plug_exchange)
