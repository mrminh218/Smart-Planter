#include <Arduino.h>
#include "Config.h"
#include "Sensors.h"
#include "Motors.h"
#include "SmartPlantFace.h"
#include "Network.h" 

SensorData sd; 
SemaphoreHandle_t dataMutex; 

// --- KHAI BÁO CÁC TRẠNG THÁI (FSM) ĐƯỢC NÂNG CẤP ---
enum RobotState {
    STATE_NORMAL,
    STATE_SURVIVAL_BACKING,     // Khi mép trước chạm vực
    STATE_SURVIVAL_FORWARDING,  // Khi mép sau chạm vực
    STATE_SURVIVAL_TURNING      // Xoay người thoát hiểm
};

RobotState currentState = STATE_NORMAL; 
unsigned long actionStartTime = 0;      

void TaskLogic(void *pvParameters) {
  unsigned long bootHoldStartTime = 0;
  bool isHoldingBoot = false;

  // --- BIẾN BỘ LỌC CHỐNG NHIỄU CHO ĐỘ ẨM ĐẤT ---
  int dryConfirmCount = 0;       // Bộ đếm số lần đọc thấy khô liên tiếp
  bool isConfirmedThirsty = false; // Trạng thái "Đã chẩn đoán chắc chắn khát"

  for (;;) {
    SensorData localSd;
    readAllSensors(localSd);

    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
        sd = localSd; 
        xSemaphoreGive(dataMutex);
    }

    // --- RESET WIFI BẰNG NÚT BOOT ---
    if (localSd.isBootPressed) {
        if (!isHoldingBoot) {
            isHoldingBoot = true;
            bootHoldStartTime = millis(); 
        } else if (millis() - bootHoldStartTime >= 3000) { 
            currentMood = SURPRISED; 
            stopMotors();
            Serial.println("!!! [HỆ THỐNG] NHẬN LỆNH RESET TỪ NÚT BOOT !!!");
            vTaskDelay(pdMS_TO_TICKS(1000)); 
            hardResetWiFi(); 
        }
    } else {
        isHoldingBoot = false;
    }

    // =========================================================
    // LỌC NHIỄU ĐỘ ẨM ĐẤT (HYSTERESIS & DEBOUNCE)
    // =========================================================
    if (localSd.soilPercent < SOIL_DRY_THRESHOLD) {
        dryConfirmCount++;
        // Nếu 3 chu kỳ liên tiếp (450ms) đều thấy khô -> Mới chắc chắn là khát
        if (dryConfirmCount >= 3) {
            isConfirmedThirsty = true;
        }
    } 
    // Chỉ khi độ ẩm > Ngưỡng khô + 10% (ví dụ: > 30%) thì mới cho phép thoát trạng thái Khát
    else if (localSd.soilPercent > SOIL_DRY_THRESHOLD + 10) {
        dryConfirmCount = 0;
        isConfirmedThirsty = false;
    }
    // =========================================================

    // --- TRIGGER SINH TỒN THÔNG MINH (TRƯỚC & SAU) ---
    if (currentState == STATE_NORMAL) {
        if (localSd.isCliffFront == HIGH) {
            currentState = STATE_SURVIVAL_BACKING; 
            actionStartTime = millis();
            if (currentCommand != "AUTO") currentCommand = "STOP"; 
            Serial.println("!!! [SINH TỒN] VỰC PHÍA TRƯỚC - KÍCH HOẠT LÙI LẠI !!!");
        } 
        else if (localSd.isCliffBack == HIGH) {
            currentState = STATE_SURVIVAL_FORWARDING; 
            actionStartTime = millis();
            if (currentCommand != "AUTO") currentCommand = "STOP"; 
            Serial.println("!!! [SINH TỒN] VỰC PHÍA SAU - KÍCH HOẠT TIẾN LÊN !!!");
        }
    }

    // --- THỰC THI MÁY TRẠNG THÁI (FSM) ---
    switch (currentState) {
        
        case STATE_SURVIVAL_BACKING:
            currentMood = SCARED;
            moveBackward(); 
            if (millis() - actionStartTime >= 800) {
                currentState = STATE_SURVIVAL_TURNING; 
                actionStartTime = millis();            
            }
            break;

        case STATE_SURVIVAL_FORWARDING:
            currentMood = SCARED;
            moveForward(); 
            if (millis() - actionStartTime >= 800) {
                currentState = STATE_SURVIVAL_TURNING; 
                actionStartTime = millis();            
            }
            break;

        case STATE_SURVIVAL_TURNING:
            currentMood = SCARED;
            turnRight(); 
            if (millis() - actionStartTime >= 400) {
                stopMotors();                
                currentState = STATE_NORMAL; 
                Serial.println("-> [SINH TỒN] Đã xoay người an toàn, trở lại Bình thường.");
            }
            break;

        case STATE_NORMAL:
            // =========================================================
            // CHUỖI LOGIC ĐÃ ĐƯỢC PHÂN CẤP ƯU TIÊN TUYỆT ĐỐI
            // Ưu tiên 1: Vuốt ve -> Ưu tiên 2: Khát nước -> Ưu tiên 3: Tìm nắng
            // =========================================================
            if (currentCommand == "AUTO") {
                
                // [ƯU TIÊN 1] VUỐT VE TƯƠNG TÁC
                if (localSd.isTouched == HIGH) {
                    currentMood = LAUGH;
                    stopMotors(); 
                    Serial.println("[AUTO] Phát hiện vuốt ve -> Cười và Đứng yên.");
                }
                
                // [ƯU TIÊN 2] KHÁT NƯỚC (Dùng biến đã lọc nhiễu)
                else if (isConfirmedThirsty) {
                    currentMood = CRY;
                    stopMotors(); 
                    Serial.println("[AUTO] Đất quá khô (Đã xác thực) -> Khóc đòi nước và Đứng yên.");
                }
                
                // [ƯU TIÊN 3] TÌM NẮNG (Chỉ chạy khi không chạm và không khát)
                else {
                    Serial.printf("[AUTO-LDR] Trái: %d | Giữa: %d | Phải: %d (Ngưỡng: %d) => Quyết định: ", 
                                  localSd.ldrL, localSd.ldrC, localSd.ldrR, LIGHT_THRESHOLD);

                    const int LDR_TOLERANCE = 250; 
                    int maxLdr = max(localSd.ldrL, max(localSd.ldrC, localSd.ldrR));

                    if (maxLdr < LIGHT_THRESHOLD) {
                        currentMood = CHILL; stopMotors(); 
                        Serial.println("DỪNG LẠI (Tối đều xung quanh)");
                    } else {
                        if (localSd.ldrC >= localSd.ldrL - LDR_TOLERANCE && localSd.ldrC >= localSd.ldrR - LDR_TOLERANCE) {
                            currentMood = HAPPY; moveForward();
                            Serial.println("TIẾN LÊN (Sáng ổn định ở giữa hoặc sáng đều)");
                        } 
                        else if (localSd.ldrL > localSd.ldrC + LDR_TOLERANCE && localSd.ldrL > localSd.ldrR) {
                            currentMood = CHILL; turnLeft();
                            Serial.println("RẼ TRÁI (Bên trái sáng hơn hẳn)");
                        }
                        else if (localSd.ldrR > localSd.ldrC + LDR_TOLERANCE && localSd.ldrR > localSd.ldrL) {
                            currentMood = CHILL; turnRight();
                            Serial.println("RẼ PHẢI (Bên phải sáng hơn hẳn)");
                        }
                        else {
                            currentMood = HAPPY; moveForward();
                            Serial.println("TIẾN LÊN (Bỏ qua nhiễu rác)");
                        }
                    }
                }
            } 
            else {
                // CHẾ ĐỘ MANUAL
                if (currentCommand == "FORWARD") moveForward();
                else if (currentCommand == "BACKWARD") moveBackward();
                else if (currentCommand == "LEFT") turnLeft();
                else if (currentCommand == "RIGHT") turnRight();
                else stopMotors();
                
                if (isConfirmedThirsty) currentMood = CRY;
                else currentMood = HAPPY; 
            }
            break;
    }

    if (millis() % 1500 < 150) { 
        Serial.printf("\n[SYS] Đất: %d%% | Nhiệt: %.1fC | Lệnh App: %s | Trạng thái FSM: %d\n", 
                      localSd.soilPercent, localSd.temp, currentCommand.c_str(), currentState);
    }

    vTaskDelay(pdMS_TO_TICKS(150)); 
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  dataMutex = xSemaphoreCreateMutex();
  initSensors();
  initMotors();
  initFirebase();
  xTaskCreatePinnedToCore(TaskFirebase, "NetTask", 8192, NULL, 1, NULL, 0);
  initFaceTask();
  xTaskCreatePinnedToCore(TaskLogic, "LogicTask", 4096, NULL, 2, NULL, 0);
  Serial.println(">>> SMART PLANTER OS: READY!");
}

void loop() {}