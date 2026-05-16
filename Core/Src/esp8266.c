#include "esp8266.h"
#include <string.h>
#include <stdio.h>

extern UART_HandleTypeDef huart2;

/* ============================================
 * 底层发送/接收函数
 * ============================================ */

// 发送 AT 指令并等待期望的响应
// 返回 1=成功, 0=超时
static uint8_t ESP_SendCmd(const char *cmd, const char *expected, uint32_t timeout_ms)
{
    uint8_t buf[256] = {0};
    uint16_t cmd_len = strlen(cmd);

    // 清空接收缓冲区
    while (HAL_UART_Receive(&huart2, buf, 1, 10) == HAL_OK);

    // 发送指令
    HAL_UART_Transmit(&huart2, (uint8_t *)cmd, cmd_len, HAL_MAX_DELAY);

    // 等待响应
    uint16_t idx = 0;
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout_ms)
    {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 10) == HAL_OK)
        {
            if (idx < sizeof(buf) - 1)
            {
                buf[idx++] = ch;
                buf[idx] = '\0';
            }
            if (strstr((char *)buf, expected) != NULL)
            {
                return 1;
            }
            if (strstr((char *)buf, "ERROR") != NULL || strstr((char *)buf, "FAIL") != NULL)
            {
                return 0;
            }
        }
    }
    return 0;
}

// 发送数据并等待 ">"
static uint8_t ESP_SendDataBegin(uint16_t len)
{
    uint8_t buf[32] = {0};
    char cmd[32];
    int n = snprintf(cmd, sizeof(cmd), "AT+CIPSEND=%d\r\n", len);

    while (HAL_UART_Receive(&huart2, buf, 1, 10) == HAL_OK);

    HAL_UART_Transmit(&huart2, (uint8_t *)cmd, n, HAL_MAX_DELAY);

    uint16_t idx = 0;
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 3000)
    {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 10) == HAL_OK)
        {
            if (idx < sizeof(buf) - 1)
            {
                buf[idx++] = ch;
                buf[idx] = '\0';
            }
            if (ch == '>')
            {
                return 1;
            }
        }
    }
    return 0;
}

static void ESP_SendRaw(uint8_t *data, uint16_t len)
{
    HAL_UART_Transmit(&huart2, data, len, HAL_MAX_DELAY);
}

/* ============================================
 * 公开接口
 * ============================================ */

uint8_t ESP8266_Init(void)
{
    return ESP_SendCmd("AT\r\n", "OK", 2000);
}

uint8_t ESP8266_ConnectWiFi(const char *ssid, const char *password)
{
    char cmd[128];

    if (!ESP_SendCmd("AT+CWMODE=1\r\n", "OK", 3000))
        return 0;

    int n = snprintf(cmd, sizeof(cmd), "AT+CWJAP=\"%s\",\"%s\"\r\n", ssid, password);
    HAL_UART_Transmit(&huart2, (uint8_t *)cmd, n, HAL_MAX_DELAY);

    uint8_t buf[128] = {0};
    uint16_t idx = 0;
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 15000)
    {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 10) == HAL_OK)
        {
            if (idx < sizeof(buf) - 1)
            {
                buf[idx++] = ch;
                buf[idx] = '\0';
            }
            if (strstr((char *)buf, "WIFI GOT IP") != NULL || strstr((char *)buf, "OK") != NULL)
            {
                return 1;
            }
            if (strstr((char *)buf, "FAIL") != NULL)
            {
                return 0;
            }
        }
    }
    return 0;
}

