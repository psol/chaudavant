# SPDX-License-Identifier: MPL-2.0
#
# Firmware temporaire du ticket #17 : le journal sur une vraie carte microSD, et les incidents en flash.
cmake_minimum_required(VERSION 3.22)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../components")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(journal_trial)
