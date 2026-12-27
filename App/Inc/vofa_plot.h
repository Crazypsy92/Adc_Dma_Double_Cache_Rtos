/**
 * @file    vofa_plot.h
 * @brief   VOFA+ FireWater 文本协议波形输出（双通道 ADC 电压）
 * @details 每 VOFA_PLOT_PERIOD_MS 通过调试串口发送一行：
 *            "ch0_mv,ch1_mv\n"
 *          ch0_mv/ch1_mv 分别为 PA0/PA1 最新块平均电压（mV，0..3300）。
 *          默认上电开启，可在 OLED 菜单 Control -> Vofa Plot 开关。
 * @note   仅由 UI 任务调用；串口采用查询发送，会短暂占用 UI 任务，
 *         但不会阻塞优先级更高的 ADC 消费任务。
 */
#ifndef PROJECT_APP_VOFA_PLOT_H
#define PROJECT_APP_VOFA_PLOT_H

#include <stdint.h>

/* 发送周期（ms），默认 10 Hz */
#ifndef VOFA_PLOT_PERIOD_MS
#define VOFA_PLOT_PERIOD_MS        100U
#endif

/* 默认上电即开启 FireWater 流 */
#ifndef VOFA_PLOT_DEFAULT_ENABLED
#define VOFA_PLOT_DEFAULT_ENABLED  1U
#endif

/** @brief 初始化模块（记录起始节拍） */
void VofaPlot_Init(void);

/** @brief 周期任务：达到 100 ms 时发送一行 "ch0_mv,ch1_mv\n"（在 UI 任务中调用） */
void VofaPlot_Task(void);

/** @brief 开/关 VOFA+ 数据流 */
void VofaPlot_SetEnabled(uint8_t enable);

/** @brief 当前是否开启 */
uint8_t VofaPlot_IsEnabled(void);

#endif /* PROJECT_APP_VOFA_PLOT_H */
