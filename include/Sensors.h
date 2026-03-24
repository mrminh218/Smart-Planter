#ifndef SENSORS_H
#define SENSORS_H

// Cấu trúc lưu trữ toàn bộ dữ liệu cảm biến
struct SensorData {
    float temp;
    float hum;
    int soilPercent;
    int ldrL, ldrC, ldrR;
    bool isTouched;
    bool isCliffL, isCliffR;
};

void initSensors();
void readAllSensors(SensorData &data);

#endif