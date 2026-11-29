/*
 * max30102.c
 * ─────────────────────────────────────────────────────────────────────────────
 * Driver for MAX30102 Pulse Oximeter & Heart Rate Sensor
 * Communication : I2C1  (PB6 = SCL, PB7 = SDA)
 * Board         : STM32F407G-DISC1
 *
 * How it works:
 *   The MAX30102 has two LEDs inside — Red and Infrared (IR).
 *   - Red LED reflection  → used to calculate Heart Rate (HR)
 *   - IR  LED reflection  → used to calculate SpO2
 *   Readings are stored in an internal FIFO buffer.
 *   We read that FIFO over I2C and compute HR + SpO2 from raw values.
 * ─────────────────────────────────────────────────────────────────────────────
 */

#include "max30102.h"
#include <string.h>

/* ─── Internal Helper: Write one byte to a register ─────────────────────── */
static HAL_StatusTypeDef MAX30102_WriteReg(I2C_HandleTypeDef *hi2c,
                                            uint8_t reg, uint8_t value)
{
    uint8_t buf[2] = { reg, value };
    return HAL_I2C_Master_Transmit(hi2c, MAX30102_I2C_ADDR,
                                   buf, 2, HAL_MAX_DELAY);
}

/* ─── Internal Helper: Read N bytes starting from a register ────────────── */
static HAL_StatusTypeDef MAX30102_ReadReg(I2C_HandleTypeDef *hi2c,
                                           uint8_t reg,
                                           uint8_t *buf, uint16_t len)
{
    // First send the register address
    HAL_StatusTypeDef status;
    status = HAL_I2C_Master_Transmit(hi2c, MAX30102_I2C_ADDR,
                                     &reg, 1, HAL_MAX_DELAY);
    if (status != HAL_OK) return status;

    // Then read the data
    return HAL_I2C_Master_Receive(hi2c, MAX30102_I2C_ADDR,
                                  buf, len, HAL_MAX_DELAY);
}

/* ─── Step A: Initialize the MAX30102 sensor ────────────────────────────── */
/*
 * Call this once in main() before the main loop.
 * Sets up:
 *   - SpO2 mode (Red + IR LEDs both active)
 *   - FIFO averaging = 4 samples
 *   - LED brightness (0x1F = medium, increase if finger detection is weak)
 *   - Sample rate = 100 samples/sec
 *   - ADC range = 4096 nA
 */
HAL_StatusTypeDef MAX30102_Init(I2C_HandleTypeDef *hi2c)
{
    HAL_StatusTypeDef status;
    uint8_t part_id = 0;

    // 1. Check sensor is connected — Part ID should be 0x15
    status = MAX30102_ReadReg(hi2c, MAX30102_REG_PART_ID, &part_id, 1);
    if (status != HAL_OK || part_id != 0x15) {
        return HAL_ERROR;   // sensor not found or wrong chip
    }

    // 2. Reset the sensor (clears all config registers)
    status = MAX30102_WriteReg(hi2c, MAX30102_REG_MODE_CONFIG, 0x40);
    if (status != HAL_OK) return status;
    HAL_Delay(100);  // wait for reset to complete

    // 3. Set FIFO config: 4 samples averaged, FIFO rollover enabled
    //    Bits [7:5] = SMP_AVE = 010 (4 samples)
    //    Bit  [4]   = FIFO_ROLLOVER_EN = 1
    status = MAX30102_WriteReg(hi2c, MAX30102_REG_FIFO_CONFIG, 0x4F);
    if (status != HAL_OK) return status;

    // 4. Set SpO2 mode (Red LED + IR LED both active)
    status = MAX30102_WriteReg(hi2c, MAX30102_REG_MODE_CONFIG,
                               MAX30102_MODE_SPO2);
    if (status != HAL_OK) return status;

    // 5. SpO2 config: ADC range=4096, sample rate=100Hz, pulse width=411us
    //    Bits [6:5] = SPO2_ADC_RGE = 01 (4096 nA range)
    //    Bits [4:2] = SPO2_SR      = 001 (100 samples/sec)
    //    Bits [1:0] = LED_PW       = 11  (411us, 18-bit ADC)
    status = MAX30102_WriteReg(hi2c, MAX30102_REG_SPO2_CONFIG, 0x27);
    if (status != HAL_OK) return status;

    // 6. Set LED brightness (0x1F = ~6.4mA, increase to 0x3F if weak signal)
    status = MAX30102_WriteReg(hi2c, MAX30102_REG_LED1_PA, 0x1F); // Red
    if (status != HAL_OK) return status;
    status = MAX30102_WriteReg(hi2c, MAX30102_REG_LED2_PA, 0x1F); // IR
    if (status != HAL_OK) return status;

    // 7. Clear FIFO pointers (start fresh)
    MAX30102_WriteReg(hi2c, MAX30102_REG_FIFO_WR_PTR, 0x00);
    MAX30102_WriteReg(hi2c, MAX30102_REG_FIFO_OVF_CTR, 0x00);
    MAX30102_WriteReg(hi2c, MAX30102_REG_FIFO_RD_PTR, 0x00);

    return HAL_OK;
}

