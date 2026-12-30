# SPDX-FileCopyrightText: 2024 Nicolai Electronics
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.10)
# The port kit, and of esp32ste and esp32emu only what an ST needs: the
# submodules are used as they are.
set(EMU ${CMAKE_CURRENT_LIST_DIR}/external/esp32emu/components)
set(EXTRA_COMPONENT_DIRS
	${CMAKE_CURRENT_LIST_DIR}/port-kit/components
	${CMAKE_CURRENT_LIST_DIR}/external/esp32ste/components/atari_st
	${EMU}/musashi ${EMU}/emudbg ${EMU}/diskspace ${EMU}/z8530 ${EMU}/am7990)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(application)
