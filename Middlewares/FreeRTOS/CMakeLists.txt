# FreeRTOS V11.3.3 kernel + Cortex-M3 GCC port (target name: freertos)
add_library(freertos STATIC
    source/croutine.c
    source/event_groups.c
    source/list.c
    source/queue.c
    source/stream_buffer.c
    source/tasks.c
    source/timers.c
    portable/GCC/ARM_CM3/port.c
    portable/MemMang/heap_4.c
)

# FreeRTOSConfig (freertos_config.h) is an application configuration file.
target_include_directories(freertos PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/portable/GCC/ARM_CM3
    ${CMAKE_SOURCE_DIR}/Config/Inc
)
