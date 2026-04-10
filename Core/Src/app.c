#include "main.h"
#include "app.h"
#include "stm32f4xx_hal.h"
#include "stm32f4xx_hal_tim.h"  

extern SPI_HandleTypeDef hspi2;
TIM_HandleTypeDef htim2;


//获取OD值
void get_od_data(od_channel_t channel, uint16_t *od_data)
{
    uint16_t tx_dummy = 0xFFFF; // 哑元数据，用来产生时钟
    uint16_t rx_data = 0;       // 存放读取到的光照值
    HAL_StatusTypeDef spi_ret;

    // 1. 先释放所有片选，避免两路器件同时占用总线
    HAL_GPIO_WritePin(CHANNEL1_CS_GPIO_Port, CHANNEL1_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(CHANNEL2_CS_GPIO_Port, CHANNEL2_CS_Pin, GPIO_PIN_SET);
    delay_us(2);

    // 2. 拉低目标片选 (CS)，选中传感器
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
            return;
    }
    delay_us(2);

    // 3. 全双工通信：发送数据的同时接收数据
    spi_ret = HAL_SPI_TransmitReceive(&hspi2, (uint8_t *)&tx_dummy, (uint8_t *)&rx_data, 1, 100);
    
    // 4. 拉高片选，释放传感器
    switch (channel) {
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

    // 5. 将结果赋值给输出指针（通信失败返回哨兵值）
    *od_data = (spi_ret == HAL_OK) ? rx_data : 0xFFFF;

}


/* 
 * 复位并检测存在脉冲 
 * 返回值: 0 = 成功 (检测到传感器), 1 = 失败
 */
static uint8_t DS18B20_ResetAndPresence(void)
{
    uint8_t retry = 0;

    // 1. 主机拉低总线
    DS18B20_LOW();
    delay_us(500);        // 保持 500us (480~960us)
    
    // 2. 释放总线
    DS18B20_RELEASE();
    
    // 3. 等待传感器拉低总线 (存在脉冲)
    while (DS18B20_READ() && retry < 100)
    {
        retry++;
        delay_us(1);
    }

    if (retry >= 100)
        return 1; // 超时，未检测到传感器拉低

    // 4. 等待传感器释放总线 (存在脉冲结束)
    retry = 0;
    while (!DS18B20_READ() && retry < 200)
    {
        retry++;
        delay_us(1);
    }
    
    // 5. 额外延时，确保总线完全恢复
    delay_us(200);               
    return 0;
}

/* 写一个字节（低位先行） */
static void DS18B20_WriteByte(uint8_t data)
{
    for (uint8_t i = 0; i < 8; i++) {
        DS18B20_LOW(); // 开始写时隙
        
        if (data & 0x01) {
            // 写 "1"
            delay_us(5);         // 短低电平
            DS18B20_RELEASE();   // 释放
            delay_us(60);        // 保持高电平直到时隙结束
        } else {
            // 写 "0"
            delay_us(60);        // 持续拉低 60us
            DS18B20_RELEASE();   // 释放
            delay_us(5);         // 时隙结束前的短暂延时
        }
        data >>= 1;
    }
}

/* 读一个字节（低位先行） */
static uint8_t DS18B20_ReadByte(void)
{
    uint8_t data = 0;
    for (uint8_t i = 0; i < 8; i++) {
        data >>= 1;
        
        DS18B20_LOW();      // 主机拉低，启动读时隙
        delay_us(2);        // 极短延时
        DS18B20_RELEASE();  // 释放总线，传感器准备输出数据
        delay_us(8);        // 采样点延时 (关键！6~15us 之间)
        
        if (DS18B20_READ())
            data |= 0x80;   // 读到高电平，置位最高位
            
        delay_us(55);       // 等待时隙结束 (总时间约 60us 以上)
    }
    return data;
}


/* 获取温度主函数 */
float get_temp_data(void)
{
    // 1. 复位并检测
    if (DS18B20_ResetAndPresence() != 0)
        return -1000.0f;    // 传感器不存在

    // 2. 跳过 ROM (0xCC)
    DS18B20_WriteByte(0xCC);
    
    // 3. 启动温度转换 (0x44)
    DS18B20_WriteByte(0x44);
    
    // 4. 等待转换完成 (12位分辨率需要 750ms)
    // 注意：这里用微秒延时死等，会占用 CPU
    delay_us(750000); 

    // 5. 再次复位
    if (DS18B20_ResetAndPresence() != 0)
        return -1000.0f;

    // 6. 跳过 ROM
    DS18B20_WriteByte(0xCC);
    
    // 7. 读暂存器 (0xBE)
    DS18B20_WriteByte(0xBE);

    // 8. 读取 2 字节数据
    uint16_t raw = DS18B20_ReadByte();         // 低字节
    raw |= ((uint16_t)DS18B20_ReadByte() << 8); // 高字节

    // 9. 数据转换
    float temp = (int16_t)raw * 0.0625f;       
    return temp;
}