uint8_t ESP8266_ConnectMQTT(const char *host, uint16_t port, const char *client_id)
{
    char cmd[128];
    int n;

    n = snprintf(cmd, sizeof(cmd), "AT+CIPSTART=\"TCP\",\"%s\",%d\r\n", host, port);
    HAL_UART_Transmit(&huart2, (uint8_t *)cmd, n, HAL_MAX_DELAY);

    uint8_t buf[128] = {0};
    uint16_t idx = 0;
    uint32_t start = HAL_GetTick();
    uint8_t connected = 0;
    while ((HAL_GetTick() - start) < 10000)
    {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 10) == HAL_OK)
        {
            if (idx < sizeof(buf) - 1)
            {
                buf[idx++] = ch;
                buf[idx] = '\0';
            }
            if (strstr((char *)buf, "CONNECT") != NULL)
            {
                connected = 1;
                break;
            }
            if (strstr((char *)buf, "ERROR") != NULL || strstr((char *)buf, "CLOSED") != NULL)
            {
                return 0;
            }
        }
    }
    if (!connected) return 0;

    // MQTT CONNECT 包
    uint16_t client_len = strlen(client_id);
    uint16_t payload_len = 2 + client_len;
    uint16_t remain_len = 10 + payload_len;

    uint8_t mqtt_connect[64];
    uint16_t pos = 0;
    mqtt_connect[pos++] = 0x10;

    if (remain_len < 128)
    {
        mqtt_connect[pos++] = (uint8_t)remain_len;
    }
    else
    {
        mqtt_connect[pos++] = (uint8_t)(remain_len % 128 + 128);
        mqtt_connect[pos++] = (uint8_t)(remain_len / 128);
    }

    mqtt_connect[pos++] = 0x00;
    mqtt_connect[pos++] = 0x04;
    mqtt_connect[pos++] = 'M';
    mqtt_connect[pos++] = 'Q';
    mqtt_connect[pos++] = 'T';
    mqtt_connect[pos++] = 'T';
    mqtt_connect[pos++] = 0x04;
    mqtt_connect[pos++] = 0x02;
    mqtt_connect[pos++] = 0x00;
    mqtt_connect[pos++] = 0x00;

    mqtt_connect[pos++] = (uint8_t)(client_len >> 8);
    mqtt_connect[pos++] = (uint8_t)(client_len & 0xFF);
    memcpy(&mqtt_connect[pos], client_id, client_len);
    pos += client_len;

    if (!ESP_SendDataBegin(pos))
        return 0;

    ESP_SendRaw(mqtt_connect, pos);

    idx = 0;
    start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 5000)
    {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 10) == HAL_OK)
        {
            if (idx < 4)
            {
                buf[idx++] = ch;
            }
            if (idx == 4 && buf[0] == 0x20 && buf[3] == 0x00)
            {
                return 1;
            }
        }
    }
    return 0;
}

uint8_t ESP8266_MQTTPublish(const char *topic, const char *message)
{
    uint16_t topic_len = strlen(topic);
    uint16_t msg_len = strlen(message);
    uint16_t payload_len = 2 + topic_len + msg_len;
    uint16_t remain_len = payload_len;

    uint8_t mqtt_pub[256];
    uint16_t pos = 0;
    mqtt_pub[pos++] = 0x30;

    if (remain_len < 128)
    {
        mqtt_pub[pos++] = (uint8_t)remain_len;
    }
    else
    {
        mqtt_pub[pos++] = (uint8_t)(remain_len % 128 + 128);
        mqtt_pub[pos++] = (uint8_t)(remain_len / 128);
    }

    mqtt_pub[pos++] = (uint8_t)(topic_len >> 8);
    mqtt_pub[pos++] = (uint8_t)(topic_len & 0xFF);
    memcpy(&mqtt_pub[pos], topic, topic_len);
    pos += topic_len;

    memcpy(&mqtt_pub[pos], message, msg_len);
    pos += msg_len;

    if (!ESP_SendDataBegin(pos))
        return 0;

    ESP_SendRaw(mqtt_pub, pos);

    uint8_t buf[32] = {0};
    uint16_t idx = 0;
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 3000)
    {
        uint8_t ch;
        if (HAL_UART_Receive(&huart2, &ch, 1, 10) == HAL_OK)
        {
            if (idx < sizeof(buf) - 1)
            {
                buf[idx++] = ch;
                buf[idx] = '\0';
            }
            if (strstr((char *)buf, "SEND OK") != NULL)
            {
                return 1;
            }
        }
    }
    return 0;
}
