# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #9 : quel geste règle le mieux une heure sur le M5Paper ?
cmake_minimum_required(VERSION 3.22)
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(time_controls)
