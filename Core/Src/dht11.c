#include "dht11.h"
#include "FreeRTOS.h"
#include "task.h"
#include <stdio.h>

// 精准延时
static void Delay_us(uint32_t us) {
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * 72; 
    while((DWT->CYCCNT - start) < ticks);
}

static void DHT11_SetMode(uint32_t mode) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = mode;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

// 修改后的 ReadBit：等待-采样-等待模式
static uint8_t DHT11_ReadBit(void) {
    uint32_t retry = 0;
    // 1. 等待低电平结束（等待高电平开始）
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET) {
        if (++retry > 10000) return 0xFF; 
    }
    
    // 2. 高电平开始了！先等 40 微秒（0和1的中点）
    Delay_us(40);
    
    // 3. 采样
    uint8_t bit = (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) ? 1 : 0;
    
    // 4. 等待剩下的高电平结束（重要：防止干扰下一个bit）
    retry = 0;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
        if (++retry > 10000) break;
    }
    
    return bit;
}

uint8_t DHT11_ReadData(uint8_t *temp, uint8_t *humi) {
    uint8_t buf[5] = {0};
    uint32_t retry = 0;

    // 开启 DWT
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    // 1. 起始信号
    DHT11_SetMode(GPIO_MODE_OUTPUT_PP);
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    vTaskDelay(pdMS_TO_TICKS(25)); // 唤醒足够长
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    Delay_us(30);
    DHT11_SetMode(GPIO_MODE_INPUT);

    // 2. 核心读取区
    taskENTER_CRITICAL(); 

    // 等待响应信号（低-高-低）
    retry = 0;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) if (++retry > 1000) goto err_exit;
    retry = 0;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET) if (++retry > 10000) goto err_exit;
    retry = 0;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) if (++retry > 10000) goto err_exit;

    // 读 40 位
    for (int i = 0; i < 40; i++) {
        uint8_t bit = DHT11_ReadBit();
        if (bit == 0xFF) goto err_exit;
        buf[i/8] <<= 1;
        buf[i/8] |= bit;
    }
    
    taskEXIT_CRITICAL(); 

    // 3. 校验
    if (buf[4] == (uint8_t)(buf[0] + buf[1] + buf[2] + buf[3])) {
        *humi = buf[0];
        *temp = buf[2];
        return 1;
    } else {
        // 如果校验失败，你可以通过调试查看 buf 里到底是什么
        return 0;
    }

err_exit:
    taskEXIT_CRITICAL();
    return 0;
}