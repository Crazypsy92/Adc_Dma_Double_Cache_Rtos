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

# Add STM32CubeMX generated sources and STM32 HAL/LL driver library.
add_subdirectory(cmake/stm32cubemx)

# Layered libraries (each layer points only downwards):
#   App -> Components -> BSP -> FreeRTOS + STM32CubeMX HAL/LL
add_subdirectory(Middlewares/FreeRTOS)
add_subdirectory(BSP)
add_subdirectory(Components)
add_subdirectory(App)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Debug UART select: 1=USART1(PA9/PA10), 2=USART2(PA2/PA3)
set(DEBUG_UART_PORT 1 CACHE STRING "Debug UART port: 1=USART1(PA9/PA10), 2=USART2(PA2/PA3)")
set_property(CACHE DEBUG_UART_PORT PROPERTY STRINGS 1 2)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE DEBUG_UART_PORT=${DEBUG_UART_PORT})
# BSP/App sources are compiled in their own libraries; propagate the selection.
target_compile_definitions(bsp PUBLIC DEBUG_UART_PORT=${DEBUG_UART_PORT})
message(STATUS "Debug UART: USART${DEBUG_UART_PORT}")

# OLED IIC backend: SOFT (default, GPIO bit-bang) or HARD (I2C2 PB10/PB11)
set(OLED_I2C_BACKEND "SOFT" CACHE STRING "OLED IIC backend: SOFT or HARD")
set_property(CACHE OLED_I2C_BACKEND PROPERTY STRINGS SOFT HARD)
if(OLED_I2C_BACKEND STREQUAL "HARD")
    target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE OLED_I2C_BACKEND_SOFT=0)
    target_compile_definitions(bsp PUBLIC OLED_I2C_BACKEND_SOFT=0)
    message(STATUS "OLED IIC backend: HARD (I2C2, PB10/PB11)")
else()
    message(STATUS "OLED IIC backend: SOFT (GPIO bit-bang, PB10/PB11)")
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Link application; PUBLIC dependencies propagate Components, BSP, FreeRTOS
# and STM32CubeMX usage requirements (include paths and compile definitions).
target_link_libraries(${CMAKE_PROJECT_NAME} app)

# Sync a flashable BIN on every link
add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary
            $<TARGET_FILE:${CMAKE_PROJECT_NAME}>
            ${CMAKE_PROJECT_NAME}.bin
    COMMENT "Generating ${CMAKE_PROJECT_NAME}.bin"
)
