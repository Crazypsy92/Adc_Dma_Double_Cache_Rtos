/**
 * @file freertos_task.h
 * @brief FreeRTOS 任务管理接口
 */
#ifndef __FREERTOS_TASK_H
#define __FREERTOS_TASK_H

/** @brief 创建 ADC 消费任务与 UI 任务并启动调度器（不返回） */
void freertos_start(void);

#endif /* __FREERTOS_TASK_H */
