cmake_minimum_required(VERSION 3.15)
get_filename_component(ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(BOARD_DIR ${ROOT}/src/boards/presto)
set(COMMON ${ROOT}/src/common)
set(PICO_BOARD pimoroni_presto)
set(PICO_PLATFORM rp2350)
list(APPEND PICO_BOARD_HEADER_DIRS ${BOARD_DIR})
include(${ROOT}/pico_sdk_import.cmake)
project(a3000 C CXX ASM)
include(../../common/usb_lab.cmake)
pico_sdk_init()
set(WEB ${COMMON}/api/web/index.html)
add_custom_command(OUTPUT web.c arc_targets.inc keyboard.inc a3000.html
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/keyboard.py . ${WEB}
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${COMMON}/api/web/fonts fonts
    COMMAND python3 ${ROOT}/tools/embed_web.py a3000.html web.c DEPENDS keyboard.py ${WEB} ${ROOT}/tools/embed_web.py)
add_executable(a3000 keyboard.inc main.c ${COMMON}/boot_banner.c ${BOARD_DIR}/presto_ambient.c audio.c arm2.c bus.c drive.c images.c sd.c usb_descriptors.c
    presto_touch.c presto_psram.c radio.c ${COMMON}/controller.c
    ${BOARD_DIR}/presto_bluetooth.c ${BOARD_DIR}/keyboard_host.c ${BOARD_DIR}/mouse_host.c ${BOARD_DIR}/mouse_ble.c ${BOARD_DIR}/mouse_bond_store.c ${BOARD_DIR}/keyboard_discovery.c web.c clock.c
    ${COMMON}/app.c ${COMMON}/boot_guard.c
    ${COMMON}/system.c ${COMMON}/controller_store.c ${COMMON}/mem.c ${COMMON}/api/api.c
    ${BOARD_DIR}/presto_lcd.c ${BOARD_DIR}/presto_net.c
    ${BOARD_DIR}/fatfs/ff.c ${BOARD_DIR}/fatfs/ffunicode.c
    ${PICO_BTSTACK_PATH}/src/classic/btstack_link_key_db_memory.c)
target_include_directories(a3000 PRIVATE . ${CMAKE_CURRENT_BINARY_DIR} ${COMMON} ${COMMON}/api ${BOARD_DIR} ${BOARD_DIR}/fatfs)
target_link_libraries(a3000 PRIVATE pico_stdlib pico_multicore hardware_spi hardware_dma hardware_pio hardware_pwm hardware_flash hardware_vreg hardware_i2c pico_flash
    pico_btstack_ble tinyusb_device pico_cyw43_arch_lwip_poll pico_lwip_mdns pico_lwip_sntp pico_btstack_classic pico_btstack_hci_transport_cyw43 pico_btstack_run_loop_async_context)
# Use the one-entry RAM database. Only a validated mouse is checkpointed.
set_source_files_properties(${PICO_BTSTACK_PATH}/src/ble/le_device_db_tlv.c PROPERTIES HEADER_FILE_ONLY ON)
foreach(pio ws2812 st7701_parallel st7701_timing st7701_nula_rgb565)
    pico_generate_pio_header(a3000 ${BOARD_DIR}/${pio}.pio)
endforeach()
option(A3000_PILOTLOG "Pre-mount PilotLog provisioning on supported Elite discs" OFF)
option(A3000_LIVE_LOG "Join guest PilotLog updates to verified native saves" OFF)
if(A3000_LIVE_LOG AND NOT A3000_PILOTLOG)
    message(FATAL_ERROR "Mounted logs require PilotLog provisioning support")
endif()
if(A3000_PILOTLOG)
    if(A3000_LIVE_LOG)
        target_sources(a3000 PRIVATE pl_live.c)
        target_compile_definitions(a3000 PRIVATE A3000_LIVE_LOG=1)
    endif()
    target_sources(a3000 PRIVATE pl_package.c pl_disc.c)
    target_link_libraries(a3000 PRIVATE pico_sha256)
    target_compile_definitions(a3000 PRIVATE A3000_PILOTLOG=1)
    target_compile_options(a3000 PRIVATE -fstack-usage)
endif()
pico_enable_stdio_uart(a3000 0)
pico_set_program_name(a3000 "8bitretro Acorn A3000")
option(A3000_PRECISE_PWM "Trial 4256-count PWM with 266 MHz system clock" OFF)
if(A3000_PRECISE_PWM)
    set_source_files_properties(audio.c PROPERTIES COMPILE_DEFINITIONS A3000_PRECISE_PWM=1)
endif()
option(A3000_TEST_266 "Experimental 266 MHz A3000 build" OFF)
if(A3000_TEST_266)
    target_compile_definitions(a3000 PRIVATE A3000_TEST_266=1)
endif()
target_compile_definitions(a3000 PRIVATE MACHINE_A3000=1 A3000_SD_PROMPT=1 WEBDIAG=1 ARC_LCD=1 BOOT_STATUS_TRIAL=1 AUDIO_OUT=1 DISKS=1 PRESTO_MOUSE_ROUTER=1 BT_MOUSE_BLE=1 BT_MOUSE_CLASSIC=1 BT_KEYBOARD_CLASSIC=1 BT_KEYBOARD_DISCOVERY=1 NIMBUS_TEST=1 PICO_STACK_SIZE=4096 PRESTO_NULA_DISPLAY_EXPERIMENT=1)
# Match common.cmake. The shared HTTP and SD handlers check for NULL.
target_compile_definitions(a3000 PRIVATE PICO_MALLOC_PANIC=0)
target_compile_options(a3000 PRIVATE -Os)
set_source_files_properties(arm2.c bus.c PROPERTIES COMPILE_OPTIONS "-O3")
set_source_files_properties(main.c PROPERTIES COMPILE_OPTIONS "-O2")
# Use SDK startup copying for the interpreter, device emulation, renderer and mixer.
file(READ "${PICO_SDK_PATH}/src/rp2_common/pico_crt0/rp2350/memmap_default.ld" layout)
string(REPLACE "EXCLUDE_FILE(*libgcc.a:" "EXCLUDE_FILE(*arm2.c.o* *bus.c.o* *main.c.o* *audio.c.o* *libgcc.a:" layout "${layout}")
# Keep one-time bus setup, infrequent USB diagnostics and the block compiler in flash.
# The emitted Thumb code and its execution path stay in SRAM.
string(REPLACE "*(EXCLUDE_FILE(*arm2.c.o*" "*arm2.c.o(.text.alu_compile* .text.invalidate .text.set_status .text.link_edges)\n        *bus.c.o(.text.reset_bus .text.diagnostic)\n        *main.c.o(.text.panel_text .text.prepare_boot_logo .text.log_usb .text.boot_text .text.boot_connections .text.line .text.arc_gesture .text.arc_profile .text.board_sd_load_disc .text.insert_sd .text.insert_media* .text.wait_here .text.aim .text.arc_present .text.web_key .text.web_pointer .text.api_touch_keys .text.release_web .text.pressed)\n        *audio.c.o(.text.audio_start)\n        *(EXCLUDE_FILE(*arm2.c.o*" layout "${layout}")
# The bus.c.o wildcard also matches cybt_shared_bus.c.o. Keep the
# Bluetooth image, diagnostic ROM, boot font and status strings in flash, preserving live code placement.
string(REPLACE ".rodata : {" ".rodata : {\n        *(.rodata.cyw43_btfw_43439)\n        *main.c.o(.rodata.colours.* .rodata.glyphs .rodata.alphabet .rodata.*str1.*)\n        *bus.c.o(.rodata.diag_rom .rodata.code.* .rodata.path.*)" layout "${layout}")
# The only user of libgcc's soft double conversion object is fpow_1
# in flash. Leave the runtime integer division and IRQ helpers in SRAM.
string(REPLACE "*arm2.c.o(.text.alu_compile*" "*libgcc.a:_arm_addsubdf3.o(.text)\n        *arm2.c.o(.text.alu_compile*" layout "${layout}")
# Keep infrequent short division and the indexed, sample and vertex
# recognisers in flash. The three execution loops stay in SRAM.
# Pay for the edge walkers with cold exception, startup and RISC OS
# helpers. Keep the decoder, mixer, renderer and interrupt paths in SRAM.
string(REPLACE ".text.invalidate .text.set_status"
    ".text.invalidate .text.invalidate.* .text.short_divide .text.indexed_decode .text.sample_decode .text.vertex_decode .text.rom_cache_init .text.elite_edge .text.supervisor_span .text.enter_get .text.leave_get .text.buffered_get .text.desktop_swi .text.clip_entry_run .text.set_status"
    layout "${layout}")
# Keep the oscillator, keyboard scan and sprite loops in SRAM. The two
# infrequent Elite operations and their opcode signatures can use XIP.
# The ROM search, file and guest-save helpers already run from flash.
string(REPLACE ".text.clip_entry_run .text.set_status"
    ".text.clip_entry_run .text.search_ptr .text.clear_strips* .text.gradient_divide* .rodata.pattern.* .rodata.entry.* .text.set_status"
    layout "${layout}")
# The SDK Bluetooth transport also ends in bus.c.o. Keep ordinary SDK
# code with the rest of the radio stack. Explicit SRAM sections are unaffected.
string(REPLACE "*main.c.o(.text.panel_text" "*cybt_shared_bus.c.o(.text*)\n        *main.c.o(.text.panel_text" layout "${layout}")
# Avoid accidentally copying lwIP mdns_domain.c.o with the main.c.o wildcard.
string(REPLACE "*main.c.o(.text.panel_text" "*mdns_domain.c.o(.text*)\n        *main.c.o(.text.panel_text" layout "${layout}")
option(A3000_ELITE_LINK "Opt-in dual-role Elite Link" OFF)
if(A3000_ELITE_LINK)
 target_sources(a3000 PRIVATE elink/link_mode.c elink/panel.c)
 target_include_directories(a3000 PRIVATE elink)
 target_compile_definitions(a3000 PRIVATE A3000_ELITE_LINK=1)
 target_link_libraries(a3000 PRIVATE pico_rand)
 string(REPLACE "    RAM(rwx)" "    LINKRAM(rw) : ORIGIN = 0x11708000, LENGTH = 32k\n    RAM(rwx)" layout "${layout}")
 string(REPLACE "    .bss (NOLOAD)" "    .linkram (NOLOAD) : { __link_begin = .; *link_mode.c.o(.bss.initial .bss.geometry .bss.local .bss.peer .bss.pending .bss.donor .bss.state .bss.world .bss.sweep .bss.session .bss.jump .bss.origin .bss.pose .bss.weapons .bss.opponent .bss.previous.* .bss.finish .bss.stall_trace) __link_end = .; } > LINKRAM\n    .bss (NOLOAD)" layout "${layout}")
endif()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/a3000.ld" "${layout}")
# Both display callbacks must stay in SRAM alongside the DMA handlers.
add_custom_command(TARGET a3000 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DNM=${CMAKE_NM} -DIMAGE=$<TARGET_FILE:a3000>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_display.cmake
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/check_flash_scan.py
        ${CMAKE_OBJDUMP} $<TARGET_FILE:a3000>)
pico_set_linker_script(a3000 "${CMAKE_CURRENT_BINARY_DIR}/a3000.ld")
pico_add_extra_outputs(a3000)

option(A3000_HANG_TRAP "Capture both cores on desktop stalls" OFF)
if(A3000_HANG_TRAP)
    target_sources(a3000 PRIVATE ${COMMON}/hang_trap.c)
    target_compile_definitions(a3000 PRIVATE A3000_HANG_TRAP=1)
endif()

if(PRESTO_USB_LAB)
    target_sources(a3000 PRIVATE peer_trace.c)
    target_link_options(a3000 PRIVATE -Wl,--wrap=att_handle_request)
endif()
