# SPDX-FileCopyrightText: 2026 BitsLabs LLC
# SPDX-License-Identifier: AGPL-3.0-or-later

cmake_minimum_required(VERSION 3.16)
project(QtCrcRev VERSION 2.0.1 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(Boost 1.67 REQUIRED)
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)

add_library(crcany STATIC
    foss/crcany/crc.c foss/crcany/crcdbl.c foss/crcany/crcgen.c foss/crcany/model.c)
target_include_directories(crcany PUBLIC foss/crcany)

add_library(crc_reveng STATIC src/crc_reveng.cpp)
target_include_directories(crc_reveng PUBLIC src)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(crc_reveng PRIVATE "$<$<CONFIG:Debug>:-O2>")
endif()

file(GLOB models CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/models/*.json")
add_custom_command(OUTPUT presets.h
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/generate_presets.py"
            "${PROJECT_SOURCE_DIR}/models" "${PROJECT_BINARY_DIR}/presets.h"
    DEPENDS generate_presets.py ${models}
    VERBATIM)
configure_file(src/version.h.in version.h @ONLY)

add_library(crc_gui STATIC
    src/crc_utils.cpp src/crccalctab.cpp src/crcfindertab.cpp src/crcsolver.cpp
    src/mainwindow.cpp src/mainwindow.ui src/mw_crccalc.cpp src/mw_crcfinder.cpp
    src/wipdialog.cpp src/wipdialog.ui "${PROJECT_BINARY_DIR}/presets.h")
set_target_properties(crc_gui PROPERTIES AUTOMOC ON AUTOUIC ON)
target_include_directories(crc_gui PUBLIC "${PROJECT_BINARY_DIR}")
target_link_libraries(crc_gui PUBLIC crc_reveng crcany Boost::boost Qt6::Widgets)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(crc_gui PRIVATE -Wall -Wextra)
endif()

add_executable(QtCrcRev WIN32 MACOSX_BUNDLE src/main.cpp)
target_link_libraries(QtCrcRev PRIVATE crc_gui)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
