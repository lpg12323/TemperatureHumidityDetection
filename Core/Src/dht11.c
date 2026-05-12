#include "dht11.h"

void Delay_us(uint16_t us)
{
    uint16_t i;
    while(us--)
    {
        i = 8;
        while(i--);
    }
}

/* GPIO设置为输出 */
void DHT11_SetOutput(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

/* GPIO设置为输入 */
void DHT11_SetInput(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;

    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

/* DHT11开始信号 */
uint8_t DHT11_Start(void)
{
    uint8_t response = 0;

    DHT11_SetOutput();

    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    HAL_Delay(20);

    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    Delay_us(30);

    DHT11_SetInput();

    Delay_us(40);

    if(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET)
    {
        Delay_us(80);

        if(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET)
        {
            response = 1;
        }
    }

    while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET);

    return response;
}

/* 读取1bit */
uint8_t DHT11_ReadBit(void)
{
    uint8_t bit = 0;

    while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET);

    Delay_us(40);

    if(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET)
    {
        bit = 1;
    }
    else
    {
        bit = 0;
    }

    while(HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET);

    return bit;
}

/* 读取1字节 */
uint8_t DHT11_ReadByte(void)
{
    uint8_t i;
    uint8_t data = 0;

    for(i = 0; i < 8; i++)
    {
        data <<= 1;
        data |= DHT11_ReadBit();
    }

    return data;
}

/* 读取温湿度数据 */
uint8_t DHT11_ReadData(uint8_t *temp, uint8_t *humi)
{
    uint8_t Rh_byte1, Rh_byte2;
    uint8_t Temp_byte1, Temp_byte2;
    uint8_t Checksum;

    if(DHT11_Start())
    {
        Rh_byte1   = DHT11_ReadByte();
        Rh_byte2   = DHT11_ReadByte();
        Temp_byte1 = DHT11_ReadByte();
        Temp_byte2 = DHT11_ReadByte();
        Checksum   = DHT11_ReadByte();

        if(Checksum == (Rh_byte1 + Rh_byte2 + Temp_byte1 + Temp_byte2))
        {
            *humi = Rh_byte1;
            *temp = Temp_byte1;
            return 1;
        }
    }

    return 0;
}