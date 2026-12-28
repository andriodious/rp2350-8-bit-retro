option(C64_ABORT_DIAG "Capture terminal callers in watchdog scratch registers" OFF)
option(C64_RESET_TRACE "Trace C64 startup on physical reset (Presto diagnostics only)" OFF)
option(C64_RUNTIME_DIAG "Read-only menu and preference-save runtime snapshots" OFF)
option(C64_WATCHDOG "Keep C64 watchdog recovery enabled (disable only for reset diagnosis)" ON)
option(C64_1581_NET_SLICES "Experimental intra-frame network polling" OFF)
option(C64_FULL_1581 "Experimental full 1581 drive for read-only D81 images" OFF)
option(C64_RAM_CPU "Experimental: execute 6510 interpreter from SRAM" ON)
option(C64_PACKED_PIXELS "Experimental: fetch four indexed pixels per PSRAM read" ON)
option(C64_RENDER_OVERLAP "Experimental: double-buffer C64 indexed frames" ON)
option(C64_RAM_VIC "Experimental: execute VIC code from SRAM" ON)
option(C64_AUDIO_EXTREMA "Track per-sample SID and PWM minima and maxima" OFF)
option(C64_PROFILE "Collect C64 stage timings over USB (adds measurement overhead)" OFF)
# FRANK/Frodo line-based PAL C64 on Presto. No HDMI, PS/2 or foreign SD drivers.
# Fetch the pinned fork and checksum-verified Elite before configuring sources.
execute_process(COMMAND python3 ${TOP_DIR}/scripts/fetch-c64.py RESULT_VARIABLE C64_FETCH_RESULT)
if(NOT C64_FETCH_RESULT EQUAL 0)
    message(FATAL_ERROR "C64 dependencies could not be prepared; see scripts/fetch-c64.py output")
endif()
set(FRANK ${TOP_DIR}/deps/frank-c64/src)
if(C64_FULL_1581)
    include(${TOP_DIR}/experiments/c64-1581/firmware/build.cmake)
endif()

