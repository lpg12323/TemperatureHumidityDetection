#include "dht11.h"
#include "FreeRTOS.h"
#include "task.h"

// 微秒延时函数 (DWT 硬件计数器版)
static void Delay_us(uint32_t us) {
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000);
    while((DWT->CYCCNT - start) < ticks);
}

// 内部函数：设置引脚方向
static void DHT11_SetMode(uint32_t mode) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = DHT11_PIN;
    GPIO_InitStruct.Mode = mode;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(DHT11_PORT, &GPIO_InitStruct);
}

// 核心读取：识别 0 和 1
static uint8_t DHT11_ReadBit(void) {
    uint32_t retry = 0;
    
    // 1. 等待变高电平
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET) {
        if (++retry > 5000) return 0xFF; 
        Delay_us(1);
    }
    
    // 2. 测量高电平持续了多少微秒
    uint32_t start = DWT->CYCCNT;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
        if ((DWT->CYCCNT - start) > (72 * 100)) break; // 超时退出
    }
    uint32_t duration = (DWT->CYCCNT - start) / (SystemCoreClock / 1000000);
    
    // 3. 判定：0 是 26us，1 是 70us，取中间值 45us
    return (duration > 45) ? 1 : 0;
}

// 主读取函数
uint8_t DHT11_ReadData(uint8_t *temp, uint8_t *humi) {
    uint8_t buf[5] = {0};
    uint8_t i, j;

    // 初始化 DWT 计数器
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    // --- 第一阶段：唤醒信号 (不关中断) ---
    DHT11_SetMode(GPIO_MODE_OUTPUT_PP);
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_RESET);
    vTaskDelay(pdMS_TO_TICKS(25)); // 拉低 25ms
    
    HAL_GPIO_WritePin(DHT11_PORT, DHT11_PIN, GPIO_PIN_SET);
    Delay_us(30);
    DHT11_SetMode(GPIO_MODE_INPUT);

    // --- 第二阶段：读取数据 (进入临界区) ---
    taskENTER_CRITICAL(); 

    // 检测响应
    uint32_t retry = 0;
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
        if (++retry > 500) { taskEXIT_CRITICAL(); return 0; }
        Delay_us(1);
    }
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_RESET) {
        if (++retry > 5000) { taskEXIT_CRITICAL(); return 0; }
        Delay_us(1);
    }
    while (HAL_GPIO_ReadPin(DHT11_PORT, DHT11_PIN) == GPIO_PIN_SET) {
        if (++retry > 10000) { taskEXIT_CRITICAL(); return 0; }
        Delay_us(1);
    }

    // 读 40 位数据
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 8; j++) {
            uint8_t bit = DHT11_ReadBit();
            if (bit == 0xFF) { taskEXIT_CRITICAL(); return 0; }
            buf[i] = (buf[i] << 1) | bit;
        }
    }
    
    taskEXIT_CRITICAL(); 

    // --- 第三阶段：校验 ---
    if (buf[4] == (uint8_t)(buf[0] + buf[1] + buf[2] + buf[3])) {
        *humi = buf[0];
        *temp = buf[2];
        return 1;
    }
    
    return 0;
}