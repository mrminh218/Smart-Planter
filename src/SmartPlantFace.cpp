#include <Arduino.h>
#include "Config.h"
#include <Wire.h>
#include "SmartPlantFace.h"

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

Mood currentMood = CHILL;
bool isBlinking = false;
unsigned long lastBlinkTime = 0;
unsigned long nextBlinkInterval = 3000;

FaceParams currentF = {30, 0, 22, 6, 10, 0, 0};
FaceParams targetF  = {30, 0, 22, 6, 10, 0, 0};

float lerp(float start, float end, float amt) { 
    return start + amt * (end - start); 
}

void updateMoodTargets() {
    switch (currentMood) {
        case CHILL:     targetF = {30, 0, 18, 6,   4, 4,   3}; break; 
        case HAPPY:     targetF = {30, -5, 20, 15, 20, 10, 1}; break;
        case LAUGH:     targetF = {30, -8, 20, 6,  30, 24, 1}; break; 
        case ANGRY:     targetF = {25, 5, 22, 8,  15, 5,  2}; break;
        case SAD:       targetF = {30, 5, 18, 12, 15, 8,  2}; break;
        case CRY:       targetF = {30, 0, 20, 4,  12, 5,  2}; break;
        case SURPRISED: targetF = {35, 0, 18, 18, 12, 12, 3}; break;
        case SCARED:    targetF = {32, -5, 24, 26, 18, 22, 4}; break; 
        case TICKLED:   targetF = {32, 0, 15, 5,  25, 12, 1}; break;
    }
}

void renderFace() {
    int cx = SCREEN_WIDTH / 2;
    int cy = SCREEN_HEIGHT / 2;

    if (currentMood == SCARED) {
        cx += random(-2, 3);
        cy += random(-2, 3);
    }

    currentF.eye_x = lerp(currentF.eye_x, targetF.eye_x, 0.2);
    currentF.eye_y = lerp(currentF.eye_y, targetF.eye_y, 0.2);
    currentF.eye_w = lerp(currentF.eye_w, targetF.eye_w, 0.2);
    currentF.eye_h = lerp(currentF.eye_h, targetF.eye_h, 0.2);
    currentF.mouth_w = lerp(currentF.mouth_w, targetF.mouth_w, 0.2);
    currentF.mouth_h = lerp(currentF.mouth_h, targetF.mouth_h, 0.2);

    float displayEyeH = currentF.eye_h;
    if (isBlinking) {
        displayEyeH = 2; 
    }

    int ex_left = cx - currentF.eye_x;
    int ex_right = cx + currentF.eye_x;
    int ey = cy + currentF.eye_y;

    // --- VẼ ĐÔI MẮT ---
    if (currentMood == CHILL && !isBlinking) {
        int w = currentF.eye_w;
        for (int i = -1; i <= 1; i++) {
            // Mắt trái
            display.drawLine(ex_left - w/2, ey + i, ex_left - w/6, ey - 3 + i, WHITE);
            display.drawLine(ex_left - w/6, ey - 3 + i, ex_left + w/6, ey + 3 + i, WHITE);
            display.drawLine(ex_left + w/6, ey + 3 + i, ex_left + w/2, ey + i, WHITE);
            // Mắt phải
            display.drawLine(ex_right - w/2, ey + i, ex_right - w/6, ey - 3 + i, WHITE);
            display.drawLine(ex_right - w/6, ey - 3 + i, ex_right + w/6, ey + 3 + i, WHITE);
            display.drawLine(ex_right + w/6, ey + 3 + i, ex_right + w/2, ey + i, WHITE);
        }
    } else {
        display.fillRoundRect(ex_left - currentF.eye_w/2, ey - displayEyeH/2, currentF.eye_w, displayEyeH, 3, WHITE);
        display.fillRoundRect(ex_right - currentF.eye_w/2, ey - displayEyeH/2, currentF.eye_w, displayEyeH, 3, WHITE);
    }

    // --- HIỆU ỨNG CHẢY NƯỚC MẮT ---
    if ((currentMood == SAD || currentMood == CRY) && !isBlinking) {
        long t = millis() / 25; 
        int tearY = t % 30;     
        if (tearY < 20) {       
            display.fillCircle(ex_left, ey + currentF.eye_h/2 + tearY, 2, WHITE);
            display.fillCircle(ex_right, ey + currentF.eye_h/2 + tearY, 2, WHITE);
        }
    }

    // --- VẼ MIỆNG ---
    int mcy = cy + 15; 
    if (targetF.mouth_type == 0) {
        display.drawLine(cx - currentF.mouth_w/2, mcy, cx + currentF.mouth_w/2, mcy, WHITE);
    } 
    else if (targetF.mouth_type == 1) { 
        display.drawRoundRect(cx - currentF.mouth_w/2, mcy - currentF.mouth_h/2, currentF.mouth_w, currentF.mouth_h, 4, WHITE);
        display.fillRect(0, mcy - currentF.mouth_h/2 - 2, SCREEN_WIDTH, currentF.mouth_h/2 + 2, BLACK);
    } 
    else if (targetF.mouth_type == 2) { 
        display.drawRoundRect(cx - currentF.mouth_w/2, mcy, currentF.mouth_w, currentF.mouth_h, 4, WHITE);
        display.fillRect(0, mcy + currentF.mouth_h/2, SCREEN_WIDTH, currentF.mouth_h/2 + 2, BLACK);
    }
    else if (targetF.mouth_type == 3) { 
        display.fillCircle(cx, mcy, currentF.mouth_w/2, WHITE);
    }
    else if (targetF.mouth_type == 4) {
        display.fillRoundRect(cx - currentF.mouth_w/2, mcy, currentF.mouth_w, currentF.mouth_h, 6, WHITE);
        display.fillRoundRect(cx - currentF.mouth_w/2 + 2, mcy + 2, currentF.mouth_w - 4, currentF.mouth_h - 4, 4, BLACK);
    }
}

