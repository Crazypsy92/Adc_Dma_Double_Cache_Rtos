/**
 * @file    debug_uart.h
 * @brief   调试串口硬件映射
 * @details 调试串口由编译选项 DEBUG_UART_PORT 选择，默认 USART1(PA9/PA10)。
 *          printf 重定向、VOFA+ 波形输出和菜单统计打印共用此串口。
 *          同一时刻仅应有一个串口工具/进程占用该端口。
 */
#ifndef PROJECT_BSP_DEBUG_UART_H
#define PROJECT_BSP_DEBUG_UART_H

#include "main.h"

/** @brief 调试串口选择：1=USART1(PA9/PA10)，2=USART2(PA2/PA3) */
#ifndef DEBUG_UART_PORT
#define DEBUG_UART_PORT 1
#endif

/** @brief 调试串口波特率（与 Core/Src/usart.c 保持一致） */
#ifndef DEBUG_UART_BAUDRATE
#define DEBUG_UART_BAUDRATE 115200U
#endif

#if DEBUG_UART_PORT == 2
#define huart_debug USART2
#else
#define huart_debug USART1
#endif

#endif /* PROJECT_BSP_DEBUG_UART_H */
