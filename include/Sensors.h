#ifndef SENSORS_H
#define SENSORS_H

// Cấu trúc lưu trữ toàn bộ dữ liệu cảm biến
struct SensorData {
    float temp;
    float hum;
    int soilPercent;
    int ldrL, ldrC, ldrR;
    bool isTouched;
    bool isCliffFront, isCliffBack; // Cập nhật tên biến
    bool isBootPressed;
};

void initSensors();
void readAllSensors(SensorData &data);

#endif