# Application layer: RTOS task orchestration, menu behavior and VOFA+ output.
add_library(app STATIC
    Src/freertos_task.c
    Src/app_menu.c
    Src/vofa_plot.c
)

target_include_directories(app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Inc)
target_link_libraries(app PUBLIC components bsp button freertos stm32cubemx)
