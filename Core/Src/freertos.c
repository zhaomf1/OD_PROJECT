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
#include "usart.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
    TEMP_TASK_STATE_START_CONVERT = 0,
    TEMP_TASK_STATE_WAIT_CONVERT,
    TEMP_TASK_STATE_RETRY_WAIT
} temp_task_state_t;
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
/* Definitions for lightTask */
osThreadId_t light_task_handle;
const osThreadAttr_t light_task_attributes = {
    .name = "lightTask",
    .stack_size = 256 * 4,
    .priority = (osPriority_t)osPriorityAboveNormal,
};

/* Definitions for tempTask */
osThreadId_t temp_task_handle;
const osThreadAttr_t temp_task_attributes = {
    .name = "tempTask",
    .stack_size = 256 * 4,
    .priority = (osPriority_t)osPriorityNormal,
};

/* Definitions for uartReportTask */
osThreadId_t uart_report_task_handle;
const osThreadAttr_t uart_report_task_attributes = {
    .name = "uartReportTask",
    .stack_size = 256 * 4,
    .priority = (osPriority_t)osPriorityBelowNormal,
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */

/* USER CODE END FunctionPrototypes */

void start_light_task(void *argument);
void start_temp_task(void *argument);
void start_uart_report_task(void *argument);

void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
 * @brief  FreeRTOS initialization
 * @param  None
 * @retval None
 */
void MX_FREERTOS_Init(void)
{
    /* USER CODE BEGIN Init */
    sensor_data_init();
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
    light_task_handle = osThreadNew(start_light_task, NULL, &light_task_attributes);
    temp_task_handle = osThreadNew(start_temp_task, NULL, &temp_task_attributes);
    uart_report_task_handle = osThreadNew(start_uart_report_task, NULL, &uart_report_task_attributes);

    /* USER CODE BEGIN RTOS_THREADS */
    /* add threads, ... */
    /* USER CODE END RTOS_THREADS */

    /* USER CODE BEGIN RTOS_EVENTS */
    /* add events, ... */
    /* USER CODE END RTOS_EVENTS */
}

/* USER CODE BEGIN Header_start_light_task */
/**
 * @brief  光照采样任务：高频采样，两路分别做中位数过滤
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_start_light_task */
void start_light_task(void *argument)
{
    sensor_report_data_t sensor_data = {0};
    uint16_t od_channel1_data = 0;
    uint16_t od_channel2_data = 0;

    /* USER CODE BEGIN start_light_task */
    for (;;)
    {
        sensor_data_get_snapshot(&sensor_data);

        if (get_od_filtered_data(OD_CHANNEL1, &od_channel1_data) == 0)
        {
            sensor_data.od_channel1_data = od_channel1_data;
        }

        if (get_od_filtered_data(OD_CHANNEL2, &od_channel2_data) == 0)
        {
            sensor_data.od_channel2_data = od_channel2_data;
        }

        sensor_data_update_od(sensor_data.od_channel1_data, sensor_data.od_channel2_data);
        osDelay(LIGHT_TASK_PERIOD_MS);
    }
    /* USER CODE END start_light_task */
}

/* USER CODE BEGIN Header_start_temp_task */
/**
 * @brief  温度采样任务：采用状态机分步执行，避免 750ms 阻塞等待
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_start_temp_task */
void start_temp_task(void *argument)
{
    temp_task_state_t temp_task_state = TEMP_TASK_STATE_START_CONVERT;
    uint32_t temp_start_tick = 0;
    float temperature_data = 0.0f;

    /* USER CODE BEGIN start_temp_task */
    for (;;)
    {
        switch (temp_task_state)
        {
            case TEMP_TASK_STATE_START_CONVERT:
                if (temp_sensor_start_convert() == 0)
                {
                    temp_start_tick = HAL_GetTick();
                    temp_task_state = TEMP_TASK_STATE_WAIT_CONVERT;
                }
                else
                {
                    sensor_data_update_temp(0.0f, 0);
                    temp_start_tick = HAL_GetTick();
                    temp_task_state = TEMP_TASK_STATE_RETRY_WAIT;
                }
                break;

            case TEMP_TASK_STATE_WAIT_CONVERT:
                if ((HAL_GetTick() - temp_start_tick) >= TEMP_CONVERT_TIME_MS)
                {
                    if (temp_sensor_read_data(&temperature_data) == 0)
                    {
                        sensor_data_update_temp(temperature_data, 1);
                        temp_task_state = TEMP_TASK_STATE_START_CONVERT;
                    }
                    else
                    {
                        sensor_data_update_temp(0.0f, 0);
                        temp_start_tick = HAL_GetTick();
                        temp_task_state = TEMP_TASK_STATE_RETRY_WAIT;
                    }
                }
                break;

            case TEMP_TASK_STATE_RETRY_WAIT:
                if ((HAL_GetTick() - temp_start_tick) >= TEMP_RETRY_INTERVAL_MS)
                {
                    temp_task_state = TEMP_TASK_STATE_START_CONVERT;
                }
                break;

            default:
                temp_task_state = TEMP_TASK_STATE_START_CONVERT;
                break;
        }

        osDelay(TEMP_TASK_PERIOD_MS);
    }
    /* USER CODE END start_temp_task */
}

/* USER CODE BEGIN Header_start_uart_report_task */
/**
 * @brief  UART 上报任务：周期读取共享数据并通过 DMA 发送
 * @param  argument: Not used
 * @retval None
 */
/* USER CODE END Header_start_uart_report_task */
void start_uart_report_task(void *argument)
{
    static uint8_t uart_data[2][32] = {0};
    static uint8_t uart_buf_index = 0;
    uint16_t uart_length = 0;
	static uint8_t state = 0;		//光源挡板
    sensor_report_data_t sensor_data = {0};

    /* USER CODE BEGIN start_uart_report_task */
    for (;;)
    {
        sensor_data_get_snapshot(&sensor_data);
        uart_length = format_uart_report_data(&sensor_data, uart_data[uart_buf_index], sizeof(uart_data[0]));

        if ((uart_length > 0U) && (huart1.gState == HAL_UART_STATE_READY))
        {
            HAL_UART_Transmit_DMA(&huart1, uart_data[uart_buf_index], uart_length);
            uart_buf_index ^= 1U;
        }

		//光源挡板
		if (state == 0)
        {
            // 状态A：打开 PB8，关闭 PB9
            light_shade_control(LIGHT_SHADE1, GPIO_PIN_SET);
            light_shade_control(LIGHT_SHADE2, GPIO_PIN_RESET);
            state = 1; 
        }
        else
        {
            // 状态B：关闭 PB8，打开 PB9
            light_shade_control(LIGHT_SHADE1, GPIO_PIN_RESET);
            light_shade_control(LIGHT_SHADE2, GPIO_PIN_SET);
            state = 0;
        }

        osDelay(UART_REPORT_PERIOD_MS);
    }
    /* USER CODE END start_uart_report_task */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */

/* USER CODE END Application */