void TaskFace(void *pv) {
    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setClock(400000); 
    
    if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
        for(;;); 
    }
    
    // --- MỚI: CÁC BIẾN THEO DÕI ĐỂ LÀM SCREEN SAVER ---
    unsigned long lastActiveTime = millis();
    Mood prevMood = CHILL;
    bool isScreenOff = false;

    for(;;) {
        unsigned long now = millis();

        // 1. KIỂM TRA SỰ KIỆN: Nếu Cảm xúc thay đổi -> Đánh thức màn hình
        if (currentMood != prevMood) {
            lastActiveTime = now;
            prevMood = currentMood;
            isScreenOff = false; // Wake up!
        }

        // 2. LOGIC NGỦ SÂU: Nếu đang CHILL mà không ai đụng vào quá 60 giây
        if (currentMood == CHILL && (now - lastActiveTime > 60000)) {
            if (!isScreenOff) {
                display.clearDisplay();
                display.display(); // Tắt toàn bộ điểm ảnh để bảo vệ
                isScreenOff = true;
                Serial.println("[OLED] Màn hình đi ngủ để chống Burn-in...");
            }
        }

        // 3. CHỈ VẼ KHUÔN MẶT KHI MÀN HÌNH ĐANG THỨC (Tiết kiệm cả CPU)
        if (!isScreenOff) {
            if (!isBlinking && (now - lastBlinkTime > nextBlinkInterval)) {
                isBlinking = true;
                lastBlinkTime = now;
            }
            if (isBlinking && (now - lastBlinkTime > 150)) { 
                isBlinking = false;
                lastBlinkTime = now;
                nextBlinkInterval = random(2000, 6000); 
            }

            display.clearDisplay();
            updateMoodTargets();
            renderFace();
            display.display();
        }
        
        vTaskDelay(pdMS_TO_TICKS(40)); 
    }
}

void initFaceTask() {
    xTaskCreatePinnedToCore(TaskFace, "FaceTask", 4096, NULL, 2, NULL, 1);
}