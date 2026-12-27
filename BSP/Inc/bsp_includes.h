/**
 * @file bsp_includes.h
 * @brief BSP 总头文件（统一入口）
 * @details 参考 FreeRTOS_Demo 的 BSP 架构：应用与驱动头文件都从这里进入。
 */
#ifndef __BSP_INCLUDES_H__
#define __BSP_INCLUDES_H__

/* Includes ------------------------------------------------------------------*/
#include "main.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>

#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "queue.h"
#include "event_groups.h"
#include "timers.h"

/* BSP 模块 */
#include "freertos_task.h"
#include "delay.h"
#include "key_port.h"
#include "multi_button.h"
#include "ec11_port.h"
#include "i2c_interface.h"
#include "oled_port.h"
#include "oled.h"
#include "free_menu.h"
#include "menu_hal.h"
#include "app_menu.h"
#include "adc_double_cache.h"
#include "vofa_plot.h"

#define DEBUG 1
#if DEBUG
#define DEBUG_PRINTF(fmt, ...) printf(fmt, ##__VA_ARGS__)
#else
#define DEBUG_PRINTF(fmt, ...) do {} while (0)
#endif

#ifndef App_Printf
#define App_Printf(...) printf(__VA_ARGS__)
#endif

#endif /* __BSP_INCLUDES_H__ */
