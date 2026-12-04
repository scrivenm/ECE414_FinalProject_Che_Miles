# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(Lab5)

pico_sdk_init()

add_executable(Lab5    
    main.c
    ts_lcd.c
    TouchScreen.c
    TFTMaster.c
)

pico_generate_pio_header(Lab5 ${CMAKE_CURRENT_LIST_DIR}/SPIPIO.pio)

target_link_libraries(Lab5  
    pico_stdlib
    hardware_gpio 
    hardware_pio 
    hardware_irq
    hardware_adc
    hardware_i2c
    pico_bootsel_via_double_reset
)

pico_enable_stdio_uart(Lab5 1)
pico_add_extra_outputs(Lab5)