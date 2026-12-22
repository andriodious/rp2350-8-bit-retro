option(STARTUP_DIAG "Rear LED startup stage diagnostics" OFF)
option(STARTUP_DIAG_PREMAIN "Include v6 pre-main LED probes in startup diagnostics" ON)
option(PRESTO_MOUSE "Bluetooth mouse on Presto" OFF)
option(BT_KEYBOARD_CLASSIC "Experimental Classic HID keyboard" OFF)
option(BT_KEYBOARD_DISCOVERY "Read-only Classic keyboard discovery trial" OFF)
option(NIMBUS_TEST "Original Nimbus Bluetooth controller support (legacy option name)" ON)
# The Pimoroni Presto (RP2350B, 8 MB PSRAM, 480x480 ST7701 panel, WiFi, SD card, piezo, seven
# LEDs on its back): what a machine's firmware needs of it. Included by the top-level
# CMakeLists.txt (-DBOARD=presto); a machine calls board_setup(<target>). See
# docs/porting-a-board.md for what a board provides.

set(PICO_BOARD pimoroni_presto CACHE STRING "Board")
set(PICO_PLATFORM rp2350 CACHE STRING "Platform")
list(APPEND PICO_BOARD_HEADER_DIRS ${BOARD_DIR})
# -DBOARD_FLASH_SAVE_SHIFT=<bytes>: the save disc that much lower in the flash (board_config.h), to
# test saving without touching the real one
set(BOARD_FLASH_SAVE_SHIFT 0 CACHE STRING "Move the save disc down the flash by this much (testing)")

