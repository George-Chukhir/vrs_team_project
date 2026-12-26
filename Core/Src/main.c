/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
#include "main.h"
#include "i2c.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "vl53l1.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define HEARTBEAT_PERIOD_MS   1000U

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* Sanity check logs to verify that NFC tag and stm communication is correct
 * Milestone 0 (check docs/nfc_id_reader_roadmap.md)
 * Comment it in future implementation*/
static void Diag_PrintBanner(void);
static void Diag_CheckI2CPullups(void);
static void Diag_PrintHeartbeat(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  LL_APB2_GRP1_EnableClock(LL_APB2_GRP1_PERIPH_SYSCFG);
  LL_APB1_GRP1_EnableClock(LL_APB1_GRP1_PERIPH_PWR);

  /* System interrupt init*/
  NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);

  /* SysTick_IRQn interrupt configuration */
  NVIC_SetPriority(SysTick_IRQn, NVIC_EncodePriority(NVIC_GetPriorityGrouping(),15, 0));

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_I2C1_Init();
  MX_TIM3_Init();
  MX_TIM6_Init();
  /* USER CODE BEGIN 2 */
  TIM6_Start();
  if (!VL53L1_PLOT_CELL)
  {
    Diag_PrintBanner();
    Diag_CheckI2CPullups();
  }

  VL53L1_InitAddresses();
  if (!VL53L1_PLOT_CELL)
    VL53L1_CheckSensors();
  VL53L1_InitRanging();
  uint32_t last_heartbeat = TIM6_GetTick();

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    VL53L1_Process();

    if ((TIM6_GetTick() - last_heartbeat) >= HEARTBEAT_PERIOD_MS)
    {
      last_heartbeat += HEARTBEAT_PERIOD_MS;
      LL_GPIO_TogglePin(STATUS_GPIO_Port, STATUS_Pin);
      if (!VL53L1_PLOT_CELL)
        Diag_PrintHeartbeat();
    }
  }
  /* USER CODE END 3 */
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
  LL_RCC_HSI_Enable();

   /* Wait till HSI is ready */
  while(LL_RCC_HSI_IsReady() != 1)
  {

  }
  LL_RCC_HSI_SetCalibTrimming(16);
  LL_RCC_PLL_ConfigDomain_SYS(LL_RCC_PLLSOURCE_HSI_DIV_2, LL_RCC_PLL_MUL_16);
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
  LL_Init1msTick(64000000);
  LL_SetSystemCoreClock(64000000);
  LL_RCC_SetI2CClockSource(LL_RCC_I2C1_CLKSOURCE_HSI);
}

/* USER CODE BEGIN 4 */
static void Diag_PrintBanner(void)
{
// \r - carriage return on the start on the line
  USART2_Print("\r\n=== vrs_team_project: NFC locker ===\r\n");
  USART2_Print("Build: " __DATE__ " " __TIME__ "\r\n");
  USART2_Print("SYSCLK: ");
  USART2_PrintUint(SystemCoreClock);
  USART2_Print(" Hz\r\n");
}

/**
  * @brief  Checks that SDA (PB7) and SCL (PB6) have external pull-up resistors.
  *         Pins are temporarily switched to input with the weak internal pull-down
  *         (~40 kOhm). An external 4.7 kOhm pull-up overrides it -> pin reads High.
  *         Without external pull-up the line reads Low.
  */
static void Diag_CheckI2CPullups(void)
{

  LL_I2C_Disable(I2C1);
  LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_6, LL_GPIO_PULL_DOWN);
  LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_7, LL_GPIO_PULL_DOWN);
  LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_6, LL_GPIO_MODE_INPUT);
  LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_7, LL_GPIO_MODE_INPUT);
  TIM6_Delay(2U);

  uint32_t scl = LL_GPIO_IsInputPinSet(GPIOB, LL_GPIO_PIN_6);
  uint32_t sda = LL_GPIO_IsInputPinSet(GPIOB, LL_GPIO_PIN_7);

  /* restore I2C1 alternate function configuration from MX_I2C1_Init() */
  LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_6, LL_GPIO_PULL_NO);
  LL_GPIO_SetPinPull(GPIOB, LL_GPIO_PIN_7, LL_GPIO_PULL_NO);
  LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_6, LL_GPIO_MODE_ALTERNATE);
  LL_GPIO_SetPinMode(GPIOB, LL_GPIO_PIN_7, LL_GPIO_MODE_ALTERNATE);
  LL_I2C_Enable(I2C1);

  USART2_Print("I2C pull-up SCL(PB6): ");
  USART2_Print(scl ? "OK\r\n" : "MISSING (line pulled low)\r\n");
  USART2_Print("I2C pull-up SDA(PB7): ");
  USART2_Print(sda ? "OK\r\n" : "MISSING (line pulled low)\r\n");

  /* after re-enable the bus must be idle (both lines released high) */
  TIM6_Delay(1U);
  USART2_Print("I2C1 bus: ");
  USART2_Print(LL_I2C_IsActiveFlag_BUSY(I2C1) ? "BUSY (stuck!)\r\n" : "idle\r\n");
}

static void Diag_PrintHeartbeat(void)
{
  USART2_Print("[");
  USART2_PrintUint(TIM6_GetTick());
  USART2_Print(" ms] alive | GPO(PA8)=");
  USART2_Print(LL_GPIO_IsInputPinSet(NFC_GPO_GPIO_Port, NFC_GPO_Pin) ? "1" : "0");
  USART2_Print(" edges=");
  USART2_PrintUint(g_nfc_gpo_edges);
  USART2_Print(" | RF_DIS(PA7)=");
  USART2_Print(LL_GPIO_IsOutputPinSet(RF_DISABLE_GPIO_Port, RF_DISABLE_Pin) ? "1" : "0");
  USART2_Print("\r\n");
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
