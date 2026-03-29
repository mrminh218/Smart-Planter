#include "Sensors.h"
#include "Config.h"
#include <DHT.h>

DHT dht(DHTPIN, DHTTYPE);
unsigned long lastDHTRead = 0;

void initSensors() {
    dht.begin();
    pinMode(BOOT_PIN, INPUT_PULLUP);
    pinMode(TOUCH_PIN, INPUT);
    pinMode(TOUCH_PIN_2, INPUT);
    pinMode(CLIFF_FRONT, INPUT);
    pinMode(CLIFF_BACK, INPUT);
}

// --- HÀM LỌC NHIỄU ADC (ĐÃ TỐI ƯU HIỆU NĂNG) ---
int readSmoothed(int pin) {
    long sum = 0;
    for (int i = 0; i < 15; i++) { 
        sum += analogRead(pin);
    }
    return sum / 15; 
}

void readAllSensors(SensorData &data) {
    // Read BOOT button
    data.isBootPressed = (digitalRead(BOOT_PIN) == LOW);

    // 1. Digital Sensors
    bool touch1 = digitalRead(TOUCH_PIN);
    bool touch2 = digitalRead(TOUCH_PIN_2);

    data.isTouched = (touch1 == HIGH || touch2 == HIGH) ? HIGH : LOW;
    
    data.isCliffFront = digitalRead(CLIFF_FRONT);
    data.isCliffBack = digitalRead(CLIFF_BACK);

    // 2. Analog Sensors (Đất) - Cũng dùng lọc nhiễu cho độ ẩm đất luôn để số % không bị nhảy lung tung
    int soilRaw = readSmoothed(SOIL_PIN);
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