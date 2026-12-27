cmake_minimum_required(VERSION 3.22)

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME Adc_Dma_Double_Cache_Rtos)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME} LANGUAGES C ASM)
message("Build type: " ${CMAKE_BUILD_TYPE})

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # BSP
    ${CMAKE_SOURCE_DIR}/BSP/Src/delay.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/key_port.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/multi_button.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/ec11_port.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/i2c_interface.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/oled_port.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/oled.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/oled_data.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/free_menu.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/menu_hal.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/app_menu.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/adc_double_cache.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/freertos_task.c
    ${CMAKE_SOURCE_DIR}/BSP/Src/vofa_plot.c

    # FreeRTOS kernel (V11.3.3)
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/source/croutine.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/source/event_groups.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/source/list.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/source/queue.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/source/stream_buffer.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/source/tasks.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/source/timers.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/portable/GCC/ARM_CM3/port.c
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/portable/MemMang/heap_4.c
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/BSP/Inc
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/include
    ${CMAKE_SOURCE_DIR}/Middlewares/FreeRTOS/portable/GCC/ARM_CM3
)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Debug UART select: 1=USART1(PA9/PA10), 2=USART2(PA2/PA3)
set(DEBUG_UART_PORT 1 CACHE STRING "Debug UART port: 1=USART1(PA9/PA10), 2=USART2(PA2/PA3)")
set_property(CACHE DEBUG_UART_PORT PROPERTY STRINGS 1 2)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE DEBUG_UART_PORT=${DEBUG_UART_PORT})
message(STATUS "Debug UART: USART${DEBUG_UART_PORT}")

# OLED IIC backend: SOFT (default, GPIO bit-bang) or HARD (I2C2 PB10/PB11)
set(OLED_I2C_BACKEND "SOFT" CACHE STRING "OLED IIC backend: SOFT or HARD")
set_property(CACHE OLED_I2C_BACKEND PROPERTY STRINGS SOFT HARD)
if(OLED_I2C_BACKEND STREQUAL "HARD")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE OLED_I2C_BACKEND_SOFT=0)
    message(STATUS "OLED IIC backend: HARD (I2C2, PB10/PB11)")
else()
    message(STATUS "OLED IIC backend: SOFT (GPIO bit-bang, PB10/PB11)")
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx
)

# Sync a flashable BIN on every link
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            ${CMAKE_PROJECT_NAME}.bin
    COMMENT "Generating ${CMAKE_PROJECT_NAME}.bin"
)
