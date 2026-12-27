/**
 * @file freertos_task.c
 * @brief FreeRTOS 任务实现（ADC 双缓冲消费任务 + 菜单 UI 任务）
 */
#include "freertos_task.h"

#include "FreeRTOS.h"
#include "task.h"
#include "event_groups.h"
#include "main.h"
#include "adc_double_cache.h"
#include "app_menu.h"
#include "key_port.h"
#include "vofa_plot.h"

/*
 * 任务资源预算（栈单位为 FreeRTOS 的 StackType_t，Cortex-M3 下 1 word = 4 B）：
 *   adc_task : 优先级 3，1.0 KB 栈，只做整数平均/统计，及时消费 A/B 半区；
 *   ui_task  : 优先级 2，1.5 KB 栈，菜单/OLED/按键/串口输出均可阻塞较久；
 *   优先级顺序保证串口查询发送或 OLED 刷新不会拖慢 ADC 数据消费。
 */
#define ADC_TASK_STACK      256U   /* words, 1 KB */
#define ADC_TASK_PRIORITY   3U     /* 高于 UI，避免半区数据来不及处理 */
#define UI_TASK_STACK       384U   /* words, 1.5 KB（含菜单/printf 栈） */
#define UI_TASK_PRIORITY    2U

static TaskHandle_t adc_task_handle = NULL;
static TaskHandle_t ui_task_handle  = NULL;

static void adc_task(void *pvParameters);
static void ui_task(void *pvParameters);

void freertos_start(void)
{
    if (xTaskCreate((TaskFunction_t)adc_task,
                    "adc_task",
                    (configSTACK_DEPTH_TYPE)ADC_TASK_STACK,
                    NULL,
                    (UBaseType_t)ADC_TASK_PRIORITY,
                    &adc_task_handle) != pdPASS)
    {
        Error_Handler();
    }

    if (xTaskCreate((TaskFunction_t)ui_task,
                    "ui_task",
                    (configSTACK_DEPTH_TYPE)UI_TASK_STACK,
                    NULL,
                    (UBaseType_t)UI_TASK_PRIORITY,
                    &ui_task_handle) != pdPASS)
    {
        Error_Handler();
    }

    vTaskStartScheduler();

    /* 仅 heap 不足导致调度器启动失败时会走到这里 */
    Error_Handler();
}

/**
 * @brief ADC 消费任务：等 EventGroup 位，处理 Buffer A/B
 */
static void adc_task(void *pvParameters)
{
    (void)pvParameters;

    /* 在任务上下文启动 ADC+DMA（内部使用 vTaskDelay 等待 ADC 稳定） */
    ADC_RTOS_Start();

    for (;;)
    {
        EventBits_t bits = xEventGroupWaitBits(adc_double_sys.event_group,
                                               EVT_ADC_HALF_CPLT | EVT_ADC_FULL_CPLT,
                                               pdTRUE,   /* 退出清除标志 */
                                               pdFALSE,  /* 任意一个即可 */
                                               portMAX_DELAY);

        if ((bits & EVT_ADC_HALF_CPLT) != 0U)
        {
            ADC_RTOS_ProcessBlock(ADC_Get_BufferA_Addr(),
                                  ADC_HALF_BUF_SIZE, 0U);
        }
        if ((bits & EVT_ADC_FULL_CPLT) != 0U)
        {
            ADC_RTOS_ProcessBlock(ADC_Get_BufferB_Addr(),
                                  ADC_HALF_BUF_SIZE, 1U);
        }
    }
}

/**
 * @brief UI 任务：5 ms 节拍驱动按键/编码器与菜单刷新
 */
static void ui_task(void *pvParameters)
{
    const TickType_t period = pdMS_TO_TICKS(5);
    TickType_t last_wake = xTaskGetTickCount();

    (void)pvParameters;

    for (;;)
    {
        AppMenu_Task();
        Key_ProcessEvents();
        VofaPlot_Task();
        xTaskDelayUntil(&last_wake, period);
    }
}
