set(CRCANY_SRC
../foss/crcany/crc.c
../foss/crcany/crc.h
../foss/crcany/crcdbl.c
../foss/crcany/crcdbl.h
../foss/crcany/model.c
../foss/crcany/model.h
)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_FLAGS "-g ${CMAKE_CXX_FLAGS}")
set(CMAKE_C_FLAGS "-g ${CMAKE_C_FLAGS}")
message(STATUS "CMAKE_CXX_FLAGS = ${CMAKE_CXX_FLAGS}")
message(STATUS "CMAKE_C_FLAGS = ${CMAKE_C_FLAGS}")
add_executable(testapp ${CRCANY_SRC} test.c)
