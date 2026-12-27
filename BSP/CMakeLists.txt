# Board support package: STM32F103C8T6 peripherals and on-board devices.
# This layer may depend on CubeMX HAL/LL and FreeRTOS, but never on the App layer.
add_library(bsp STATIC
    Src/delay.c
    Src/key_port.c
    Src/ec11_port.c
    Src/i2c_interface.c
    Src/oled_port.c
    Src/adc_double_cache.c
)

target_include_directories(bsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Inc)
# key_port/ec11_port use the generic multi_button state machine.
target_link_libraries(bsp PUBLIC freertos stm32cubemx button)
