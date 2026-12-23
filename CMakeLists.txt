cmake_minimum_required(VERSION 3.13)

# Konfiguracja pod płytkę NULA Max RP2350 (RP2350B, 48 GPIO, ADC na GPIO 40-47)
set(PICO_PLATFORM rp2350)
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)
set(PICO_BOARD nula_max_rp2350)

include(pico_sdk_import.cmake)

project(gameboy_rp2350 C CXX ASM)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(${PROJECT_NAME}
    src/main.cpp
    drivers/tact_switch.cpp
    drivers/analog_stick.cpp
    drivers/spi_bus.cpp
    drivers/fpga_pad.cpp
    drivers/haptic_motor.cpp
    drivers/display.cpp
    drivers/i2s_audio.cpp
    core/input_manager.cpp
)

# Kompilacja programu PIO -> i2s_audio.pio.h (katalog build/ dodawany automatycznie)
pico_generate_pio_header(${PROJECT_NAME}
    ${CMAKE_CURRENT_LIST_DIR}/drivers/i2s_audio.pio
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include
    ${CMAKE_CURRENT_LIST_DIR}/drivers
    ${CMAKE_CURRENT_LIST_DIR}/core
)

target_link_libraries(${PROJECT_NAME}
    pico_stdlib
    hardware_gpio
    hardware_adc
    hardware_spi
    hardware_dma
    hardware_pwm
    hardware_pio
    hardware_clocks
)

pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)

# Generowanie pliku .uf2 do wgrania na płytkę
pico_add_extra_outputs(${PROJECT_NAME})
