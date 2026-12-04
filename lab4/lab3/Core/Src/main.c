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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "oled.h"
#include "fonts.h"
#include "eeprom_mcp79411.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
I2C_HandleTypeDef hi2c1;

UART_HandleTypeDef huart6;

/* USER CODE BEGIN PV */
#define LINE_MAX 128
static char     s_line[LINE_MAX];
static uint8_t  s_line_len = 0;
static uint8_t  s_segment_data[EEPROM_SEGMENT_SIZE];
static uint8_t  s_active_segment = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
static void MX_USART6_UART_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
static void uart_send(const char *s)
{
    HAL_UART_Transmit(&huart6, (uint8_t*)s, strlen(s), 100);
}
static void oled_show_segment(uint8_t seg)
{
    char line[24];

    oled_Fill(Black);

    oled_SetCursor(0, 0);
    snprintf(line, sizeof(line), "SEG %u", (unsigned)seg);
    oled_WriteString(line, Font_7x10, White);

    for (int row = 0; row < 4; row++) {
        oled_SetCursor(0, 12 + row * 10);
        snprintf(line, sizeof(line), "%02X %02X %02X %02X",
                 s_segment_data[row * 4 + 0],
                 s_segment_data[row * 4 + 1],
                 s_segment_data[row * 4 + 2],
                 s_segment_data[row * 4 + 3]);
        oled_WriteString(line, Font_7x10, White);
    }

    oled_UpdateScreen();
}

static void send_segment_hex(uint8_t seg)
{
    char buf[8];
    snprintf(buf, sizeof(buf), "SEG %u:", (unsigned)seg);
    uart_send(buf);
    for (int i = 0; i < EEPROM_SEGMENT_SIZE; i++) {
        snprintf(buf, sizeof(buf), " %02X", s_segment_data[i]);
        uart_send(buf);
    }
    uart_send("\n");
}
static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static void process_command(const char *cmd)
{
    /* --- PING --- */
    if (strcmp(cmd, "PING") == 0) {
        uart_send("PONG\n");
        return;
    }

    /* --- READ <n> --- */
    if (strncmp(cmd, "READ ", 5) == 0) {
        int seg = atoi(cmd + 5);
        if (seg < 0 || seg >= EEPROM_SEGMENT_COUNT) {
            uart_send("ERR seg\n");
            return;
        }
        if (!eeprom_read_segment(&hi2c1, (uint8_t)seg, s_segment_data)) {
            uart_send("ERR i2c\n");
            return;
        }
        s_active_segment = (uint8_t)seg;
        oled_show_segment(s_active_segment);
        send_segment_hex(s_active_segment);
        return;
    }

    /* --- WRITE <n> <32 hex> --- */
    if (strncmp(cmd, "WRITE ", 6) == 0) {
        int  seg = 0;
        char hex[33] = {0};
        if (sscanf(cmd + 6, "%d %32s", &seg, hex) != 2) {
            uart_send("ERR args\n");
            return;
        }
        if (seg < 0 || seg >= EEPROM_SEGMENT_COUNT || strlen(hex) != 32) {
            uart_send("ERR seg/len\n");
            return;
        }
        uint8_t data[EEPROM_SEGMENT_SIZE];
        for (int i = 0; i < EEPROM_SEGMENT_SIZE; i++) {
            int hi = hex_nibble(hex[i * 2]);
            int lo = hex_nibble(hex[i * 2 + 1]);
            if (hi < 0 || lo < 0) {
                uart_send("ERR hex\n");
                return;
            }
            data[i] = (uint8_t)((hi << 4) | lo);
        }
        if (!eeprom_write_segment(&hi2c1, (uint8_t)seg, data)) {
            uart_send("ERR i2c\n");
            return;
        }
        memcpy(s_segment_data, data, EEPROM_SEGMENT_SIZE);
        s_active_segment = (uint8_t)seg;
        oled_show_segment(s_active_segment);
        send_segment_hex(s_active_segment);
        return;
    }

    /* --- ERASE <n> --- */
    if (strncmp(cmd, "ERASE ", 6) == 0) {
        int seg = atoi(cmd + 6);
        if (seg < 0 || seg >= EEPROM_SEGMENT_COUNT) {
            uart_send("ERR seg\n");
            return;
        }
        if (!eeprom_erase_segment(&hi2c1, (uint8_t)seg)) {
            uart_send("ERR i2c\n");
            return;
        }
        memset(s_segment_data, 0xFF, EEPROM_SEGMENT_SIZE);
        s_active_segment = (uint8_t)seg;
        oled_show_segment(s_active_segment);
        send_segment_hex(s_active_segment);
        return;
    }

    uart_send("ERR unknown\n");
}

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
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_I2C1_Init();
  MX_USART6_UART_Init();
  /* USER CODE BEGIN 2 */
  oled_Init();

  if (!eeprom_init(&hi2c1)) {
      oled_Fill(Black);
      oled_SetCursor(0, 0);
      oled_WriteString("EEPROM", Font_11x18, White);
      oled_SetCursor(0, 22);
      oled_WriteString("NOT FOUND", Font_11x18, White);
      oled_UpdateScreen();
  } else {
      eeprom_read_segment(&hi2c1, 0, s_segment_data);
      s_active_segment = 0;
      oled_show_segment(0);
  }

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
      uint8_t b;
      if (HAL_UART_Receive(&huart6, &b, 1, 0) == HAL_OK)
      {
          if (b == '\n' || b == '\r')
          {
              if (s_line_len > 0)
              {
                  s_line[s_line_len] = '\0';
                  process_command(s_line);
                  s_line_len = 0;
              }
          }
          else if (s_line_len < LINE_MAX - 1)
          {
              s_line[s_line_len++] = (char)b;
          }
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
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief USART6 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART6_UART_Init(void)
{

  /* USER CODE BEGIN USART6_Init 0 */

  /* USER CODE END USART6_Init 0 */

  /* USER CODE BEGIN USART6_Init 1 */

  /* USER CODE END USART6_Init 1 */
  huart6.Instance = USART6;
  huart6.Init.BaudRate = 115200;
  huart6.Init.WordLength = UART_WORDLENGTH_8B;
  huart6.Init.StopBits = UART_STOPBITS_1;
  huart6.Init.Parity = UART_PARITY_NONE;
  huart6.Init.Mode = UART_MODE_TX_RX;
  huart6.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart6.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart6) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART6_Init 2 */

  /* USER CODE END USART6_Init 2 */

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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
