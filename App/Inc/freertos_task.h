/**
 * @file freertos_task.h
 * @brief FreeRTOS 任务管理接口
 * @details 启动后只运行两个应用任务：
 *          - adc_task（优先级 3）：消费 ADC DMA 的 A/B 半区；
 *          - ui_task （优先级 2）：驱动菜单、按键、编码器和 VOFA+ 输出。
 *          定时器服务任务由 FreeRTOS 内核创建，用于事件组的 ISR 延迟置位。
 */
#ifndef PROJECT_APP_FREERTOS_TASK_H
#define PROJECT_APP_FREERTOS_TASK_H

/**
 * @brief 创建 ADC 消费任务与 UI 任务并启动调度器
 * @note 调度器启动成功后本函数不返回；堆内存不足时进入 Error_Handler()。
 *       必须在所有 RTOS 对象和应用外设初始化完成后调用。
 */
void freertos_start(void);

#endif /* PROJECT_APP_FREERTOS_TASK_H */