function(board_setup TARGET)
    if(STARTUP_DIAG)
        target_compile_definitions(${TARGET} PRIVATE STARTUP_DIAG=1)
        target_sources(${TARGET} PRIVATE ${BOARD_DIR}/startup_diag.c ${BOARD_DIR}/startup_usb_diag.c)
        if(STARTUP_DIAG_PREMAIN)
            target_sources(${TARGET} PRIVATE ${BOARD_DIR}/startup_runtime_diag.c)
            target_link_options(${TARGET} PRIVATE "LINKER:--wrap=main")
        endif()
        target_link_options(${TARGET} PRIVATE
            "LINKER:--wrap=stdio_usb_init" "LINKER:--wrap=tusb_rhport_init"
            "LINKER:--wrap=dcd_init" "LINKER:--wrap=rp2040_usb_init")
        if(NOT AMBIENT)
            pico_generate_pio_header(${TARGET} ${BOARD_DIR}/ws2812.pio)
        endif()
    endif()
    target_compile_definitions(${TARGET} PRIVATE WEBDIAG=$<BOOL:${WEBDIAG}>)
    if(NIMBUS_TEST)
        if(BT_KEYBOARD_CLASSIC)
            target_sources(${TARGET} PRIVATE ${BOARD_DIR}/keyboard_host.c)
            target_compile_definitions(${TARGET} PRIVATE BT_KEYBOARD_CLASSIC=1)
        endif()
        if(BT_KEYBOARD_CLASSIC AND BT_KEYBOARD_DISCOVERY AND PRESTO_MOUSE)
            target_sources(${TARGET} PRIVATE ${BOARD_DIR}/mouse_host.c ${BOARD_DIR}/mouse_ble.c ${BOARD_DIR}/mouse_bond_store.c)
            target_compile_definitions(${TARGET} PRIVATE PRESTO_MOUSE_ROUTER=1 BT_MOUSE_BLE=1 BT_MOUSE_CLASSIC=1 PRESTO_MOUSE_POOL=1)
            target_link_libraries(${TARGET} PRIVATE pico_btstack_ble)
            set_source_files_properties(${PICO_BTSTACK_PATH}/src/ble/le_device_db_tlv.c PROPERTIES HEADER_FILE_ONLY ON)
        endif()
        if(BT_KEYBOARD_DISCOVERY)
            target_sources(${TARGET} PRIVATE ${BOARD_DIR}/keyboard_discovery.c)
            target_compile_definitions(${TARGET} PRIVATE BT_KEYBOARD_DISCOVERY=1)
        endif()
        target_sources(${TARGET} PRIVATE ${BOARD_DIR}/presto_bluetooth.c ${COMMON_DIR}/controller.c ${COMMON_DIR}/controller_store.c
            ${PICO_BTSTACK_PATH}/src/classic/btstack_link_key_db_memory.c)
        target_compile_definitions(${TARGET} PRIVATE NIMBUS_TEST=1)
        target_link_libraries(${TARGET} PRIVATE pico_btstack_classic
            pico_btstack_hci_transport_cyw43 pico_btstack_run_loop_async_context)
    endif()
    target_sources(${TARGET} PRIVATE
            ${BOARD_DIR}/presto_board.c     # board_init
            ${BOARD_DIR}/presto_lcd.c       # the panel: 4-bit rows, scanned out by PIO and DMA
            ${BOARD_DIR}/presto_psram.c
            ${BOARD_DIR}/presto_touch.c
            ${BOARD_DIR}/presto_sd.c        # the SD card and the disc in drive 0
            ${BOARD_DIR}/fatfs/ff.c
            ${BOARD_DIR}/fatfs/ffunicode.c
            ${BOARD_DIR}/presto_net.c       # WiFi, the HTTP server for /api/<name> and the page
            )
    if (MACHINE STREQUAL "c64" OR MACHINE STREQUAL "spectrum")
        pico_generate_pio_header(${TARGET} ${BOARD_DIR}/st7701_rgb565.pio)
    else()
        pico_generate_pio_header(${TARGET} ${BOARD_DIR}/st7701_parallel.pio)
    endif()
    if(PRESTO_NULA_DISPLAY_EXPERIMENT)
        if(NOT MACHINE STREQUAL "beeb")
            message(FATAL_ERROR "NuLA display experiment is BBC-only")
        endif()
        target_compile_definitions(${TARGET} PRIVATE PRESTO_NULA_DISPLAY_EXPERIMENT=1)
        pico_generate_pio_header(${TARGET} ${BOARD_DIR}/st7701_nula_rgb565.pio)
    endif()
    pico_generate_pio_header(${TARGET} ${BOARD_DIR}/st7701_timing.pio)
    target_include_directories(${TARGET} PRIVATE ${BOARD_DIR} ${BOARD_DIR}/fatfs)
    target_compile_definitions(${TARGET} PRIVATE
            BOARD_FLASH_SAVE_SHIFT=${BOARD_FLASH_SAVE_SHIFT}
            CYW43_HOST_NAME="8bitretro")     # its DHCP name; it also answers as 8bitretro.local (mDNS)
    target_link_libraries(${TARGET} PRIVATE
            hardware_i2c hardware_pio hardware_dma hardware_spi hardware_pwm hardware_adc hardware_flash pico_flash
            pico_cyw43_arch_lwip_poll   # WiFi, polled from core 0 (presto_net.c)
            pico_lwip_mdns)

    # the web page (src/common/api/web), gzipped into flash
    set(WEB_C ${CMAKE_CURRENT_BINARY_DIR}/presto_web_page.c)
    set(WEB_DIR ${COMMON_DIR}/api/web)
    add_custom_command(OUTPUT ${WEB_C}
            COMMAND python3 ${TOP_DIR}/tools/embed_web.py ${WEB_DIR}/index.html ${WEB_C} --webdiag=${WEBDIAG}
            DEPENDS ${WEB_DIR}/index.html ${WEB_DIR}/fonts/OpenGorton-Regular.otf
                    ${WEB_DIR}/fonts/OpenGorton-Bold.otf ${TOP_DIR}/tools/embed_web.py)
    target_sources(${TARGET} PRIVATE ${WEB_C})

    # -DAMBIENT=ON: the seven LEDs on the back lit with what's on screen (presto_ambient.c), on
    # core 1 when it's idle
    if (AMBIENT)
        target_sources(${TARGET} PRIVATE ${BOARD_DIR}/presto_ambient.c)
        pico_generate_pio_header(${TARGET} ${BOARD_DIR}/ws2812.pio)
        target_compile_definitions(${TARGET} PRIVATE WITH_AMBIENT=1)
    endif()
endfunction()
