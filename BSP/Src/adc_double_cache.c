/**
 * @file    adc_double_cache.c
 * @brief   ADC1 + DMA1_Channel1 循环模式双缓冲（A/B 半区）RTOS 驱动实现
 * @details 从 LL/RTOS 参考工程的 ADC_Double_Cache_Area.c 移植：
 *          - DMA 循环模式，HT 表示 Buffer A 满，TC 表示 Buffer B 满；
 *          - ISR 仅置 EventGroup 位（修正了参考工程 TC 误置 HALF 位的 bug）；
 *          - 数据平均/电压换算放在 ADC 任务里完成。
 */
#include "adc_double_cache.h"

#include <stdio.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"

adc_rtos_dev_t adc_double_sys;

void ADC_RTOS_Init(void)
{
    memset(adc_double_sys.dma_buffer, 0, sizeof(adc_double_sys.dma_buffer));

    adc_double_sys.ch0_raw = 0U;
    adc_double_sys.ch1_raw = 0U;
    adc_double_sys.ch0_mv  = 0U;
    adc_double_sys.ch1_mv  = 0U;
    adc_double_sys.blocks_a = 0U;
    adc_double_sys.blocks_b = 0U;
    adc_double_sys.ht_irqs  = 0U;
    adc_double_sys.tc_irqs  = 0U;
    adc_double_sys.dma_errors = 0U;
    adc_double_sys.samples_total = 0U;
    adc_double_sys.running = 0U;
    adc_double_sys.wave_head = 0U;
    adc_double_sys.wave_count = 0U;
    adc_double_sys.wave_decim = 0U;

    if (adc_double_sys.event_group == NULL)
    {
        adc_double_sys.event_group = xEventGroupCreate();
    }
    if (adc_double_sys.event_group == NULL)
    {
        printf("Error: ADC EventGroup Create Failed!\r\n");
    }
    else
    {
        printf("ADC Double Buffer (RTOS) Init OK. Half=%u Full=%u\r\n",
               (unsigned)ADC_HALF_BUF_SIZE, (unsigned)ADC_FULL_BUF_SIZE);
    }
}

