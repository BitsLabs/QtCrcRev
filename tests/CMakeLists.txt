# SPDX-FileCopyrightText: 2026 BitsLabs LLC
# SPDX-License-Identifier: AGPL-3.0-or-later

add_executable(reveng_test reveng_test.cpp)
target_link_libraries(reveng_test PRIVATE crc_reveng crcany)
add_test(NAME reveng COMMAND reveng_test)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_executable(web_native_test ../web/tests/native_test.cpp ../web/wasm/crc_wasm.cpp)
    target_link_libraries(web_native_test PRIVATE crc_reveng)
    add_test(NAME web_native COMMAND web_native_test)
endif()

add_executable(cf_gui_test cf_gui_test.cpp)
target_link_libraries(cf_gui_test PRIVATE crc_gui)
add_test(NAME cf_gui COMMAND cf_gui_test)
set_tests_properties(cf_gui PROPERTIES TIMEOUT 240
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/config")

add_executable(calculator_test calculator_test.cpp)
target_link_libraries(calculator_test PRIVATE crc_gui)
if(UNIX AND NOT CMAKE_CROSSCOMPILING AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_test(NAME calculator COMMAND calculator_test "${CMAKE_C_COMPILER}")
else()
    add_test(NAME calculator COMMAND calculator_test)
endif()
