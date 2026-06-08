# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico2_w CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(AtividadeGustavo C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. (Lembre de renomear o seu arquivo .cpp para Atividade_Gustavo.cpp na pasta!)
add_executable(AtividadeGustavo AtividadeGustavo.cpp )

pico_set_program_name(AtividadeGustavo "AtividadeGustavo")
pico_set_program_version(AtividadeGustavo "0.1")

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(AtividadeGustavo 0)
pico_enable_stdio_usb(AtividadeGustavo 1)

# Add the standard library to the build
target_link_libraries(AtividadeGustavo
        pico_stdlib)

# Add the standard include files to the build
target_include_directories(AtividadeGustavo PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
)

# Add any user requested libraries
target_link_libraries(AtividadeGustavo
        pico_stdlib
        pico_cyw43_arch_none
        pico_lwip_mqtt
        pico_lwip_mbedtls
        pico_cyw43_arch_lwip_threadsafe_background
        tinyusb_board
        hardware_adc
)

pico_add_extra_outputs(AtividadeGustavo)