void ADC_RTOS_Start(void)
{
    const uint32_t ch = LL_DMA_CHANNEL_1;

    if (adc_double_sys.event_group == NULL)
    {
        return;
    }

    /* 1. 停止外设，避免在配置过程中产生 DMA 请求 */
    LL_DMA_DisableIT_HT(DMA1, ch);
    LL_DMA_DisableIT_TC(DMA1, ch);
    LL_DMA_DisableIT_TE(DMA1, ch);
    LL_DMA_DisableChannel(DMA1, ch);
    LL_ADC_Disable(ADC1);

    LL_DMA_ClearFlag_GI1(DMA1);
    LL_DMA_ClearFlag_HT1(DMA1);
    LL_DMA_ClearFlag_TC1(DMA1);
    LL_DMA_ClearFlag_TE1(DMA1);

    /* 2. 配置 DMA 循环模式（总长 A+B） */
    LL_DMA_SetDataTransferDirection(DMA1, ch, LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
    LL_DMA_SetChannelPriorityLevel(DMA1, ch, LL_DMA_PRIORITY_HIGH);
    LL_DMA_SetMode(DMA1, ch, LL_DMA_MODE_CIRCULAR);
    LL_DMA_SetPeriphIncMode(DMA1, ch, LL_DMA_PERIPH_NOINCREMENT);
    LL_DMA_SetMemoryIncMode(DMA1, ch, LL_DMA_MEMORY_INCREMENT);
    LL_DMA_SetPeriphSize(DMA1, ch, LL_DMA_PDATAALIGN_HALFWORD);
    LL_DMA_SetMemorySize(DMA1, ch, LL_DMA_MDATAALIGN_HALFWORD);
    LL_DMA_SetPeriphAddress(DMA1, ch,
                            LL_ADC_DMA_GetRegAddr(ADC1, LL_ADC_DMA_REG_REGULAR_DATA));
    LL_DMA_SetMemoryAddress(DMA1, ch, (uint32_t)adc_double_sys.dma_buffer);
    LL_DMA_SetDataLength(DMA1, ch, ADC_FULL_BUF_SIZE);

    /* 启动前打印日志，避免串口阻塞期间 DMA 已经产生 HT/TC 事件 */
    printf("ADC DMA Double Buffer Started.\r\n");

    /* 3. 开启 HT(A 满) / TC(B 满) / TE 中断，启动通道 */
    LL_DMA_EnableIT_HT(DMA1, ch);
    LL_DMA_EnableIT_TC(DMA1, ch);
    LL_DMA_EnableIT_TE(DMA1, ch);
    LL_DMA_EnableChannel(DMA1, ch);

    /* 4. 启动 ADC：上电 -> 校准 -> 连续转换 + 无限 DMA 请求 */
    LL_ADC_Enable(ADC1);
    vTaskDelay(pdMS_TO_TICKS(1));

    LL_ADC_StartCalibration(ADC1);
    {
        uint32_t timeout = 1000000U;
        while ((LL_ADC_IsCalibrationOnGoing(ADC1) != 0U) && (timeout-- != 0U)) { }
    }

    LL_ADC_ClearFlag_EOS(ADC1);
    LL_ADC_REG_SetDMATransfer(ADC1, LL_ADC_REG_DMA_TRANSFER_UNLIMITED);
    LL_ADC_REG_StartConversionSWStart(ADC1);

    adc_double_sys.running = 1U;
}

void ADC_RTOS_Stop(void)
{
    const uint32_t ch = LL_DMA_CHANNEL_1;

    adc_double_sys.running = 0U;

    LL_DMA_DisableIT_HT(DMA1, ch);
    LL_DMA_DisableIT_TC(DMA1, ch);
    LL_DMA_DisableIT_TE(DMA1, ch);
    LL_DMA_DisableChannel(DMA1, ch);
    LL_DMA_ClearFlag_GI1(DMA1);
    LL_ADC_Disable(ADC1);

    if (adc_double_sys.event_group != NULL)
    {
        (void)xEventGroupClearBits(adc_double_sys.event_group,
                                   EVT_ADC_HALF_CPLT | EVT_ADC_FULL_CPLT);
    }
}

void ADC_RTOS_ResetStats(void)
{
    taskENTER_CRITICAL();
    adc_double_sys.blocks_a = 0U;
    adc_double_sys.blocks_b = 0U;
    adc_double_sys.ht_irqs  = 0U;
    adc_double_sys.tc_irqs  = 0U;
    adc_double_sys.dma_errors = 0U;
    adc_double_sys.samples_total = 0U;
    taskEXIT_CRITICAL();
}

uint16_t *ADC_Get_BufferA_Addr(void)
{
    return &adc_double_sys.dma_buffer[0];
}

uint16_t *ADC_Get_BufferB_Addr(void)
{
    return &adc_double_sys.dma_buffer[ADC_HALF_BUF_SIZE];
}

uint8_t ADC_Get_DMA_Status(uint32_t *remaining, uint32_t *written)
{
    uint32_t current_cndt = LL_DMA_GetDataLength(DMA1, LL_DMA_CHANNEL_1);
    uint32_t data_written = ADC_FULL_BUF_SIZE - current_cndt;

    if (remaining != NULL) *remaining = current_cndt;
    if (written != NULL)   *written = data_written;

    return (data_written < ADC_HALF_BUF_SIZE) ? 0U : 1U;
}

void ADC_RTOS_ProcessBlock(const uint16_t *pData, uint32_t len, uint8_t block_b)
{
    uint32_t sum_ch0 = 0U;
    uint32_t sum_ch1 = 0U;
    uint32_t count = len / 2U;

    if (count == 0U)
    {
        return;
    }

    /* 数据排列：CH0, CH1, CH0, CH1 ... */
    for (uint32_t i = 0U; i < (count * 2U); i += 2U)
    {
        sum_ch0 += pData[i];
        sum_ch1 += pData[i + 1U];
    }

    uint16_t raw0 = (uint16_t)(sum_ch0 / count);
    uint16_t raw1 = (uint16_t)(sum_ch1 / count);
    uint16_t mv0  = (uint16_t)(((uint32_t)raw0 * 3300U) / 4095U);
    uint16_t mv1  = (uint16_t)(((uint32_t)raw1 * 3300U) / 4095U);

    adc_double_sys.ch0_raw = raw0;
    adc_double_sys.ch1_raw = raw1;
    adc_double_sys.ch0_mv  = mv0;
    adc_double_sys.ch1_mv  = mv1;
    adc_double_sys.samples_total += len;

    if (block_b != 0U)
    {
        adc_double_sys.blocks_b++;
    }
    else
    {
        adc_double_sys.blocks_a++;
    }

    /* OLED 波形环：抽取降速到约 70 Hz，64 点约 0.9 s 窗口 */
    if (++adc_double_sys.wave_decim >= ADC_WAVE_DECIM)
    {
        adc_double_sys.wave_decim = 0U;
        adc_double_sys.wave_ch0[adc_double_sys.wave_head] = mv0;
        adc_double_sys.wave_ch1[adc_double_sys.wave_head] = mv1;
        adc_double_sys.wave_head = (uint16_t)((adc_double_sys.wave_head + 1U) % ADC_WAVE_POINTS);
        if (adc_double_sys.wave_count < ADC_WAVE_POINTS)
        {
            adc_double_sys.wave_count++;
        }
    }
}

void ADC_RTOS_GetWave(uint16_t *ch0_mv, uint16_t *ch1_mv, uint16_t *count)
{
    if ((ch0_mv == NULL) || (ch1_mv == NULL) || (count == NULL))
    {
        return;
    }

    taskENTER_CRITICAL();
    {
        uint16_t n = adc_double_sys.wave_count;
        uint16_t start = (uint16_t)((adc_double_sys.wave_head + ADC_WAVE_POINTS - n) % ADC_WAVE_POINTS);

        for (uint16_t i = 0U; i < n; i++)
        {
            uint16_t idx = (uint16_t)((start + i) % ADC_WAVE_POINTS);
            ch0_mv[i] = adc_double_sys.wave_ch0[idx];
            ch1_mv[i] = adc_double_sys.wave_ch1[idx];
        }
        *count = n;
    }
    taskEXIT_CRITICAL();
}

void ADC_DMA_Double_IRQHandler(void)
{
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;

    if (LL_DMA_IsActiveFlag_HT1(DMA1))
    {
        LL_DMA_ClearFlag_HT1(DMA1);
        adc_double_sys.ht_irqs++;
        if (adc_double_sys.event_group != NULL)
        {
            (void)xEventGroupSetBitsFromISR(adc_double_sys.event_group,
                                            EVT_ADC_HALF_CPLT,
                                            &xHigherPriorityTaskWoken);
        }
    }

    if (LL_DMA_IsActiveFlag_TC1(DMA1))
    {
        LL_DMA_ClearFlag_TC1(DMA1);
        adc_double_sys.tc_irqs++;
        if (adc_double_sys.event_group != NULL)
        {
            (void)xEventGroupSetBitsFromISR(adc_double_sys.event_group,
                                            EVT_ADC_FULL_CPLT,
                                            &xHigherPriorityTaskWoken);
        }
    }

    if (LL_DMA_IsActiveFlag_TE1(DMA1))
    {
        LL_DMA_ClearFlag_TE1(DMA1);
        adc_double_sys.dma_errors++;
    }

    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}
