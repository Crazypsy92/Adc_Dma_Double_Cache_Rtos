/**
 * @file    adc_double_cache.h
 * @brief   ADC1 + DMA1_Channel1 循环模式双缓冲（A/B 半区）RTOS 驱动
 * @details 从 LL/RTOS 工程 ADC_Double_Cache_Area 移植到 CMake + HAL/LL + FreeRTOS 架构。
 *          DMA 循环模式一次搬运 ADC_FULL_BUF_SIZE 个半字：
 *            - HT 中断：Buffer A（前半段）就绪 -> EVT_ADC_HALF_CPLT
 *            - TC 中断：Buffer B（后半段）就绪 -> EVT_ADC_FULL_CPLT
 *          ISR 只置 EventGroup 位，数据处理在 ADC 任务中完成。
 *          引脚：PA0 = ADC1_IN0，PA1 = ADC1_IN1。
 */
#ifndef __ADC_DOUBLE_CACHE_H__
#define __ADC_DOUBLE_CACHE_H__

#include "main.h"
#include "FreeRTOS.h"
#include "event_groups.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- 配置参数 --- */
#define ADC_CH_NUM          2U      /* PA0, PA1 */
#define ADC_SAMPLES_PER_CH  64U     /* 每个通道每半区的采样数 */
#define ADC_HALF_BUF_SIZE   (ADC_CH_NUM * ADC_SAMPLES_PER_CH) /* 128 */
#define ADC_FULL_BUF_SIZE   (ADC_HALF_BUF_SIZE * 2U)          /* 256 */

/* --- OLED 波形页使用的采样环（约 0.9 s 窗口） --- */
#define ADC_WAVE_POINTS     64U     /* 保存最近 64 个点 */
#define ADC_WAVE_DECIM      16U     /* 每 16 个半区块记录 1 点（约 14 ms/点） */

/* --- 事件标志位 --- */
#define EVT_ADC_HALF_CPLT   (1U << 0) /* Buffer A（前半段）就绪 */
#define EVT_ADC_FULL_CPLT   (1U << 1) /* Buffer B（后半段）就绪 */

/* --- 设备实例 --- */
typedef struct {
    uint16_t dma_buffer[ADC_FULL_BUF_SIZE]; /* 原始 DMA 数据区（A + B） */
    EventGroupHandle_t event_group;         /* RTOS 同步事件组 */
    volatile uint16_t ch0_raw;              /* CH0 最新块平均值 */
    volatile uint16_t ch1_raw;              /* CH1 最新块平均值 */
    volatile uint16_t ch0_mv;               /* CH0 最新块平均电压 mV */
    volatile uint16_t ch1_mv;               /* CH1 最新块平均电压 mV */
    volatile uint32_t blocks_a;             /* 已处理 Buffer A 块数 */
    volatile uint32_t blocks_b;             /* 已处理 Buffer B 块数 */
    volatile uint32_t ht_irqs;              /* HT 中断次数（用于丢块估算） */
    volatile uint32_t tc_irqs;              /* TC 中断次数 */
    volatile uint32_t dma_errors;           /* DMA 传输错误次数 */
    volatile uint32_t samples_total;        /* 已消费样本总数（含两通道） */
    volatile uint8_t  running;              /* 1 = ADC+DMA 已启动 */

    /* OLED 波形环：ADC 任务写入，UI 任务读取 */
    uint16_t wave_ch0[ADC_WAVE_POINTS];
    uint16_t wave_ch1[ADC_WAVE_POINTS];
    uint16_t wave_head;                     /* 下一个写入位置 */
    uint16_t wave_count;                    /* 有效点数 0..ADC_WAVE_POINTS */
    uint16_t wave_decim;                    /* 抽取计数 */
} adc_rtos_dev_t;

extern adc_rtos_dev_t adc_double_sys;

/* --- 接口 --- */
/** @brief 初始化事件组与统计（调度器启动前调用，xEventGroupCreate 可用） */
void ADC_RTOS_Init(void);

/** @brief 配置 DMA 循环模式并启动 ADC 连续转换（任务上下文调用） */
void ADC_RTOS_Start(void);

/** @brief 停止 ADC/DMA（任务上下文调用） */
void ADC_RTOS_Stop(void);

/** @brief 清空处理统计（不清 DMA 缓冲） */
void ADC_RTOS_ResetStats(void);

/** @brief 返回 Buffer A / B 首地址 */
uint16_t *ADC_Get_BufferA_Addr(void);
uint16_t *ADC_Get_BufferB_Addr(void);

/** @brief 获取 DMA 当前写入位置：0=正在写 Buffer A，1=正在写 Buffer B */
uint8_t ADC_Get_DMA_Status(uint32_t *remaining, uint32_t *written);

/** @brief 在任务中处理一个半区：按 CH0,CH1 交错求平均并更新统计 */
void ADC_RTOS_ProcessBlock(const uint16_t *pData, uint32_t len, uint8_t block_b);

/** @brief 复制最近波形点到调用者缓冲（按时间从旧到新排列，调用者保证 ch0/ch1 有 ADC_WAVE_POINTS 空间） */
void ADC_RTOS_GetWave(uint16_t *ch0_mv, uint16_t *ch1_mv, uint16_t *count);

/** @brief DMA1_Channel1 中断入口（stm32f1xx_it.c 调用） */
void ADC_DMA_Double_IRQHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* __ADC_DOUBLE_CACHE_H__ */