/* ─── Step A: Read one sample from FIFO ─────────────────────────────────── */
/*
 * Each FIFO sample = 6 bytes:
 *   Byte 0,1,2 = Red LED (18-bit value, MSB in byte 0 bits[1:0])
 *   Byte 3,4,5 = IR  LED (18-bit value, same format)
 */
HAL_StatusTypeDef MAX30102_ReadFIFO(I2C_HandleTypeDef *hi2c, MAX30102_Data *data)
{
    uint8_t raw[6] = {0};
    HAL_StatusTypeDef status;

    status = MAX30102_ReadReg(hi2c, MAX30102_REG_FIFO_DATA, raw, 6);
    if (status != HAL_OK) return status;

    // Reconstruct 18-bit values from 3 bytes each
    // Mask with 0x3FFFF to keep only 18 bits
    data->red_raw = ((uint32_t)(raw[0] & 0x03) << 16)
                  | ((uint32_t) raw[1]          <<  8)
                  | ((uint32_t) raw[2]);

    data->ir_raw  = ((uint32_t)(raw[3] & 0x03) << 16)
                  | ((uint32_t) raw[4]          <<  8)
                  | ((uint32_t) raw[5]);

    return HAL_OK;
}

/* ─── Step A: Check if finger is placed on sensor ───────────────────────── */
/*
 * If IR reading is below 5000, finger is probably not on sensor.
 * This threshold may need tuning depending on LED brightness setting.
 */
uint8_t MAX30102_CheckFingerPresent(MAX30102_Data *data)
{
    if (data->ir_raw > 5000) {
        data->valid = 1;
        return 1;
    }
    data->valid = 0;
    return 0;
}

/* ─── Step A: Simple HR + SpO2 calculation from raw values ─────────────── */
/*
 * NOTE: This is a simplified calculation suitable for a demo/academic project.
 * Real clinical devices use peak detection algorithms (Pan-Tompkins etc.)
 *
 * SpO2 formula:  SpO2 ≈ 110 - 25 × (Red/IR ratio)
 *   - R ratio = (Red AC / Red DC) / (IR AC / IR DC)
 *   - Here we use a simplified linear approximation
 *
 * Heart Rate: For a proper calculation you need to detect peaks over time.
 * This simplified version estimates from the signal amplitude as a demo.
 * For your actual project, collect 100 samples and count peaks — we'll
 * add that in the main loop with a ring buffer.
 */
void MAX30102_Calculate(MAX30102_Data *data)
{
    if (!data->valid) {
        data->heart_rate = 0;
        data->spo2       = 0;
        return;
    }

    // Simplified SpO2: ratio of Red to IR
    // Real SpO2 needs AC/DC separation — this gives a rough estimate
    float ratio = 0.0f;
    if (data->ir_raw > 0) {
        ratio = (float)data->red_raw / (float)data->ir_raw;
    }

    // Empirical SpO2 approximation (valid range 80-100%)
    int16_t spo2_calc = (int16_t)(110.0f - (25.0f * ratio));

    // Clamp to valid physiological range
    if (spo2_calc > 100) spo2_calc = 100;
    if (spo2_calc < 80)  spo2_calc = 80;
    data->spo2 = (uint8_t)spo2_calc;

    // Simplified HR: based on IR signal strength (placeholder)
    // Replace with peak-detection algorithm in main loop for accuracy
    uint32_t ir = data->ir_raw;
    if      (ir > 200000) data->heart_rate = 72;
    else if (ir > 100000) data->heart_rate = 80;
    else if (ir > 50000)  data->heart_rate = 90;
    else                  data->heart_rate = 60;
}
