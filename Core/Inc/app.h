#ifndef __APP_H
#define __APP_H

#include "main.h"
#include "cmsis_os.h"

#define CHANNEL1_CS_GPIO_Port    GPIOC
#define CHANNEL1_CS_Pin          GPIO_PIN_7
#define CHANNEL2_CS_GPIO_Port    GPIOB
#define CHANNEL2_CS_Pin          GPIO_PIN_15

/* 用户配置：修改为实际连接的引脚 */
#define DS18B20_PORT        GPIOB
#define DS18B20_PIN         GPIO_PIN_8

/* 总线操作宏（HAL库版本） */
/* 开漏模式下，Reset 为拉低，Set 为释放（由上拉电阻拉高） */
#define DS18B20_LOW()       HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_RESET)
#define DS18B20_RELEASE()   HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_SET)
#define DS18B20_READ()      HAL_GPIO_ReadPin(DS18B20_PORT, DS18B20_PIN)

#define OD_FILTER_SAMPLE_COUNT       5U
#define TEMP_CONVERT_TIME_MS         750U
#define TEMP_RETRY_INTERVAL_MS       1000U
#define LIGHT_TASK_PERIOD_MS         20U
#define TEMP_TASK_PERIOD_MS          10U
#define UART_REPORT_PERIOD_MS        1000U

typedef enum
{
    LIGHT_SHADE1 = 0,
    LIGHT_SHADE2 = 1
} light_shade_t;


typedef enum
{
    OD_CHANNEL1 = 0,
    OD_CHANNEL2 = 1
} od_channel_t;

typedef struct
{
    uint16_t od_channel1_data;
    uint16_t od_channel2_data;
    float temperature_data;
    uint8_t temperature_valid;
} sensor_report_data_t;

/* 共享数据管理 */
void sensor_data_init(void);
void sensor_data_update_od(uint16_t od_channel1_data, uint16_t od_channel2_data);
void sensor_data_update_temp(float temperature_data, uint8_t temperature_valid);
void sensor_data_get_snapshot(sensor_report_data_t *sensor_data);

/* 光照采样接口 */
uint8_t get_od_filtered_data(od_channel_t channel, uint16_t *od_data);

/* 温度采样接口（分步执行，避免阻塞等待 750ms） */
uint8_t temp_sensor_start_convert(void);
uint8_t temp_sensor_read_data(float *temp_data);

void light_shade_control(light_shade_t light_shade, GPIO_PinState pin_state);

/* UART 上报格式化接口 */
uint16_t format_uart_report_data(const sensor_report_data_t *sensor_data, uint8_t *uart_data, uint16_t uart_size);

#endif /* __APP_H */
