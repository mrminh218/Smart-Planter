#include <Arduino.h>
#include "Config.h"
#include "Sensors.h"
#include "Motors.h"
#include "SmartPlantFace.h"
#include "Network.h" // PHẢI CÓ: Để đồng bộ với App qua Firebase

// Biến lưu trữ trạng thái cảm biến toàn cục
SensorData sd; 
SemaphoreHandle_t dataMutex; // Ổ khóa bảo vệ dữ liệu khi chạy đa nhiệm (FreeRTOS)

// ================= TASK LOGIC CỐT LÕI (Core 0) =================
void TaskLogic(void *pvParameters) {
  for (;;) {
    // 1. GỌI MODULE CẢM BIẾN LẤY DỮ LIỆU
    if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
        readAllSensors(sd);
        xSemaphoreGive(dataMutex);
    }

    // 2. CÂY QUYẾT ĐỊNH (ĐÃ CẤU TRÚC LẠI)

    // [ƯU TIÊN TỐI CAO - MỌI CHẾ ĐỘ] SINH TỒN: Phát hiện vực thẳm
    // Robot sẽ tự cứu mình bất kể bạn đang lái bằng tay hay tự động
    if (sd.isCliffL == HIGH || sd.isCliffR == HIGH) {
        currentMood = SCARED;      // Đổi mặt sợ hãi ngay lập tức
        moveBackward();            // Lùi lại
        vTaskDelay(pdMS_TO_TICKS(800)); 
        turnRight();               // Đổi hướng
        vTaskDelay(pdMS_TO_TICKS(400)); 
        stopMotors();              // Phanh gấp
        
        // Nếu đang lái bằng tay, ép hệ thống nhả lệnh để không lao tiếp
        if (currentCommand != "AUTO") {
            currentCommand = "STOP"; 
        }
    }
    // NẾU KHÔNG CÓ VỰC THẲM THÌ MỚI XÉT ĐẾN CÁC CHẾ ĐỘ
    else if (currentCommand == "AUTO") {
        
        // [Ưu tiên 2] TƯƠNG TÁC: Được chủ nhân vuốt ve
        if (sd.isTouched == HIGH) {
            currentMood = LAUGH;
            stopMotors(); 
        }
        // [Ưu tiên 3] CẢNH BÁO: Cây khát nước
        else if (sd.soilPercent < SOIL_DRY_THRESHOLD) {
            currentMood = CRY;
            stopMotors(); 
        }
        // [Ưu tiên 4] TỰ HÀNH: Tìm ánh nắng
        else {
            if (sd.ldrC > sd.ldrL && sd.ldrC > sd.ldrR && sd.ldrC > LIGHT_THRESHOLD) {
                currentMood = HAPPY;
                moveForward();
            } 
            else if (sd.ldrL > sd.ldrC && sd.ldrL > sd.ldrR && sd.ldrL > LIGHT_THRESHOLD) {
                currentMood = CHILL;
                turnLeft();
            }
            else if (sd.ldrR > sd.ldrC && sd.ldrR > sd.ldrL && sd.ldrR > LIGHT_THRESHOLD) {
                currentMood = CHILL;
                turnRight();
            }
            else {
                currentMood = CHILL; 
                stopMotors(); 
            }
        }
    } 
    else {
        // --- CHẾ ĐỘ ĐIỀU KHIỂN TAY (MANUAL) ---
        if (currentCommand == "FORWARD") moveForward();
        else if (currentCommand == "BACKWARD") moveBackward();
        else if (currentCommand == "LEFT") turnLeft();
        else if (currentCommand == "RIGHT") turnRight();
        else stopMotors();
        
        // Chỉ vui vẻ khi không gặp nguy hiểm
        currentMood = HAPPY; 
    }

    // In Log ra Terminal
    Serial.printf("Dat: %d%% | Temp: %.1f | Mode: %s | Mood: %d\n", 
                  sd.soilPercent, sd.temp, currentCommand.c_str(), currentMood);

    vTaskDelay(pdMS_TO_TICKS(150)); 
  }
}

// ================= SETUP CHÍNH =================
void setup() {
  Serial.begin(115200);
  delay(1000);

  // Khởi tạo ổ khóa bảo vệ dữ liệu
  dataMutex = xSemaphoreCreateMutex();

  // 1. Khởi tạo các thành phần Cơ điện tử
  initSensors();
  initMotors();

  // 2. Khởi tạo Mạng & Firebase (Kết nối linh hồn robot với Cloud)
  initFirebase();
  // Tạo task xử lý mạng trên Core 0 để không làm lag màn hình
  xTaskCreatePinnedToCore(TaskFirebase, "NetTask", 8192, NULL, 1, NULL, 0);

  // 3. Khởi tạo Task Màn hình OLED (Chạy trên Core 1)
  initFaceTask();

  // 4. Khởi tạo Task Não Bộ (Chạy trên Core 0)
  xTaskCreatePinnedToCore(TaskLogic, "LogicTask", 4096, NULL, 2, NULL, 0);
  
  Serial.println(">>> SMART PLANTER OS: READY TO CONNECT HEARTS!");
}

void loop() {
  // FreeRTOS quản lý đa nhiệm, loop trống để tiết kiệm tài nguyên
}