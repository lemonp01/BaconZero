set(BZERO_COMMON_SOURCES
    app/src/app.c
    app/ui/src/ui.c
    app/radio/src/radio_manager.c
    app/infrared/src/infrared_app.c
    app/rfid/src/rfid_app.c
    app/power/src/power_manager.c
    services/src/event.c
    services/src/log.c
    platform/src/spi.c
    drivers/nrf24/src/nrf24.c
    drivers/cc1101/src/cc1101.c
    drivers/infrared/src/ir.c
    drivers/rfid/src/rfid.c
)

add_library(baconzero_firmware STATIC ${BZERO_COMMON_SOURCES})

target_include_directories(baconzero_firmware
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/app/include
        ${CMAKE_CURRENT_SOURCE_DIR}/app/ui/include
        ${CMAKE_CURRENT_SOURCE_DIR}/app/radio/include
        ${CMAKE_CURRENT_SOURCE_DIR}/app/infrared/include
        ${CMAKE_CURRENT_SOURCE_DIR}/app/rfid/include
        ${CMAKE_CURRENT_SOURCE_DIR}/app/power/include
        ${CMAKE_CURRENT_SOURCE_DIR}/services/include
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/include
        ${CMAKE_CURRENT_SOURCE_DIR}/drivers/nrf24/include
        ${CMAKE_CURRENT_SOURCE_DIR}/drivers/cc1101/include
        ${CMAKE_CURRENT_SOURCE_DIR}/drivers/infrared/include
        ${CMAKE_CURRENT_SOURCE_DIR}/drivers/rfid/include
        ${CMAKE_CURRENT_SOURCE_DIR}/config
)

if(MSVC)
    target_compile_options(baconzero_firmware PRIVATE /W4)
else()
    target_compile_options(baconzero_firmware PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BZERO_PLATFORM STREQUAL "host")
    target_sources(baconzero_firmware
        PRIVATE
            platform/host/src/gpio_host.c
            platform/host/src/log_host.c
            platform/host/src/time_host.c
            platform/host/src/spi_emulator.c
    )
    target_include_directories(baconzero_firmware
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/platform/host/include
    )
    target_compile_definitions(baconzero_firmware PUBLIC BZERO_PLATFORM_HOST=1)

    add_executable(baconzero_host_smoke app/src/main.c)
    target_link_libraries(baconzero_host_smoke PRIVATE baconzero_firmware)
elseif(BZERO_PLATFORM STREQUAL "nrf52840")
    if(NOT BZERO_BOARD STREQUAL "nice_nano_v2")
        message(FATAL_ERROR "The nRF52840 build currently supports BZERO_BOARD=nice_nano_v2 only.")
    endif()

    if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU" OR NOT CMAKE_CROSSCOMPILING)
        message(FATAL_ERROR "Use the nice-nano preset so the ARM GNU toolchain file is loaded before project().")
    endif()

    include(FetchContent)

    add_library(freertos_config INTERFACE)
    target_include_directories(freertos_config SYSTEM INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/nrf52840/config
    )

    set(FREERTOS_PORT "GCC_ARM_CM4F" CACHE STRING "" FORCE)
    set(FREERTOS_HEAP "4" CACHE STRING "" FORCE)
    FetchContent_Declare(
        freertos_kernel
        GIT_REPOSITORY https://github.com/FreeRTOS/FreeRTOS-Kernel.git
        GIT_TAG 9b777ae5c5b8e9e456065a00294d1e5f5f9facf5
        GIT_PROGRESS TRUE
    )
    FetchContent_MakeAvailable(freertos_kernel)

    target_sources(baconzero_firmware
        PRIVATE
            platform/nrf52840/src/gpio_nrf52840.c
            platform/nrf52840/src/log_nrf52840.c
            platform/nrf52840/src/time_nrf52840.c
    )
    target_include_directories(baconzero_firmware
        PUBLIC
            ${CMAKE_CURRENT_SOURCE_DIR}/platform/nrf52840/include
    )
    target_compile_definitions(baconzero_firmware PUBLIC
        BZERO_PLATFORM_NRF52840=1
        BZERO_BOARD_NICE_NANO_V2=1
    )
    target_link_libraries(baconzero_firmware PUBLIC freertos_kernel)

    add_executable(baconzero_nice_nano
        platform/nrf52840/src/main_nrf52840.c
        platform/nrf52840/src/startup_nrf52840.c
        platform/nrf52840/src/syscalls_nrf52840.c
    )
    set_target_properties(baconzero_nice_nano PROPERTIES
        OUTPUT_NAME baconzero_nice_nano
        SUFFIX .elf
    )
    target_link_libraries(baconzero_nice_nano PRIVATE baconzero_firmware)
    target_link_options(baconzero_nice_nano PRIVATE
        -T${CMAKE_CURRENT_SOURCE_DIR}/platform/nrf52840/linker/nice_nano_v2_s140_v6.ld
        -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/baconzero_nice_nano.map
        -Wl,--gc-sections
        -Wl,--cref
        -Wl,--no-warn-rwx-segments
    )

    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(BZERO_ARTIFACT_DIR ${CMAKE_CURRENT_BINARY_DIR}/artifacts)
    set(BZERO_HEX ${BZERO_ARTIFACT_DIR}/baconzero_nice_nano.hex)
    set(BZERO_BIN ${BZERO_ARTIFACT_DIR}/baconzero_nice_nano.bin)
    set(BZERO_UF2 ${BZERO_ARTIFACT_DIR}/baconzero_nice_nano.uf2)

    add_custom_command(TARGET baconzero_nice_nano POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${BZERO_ARTIFACT_DIR}
        COMMAND ${CMAKE_OBJCOPY} -O ihex $<TARGET_FILE:baconzero_nice_nano> ${BZERO_HEX}
        COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:baconzero_nice_nano> ${BZERO_BIN}
        COMMAND ${Python3_EXECUTABLE}
                ${PROJECT_SOURCE_DIR}/tools/uf2pack.py pack
                --input ${BZERO_BIN}
                --output ${BZERO_UF2}
                --base-address 0x26000
                --max-address 0xEC000
                --family-id 0xADA52840
        COMMAND ${CMAKE_SIZE} $<TARGET_FILE:baconzero_nice_nano>
        VERBATIM
        COMMENT "Generating bootloader-safe nice!nano HEX, BIN, and UF2 images"
    )

    add_custom_target(baconzero_uf2 ALL DEPENDS baconzero_nice_nano)

    if(CMAKE_HOST_WIN32)
        add_custom_target(flash-nice-nano
            COMMAND powershell -NoProfile -ExecutionPolicy Bypass
                    -File ${PROJECT_SOURCE_DIR}/tools/flash_nice_nano.ps1
                    -Uf2Path ${BZERO_UF2}
            DEPENDS baconzero_nice_nano
            VERBATIM
            COMMENT "Flashing BaconZero to the mounted NICENANO UF2 volume"
        )
    endif()
else()
    message(FATAL_ERROR "Unsupported BZERO_PLATFORM value: ${BZERO_PLATFORM}")
endif()

if(BZERO_BUILD_TESTS)
    add_subdirectory(tests)
endif()
