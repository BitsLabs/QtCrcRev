cmake_minimum_required(VERSION 3.5)
set(CMAKE_DISABLE_SOURCE_CHANGES ON)
set(CMAKE_DISABLE_IN_SOURCE_BUILD ON)

project(SumX C CXX)

# An empty build type means no optimization at all, which makes the CRC finder
# several times slower. Default to Release unless a type was given.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type (Debug, Release, RelWithDebInfo, MinSizeRel)" FORCE)
    message(STATUS "No build type given, defaulting to ${CMAKE_BUILD_TYPE}")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Get the latest abbreviated commit hash of the working branch
execute_process(
    COMMAND git log -1 --format=%h -- ${CMAKE_CURRENT_SOURCE_DIR}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

set (PRODUCT_VERSION_MAJOR 2)
set (PRODUCT_VERSION_MINOR 0)
set (PRODUCT_VERSION_PATCH 1)
set (PRODUCT_VERSION_BUILD  ${GIT_COMMIT_HASH})
set (PRODUCT_VERSION_STRING ${PRODUCT_VERSION_MAJOR}.${PRODUCT_VERSION_MINOR}.${PRODUCT_VERSION_PATCH}.${PRODUCT_VERSION_BUILD})
set (PRODUCT_VERSION_NUMBER ${PRODUCT_VERSION_MAJOR}${PRODUCT_VERSION_MINOR}${PRODUCT_VERSION_PATCH}${PRODUCT_VERSION_BUILD})

# Global settings
set(GLOBAL_OUTPUT_PATH ${PROJECT_BINARY_DIR}/bin)
set(CMAKE_INSTALL_PREFIX ${PROJECT_BINARY_DIR}/install)
set(BUILD_ROOT ${CMAKE_CURRENT_SOURCE_DIR})

# Sets global output directory for single configuration
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${GLOBAL_OUTPUT_PATH})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${GLOBAL_OUTPUT_PATH})
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${GLOBAL_OUTPUT_PATH})

# Sets global output directory for sub-configurations (msvc, mingw)
foreach(OUTPUTCONFIG ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${OUTPUTCONFIG} OUTPUTCONFIG)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${GLOBAL_OUTPUT_PATH})
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${GLOBAL_OUTPUT_PATH})
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY_${OUTPUTCONFIG} ${GLOBAL_OUTPUT_PATH})
endforeach(OUTPUTCONFIG CMAKE_CONFIGURATION_TYPES)

# get the timestamps for build info
string(TIMESTAMP CURRENT_YEAR %Y)
string(TIMESTAMP PRODUCT_BUILD_TIME %Y-%m-%d,%H:%M:%S)

# predefine the product information
set(PRODUCT_COMPANY_NAME_FULL   "TuringByte Inc.")
set(PRODUCT_COMPANY_NAME_SHORT  "turingbyte")
set(PRODUCT_COMPANY_DOMAIN      "www.turingbyte.com")
set(PRODUCT_LEGAL_COPYRIGHT     "Copyright 2008-${CURRENT_YEAR} TuringByte Inc.")
set(PRODUCT_PRODUCT_NAME        "SumX")
set(PRODUCT_PRODUCT_VERSION     ${PRODUCT_VERSION_STRING})


# Get the latest abbreviated commit hash of the working branch
execute_process(
    COMMAND git log -1 --format=%h -- ${CMAKE_CURRENT_SOURCE_DIR}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

# get the build info
if(DEFINED ENV{build_platform})
   set(BUILD_PLATFORM   "build platform, Win32 or x64" CACHE STRING $ENV{build_platform})
else()
    message(STATUS "Environment variable build_platform is not defined")
    if(CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(BUILD_PLATFORM "x64" CACHE STRING "build platform: win32 or x64")
    else()
        set(BUILD_PLATFORM "win32" CACHE STRING "build platform: win32 or x64")
    endif()
endif()

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()
message(STATUS "Build platform is ${BUILD_PLATFORM}")
message(STATUS "CMAKE_BUILD_TYPE is ${CMAKE_BUILD_TYPE}")

string(TOLOWER ${BUILD_PLATFORM} BUILD_PLATFORM_LOWER)
string(TOLOWER ${CMAKE_BUILD_TYPE} BUILD_TYPE_LOWER)

if( (${BUILD_PLATFORM_LOWER} STREQUAL win32) OR (CMAKE_SIZEOF_VOID_P EQUAL 4) )
    set(SYSTEM_PLATFORM_BITS "32 bit")
else()
    set(SYSTEM_PLATFORM_BITS "64 bit")
endif()

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/version.h.in
    ${CMAKE_BINARY_DIR}/version.h
)

# enable custom build preprocessor
list(APPEND SUMX_COMPILE_DEFINITIONS BUILD_SUMX)
list(APPEND SUMX_COMPILE_DEFINITIONS OPTZ)
list(APPEND SUMX_COMPILE_DEFINITIONS DEBUG_LEVEL=spdlog::level::trace)
list(APPEND SUMX_COMPILE_DEFINITIONS LOG_LEVEL=spdlog::level::debug)
if(WIN32)
    list(APPEND SUMX_COMPILE_DEFINITIONS _CRT_SECURE_NO_WARNINGS)
endif()

#spdlogger
find_package(spdlog 1.2.0 REQUIRED)
list(APPEND SUMX_INCLUDE_DIRECTORIES ${spdlog_INCLUDE_DIRS})

#Find boost
find_package(Boost 1.67.0 REQUIRED)
list(APPEND SUMX_INCLUDE_DIRECTORIES ${Boost_INCLUDE_DIRS})
if(Boost_FOUND)
    list(APPEND SUMX_COMPILE_DEFINITIONS USE_BOOST_128BIT)
endif()

# Find the QtWidgets and other library
find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(Qt6 REQUIRED COMPONENTS Core)
find_package(Qt6 REQUIRED COMPONENTS Concurrent)

# Instruct CMake to run moc automatically when needed.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# generate ui forms into header files
qt6_wrap_ui(UIS_HDRS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/mainwindow.ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/wipdialog.ui
)

# Add the include directories for the Qt 5 Widgets module to
# the compile lines.
list(APPEND SUMX_INCLUDE_DIRECTORIES ${Qt6Widgets_INCLUDE_DIRS})
list(APPEND SUMX_INCLUDE_DIRECTORIES ${Qt6Concurrent_INCLUDE_DIRS})

list(APPEND SUMX_INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/src)
list(APPEND SUMX_INCLUDE_DIRECTORIES ${CMAKE_BINARY_DIR})

# Use the compile definitions defined in the Qt 5 Widgets module
list(APPEND SUMX_COMPILE_DEFINITIONS ${Qt6Widgets_DEFINITIONS})
list(APPEND SUMX_COMPILE_DEFINITIONS ${Qt6Concurrent_DEFINITIONS})

# Add compiler flags for building executables (-fPIE)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${Qt6Widgets_EXECUTABLE_COMPILE_FLAGS}")

#create macro for short file names
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -D__FILENAME__='\"$(notdir $(basename $(filter %.cpp %.c, $(abspath $<))))\"'")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -D__FILENAME__='\"$(notdir $(basename $(filter %.c, $(abspath $<))))\"'")

