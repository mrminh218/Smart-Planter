#include "Network.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include <Firebase_ESP_Client.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

#define API_KEY "AIzaSyDD8esyJlzbqmBA-WArsBJ2Lu3SBRZw-a0"
#define DATABASE_URL "https://smartplanter-controller-default-rtdb.asia-southeast1.firebasedatabase.app"

FirebaseData fbdo;
FirebaseData stream;
FirebaseAuth auth;
FirebaseConfig config;

String currentCommand = "AUTO"; 
extern SensorData sd;           
extern SemaphoreHandle_t dataMutex;

float lastSentTemp = -999.0;
float lastSentHum = -999.0;
int lastSentSoil = -999;
bool isFirebaseInitialized = false;

// Đưa WiFiManager ra làm biến toàn cục để không bị hủy khi Task chạy lại
WiFiManager wm; 

void streamCallback(FirebaseStream data) {
    if (data.dataType() == "string") {
        currentCommand = data.stringData();
        Serial.print("[MẠNG] Nhận lệnh từ App: ");
        Serial.println(currentCommand);
    }
}

void streamTimeoutCallback(bool timeout) {
    if (timeout) Serial.println("[MẠNG] Stream timeout, đang thử đồng bộ lại...");
}

void initFirebase() {
    Serial.println("[MẠNG] Khởi tạo trình quản lý WiFi Non-Blocking...");
    
    // --- CẤU HÌNH NON-BLOCKING CHO WIFIMANAGER ---
    wm.setConfigPortalBlocking(false); 
    
    // TỐI ƯU GIAO DIỆN (Tắt bớt các trang thừa để Web server chạy nhẹ hơn)
    wm.setCustomHeadElement("<style>body{background-color: #2E312D; color: #E2E3DD;}</style>"); // Thêm màu nền Dark Mode cực ngầu!
    std::vector<const char *> menu = {"wifi", "info", "restart"};
    wm.setMenu(menu);

    // CHỈ CHỜ 10 GIÂY THAY VÌ 30 GIÂY (Để robot phản hồi nhanh hơn)
    wm.setConnectTimeout(10); 
    
    if(wm.autoConnect("Smart-Plant-Setup")) {
        Serial.println("[MẠNG] Đã kết nối WiFi đã lưu!");
    } else {
        Serial.println("[MẠNG] Đang mở portal Setup: Smart-Plant-Setup");
    }
}

void TaskFirebase(void *pvParameters) {
    for (;;) {
        // --- 1. XỬ LÝ WIFIMANAGER LÀ ƯU TIÊN SỐ 1 KHI CHƯA CÓ MẠNG ---
        if (WiFi.status() != WL_CONNECTED) {
            wm.process(); // Nuôi Web Server
            
            isFirebaseInitialized = false;
            if (currentCommand != "AUTO" && currentCommand != "STOP") {
                currentCommand = "AUTO"; 
            }
            
            // DELAY NGẮN NHƯNG DÙNG YIELD: yield() giúp ESP32 xử lý nền các tác vụ WiFi một cách mượt mà nhất
            vTaskDelay(pdMS_TO_TICKS(10)); 
            yield(); 
            continue; // BỎ QUA TOÀN BỘ PHẦN DƯỚI ĐỂ TẬP TRUNG CHẠY WEB SERVER
        }

        // --- 2. KHI ĐÃ CÓ MẠNG THÌ SETUP FIREBASE ---
        if (WiFi.status() == WL_CONNECTED && !isFirebaseInitialized) {
            config.api_key = API_KEY;
            config.database_url = DATABASE_URL;

            if (Firebase.signUp(&config, &auth, "", "")) {
                Serial.println("[FIREBASE] Xác thực thành công.");
            }
            Firebase.begin(&config, &auth);
            Firebase.reconnectWiFi(true);

            if (Firebase.RTDB.beginStream(&stream, "/robot/command")) {
                Firebase.RTDB.setStreamCallback(&stream, streamCallback, streamTimeoutCallback);
                isFirebaseInitialized = true;
                Serial.println("[FIREBASE] HỆ THỐNG ĐỒNG BỘ ĐÃ SẴN SÀNG!");
            }
        }

        // --- 3. ĐẨY DỮ LIỆU ---
        if (isFirebaseInitialized && Firebase.ready()) {
            SensorData safeSd;
            if (xSemaphoreTake(dataMutex, portMAX_DELAY)) {
                safeSd = sd;
                xSemaphoreGive(dataMutex);
            }

            if (abs(safeSd.temp - lastSentTemp) >= 2) {
                Firebase.RTDB.setFloat(&fbdo, "/robot/sensors/temp", safeSd.temp);
                lastSentTemp = safeSd.temp;
            }
            if (abs(safeSd.hum - lastSentHum) >= 2.0) {
                Firebase.RTDB.setFloat(&fbdo, "/robot/sensors/hum", safeSd.hum);
                lastSentHum = safeSd.hum;
            }
            if (abs(safeSd.soilPercent - lastSentSoil) >= 5) {
                Firebase.RTDB.setInt(&fbdo, "/robot/sensors/soil", safeSd.soilPercent);
                lastSentSoil = safeSd.soilPercent;
            }
        }

        // Khi mạng ổn định, delay dài hơn để tiết kiệm CPU
        vTaskDelay(pdMS_TO_TICKS(500)); 
    }
}