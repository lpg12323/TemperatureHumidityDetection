#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f1xx_hal.h"

#define DHT11_PORT GPIOA
#define DHT11_PIN  GPIO_PIN_1

void DHT11_SetOutput(void);
void DHT11_SetInput(void);

uint8_t DHT11_Start(void);
uint8_t DHT11_ReadBit(void);
uint8_t DHT11_ReadByte(void);

uint8_t DHT11_ReadData(uint8_t *temp, uint8_t *humi);

#endif