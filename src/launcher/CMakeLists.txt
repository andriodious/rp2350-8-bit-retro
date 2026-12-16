cmake_minimum_required(VERSION 3.13)

# The launcher (docs/dual-boot.md): the small firmware at the bottom of the flash that boots the
# machine chosen, with the partition table in it. Built on its own, by scripts/build-dual-boot.sh:
#   cmake -S src/launcher -B build-launcher -G Ninja && ninja -C build-launcher
# -> presto_launcher.uf2, joined with the two machines by tools/dual_boot_uf2.py.

set(TOP_DIR ${CMAKE_CURRENT_LIST_DIR}/../..)
set(BOARD presto CACHE STRING "The board to build for: presto (Pimoroni Presto)")
set(BOARD_DIR ${TOP_DIR}/src/boards/${BOARD})
include(${BOARD_DIR}/board.cmake)      # PICO_BOARD and its header
include(${TOP_DIR}/pico_sdk_import.cmake)

project(presto_launcher C CXX ASM)
pico_sdk_init()

add_executable(presto_launcher launcher.c)
target_include_directories(presto_launcher PRIVATE ${TOP_DIR}/src/common ${BOARD_DIR})
target_link_libraries(presto_launcher PRIVATE pico_stdlib pico_bootrom hardware_flash hardware_watchdog)
# its RAM at the top of SRAM, clear of what a machine keeps across a reset
pico_set_linker_script(presto_launcher ${CMAKE_CURRENT_LIST_DIR}/memmap_launcher.ld)
# the partition table, in its block loop
pico_embed_pt_in_binary(presto_launcher ${CMAKE_CURRENT_LIST_DIR}/partitions.json)
pico_add_extra_outputs(presto_launcher)

option(LAUNCHER_C64_GUARD "Guard the C64 handoff on cold and physical reset" OFF)
if(LAUNCHER_C64_GUARD)
    target_compile_definitions(presto_launcher PRIVATE LAUNCHER_C64_GUARD=1)
endif()

option(LAUNCHER_RESET_TRACE "Trace physical startup and guard the C64 handoff" OFF)
if(LAUNCHER_RESET_TRACE)
    if(STARTUP_DIAG)
        message(FATAL_ERROR "Reset trace requires the normal partition loader")
    endif()
    target_compile_definitions(presto_launcher PRIVATE LAUNCHER_RESET_TRACE=1)
    target_sources(presto_launcher PRIVATE ${BOARD_DIR}/startup_diag.c)
    target_link_libraries(presto_launcher PRIVATE hardware_pio)
    pico_generate_pio_header(presto_launcher ${BOARD_DIR}/ws2812.pio)
endif()

if(STARTUP_DIAG)
    target_compile_definitions(presto_launcher PRIVATE STARTUP_DIAG=1 STARTUP_DIAG_LAUNCHER=1)
    target_sources(presto_launcher PRIVATE ${BOARD_DIR}/startup_diag.c)
    if(STARTUP_DIAG_PREMAIN)
        target_sources(presto_launcher PRIVATE ${BOARD_DIR}/startup_runtime_diag.c)
        target_link_options(presto_launcher PRIVATE "LINKER:--wrap=main")
    endif()
    # Preserve the v6 launcher link order for controlled warm-reset comparisons.
    target_sources(presto_launcher PRIVATE partition_diag.c)
    target_link_libraries(presto_launcher PRIVATE hardware_pio)
    pico_generate_pio_header(presto_launcher ${BOARD_DIR}/ws2812.pio)
endif()

# Experimental: distinguish launcher fallback from ROM USB boot entry.
option(LAUNCHER_BOOT_REPORT "Report failed machine boot attempts over USB instead of BOOTSEL" OFF)
if(LAUNCHER_BOOT_REPORT)
    if(NOT STARTUP_DIAG)
        message(FATAL_ERROR "LAUNCHER_BOOT_REPORT requires STARTUP_DIAG")
    endif()
    target_compile_definitions(presto_launcher PRIVATE LAUNCHER_BOOT_REPORT=1
        PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE=0
        PICO_STDIO_USB_ENABLE_RESET_VIA_VENDOR_INTERFACE=0)
    target_link_libraries(presto_launcher PRIVATE pico_stdio_usb)
    # Do not start USB before attempting to chain a machine.
    pico_enable_stdio_usb(presto_launcher 0)
    pico_enable_stdio_uart(presto_launcher 0)
endif()
