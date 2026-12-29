# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #5 : la prise se pilote-t-elle en Bluetooth, WiFi coupé ?
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(plug_ble)
