#ifndef ESP8266_H
#define ESP8266_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

/* ─── Configuration — Change these to your network & HiveMQ details ──────── */
#define WIFI_SSID           "Airtel_KhaleesiKonnection"
#define WIFI_PASSWORD       "H.P.PhilosopherStone01"

#define MQTT_HOST           "492ee599d6bd48d9a748802216feba87.s1.eu.hivemq.cloud"
#define MQTT_PORT           "8883"                // HiveMQ TLS port
#define MQTT_USER           "Smart_Ambulance"
#define MQTT_PASS           "Iot@123456"
#define MQTT_CLIENT_ID      "ambulance_stm32_01"
#define MQTT_TOPIC          "/apollo/amb_1/vitals"

/* ─── Timeouts ────────────────────────────────────────────────────────────── */
#define ESP_TIMEOUT_SHORT   3000    // ms — for quick AT commands
#define ESP_TIMEOUT_LONG    10000   // ms — for connect / publish

/* ─── Function Prototypes ─────────────────────────────────────────────────── */
uint8_t ESP8266_Init(UART_HandleTypeDef *huart);
uint8_t ESP8266_ConnectWiFi(UART_HandleTypeDef *huart);
uint8_t ESP8266_MQTTConnect(UART_HandleTypeDef *huart);
uint8_t ESP8266_MQTTPublish(UART_HandleTypeDef *huart,
                             const char *topic, const char *payload);
uint8_t ESP8266_SendAT(UART_HandleTypeDef *huart,
                        const char *cmd, const char *expected,
                        uint32_t timeout_ms);

#endif /* ESP8266_H */
