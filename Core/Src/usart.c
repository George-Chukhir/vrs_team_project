/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    usart.c
  * @brief   This file provides code for the configuration
  *          of the USART instances.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "usart.h"

/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* USART2 init function */

void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  LL_USART_InitTypeDef USART_InitStruct = {0};

  LL_GPIO_InitTypeDef GPIO_InitStruct = {0};

  /* Peripheral clock enable */
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_USART2);

  LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
  /**USART2 GPIO Configuration
  PA2   ------> USART2_TX
  PA15   ------> USART2_RX
  */
  GPIO_InitStruct.Pin = LL_GPIO_PIN_2|LL_GPIO_PIN_15;
  GPIO_InitStruct.Mode = LL_GPIO_MODE_ALTERNATE;
  GPIO_InitStruct.Speed = LL_GPIO_SPEED_FREQ_HIGH;
  GPIO_InitStruct.OutputType = LL_GPIO_OUTPUT_PUSHPULL;
  GPIO_InitStruct.Pull = LL_GPIO_PULL_NO;
  GPIO_InitStruct.Alternate = LL_GPIO_AF_7;
  LL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USART2 interrupt Init */
  NVIC_SetPriority(USART2_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(),1, 0));
  NVIC_EnableIRQ(USART2_IRQn);

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  USART_InitStruct.BaudRate = 115200;
  USART_InitStruct.DataWidth = LL_USART_DATAWIDTH_8B;
  USART_InitStruct.StopBits = LL_USART_STOPBITS_1;
  USART_InitStruct.Parity = LL_USART_PARITY_NONE;
  USART_InitStruct.TransferDirection = LL_USART_DIRECTION_TX_RX;
  USART_InitStruct.HardwareFlowControl = LL_USART_HWCONTROL_NONE;
  USART_InitStruct.OverSampling = LL_USART_OVERSAMPLING_16;
  LL_USART_Init(USART2, &USART_InitStruct);
  LL_USART_DisableIT_CTS(USART2);
  LL_USART_ConfigAsyncMode(USART2);
  LL_USART_Enable(USART2);
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/* USER CODE BEGIN 1 */
void USART2_SendByte(uint8_t byte)
{
  while (!LL_USART_IsActiveFlag_TXE(USART2))
  {
  }
  LL_USART_TransmitData8(USART2, byte);
}

void USART2_Write(const uint8_t *data, uint16_t len)
{
  for (uint16_t i = 0U; i < len; i++)
  {
    USART2_SendByte(data[i]);
  }
  /* wait until the last byte has physically left the shifter */
  while (!LL_USART_IsActiveFlag_TC(USART2))
  {
  }
}

void USART2_Print(const char *str)
{
  while (*str != '\0')
  {
    USART2_SendByte((uint8_t)*str++);
  }
  while (!LL_USART_IsActiveFlag_TC(USART2))
  {
  }
}

void USART2_PrintUint(uint32_t value)
{
  char buf[11];
  uint8_t i = 0U;

  do
  {
    buf[i++] = (char)('0' + (value % 10U));
    value /= 10U;
  } while (value != 0U);

  while (i > 0U)
  {
    USART2_SendByte((uint8_t)buf[--i]);
  }
}

void USART2_PrintHex8(uint8_t value)
{
  static const char hex[] = "0123456789ABCDEF";
  USART2_SendByte((uint8_t)hex[(value >> 4) & 0x0FU]);
  USART2_SendByte((uint8_t)hex[value & 0x0FU]);
}

void USART2_PrintHex16(uint16_t value)
{
  USART2_PrintHex8((uint8_t)(value >> 8));
  USART2_PrintHex8((uint8_t)(value & 0xFFU));
}

/* USER CODE END 1 */

