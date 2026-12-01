cmake_minimum_required(VERSION 3.20)

project(BaconZero C ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(BZERO_PLATFORM "host" CACHE STRING "BaconZero platform: host or nrf52840")
set_property(CACHE BZERO_PLATFORM PROPERTY STRINGS host nrf52840)

set(BZERO_BOARD "" CACHE STRING "BaconZero hardware board")
set_property(CACHE BZERO_BOARD PROPERTY STRINGS nice_nano_v2)

option(BZERO_BUILD_TESTS "Build BaconZero smoke tests" ON)

if(BZERO_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(firmware)
