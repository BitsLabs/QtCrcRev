cmake_minimum_required(VERSION 3.5)
set(CMAKE_DISABLE_SOURCE_CHANGES ON)
set(CMAKE_DISABLE_IN_SOURCE_BUILD ON)

project(SumX C CXX)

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
set(PRODUCT_COMPANY_NAME_FULL   "Cenozech Inc.")
set(PRODUCT_COMPANY_NAME_SHORT  "Cenozech")
set(PRODUCT_COMPANY_DOMAIN      "www.cenozech.com")
set(PRODUCT_LEGAL_COPYRIGHT     "Copyright 2008-${CURRENT_YEAR} Cenozech Inc.")
set(PRODUCT_PRODUCT_NAME        "SumX")
set(PRODUCT_PRODUCT_VERSION     ${PRODUCT_VERSION_STRING})


# Get the latest abbreviated commit hash of the working branch
execute_process(
    COMMAND git log -1 --format=%h -- ${CMAKE_CURRENT_SOURCE_DIR}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
)

# use C++11 syntax
set (CMAKE_CXX_STANDARD 17)
#set(CMAKE_POSITION_INDEPENDENT_CODE ON)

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
add_definitions(-DBUILD_SUMX)
add_definitions(-DOPTZ)
add_definitions(-DDEBUG_LEVEL=spdlog::level::trace)
if(WIN32)
    add_definitions(-D_CRT_SECURE_NO_WARNINGS)
endif()


#Find spdlog
find_package(PkgConfig REQUIRED)
pkg_check_modules(SPDLOG REQUIRED spdlog>=1.2.0)
include_directories(${SPDLOG_INCLUDEDIR})

#Find boost
find_package(Boost 1.67.0 REQUIRED)
INCLUDE_DIRECTORIES(${Boost_INCLUDE_DIRS})
if(Boost_FOUND)
    add_definitions(-DUSE_BOOST_128BIT)
endif()

# Find the QtWidgets and other library
find_package(Qt5Core REQUIRED)
find_package(Qt5Widgets REQUIRED)
find_package(Qt5Concurrent REQUIRED)

# Instruct CMake to run moc automatically when needed.
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# generate ui forms into header files
qt5_wrap_ui(UIS_HDRS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/mainwindow.ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crclookuptabledialog.ui
    ${CMAKE_CURRENT_SOURCE_DIR}/src/workinprogressdialog.ui
)

# Add the include directories for the Qt 5 Widgets module to
# the compile lines.
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/src)
include_directories(${CMAKE_BINARY_DIR})
include_directories(${Qt5Widgets_INCLUDE_DIRS})
include_directories(${Qt5Concurrent_INCLUDE_DIRS})

# Use the compile definitions defined in the Qt 5 Widgets module
add_definitions(${Qt5Widgets_DEFINITIONS})
add_definitions(${Qt5Concurrent_DEFINITIONS})

# Add compiler flags for building executables (-fPIE)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} ${Qt5Widgets_EXECUTABLE_COMPILE_FLAGS}")

#create macro for short file names
if(NOT WIN32)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -D__FILENAME__='\"$(notdir $(basename $(filter %.cpp %.c, $(abspath $<))))\"'")
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -D__FILENAME__='\"$(notdir $(basename $(filter %.c, $(abspath $<))))\"'")
endif()

# define log level
add_definitions(-DLOG_LEVEL=spdlog::level::debug)

# collect all source files
set(SRC_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crccalctab.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/logger.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crcsolver.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crcworker.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crclookuptabledialog.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/mainwindow.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crcfindertab.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crc_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/resource.qrc
    ${CMAKE_CURRENT_SOURCE_DIR}/src/hdlen.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/workinprogressdialog.cpp
)

# collect all header files
set(HEADER_FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crccalctab.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crcsolver.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crcworker.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crclookuptabledialog.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/mainwindow.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crcfindertab.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/crc_utils.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/stylesheet.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/tooltips.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/settingkeys.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/logger.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/constants.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/error_code.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/workinprogressdialog.h
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common_defs.h
)

# foss project codes
set(CRCANY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/foss/crcany)
INCLUDE_DIRECTORIES(${CRCANY_DIR})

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
    set(GUI_TYPE MACOSX_BUNDLE)
endif()

# add target now
add_executable(${PROJECT_NAME} ${GUI_TYPE}
    ${SRC_FILES}
    ${HEADER_FILES}
    ${UIS_HDRS}
    ${CRCANY_SRC_FILES}
    ${CRCANY_HDR_FILES}
)

#Link the executable to the Qt 5 widgets library.
target_link_libraries(${PROJECT_NAME} Qt5::Widgets Qt5::Concurrent)

