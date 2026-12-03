#ifndef HARDWARE_CONFIG_H
#define HARDWARE_CONFIG_H

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"

// --- 1. Силовая периферия (Реле управления светом) ---
#define RELAY_LIGHT_GPIO            GPIO_NUM_21

// --- 2. Звуковой оповещатель (Зуммер KY-006) ---
#define KY_006_GPIO_PIN             GPIO_NUM_14

// --- 3. Часы реального времени DS3231 (I2C шина) ---
#define I2C_MASTER_NUM              I2C_NUM_0
#define I2C_MASTER_SDA_GPIO         GPIO_NUM_4
#define I2C_MASTER_SCL_GPIO         GPIO_NUM_5
#define I2C_MASTER_FREQ_HZ          100000    // 100 kHz

// --- 4. Сегментный дисплей TM1637 (Таймер) ---
#define TM1637_CLK_PIN              GPIO_NUM_47
#define TM1637_DIO_PIN              GPIO_NUM_45

// --- 5. Цветной TFT-дисплей ST7735 (SPI шина) ---
#define TFT_SPI_HOST                SPI2_HOST
#define DISPLAY_SCL_PIN             GPIO_NUM_12
#define DISPLAY_SDA_PIN             GPIO_NUM_11
#define DISPLAY_RES_PIN             GPIO_NUM_15
#define DISPLAY_DC_PIN              GPIO_NUM_16
#define DISPLAY_CS_PIN              GPIO_NUM_10
#define DISPLAY_BL_PIN              GPIO_NUM_18

#endif // HARDWARE_CONFIG_H
