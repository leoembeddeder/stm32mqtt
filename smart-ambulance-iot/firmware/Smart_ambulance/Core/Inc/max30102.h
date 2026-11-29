#ifndef MAX30102_H
#define MAX30102_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

/* ─── I2C Address ─────────────────────────────────────────────────────────── */
#define MAX30102_I2C_ADDR       (0x57 << 1)   // 7-bit addr 0x57, shifted for HAL

/* ─── Register Map ────────────────────────────────────────────────────────── */
#define MAX30102_REG_INT_STATUS1    0x00
#define MAX30102_REG_INT_ENABLE1    0x02
#define MAX30102_REG_FIFO_WR_PTR    0x04
#define MAX30102_REG_FIFO_OVF_CTR   0x05
#define MAX30102_REG_FIFO_RD_PTR    0x06
#define MAX30102_REG_FIFO_DATA      0x07
#define MAX30102_REG_FIFO_CONFIG    0x08
#define MAX30102_REG_MODE_CONFIG    0x09
#define MAX30102_REG_SPO2_CONFIG    0x0A
#define MAX30102_REG_LED1_PA        0x0C   // Red LED (HR)
#define MAX30102_REG_LED2_PA        0x0D   // IR  LED (SpO2)
#define MAX30102_REG_PART_ID        0xFF   // Should read 0x15

/* ─── Mode Values ─────────────────────────────────────────────────────────── */
#define MAX30102_MODE_HR_ONLY       0x02   // Heart-rate only
#define MAX30102_MODE_SPO2          0x03   // SpO2 (Red + IR)

/* ─── Data Structure ──────────────────────────────────────────────────────── */
typedef struct {
    uint32_t red_raw;       // Raw RED LED reading  (used for HR)
    uint32_t ir_raw;        // Raw IR  LED reading  (used for SpO2)
    uint8_t  heart_rate;    // Calculated beats-per-minute
    uint8_t  spo2;          // Calculated SpO2 percentage (0-100)
    uint8_t  valid;         // 1 = readings are valid, 0 = finger not detected
} MAX30102_Data;

/* ─── Function Prototypes ─────────────────────────────────────────────────── */
HAL_StatusTypeDef MAX30102_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef MAX30102_ReadFIFO(I2C_HandleTypeDef *hi2c, MAX30102_Data *data);
void              MAX30102_Calculate(MAX30102_Data *data);
uint8_t           MAX30102_CheckFingerPresent(MAX30102_Data *data);

#endif /* MAX30102_H */
