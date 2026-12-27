/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  * @details        ADC1 (PA0/PA1) + DMA1_Channel1 循环双缓冲 + FreeRTOS + OLED 菜单
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "usart.h"
#include "gpio.h"

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);

int main(void)
{
  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* Configure the system clock */
  SystemClock_Config();

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
#if DEBUG_UART_PORT == 2
  MX_USART2_UART_Init();
#else
  MX_USART1_UART_Init();
#endif
  MX_ADC1_Init();

  /* USER CODE BEGIN 2 */
  /* 统一时间基准：DWT 微秒（软件 I2C）+ HAL/TIM4 毫秒 */
  DWT_Init();

  /* 按键驱动（KEY1/KEY2，LED） */
  KEY_Init();

  /* OLED 上电稳定后初始化 */
  Delay_ms(100);
  OLED_Init(&g_oled);
  OLED_Clear(&g_oled);

  /* ADC 双缓冲 RTOS 对象（事件组） */
  ADC_RTOS_Init();

  /* EC11 + OLED 菜单系统初始化 */
  AppMenu_Init();

  /* VOFA+ FireWater 波形输出模块 */
  VofaPlot_Init();

  /* 创建任务并启动 FreeRTOS 调度器（不返回） */
  freertos_start();
  /* USER CODE END 2 */

  while (1)
  {
  }
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  LL_FLASH_SetLatency(LL_FLASH_LATENCY_2);
  while(LL_FLASH_GetLatency()!= LL_FLASH_LATENCY_2)
  {
  }
  LL_RCC_HSE_Enable();

   /* Wait till HSE is ready */
  while(LL_RCC_HSE_IsReady() != 1)
  {

  }
  LL_RCC_PLL_ConfigDomain_SYS(LL_RCC_PLLSOURCE_HSE_DIV_1, LL_RCC_PLL_MUL_9);
  LL_RCC_PLL_Enable();

   /* Wait till PLL is ready */
  while(LL_RCC_PLL_IsReady() != 1)
  {

  }
  LL_RCC_SetAHBPrescaler(LL_RCC_SYSCLK_DIV_1);
  LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_DIV_2);
  LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_DIV_1);
  LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PLL);

   /* Wait till System clock is ready */
  while(LL_RCC_GetSysClkSource() != LL_RCC_SYS_CLKSOURCE_STATUS_PLL)
  {

  }
  LL_SetSystemCoreClock(72000000);

  /* ADC clock = PCLK2 / 6 = 12 MHz (F103 ADC max 14 MHz) */
  LL_RCC_SetADCClockSource(LL_RCC_ADC_CLKSRC_PCLK2_DIV_6);

   /* Update the time base (HAL tick on TIM4) */
  if (HAL_InitTick (TICK_INT_PRIORITY) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief  Period elapsed callback in non blocking mode (TIM4 HAL tick)
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM4)
  {
    HAL_IncTick();
  }
}

/**
  * @brief  This function is executed in case of error occurrence.
  */
void Error_Handler(void)
{
  __disable_irq();
  while (1)
  {
  }
}
