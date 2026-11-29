/*
 * esp8266.c
 * ─────────────────────────────────────────────────────────────────────────────
 * ESP8266 Wi-Fi + MQTT driver using AT commands over USART2
 * STM32 TX = PA2  →  ESP8266 RX
 * STM32 RX = PA3  →  ESP8266 TX
 *
 * How AT commands work:
 *   STM32 sends a text command like "AT+CWJAP=..." over UART
 *   ESP8266 executes it and replies "OK" or "ERROR"
 *   We wait for the expected reply within a timeout period
 *
 * MQTT over ESP8266:
 *   ESP8266 firmware v2.x+ supports MQTT AT commands natively.
 *   We use: AT+MQTTUSERCFG, AT+MQTTCONN, AT+MQTTPUB
 * ─────────────────────────────────────────────────────────────────────────────
 */

#include "esp8266.h"
#include <string.h>
#include <stdio.h>

/* ─── Internal RX buffer for reading ESP8266 responses ──────────────────── */
static char rx_buf[512];

/* ─── Internal: Send raw string over UART ───────────────────────────────── */
static void ESP_Send(UART_HandleTypeDef *huart, const char *str)
{
    HAL_UART_Transmit(huart, (uint8_t *)str, strlen(str), HAL_MAX_DELAY);
}

/* ─── Step C: Send AT command and wait for expected response ─────────────── */
/*
 * Returns 1 if expected string found in response, 0 if timeout or error.
 * This is the core function all other ESP functions use.
 */
uint8_t ESP8266_SendAT(UART_HandleTypeDef *huart,
                        const char *cmd, const char *expected,
                        uint32_t timeout_ms)
{
    memset(rx_buf, 0, sizeof(rx_buf));
    uint16_t idx = 0;
    uint32_t start = HAL_GetTick();

    // Send the AT command
    ESP_Send(huart, cmd);
    ESP_Send(huart, "\r\n");

    // Read response byte by byte until expected string found or timeout
    while ((HAL_GetTick() - start) < timeout_ms) {
        uint8_t byte = 0;
        if (HAL_UART_Receive(huart, &byte, 1, 10) == HAL_OK) {
            if (idx < sizeof(rx_buf) - 1) {
                rx_buf[idx++] = (char)byte;
                rx_buf[idx]   = '\0';
            }
            // Check if expected response is in buffer
            if (strstr(rx_buf, expected) != NULL) {
                return 1;  // success
            }
        }
    }
    return 0;  // timeout
}

/* ─── Step C: Initialize ESP8266 ────────────────────────────────────────── */
/*
 * Sends basic AT commands to verify module is alive and ready.
 * Call once in main() before ConnectWiFi.
 */
uint8_t ESP8266_Init(UART_HandleTypeDef *huart)
{
    HAL_Delay(1000);  // Give ESP8266 time to boot

    // Test communication
    if (!ESP8266_SendAT(huart, "AT", "OK", ESP_TIMEOUT_SHORT)) {
        return 0;  // ESP8266 not responding
    }

    // Disable echo (so responses are cleaner)
    ESP8266_SendAT(huart, "ATE0", "OK", ESP_TIMEOUT_SHORT);

    // Set to Station mode (connects to router, not an access point)
    if (!ESP8266_SendAT(huart, "AT+CWMODE=1", "OK", ESP_TIMEOUT_SHORT)) {
        return 0;
    }

    return 1;  // init success
}

/* ─── Step C: Connect ESP8266 to Wi-Fi network ───────────────────────────── */
uint8_t ESP8266_ConnectWiFi(UART_HandleTypeDef *huart)
{
    char cmd[128];

    // Build command: AT+CWJAP="SSID","PASSWORD"
    snprintf(cmd, sizeof(cmd),
             "AT+CWJAP=\"" WIFI_SSID "\",\"" WIFI_PASSWORD "\"");

    // This can take up to 10 seconds
    if (!ESP8266_SendAT(huart, cmd, "WIFI GOT IP", ESP_TIMEOUT_LONG)) {
        return 0;  // Wi-Fi connection failed
    }

    return 1;
}

/* ─── Step D: Connect to HiveMQ MQTT broker ─────────────────────────────── */
/*
 * Uses ESP8266 native MQTT AT commands (firmware v2.x+)
 * Steps:
 *   1. AT+MQTTUSERCFG  — set client ID, username, password
 *   2. AT+MQTTCONN     — connect to broker
 */
uint8_t ESP8266_MQTTConnect(UART_HandleTypeDef *huart)
{
    char cmd[256];

    // Step 1: Configure MQTT user credentials
    // AT+MQTTUSERCFG=<LinkID>,<scheme>,<clientID>,<username>,<password>,0,0,""
    // scheme 2 = MQTT over TLS (needed for HiveMQ cloud)
    snprintf(cmd, sizeof(cmd),
             "AT+MQTTUSERCFG=0,2,\"%s\",\"%s\",\"%s\",0,0,\"\"",
             MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS);

    if (!ESP8266_SendAT(huart, cmd, "OK", ESP_TIMEOUT_SHORT)) {
        return 0;
    }

    // Step 2: Connect to broker
    // AT+MQTTCONN=<LinkID>,<host>,<port>,<reconnect>
    snprintf(cmd, sizeof(cmd),
             "AT+MQTTCONN=0,\"%s\",%s,1",
             MQTT_HOST, MQTT_PORT);

    if (!ESP8266_SendAT(huart, cmd, "OK", ESP_TIMEOUT_LONG)) {
        return 0;
    }

    return 1;
}

/* ─── Step D: Publish a JSON payload to MQTT topic ──────────────────────── */
/*
 * AT+MQTTPUB=<LinkID>,<topic>,<payload>,<qos>,<retain>
 * QoS 1 = at least once delivery (good for vitals)
 * retain 0 = don't store on broker
 */
uint8_t ESP8266_MQTTPublish(UART_HandleTypeDef *huart,
                              const char *topic, const char *payload)
{
    char cmd[512];

    snprintf(cmd, sizeof(cmd),
             "AT+MQTTPUB=0,\"%s\",\"%s\",1,0",
             topic, payload);

    if (!ESP8266_SendAT(huart, cmd, "OK", ESP_TIMEOUT_SHORT)) {
        return 0;
    }

    return 1;
}
