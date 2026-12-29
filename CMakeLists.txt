# SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.20)
project(driftwood VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

include(GNUInstallDirs)
include(CTest)

add_subdirectory(engine)
add_subdirectory(dictionaries)

option(DRIFTWOOD_KEYBOARD "Build the keyboard app (needs Qt 6)" ON)
if(DRIFTWOOD_KEYBOARD)
    add_subdirectory(app)
endif()
