/**
  ******************************************************************************
  * @file    dma.c
  * @brief   DMA controller clock and DMA1_Channel1 (ADC1) interrupt init
  * @note    DMA priority MUST be numerically >= configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY
  *          (5) because the ISR calls xEventGroupSetBitsFromISR().
  ******************************************************************************
  */
#include "dma.h"

void MX_DMA_Init(void)
{
  /* DMA controller clock enable */
  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_DMA1);

  /* DMA1_Channel1_IRQn interrupt configuration (ADC1 dual buffer) */
  NVIC_SetPriority(DMA1_Channel1_IRQn,
                   NVIC_EncodePriority(NVIC_GetPriorityGrouping(), 5, 0));
  NVIC_EnableIRQ(DMA1_Channel1_IRQn);
}
