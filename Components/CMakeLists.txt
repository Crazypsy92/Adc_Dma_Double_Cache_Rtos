# Generic button state machine. It has no hardware dependency and is also used by
# the BSP key/encoder port layer, so keep it as a separate low-level library.
add_library(button STATIC Src/multi_button.c)
target_include_directories(button PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Inc)

# Reusable UI components (OLED core, menu framework_hal). Their hardware access
# stays behind the port layer in BSP.
add_library(components STATIC
    Src/oled.c
    Src/oled_data.c
    Src/free_menu.c
    Src/menu_hal.c
)

target_include_directories(components PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Inc)
target_link_libraries(components PUBLIC bsp button)
