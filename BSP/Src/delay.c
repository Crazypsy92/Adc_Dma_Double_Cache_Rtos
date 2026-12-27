/**
 * @file    delay.c
 * @brief   统一时间基准实现（FreeRTOS 工程版）
 */
#include "bsp_includes.h"

#define DWT_CYCCNT  (*(volatile uint32_t *)0xE0001004U)
#define DWT_CTRL    (*(volatile uint32_t *)0xE0001000U)
#define DEMCR       (*(volatile uint32_t *)0xE000EDFCU)

extern uint32_t SystemCoreClock;

void DWT_Init(void)
{
    DEMCR      |= (1U << 24);   /* TRCENA: enable DWT */
    DWT_CYCCNT  = 0U;
    DWT_CTRL   |= 1U;           /* CYCCNTENA */
}

void Delay_us(uint32_t us)
{
    uint32_t start = DWT_CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000U);

    while ((DWT_CYCCNT - start) < ticks) { }
}

void DWT_Delay_us(uint32_t us)
{
    Delay_us(us);
}

void DWT_Delay_ms(uint32_t ms)
{
    uint32_t start = DWT_CYCCNT;
    uint32_t ticks = ms * (SystemCoreClock / 1000U);

    while ((DWT_CYCCNT - start) < ticks) { }
}

void Delay_ms(uint32_t ms)
{
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING)
    {
        TickType_t t = pdMS_TO_TICKS(ms);
        vTaskDelay((t == 0U) ? 1U : t);
    }
    else
    {
        uint32_t start = HAL_GetTick();
        while ((HAL_GetTick() - start) < ms) { }
    }
}

uint32_t GetTick_ms(void)
{
    return HAL_GetTick();
}

uint32_t GetCycles(void)
{
    return DWT_CYCCNT;
}

uint32_t CyclesToUs(uint32_t cycles)
{
    return cycles / (SystemCoreClock / 1000000U);
}

#if ENABLE_PRINTF_REDIRECT
/* newlib syscalls.c 的 _write() 逐个字符调用 __io_putchar() */
int __io_putchar(int ch)
{
    while (!LL_USART_IsActiveFlag_TXE(huart_debug)) { }
    LL_USART_TransmitData8(huart_debug, (uint8_t)ch);
    return ch;
}
#endif