set(C64_CPU_SOURCE "${FRANK}/CPUC64.cpp")
if(PRESTO_MOUSE AND BT_KEYBOARD_CLASSIC AND BT_KEYBOARD_DISCOVERY)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${C64_CPU_SOURCE}")
    file(READ "${C64_CPU_SOURCE}" cpu_source)
    set(sid_read "return the_sid->ReadRegister(adr & 0x1f);")
    string(FIND "${cpu_source}" "${sid_read}" sid_index)
    if(sid_index EQUAL -1)
        message(FATAL_ERROR "FRANK SID read hook changed")
    endif()
    string(REPLACE "${sid_read}" "{ unsigned r=adr&31; auto value=the_sid->ReadRegister(r); return (r==25||r==26)?c64_mouse_pot(r,the_cia1->PAOut(),value):value; }" cpu_source "${cpu_source}")
    set(C64_CPU_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/mouse/CPUC64.cpp")
    file(WRITE "${C64_CPU_SOURCE}" "extern \"C\" unsigned char c64_mouse_pot(unsigned,unsigned,unsigned);\n${cpu_source}")
endif()
option(C64_SRAM_VIDEO "Convert completed VIC lines from SRAM" OFF)
option(C64_SRAM_CHIPS "Keep small C64 startup objects on chip" OFF)
set(C64_VIC_SOURCE "${FRANK}/VIC.cpp")
if(C64_SRAM_VIDEO)
    if(C64_RENDER_OVERLAP OR C64_PROFILE)
        message(FATAL_ERROR "SRAM video requires C64_RENDER_OVERLAP=OFF and C64_PROFILE=OFF")
    endif()
    # Keep the pinned dependency pristine and retain VIC.cpp's linker placement.
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${C64_VIC_SOURCE}")
    file(READ "${C64_VIC_SOURCE}" vic_source)
    string(REGEX MATCHALL "chunky_line_start [+]= xmod" row_hooks "${vic_source}")
    list(LENGTH row_hooks hook_count)
    if(NOT hook_count EQUAL 1)
        message(FATAL_ERROR "Review VIC scanline hook for this FRANK revision")
    endif()
    string(REPLACE "chunky_line_start += xmod;"
        "c64_finish_line(raster - FIRST_DISP_LINE, chunky_line_start);"
        vic_source "${vic_source}")
    if(NOT vic_source MATCHES "c64_finish_line")
        message(FATAL_ERROR "Missing VIC line hand-off")
    endif()
    set(C64_VIC_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/sram-video/VIC.cpp")
    file(WRITE "${C64_VIC_SOURCE}" "extern void c64_finish_line(unsigned, const unsigned char *);\n${vic_source}")
endif()

add_executable(presto_c64 main.cpp display.cpp memory.cpp disk_file.c t64.c crt.cpp
    ${FRANK}/rp2350/C64_rp2350.cpp ${FRANK}/rp2350/Prefs_rp2350.cpp
    ${FRANK}/rp2350/ROM_data.cpp ${FRANK}/rp2350/SID_rp2350.cpp
    ${FRANK}/rp2350/Tape_stub.cpp ${C64_CPU_SOURCE} ${C64_VIC_SOURCE}
    ${FRANK}/CIA.cpp ${FRANK}/IEC.cpp ${FRANK}/Cartridge.cpp ${FRANK}/REU.cpp
    ${FRANK}/1541d64.cpp ${FRANK}/1541gcr.cpp ${FRANK}/CPU1541.cpp ${FRANK}/VIA.cpp)
# Relative sources above are relative to the top-level source directory.
get_target_property(_src presto_c64 SOURCES)
list(TRANSFORM _src PREPEND "${MACHINE_DIR}/" REGEX "^[^/].*")
set_property(TARGET presto_c64 PROPERTY SOURCES "${_src}")
if(C64_RESET_TRACE)
    if(NOT C64_RUNTIME_DIAG OR NOT C64_WATCHDOG OR NOT AMBIENT OR STARTUP_DIAG)
        message(FATAL_ERROR "Reset trace requires runtime diagnostics, watchdog and ambient with legacy startup diagnostics off")
    endif()
    target_sources(presto_c64 PRIVATE ${MACHINE_DIR}/reset_trace.c ${BOARD_DIR}/startup_diag.c)
    target_compile_definitions(presto_c64 PRIVATE C64_RESET_TRACE=1)
    # Only emit the early LEDs from main. Avoid USB/CRT wrappers and stop before ambient owns the pins.
    set_property(SOURCE ${MACHINE_DIR}/main.cpp ${BOARD_DIR}/startup_diag.c
                 APPEND PROPERTY COMPILE_DEFINITIONS STARTUP_DIAG=1)
endif()
if(C64_RUNTIME_DIAG)
    target_sources(presto_c64 PRIVATE ${MACHINE_DIR}/runtime_diag.c)
    target_compile_definitions(presto_c64 PRIVATE C64_RUNTIME_DIAG=1)
endif()
if(C64_ABORT_DIAG)
    target_sources(presto_c64 PRIVATE ${MACHINE_DIR}/abort_diag.c)
    target_compile_definitions(presto_c64 PRIVATE C64_ABORT_DIAG=1)
    target_link_options(presto_c64 PRIVATE -Wl,--wrap=abort -Wl,--wrap=exit -Wl,--wrap=panic)
endif()
common_setup(presto_c64)
board_setup(presto_c64)
target_include_directories(presto_c64 PRIVATE ${MACHINE_DIR} ${FRANK} ${FRANK}/rp2350)
target_compile_definitions(presto_c64 PRIVATE C64_1581_NET_SLICES=$<BOOL:${C64_1581_NET_SLICES}> MACHINE_C64=1 FRODO_RP2350=1 C64_WATCHDOG=$<BOOL:${C64_WATCHDOG}>
    C64_SRAM_VIDEO=$<BOOL:${C64_SRAM_VIDEO}> C64_SRAM_CHIPS=$<BOOL:${C64_SRAM_CHIPS}>
    C64_RAM_CPU=$<BOOL:${C64_RAM_CPU}> C64_PACKED_PIXELS=$<BOOL:${C64_PACKED_PIXELS}> C64_RENDER_OVERLAP=$<BOOL:${C64_RENDER_OVERLAP}> C64_PROFILE=$<BOOL:${C64_PROFILE}> C64_AUDIO_EXTREMA=$<BOOL:${C64_AUDIO_EXTREMA}> PSRAM_MAX_FREQ_MHZ=125 ENABLE_DEBUG_LOGS=0 PRESTO_DISC_STAGE_OFFSET=0
    $<$<COMPILE_LANGUAGE:CXX>:PICO_CXX_DISABLE_ALLOCATION_OVERRIDES=1>)
target_compile_options(presto_c64 PRIVATE -O2 -fwrapv -Wall
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>)
set_target_properties(presto_c64 PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED YES)
target_link_libraries(presto_c64 PRIVATE pico_stdlib pico_multicore pico_flash hardware_watchdog)
pico_enable_stdio_usb(presto_c64 1)
pico_enable_stdio_uart(presto_c64 0)
pico_add_extra_outputs(presto_c64)

# IEC/D81 helpers have multi-kilobyte local structures. Reserve a 16 KiB core-0
# stack from main SRAM instead of the SDK's 2 KiB scratch-bank default.
file(READ ${PICO_SDK_PATH}/src/rp2_common/pico_crt0/rp2350/memmap_default.ld C64_LINKER)
if(NOT C64_LINKER MATCHES "ORIGIN =  0x20000000, LENGTH = 512k" OR NOT C64_LINKER MATCHES "ORIGIN = 0x20081000, LENGTH = 4k")
    message(FATAL_ERROR "C64 stack layout needs updating for this SDK linker script")
endif()
string(REPLACE "ORIGIN =  0x20000000, LENGTH = 512k" "ORIGIN =  0x20000000, LENGTH = 496k" C64_LINKER "${C64_LINKER}")
string(REPLACE "ORIGIN = 0x20081000, LENGTH = 4k" "ORIGIN = 0x2007c000, LENGTH = 16k" C64_LINKER "${C64_LINKER}")
# First measured experiment: move only the graphics core's code, retaining its
# constants in flash. Preserve room for Wi-Fi rather than moving the entire CPU
# and graphics implementation at once. SDK .data collects the excluded .text.
if(C64_RAM_VIC)
    string(REPLACE
        "EXCLUDE_FILE(*libgcc.a: *libc.a:*lib_a-mem*.o *libm.a:) .text*"
        "EXCLUDE_FILE(*libgcc.a: *libc.a:*lib_a-mem*.o *libm.a: *VIC.cpp${CMAKE_CXX_OUTPUT_EXTENSION}) .text*"
        C64_LINKER_RAM "${C64_LINKER}")
    if(C64_LINKER_RAM STREQUAL C64_LINKER)
        message(FATAL_ERROR "C64 VIC SRAM placement needs updating for this SDK linker script")
    endif()
    set(C64_LINKER "${C64_LINKER_RAM}")
endif()
if(C64_RESET_TRACE)
    string(REPLACE "*(.time_critical*)" "
        . = ALIGN(4);
        __psram_first = .;
        *(.time_critical.direct_command .time_critical.psram_setup)
        . = ALIGN(4);
        __psram_last = .;
        *(.time_critical*)" C64_LINKER "${C64_LINKER}")
    string(APPEND C64_LINKER "
        __psram_load = LOADADDR(.data) + (__psram_first - ADDR(.data));
        ASSERT(__psram_last > __psram_first, \"Missing PSRAM setup code\")
    ")
endif()
# Opt-in P4 layout trial for the Debug 5 toolchain. Keep the C64 and Rust
# bridge in place, then separate the drive core from hot XIP cache sets.
option(C64_P7_FLASH_LAYOUT "Experimental P4 drive flash placement" OFF)
# P9 iec trial. Keep the drive core at 0x12c4 modulo 8192.
if(C64_P7_FLASH_LAYOUT)
    if(NOT (C64_FULL_1581 AND C64_1581_LOADING_SRAM AND C64_RAM_VIC))
        message(FATAL_ERROR "C64 P7 requires the P4 1581 and VIC layout")
    endif()
    set(p7_rule "*(EXCLUDE_FILE(*libgcc.a: *libc.a:*lib_a-mem*.o *libm.a: *VIC.cpp${CMAKE_CXX_OUTPUT_EXTENSION}) .text*)")
    string(REPLACE "${p7_rule}" "*(EXCLUDE_FILE(*.a: *VIC.cpp${CMAKE_CXX_OUTPUT_EXTENSION}) .text*)
        . = ALIGN(. - 0x1250, 8192) + 0x1250;
        *libretro_1581_loading_sram.a:retro_1581_firmware-*(.text*)
        ASSERT((. & 0x1fff) == 0x450, \"P9 flash layout changed, reprofile\");
        . += 3700;
        ${p7_rule}" p7_linker "${C64_LINKER}")
    if(p7_linker STREQUAL C64_LINKER)
        message(FATAL_ERROR "C64 P7 linker rule missing")
    endif()
    set(C64_LINKER "${p7_linker}")
endif()
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/memmap_c64.ld "${C64_LINKER}")
pico_set_linker_script(presto_c64 ${CMAKE_CURRENT_BINARY_DIR}/memmap_c64.ld)
target_compile_definitions(presto_c64 PRIVATE $<$<COMPILE_LANGUAGE:ASM>:PICO_STACK_SIZE=0x4000>)

set(C64_DISC ${TOP_DIR}/discs/elite-commodore-64-gma86-pal.d64 CACHE FILEPATH "Default C64 disk")
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/c64_disc.c
    COMMAND python3 ${TOP_DIR}/src/machines/master/embed.py ${CMAKE_CURRENT_BINARY_DIR}/c64_disc.c c64_default_disc=${C64_DISC}
    DEPENDS ${C64_DISC} ${TOP_DIR}/src/machines/master/embed.py)
target_sources(presto_c64 PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/c64_disc.c)

if(C64_FULL_1581)
    add_dependencies(presto_c64 c64_drive1581)
    target_sources(presto_c64 PRIVATE ${DRIVE1581_GLUE}/panic.c ${DRIVE1581_DIR}/rom.c)
    target_include_directories(presto_c64 PRIVATE ${DRIVE1581_GLUE})
    target_link_libraries(presto_c64 PRIVATE ${DRIVE1581_LIB})
    target_compile_definitions(presto_c64 PRIVATE C64_FULL_1581=1 C64_1581_DRIVE_PROFILE=$<BOOL:${C64_1581_DRIVE_PROFILE}>)
endif()
