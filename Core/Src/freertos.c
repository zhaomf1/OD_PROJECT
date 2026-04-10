/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * File Name          : freertos.c
 * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"
#include "app.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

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
/* USER CODE BEGIN Variables */

/* USER CODE END Variables */
/* Definitions for defaultTask */
osThreadId_t defaultTaskHandle;
const osThreadAttr_t defaultTask_attributes = {
	.name = "defaultTask",
	.stack_size = 128 * 4,
	.priority = (osPriority_t)osPriorityNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void StartDefaultTask(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
 * @brief  FreeRTOS initialization
 * @param  None
 * @retval None
 */
void MX_FREERTOS_Init(void)
{
	/* USER CODE BEGIN Init */

	/* USER CODE END Init */

	/* USER CODE BEGIN RTOS_MUTEX */
	/* add mutexes, ... */
	/* USER CODE END RTOS_MUTEX */

	/* USER CODE BEGIN RTOS_SEMAPHORES */
	/* add semaphores, ... */
	/* USER CODE END RTOS_SEMAPHORES */

	/* USER CODE BEGIN RTOS_TIMERS */
	/* start timers, add new ones, ... */
	/* USER CODE END RTOS_TIMERS */

	/* USER CODE BEGIN RTOS_QUEUES */
	/* add queues, ... */
	/* USER CODE END RTOS_QUEUES */

	/* Create the thread(s) */
	/* creation of defaultTask */
	defaultTaskHandle = osThreadNew(StartDefaultTask, NULL, &defaultTask_attributes);

	/* USER CODE BEGIN RTOS_THREADS */
	/* add threads, ... */
	/* USER CODE END RTOS_THREADS */

	/* USER CODE BEGIN RTOS_EVENTS */
	/* add events, ... */
	/* USER CODE END RTOS_EVENTS */
}

/* USER CODE BEGIN Header_StartDefaultTask */
/**
 * @brief  Function implementing the defaultTask thread.
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_StartDefaultTask */
void StartDefaultTask(void *argument)
{
	static uint8_t uart_data[32] = {0}; // UART发送缓冲区
	uint16_t od_channel1_data = 0;
	uint16_t od_channel2_data = 0;
	/* USER CODE BEGIN StartDefaultTask */
	/* Infinite loop */
	for (;;)
	{
		//获取光照值
		get_od_data(OD_CHANNEL1, &od_channel1_data);
		// osDelay(1000);
		get_od_data(OD_CHANNEL2, &od_channel2_data);
		//获取温湿度
		float temperature = get_temp_data();
		uint16_t temp_int = (uint16_t)(temperature * 10); // 转换为整数，保留两位小数
		//上报数据
		uart_data[0] = od_channel1_data/10000+0x30;
		uart_data[1] = od_channel1_data%10000/1000+0x30;
		uart_data[2] = od_channel1_data%10000%1000/100+0x30;
		uart_data[3] = od_channel1_data%10000%1000%100/10+0x30;
		uart_data[4] = od_channel1_data%10000%100%100%10+0x30;
		uart_data[5] = ' ';  //空格
		uart_data[6] = ' ';  //空格
		uart_data[7] = od_channel2_data/10000+0x30;
		uart_data[8] = od_channel2_data%10000/1000+0x30;
		uart_data[9] = od_channel2_data%10000%1000/100+0x30;
		uart_data[10] = od_channel2_data%10000%1000%100/10+0x30;
		uart_data[11] = od_channel2_data%10000%100%100%10+0x30;
		uart_data[12] = ' ';  //空格
		uart_data[13] = ' ';  //空格
		uart_data[14] = temp_int/100+0x30;
		uart_data[15] = temp_int%100/10+0x30;
		uart_data[16] = '.';
		uart_data[17]= temp_int % 10 + 0x30;
		uart_data[18] = '\r';
		uart_data[19] = '\n';

		extern UART_HandleTypeDef huart1;
		HAL_UART_Transmit_DMA(&huart1, uart_data, 20);

		osDelay(145);
	}
	/* USER CODE END StartDefaultTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */
