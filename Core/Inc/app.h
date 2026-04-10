#ifndef __APP_H
#define __APP_H

#define CHANNEL1_CS_GPIO_Port    GPIOC
#define CHANNEL1_CS_Pin          GPIO_PIN_7
#define CHANNEL2_CS_GPIO_Port    GPIOB
#define CHANNEL2_CS_Pin          GPIO_PIN_15

/* 用户配置：修改为实际连接的引脚 */
#define DS18B20_PORT        GPIOB
#define DS18B20_PIN         GPIO_PIN_8

/* 总线操作宏（HAL库版本） */
// 开漏模式下，Reset 为拉低，Set 为释放（由上拉电阻拉高）
#define DS18B20_LOW()       HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_RESET)
#define DS18B20_RELEASE()   HAL_GPIO_WritePin(DS18B20_PORT, DS18B20_PIN, GPIO_PIN_SET)
#define DS18B20_READ()      HAL_GPIO_ReadPin(DS18B20_PORT, DS18B20_PIN)

typedef enum{
    OD_CHANNEL1 = 0,
    OD_CHANNEL2 = 1
} od_channel_t;

/* 接口函数 */
float get_temp_data(void);
void get_od_data(od_channel_t channel, uint16_t *od_data);


#endif /* __APP_H */