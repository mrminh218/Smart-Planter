#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- I2C (OLED) ---
#define I2C_SDA 23
#define I2C_SCL 21

// --- CẢM BIẾN MÔI TRƯỜNG ---
#define DHTPIN 27
#define DHTTYPE DHT11
#define SOIL_PIN 32

// --- CẢM BIẾN AN TOÀN & TƯƠNG TÁC ---
#define TOUCH_PIN 4
#define CLIFF_L 18
#define CLIFF_R 19

// --- CẢM BIẾN ÁNH SÁNG (ADC1) ---
#define LDR_L 33
#define LDR_C 34
#define LDR_R 35

// --- ĐỘNG CƠ (MX1508 / L298N Mini) ---
#define IN1 12 // Trái Tiến
#define IN2 13 // Trái Lùi
#define IN3 25 // Phải Tiến
#define IN4 26 // Phải Lùi

// --- NGƯỠNG LOGIC (THRESHOLDS) ---
#define SOIL_DRY_THRESHOLD 20   // Dưới 20% là khát nước
#define LIGHT_THRESHOLD 2000    // Lớn hơn mức này là có nắng
#define TOUCH_THRESHOLD 30

#endif