# define log level

if(NOT DEFINED SRC_FILES)
    FILE(GLOB_RECURSE SRC_FILES ${CMAKE_CURRENT_LIST_DIR}/src/*.cpp)
endif()

if(NOT DEFINED HEADER_FILES)
    FILE(GLOB_RECURSE HEADER_FILES ${CMAKE_CURRENT_LIST_DIR}/src/*.h)
endif()

if(NOT DEFINED QRC_FILES)
    FILE(GLOB_RECURSE QRC_FILES ${CMAKE_CURRENT_LIST_DIR}/src/*.qrc)
endif()

# foss project codes
set(CRCANY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/foss/crcany)
list(APPEND SUMX_INCLUDE_DIRECTORIES ${CRCANY_DIR})
set(CRCANY_SRC_FILES
    ${CRCANY_DIR}/crc.c
    ${CRCANY_DIR}/crcdbl.c
    ${CRCANY_DIR}/crcgen.c
    ${CRCANY_DIR}/model.c
)
set(CRCANY_HDR_FILES
    ${CRCANY_DIR}/crc.h
    ${CRCANY_DIR}/crcdbl.h
    ${CRCANY_DIR}/crcgen.h
    ${CRCANY_DIR}/model.h
)

if(WIN32)
    set(GUI_TYPE WIN32)
elseif(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0)
    set(GUI_TYPE MACOSX_BUNDLE)
endif()

# keep the CRC reverse-engineering engine fast even in Debug builds
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/src/crc_reveng.cpp
        PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
endif()

# add target now
add_executable(${PROJECT_NAME} ${GUI_TYPE}
    ${SRC_FILES}
    ${HEADER_FILES}
    ${QRC_FILES}
    ${UIS_HDRS}
    ${CRCANY_SRC_FILES}
    ${CRCANY_HDR_FILES}
)

target_compile_definitions(${PROJECT_NAME} PRIVATE ${SUMX_COMPILE_DEFINITIONS})
target_compile_options(${PROJECT_NAME} PRIVATE
     $<$<OR:$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>,$<CXX_COMPILER_ID:GNU>>:
          -Wall -Wextra -Werror>
     $<$<CXX_COMPILER_ID:MSVC>:
          /W4>)
target_include_directories(${PROJECT_NAME} PRIVATE ${SUMX_INCLUDE_DIRECTORIES})
#Link the executable to the Qt 5 widgets library.
target_link_libraries(${PROJECT_NAME} PRIVATE Qt6::Core Qt6::Widgets Qt6::Concurrent spdlog::spdlog)

# Headless integration test of the CRC finder GUI (not built by default):
#   cmake --build <build-dir> --target cf_gui_test
#   QT_QPA_PLATFORM=offscreen XDG_CONFIG_HOME=$(mktemp -d) <build-dir>/bin/cf_gui_test
set(GUI_TEST_SRC_FILES ${SRC_FILES})
list(FILTER GUI_TEST_SRC_FILES EXCLUDE REGEX ".*/src/main\\.cpp$")
add_executable(cf_gui_test EXCLUDE_FROM_ALL
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/cf_gui_test.cpp
    ${GUI_TEST_SRC_FILES}
    ${HEADER_FILES}
    ${QRC_FILES}
    ${UIS_HDRS}
    ${CRCANY_SRC_FILES}
    ${CRCANY_HDR_FILES}
)
target_compile_definitions(cf_gui_test PRIVATE ${SUMX_COMPILE_DEFINITIONS})
target_include_directories(cf_gui_test PRIVATE ${SUMX_INCLUDE_DIRECTORIES})
target_link_libraries(cf_gui_test PRIVATE Qt6::Core Qt6::Widgets Qt6::Concurrent spdlog::spdlog)

