/**
 * @file    vofa_plot.c
 * @brief   VOFA+ FireWater 文本协议波形输出实现
 * @details 每 100 ms 发送一行 "ch0_mv,ch1_mv\n"，VOFA+ 选择 FireWater 引擎即可
 *          同时观察 PA0/PA1 两路电压波形。发送在 UI 任务中完成，ADC 任务优先级
 *          更高，串口等待期间仍可被 ADC 任务抢占，不会造成双缓冲丢块。
 */
#include "vofa_plot.h"

#include <stdio.h>
#include "debug_uart.h"
#include "delay.h"
#include "adc_double_cache.h"

static volatile uint8_t s_vofa_enabled = VOFA_PLOT_DEFAULT_ENABLED;
static uint32_t s_vofa_last_ms;
static uint8_t  s_vofa_inited;

void VofaPlot_Init(void)
{
    s_vofa_last_ms = GetTick_ms();
    s_vofa_inited  = 1U;
}

void VofaPlot_Task(void)
{
    uint32_t now;
    uint16_t ch0_mv;
    uint16_t ch1_mv;
    char line[32];
    int len;

    if (s_vofa_enabled == 0U)
    {
        return;
    }

    now = GetTick_ms();
    if ((s_vofa_inited != 0U) && ((now - s_vofa_last_ms) < VOFA_PLOT_PERIOD_MS))
    {
        return;
    }
    s_vofa_last_ms = now;
    s_vofa_inited  = 1U;

    ch0_mv = adc_double_sys.ch0_mv;
    ch1_mv = adc_double_sys.ch1_mv;

    len = snprintf(line, sizeof(line), "%u,%u\n",
                   (unsigned)ch0_mv, (unsigned)ch1_mv);
    if (len <= 0)
    {
        return;
    }
    if ((size_t)len >= sizeof(line))
    {
        len = (int)(sizeof(line) - 1U);
    }

    for (int i = 0; i < len; i++)
    {
        while (!LL_USART_IsActiveFlag_TXE(huart_debug)) { }
        LL_USART_TransmitData8(huart_debug, (uint8_t)line[i]);
    }
}

void VofaPlot_SetEnabled(uint8_t enable)
{
    s_vofa_enabled = (enable != 0U) ? 1U : 0U;
}

uint8_t VofaPlot_IsEnabled(void)
{
    return s_vofa_enabled;
}