if(WIN32)
    ## define required dlls from Qt
    if("${BUILD_PLATFORM_LOWER}" STREQUAL "win32")
        if(DEFINED ENV{QT5_X86_PATH})
            set(QT5_INSTALL_PATH $ENV{QT5_X86_PATH})
        else()
            message(FATAL_ERROR "Environment variable QT5_X86_PATH is not defined")
        endif()
    elseif ("${BUILD_PLATFORM_LOWER}" STREQUAL "x64")
        if(DEFINED ENV{QT5_X64_PATH})
            set(QT5_INSTALL_PATH $ENV{QT5_X64_PATH})
        else()
            message(FATAL_ERROR "Environment variable QT5_X64_PATH is not defined")
        endif()
    else()
            message(FATAL_ERROR "Invalid BUILD_PLATFORM: ${BUILD_PLATFORM}")
    endif()

    if("${BUILD_TYPE_LOWER}" STREQUAL "debug")
        set(QT5CORE_DLL Qt5Cored.dll)
        set(Qt5GUI_DLL Qt5Guid.dll)
        set(Qt5WIDGETS_DLL Qt5Widgetsd.dll)
        set(Qt5NETWORK_DLL Qt5Networkd.dll)
        set(QWINDOWS_DLL qwindowsd.dll)
    else()
        set(QT5CORE_DLL Qt5Core.dll)
        set(Qt5GUI_DLL Qt5Gui.dll)
        set(Qt5WIDGETS_DLL Qt5Widgets.dll)
        set(Qt5NETWORK_DLL Qt5Network.dll)
        set(QWINDOWS_DLL qwindows.dll)
    endif()


    ##### find all the required dlls from Qt and copy them to bin folder
    set(QT5DLLS)
    find_file(QT5COREDLL NAMES ${QT5CORE_DLL}
              HINTS ${QT5_INSTALL_PATH}/bin)
    if(DEFINED QT5COREDLL-NOTFOUND)
    message(FATAL_ERROR "cannot find ${QT5CORE_DLL},make sure QT5_X86_PATH or QT5_X64_PATH is set correctly!")
    endif()
    list( APPEND QT5DLLS ${QT5COREDLL})

    find_file(Qt5GUIDLL NAMES ${Qt5GUI_DLL}
              HINTS ${QT5_INSTALL_PATH}/bin)
    if(DEFINED Qt5GUIDLL-NOTFOUND)
    message(FATAL_ERROR "cannot find ${Qt5GUI_DLL},make sure QT5_X86_PATH or QT5_X64_PATH is set correctly!")
    endif()
    list( APPEND QT5DLLS ${Qt5GUIDLL})


    find_file(Qt5WIDGETSDLL NAMES ${Qt5WIDGETS_DLL}
              HINTS ${QT5_INSTALL_PATH}/bin)
    if(DEFINED Qt5WIDGETSDLL-NOTFOUND)
    message(FATAL_ERROR "cannot find ${Qt5WIDGETS_DLL},make sure QT5_X86_PATH or QT5_X64_PATH is set correctly!")
    endif()
    list( APPEND QT5DLLS ${Qt5WIDGETSDLL})

    find_file(Qt5NETWORKDLL NAMES ${Qt5NETWORK_DLL}
              HINTS ${QT5_INSTALL_PATH}/bin)
    if(DEFINED Qt5NETWORKDLL-NOTFOUND)
    message(FATAL_ERROR "cannot find ${Qt5NETWORK_DLL},make sure QT5_X86_PATH or QT5_X64_PATH is set correctly!")
    endif()
    list( APPEND QT5DLLS ${Qt5NETWORKDLL})

    find_file(QWINDOWSDLL NAMES ${QWINDOWS_DLL}
              HINTS ${QT5_INSTALL_PATH}/plugins/platforms)
    if(DEFINED QWINDOWSDLL-NOTFOUND)
    message(FATAL_ERROR "cannot find ${QWINDOWS_DLL},make sure QT5_X86_PATH or QT5_X64_PATH is set correctly!")
    endif()

    add_custom_command(TARGET ${PROJECT_NAME}
                       POST_BUILD
                       COMMAND ${CMAKE_COMMAND} -E copy ${QT5DLLS} ${GLOBAL_OUTPUT_PATH}
                       COMMAND ${CMAKE_COMMAND} -E make_directory ${GLOBAL_OUTPUT_PATH}/platforms
                       COMMAND ${CMAKE_COMMAND} -E copy ${QWINDOWSDLL} ${GLOBAL_OUTPUT_PATH}/platforms
    )
endif(WIN32)

if(NOT WIN32)
# add_subdirectory(foss)
endif()

#if("${BUILD_TYPE_LOWER}" STREQUAL "debug")
    add_subdirectory(tests)
#endif()
