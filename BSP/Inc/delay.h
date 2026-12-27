/**
 * @file    delay.h
 * @brief   统一时间基准（FreeRTOS 工程版）
 * @details SysTick 交给 FreeRTOS 做系统节拍，HAL 时基使用 TIM4；
 *          DWT 周期计数器用于微秒延时（软件 I2C 时序），
 *          GetTick_ms() 返回 HAL 毫秒时基。
 */
#ifndef __DELAY_H_
#define __DELAY_H_

/* ================================================================================== */
/* 配置选项                                                           */
/* ================================================================================== */

/** @brief 1=启用 printf 串口重定向（USART2 PA2/PA3, 115200） */
#define ENABLE_PRINTF_REDIRECT   1

/** @brief 调试串口选择：1=USART1(PA9/PA10)，2=USART2(PA2/PA3)，默认与 CMake 工程一致用 USART1 */
#ifndef DEBUG_UART_PORT
#define DEBUG_UART_PORT 1
#endif
#if DEBUG_UART_PORT == 2
#define huart_debug USART2
#else
#define huart_debug USART1
#endif

#include "bsp_includes.h"

/* ================================================================================== */
/* 公共函数                                                           */
/* ================================================================================== */

/** @brief 初始化 DWT 周期计数器（main 中、OLED 初始化前调用一次） */
void DWT_Init(void);

/** @brief 微秒级阻塞延时（DWT） */
void Delay_us(uint32_t us);

/** @brief 毫秒级延时：调度器运行中走 vTaskDelay，否则忙等 HAL tick */
void Delay_ms(uint32_t ms);

/** @brief 兼容 FreeRTOS_Demo 的接口命名 */
#define delay_us(us)    Delay_us(us)
#define delay_ms(ms)    Delay_ms(ms)

/** @brief 读取毫秒时基（HAL_GetTick） */
uint32_t GetTick_ms(void);

/** @brief 读取 DWT 原始周期计数 */
uint32_t GetCycles(void);

/** @brief 将 DWT 周期差换算为微秒 */
uint32_t CyclesToUs(uint32_t cycles);

/** @brief 兼容 FreeRTOS_Demo 的 DWT 接口 */
void DWT_Delay_us(uint32_t us);
void DWT_Delay_ms(uint32_t ms);

#if ENABLE_PRINTF_REDIRECT
#include <stdio.h>
/** @brief newlib syscalls.c 的 _write 出口 */
int __io_putchar(int ch);
#endif

#endif /* __DELAY_H_ */
