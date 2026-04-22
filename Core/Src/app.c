#include "main.h"
#include "app.h"
#include "stm32f4xx_hal.h"
#include <stdio.h>
#include <string.h>

extern SPI_HandleTypeDef hspi2;

static sensor_report_data_t g_sensor_report_data = {0};
static osMutexId_t g_sensor_data_mutex = NULL;

static uint8_t get_od_raw_data(od_channel_t channel, uint16_t *od_data);
static void sort_u16_data(uint16_t *data, uint8_t length);
static uint8_t ds18b20_reset_and_presence(void);
static void ds18b20_write_byte(uint8_t data);
static uint8_t ds18b20_read_byte(void);
static void format_temp_text(const sensor_report_data_t *sensor_data, char *temp_text, uint16_t text_size);

void sensor_data_init(void)
{
    const osMutexAttr_t sensor_data_mutex_attributes = {
        .name = "sensorDataMutex"
    };

    g_sensor_data_mutex = osMutexNew(&sensor_data_mutex_attributes);

    g_sensor_report_data.od_channel1_data = 0;
    g_sensor_report_data.od_channel2_data = 0;
    g_sensor_report_data.temperature_data = 0.0f;
    g_sensor_report_data.temperature_valid = 0;
}

void sensor_data_update_od(uint16_t od_channel1_data, uint16_t od_channel2_data)
{
    if (g_sensor_data_mutex != NULL)
    {
        osMutexAcquire(g_sensor_data_mutex, osWaitForever);
    }

    g_sensor_report_data.od_channel1_data = od_channel1_data;
    g_sensor_report_data.od_channel2_data = od_channel2_data;

    if (g_sensor_data_mutex != NULL)
    {
        osMutexRelease(g_sensor_data_mutex);
    }
}

void sensor_data_update_temp(float temperature_data, uint8_t temperature_valid)
{
    if (g_sensor_data_mutex != NULL)
    {
        osMutexAcquire(g_sensor_data_mutex, osWaitForever);
    }

    g_sensor_report_data.temperature_data = temperature_data;
    g_sensor_report_data.temperature_valid = temperature_valid;

    if (g_sensor_data_mutex != NULL)
    {
        osMutexRelease(g_sensor_data_mutex);
    }
}

void sensor_data_get_snapshot(sensor_report_data_t *sensor_data)
{
    if (sensor_data == NULL)
    {
        return;
    }

    if (g_sensor_data_mutex != NULL)
    {
        osMutexAcquire(g_sensor_data_mutex, osWaitForever);
    }

    memcpy(sensor_data, &g_sensor_report_data, sizeof(sensor_report_data_t));

    if (g_sensor_data_mutex != NULL)
    {
        osMutexRelease(g_sensor_data_mutex);
    }
}

