#ifndef __ESP8266_H
#define __ESP8266_H

#include "main.h"

// 返回 1=成功, 0=失败
uint8_t ESP8266_Init(void);
uint8_t ESP8266_ConnectWiFi(const char *ssid, const char *password);
uint8_t ESP8266_ConnectMQTT(const char *host, uint16_t port, const char *client_id);
uint8_t ESP8266_MQTTPublish(const char *topic, const char *message);

#endif
