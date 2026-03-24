#include "Sensors.h"
#include "Config.h"
#include <DHT.h>

DHT dht(DHTPIN, DHTTYPE);
unsigned long lastDHTRead = 0;

void initSensors() {
    dht.begin();
    pinMode(TOUCH_PIN, INPUT);
    pinMode(CLIFF_L, INPUT);
    pinMode(CLIFF_R, INPUT);
}

// --- HÀM LỌC NHIỄU ADC (ĐÃ TỐI ƯU HIỆU NĂNG) ---
int readSmoothed(int pin) {
    long sum = 0;
    for (int i = 0; i < 15; i++) { 
        sum += analogRead(pin);
        // Đã xóa bỏ delay(2) ở đây. 15 lần đọc giờ chỉ tốn ~0.15ms thay vì 30ms!
    }
    return sum / 15; 
}

void readAllSensors(SensorData &data) {
    // 1. Digital Sensors
    data.isTouched = digitalRead(TOUCH_PIN);
    data.isCliffL = digitalRead(CLIFF_L);
    data.isCliffR = digitalRead(CLIFF_R);

    // 2. Analog Sensors (Đất) - Cũng dùng lọc nhiễu cho độ ẩm đất luôn để số % không bị nhảy lung tung
    int soilRaw = readSmoothed(SOIL_PIN);
    // data.soilPercent = map(soilRaw, 4095, 1500, 0, 100);
    // data.soilPercent = constrain(data.soilPercent, 0, 100);
    // Cập nhật dải giá trị CHUẨN: Khô (Không khí) = 2660 | Ướt (Ngập nước) = 820
    data.soilPercent = map(soilRaw, 2370, 760, 0, 100);
    data.soilPercent = constrain(data.soilPercent, 0, 100);

    // 3. Analog Sensors (Ánh sáng) - Đã thay thế analogRead bằng readSmoothed
    data.ldrL = readSmoothed(LDR_L);
    data.ldrC = readSmoothed(LDR_C);
    data.ldrR = readSmoothed(LDR_R);

    // 4. DHT22
    if (millis() - lastDHTRead >= 2000) {
        float t = dht.readTemperature();
        float h = dht.readHumidity();
        if (!isnan(t) && !isnan(h)) {
            data.temp = t;
            data.hum = h;
        }
        lastDHTRead = millis();
    }
}