/* 获取 OD 原始值 */
static uint8_t get_od_raw_data(od_channel_t channel, uint16_t *od_data)
{
    uint16_t tx_dummy = 0xFFFF;
    uint16_t rx_data = 0;
    HAL_StatusTypeDef spi_ret;

    if (od_data == NULL)
    {
        return 1;
    }

    HAL_GPIO_WritePin(CHANNEL1_CS_GPIO_Port, CHANNEL1_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(CHANNEL2_CS_GPIO_Port, CHANNEL2_CS_Pin, GPIO_PIN_SET);
    delay_us(4);

    switch (channel)
    {
        case OD_CHANNEL1:
            HAL_GPIO_WritePin(CHANNEL1_CS_GPIO_Port, CHANNEL1_CS_Pin, GPIO_PIN_RESET);
            break;

        case OD_CHANNEL2:
            HAL_GPIO_WritePin(CHANNEL2_CS_GPIO_Port, CHANNEL2_CS_Pin, GPIO_PIN_RESET);
            break;

        default:
            *od_data = 0xFFFF;
            return 1;
    }

    delay_us(2);

    spi_ret = HAL_SPI_TransmitReceive(&hspi2, (uint8_t *)&tx_dummy, (uint8_t *)&rx_data, 1, 100);

    // if (HAL_SPI_Receive(&hspi2, (uint8_t *)&rx_data, 1, 100) != HAL_OK)
    // {
    //     *od_data = 0xFFFF;
    //     return 1;  // 你也可以改成错误码处理
    // }

    switch (channel)
    {
        case OD_CHANNEL1:
            HAL_GPIO_WritePin(CHANNEL1_CS_GPIO_Port, CHANNEL1_CS_Pin, GPIO_PIN_SET);
            break;

        case OD_CHANNEL2:
            HAL_GPIO_WritePin(CHANNEL2_CS_GPIO_Port, CHANNEL2_CS_Pin, GPIO_PIN_SET);
            break;

        default:
            break;
    }

    delay_us(2);

    if (spi_ret != HAL_OK)
    {
        *od_data = 0xFFFF;
        return 1;
    }

    *od_data = rx_data;
    return 0;
}

/* 获取 OD 过滤值：连续采样后取中位数，规避异常值 */
uint8_t get_od_filtered_data(od_channel_t channel, uint16_t *od_data)
{
    uint16_t sample_data[OD_FILTER_SAMPLE_COUNT] = {0};
    uint8_t valid_count = 0;
    uint16_t raw_data = 0;

    if (od_data == NULL)
    {
        return 1;
    }

    for (uint8_t i = 0; i < OD_FILTER_SAMPLE_COUNT; i++)
    {
        if (get_od_raw_data(channel, &raw_data) == 0)
        {
            sample_data[valid_count] = raw_data;
            valid_count++;
        }
        delay_us(50);
    }

    if (valid_count == 0)
    {
        *od_data = 0xFFFF;
        return 1;
    }

    sort_u16_data(sample_data, valid_count);
    *od_data = sample_data[valid_count / 2U];

    return 0;
}

static void sort_u16_data(uint16_t *data, uint8_t length)
{
    uint16_t temp = 0;

    if ((data == NULL) || (length < 2U))
    {
        return;
    }

    for (uint8_t i = 0; i < (length - 1U); i++)
    {
        for (uint8_t j = 0; j < (length - 1U - i); j++)
        {
            if (data[j] > data[j + 1U])
            {
                temp = data[j];
                data[j] = data[j + 1U];
                data[j + 1U] = temp;
            }
        }
    }
}

/*
 * 复位并检测存在脉冲
 * 返回值: 0 = 成功（检测到传感器），1 = 失败
 */
static uint8_t ds18b20_reset_and_presence(void)
{
    uint8_t retry = 0;

    DS18B20_LOW();
    delay_us(500);

    DS18B20_RELEASE();

    while (DS18B20_READ() && (retry < 100U))
    {
        retry++;
        delay_us(1);
    }

    if (retry >= 100U)
    {
        return 1;
    }

    retry = 0;
    while ((!DS18B20_READ()) && (retry < 200U))
    {
        retry++;
        delay_us(1);
    }

    delay_us(200);
    return 0;
}

/* 写一个字节（低位先行） */
static void ds18b20_write_byte(uint8_t data)
{
    for (uint8_t i = 0; i < 8U; i++)
    {
        DS18B20_LOW();

        if (data & 0x01U)
        {
            delay_us(5);
            DS18B20_RELEASE();
            delay_us(60);
        }
        else
        {
            delay_us(60);
            DS18B20_RELEASE();
            delay_us(5);
        }

        data >>= 1;
    }
}

/* 读一个字节（低位先行） */
static uint8_t ds18b20_read_byte(void)
{
    uint8_t data = 0;

    for (uint8_t i = 0; i < 8U; i++)
    {
        data >>= 1;

        DS18B20_LOW();
        delay_us(2);
        DS18B20_RELEASE();
        delay_us(8);

        if (DS18B20_READ())
        {
            data |= 0x80U;
        }

        delay_us(55);
    }

    return data;
}

/* 启动一次温度转换：只负责下发转换命令，不等待 750ms */
uint8_t temp_sensor_start_convert(void)
{
    if (ds18b20_reset_and_presence() != 0)
    {
        return 1;
    }

    ds18b20_write_byte(0xCC);
    ds18b20_write_byte(0x44);

    return 0;
}

/* 读取一次温度结果：需要在转换完成后再调用 */
uint8_t temp_sensor_read_data(float *temp_data)
{
    uint16_t raw = 0;

    if (temp_data == NULL)
    {
        return 1;
    }

    if (ds18b20_reset_and_presence() != 0)
    {
        return 1;
    }

    ds18b20_write_byte(0xCC);
    ds18b20_write_byte(0xBE);

    raw = ds18b20_read_byte();
    raw |= ((uint16_t)ds18b20_read_byte() << 8);

    *temp_data = (int16_t)raw * 0.0625f;
    return 0;
}

uint16_t format_uart_report_data(const sensor_report_data_t *sensor_data, uint8_t *uart_data, uint16_t uart_size)
{
    char temp_text[8] = {0};
    int text_length = 0;

    if ((sensor_data == NULL) || (uart_data == NULL) || (uart_size == 0U))
    {
        return 0;
    }

    format_temp_text(sensor_data, temp_text, sizeof(temp_text));

    text_length = snprintf((char *)uart_data,
                           uart_size,
                           "%05u  %05u  %s\r\n",
                           sensor_data->od_channel1_data,
                           sensor_data->od_channel2_data,
                           temp_text);

    if ((text_length < 0) || ((uint16_t)text_length >= uart_size))
    {
        return 0;
    }

    return (uint16_t)text_length;
}

static void format_temp_text(const sensor_report_data_t *sensor_data, char *temp_text, uint16_t text_size)
{
    int16_t temp_x10 = 0;
    uint16_t temp_abs_x10 = 0;

    if ((sensor_data == NULL) || (temp_text == NULL) || (text_size < 5U))
    {
        return;
    }

    if (sensor_data->temperature_valid == 0U)
    {
        snprintf(temp_text, text_size, "--.-");
        return;
    }

    if (sensor_data->temperature_data >= 0.0f)
    {
        temp_x10 = (int16_t)(sensor_data->temperature_data * 10.0f + 0.5f);
    }
    else
    {
        temp_x10 = (int16_t)(sensor_data->temperature_data * 10.0f - 0.5f);
    }

    temp_abs_x10 = (uint16_t)((temp_x10 < 0) ? (-temp_x10) : temp_x10);

    if (temp_x10 < 0)
    {
        snprintf(temp_text,
                 text_size,
                 "-%u.%u",
                 temp_abs_x10 / 10U,
                 temp_abs_x10 % 10U);
    }
    else
    {
        snprintf(temp_text,
                 text_size,
                 "%u.%u",
                 temp_abs_x10 / 10U,
                 temp_abs_x10 % 10U);
    }
}


//光源挡板控制
void light_shade_control(light_shade_t light_shade, GPIO_PinState pin_state)
{
    switch (light_shade)
    {
        case LIGHT_SHADE1:
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, pin_state);
            break;

        case LIGHT_SHADE2:
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, pin_state);
            break;

        default:
            break;
    }   
}