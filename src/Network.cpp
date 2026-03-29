#include "Network.h"
#include <WiFi.h>
#include <WiFiManager.h>
#include <Firebase_ESP_Client.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

#define API_KEY "AIzaSyDD8esyJlzbqmBA-WArsBJ2Lu3SBRZw-a0"
#define DATABASE_URL "https://smartplanter-controller-default-rtdb.asia-southeast1.firebasedatabase.app"

// Khai báo 3 đối tượng Firebase: 1 để gửi/nhận Data, 2 để lắng nghe Stream (Non-blocking)
FirebaseData fbdo;
FirebaseData streamCmd;
FirebaseData streamPing;

FirebaseAuth auth;
FirebaseConfig config;

String currentCommand = "AUTO"; 
extern SensorData sd;           
extern SemaphoreHandle_t dataMutex;

float lastSentTemp = -999.0;
float lastSentHum = -999.0;
int lastSentSoil = -999;
bool isFirebaseInitialized = false;

// Biến phục vụ Ping/Pong & Failsafe
String pendingPing = "";
bool hasNewPing = false;
unsigned long lastPingTime = 0; 

unsigned long lastHeartbeatTime = 0;
long heartbeatCount = 0;

WiFiManager wm; 

// --- CALLBACK 1: LẮNG NGHE LỆNH ĐIỀU KHIỂN ---
void cmdStreamCallback(FirebaseStream data) {
    if (data.dataType() == "string") {
        currentCommand = data.stringData();
        Serial.print("[MẠNG] Lệnh điều khiển: ");
        Serial.println(currentCommand);
    }
}

// --- CALLBACK 2: LẮNG NGHE PING TỪ APP ---
void pingStreamCallback(FirebaseStream data) {
    // Lưu lại timestamp của App dưới dạng String để tránh tràn bộ nhớ int của ESP32
    pendingPing = data.stringData(); 
    hasNewPing = true;
    lastPingTime = millis(); // Reset đồng hồ Failsafe
}

void streamTimeoutCallback(bool timeout) {
    if (timeout) Serial.println("[MẠNG] Stream timeout, đang thử đồng bộ lại...");
}

void initFirebase() {
    Serial.println("[MẠNG] Khởi tạo trình quản lý WiFi Non-Blocking...");
    wm.setConfigPortalBlocking(false); 
    wm.setCustomHeadElement("<style>body{background-color: #2E312D; color: #E2E3DD;}</style>"); 
    std::vector<const char *> menu = {"wifi", "info", "restart"};
    wm.setMenu(menu);
    wm.setConnectTimeout(10); 
    
    if(wm.autoConnect("Smart-Plant-Setup")) {
        Serial.println("[MẠNG] Đã kết nối WiFi đã lưu!");
    } else {
        Serial.println("[MẠNG] Đang mở portal Setup: Smart-Plant-Setup");
    }
}

void TaskFirebase(void *pvParameters) {
    for (;;) {
        // --- 1. NUÔI WIFIMANAGER KHI RỚT MẠNG ---
        if (WiFi.status() != WL_CONNECTED) {
            wm.process(); 
            isFirebaseInitialized = false;
            
            // Nếu mất WiFi, đưa xe về chế độ an toàn
            if (currentCommand != "AUTO" && currentCommand != "STOP") {
                currentCommand = "AUTO"; 
            }
            vTaskDelay(pdMS_TO_TICKS(10)); 
            yield(); 
            continue; 
        }

        // --- 2. KHỞI TẠO FIREBASE & CÁC TÍNH NĂNG MỚI ---
        if (WiFi.status() == WL_CONNECTED && !isFirebaseInitialized) {
            config.api_key = API_KEY;
            config.database_url = DATABASE_URL;

            if (Firebase.signUp(&config, &auth, "", "")) {
                Serial.println("[FIREBASE] Xác thực thành công.");
            }
            Firebase.begin(&config, &auth);
            Firebase.reconnectWiFi(true);

            // [NÂNG CẤP A] HỆ THỐNG PRESENCE ("DI CHÚC" KẾT NỐI)
            if (millis() - lastHeartbeatTime > 5000) {
                Firebase.RTDB.setInt(&fbdo, "/status/heartbeat", heartbeatCount);
                heartbeatCount++;
                if (heartbeatCount > 999) heartbeatCount = 0; // Reset về 0, không bao giờ lo tràn hay tốn băng thông!
                lastHeartbeatTime = millis();
            }

            // [NÂNG CẤP B] ĐĂNG KÝ 2 LUỒNG LẮNG NGHE (LỆNH & PING)
            if (Firebase.RTDB.beginStream(&streamCmd, "/robot/command")) {
                Firebase.RTDB.setStreamCallback(&streamCmd, cmdStreamCallback, streamTimeoutCallback);
            }
            if (Firebase.RTDB.beginStream(&streamPing, "/robot/ping")) {
                Firebase.RTDB.setStreamCallback(&streamPing, pingStreamCallback, streamTimeoutCallback);
            }
            
            isFirebaseInitialized = true;
            Serial.println("[FIREBASE] HỆ THỐNG ĐỒNG BỘ ĐÃ SẴN SÀNG!");
            lastPingTime = millis(); // Khởi tạo mốc an toàn
        }

        // --- 3. LOGIC CHẠY XUYÊN SUỐT ---
        if (isFirebaseInitialized && Firebase.ready()) {
            if (millis() - lastHeartbeatTime > 10000) {
                Firebase.RTDB.setInt(&fbdo, "/status/heartbeat", heartbeatCount);
                heartbeatCount++;
                if (heartbeatCount > 999) heartbeatCount = 0;
                lastHeartbeatTime = millis();
            }
            // [NÂNG CẤP C] DỘI PING (PONG)
            if (hasNewPing) {
                Firebase.RTDB.setString(&fbdo, "/robot/pong", pendingPing);
                hasNewPing = false;
            }

            // [NÂNG CẤP D] BẢO VỆ NGẮT KẾT NỐI (FAILSAFE)
            // App gửi Ping mỗi 3 giây. Nếu 5 giây không thấy Ping (App sập / WiFi nhiễu), tự động đạp phanh!
            if (currentCommand != "AUTO" && currentCommand != "STOP") {
                if (millis() - lastPingTime > 5000) {
                    currentCommand = "STOP";
                    Serial.println("!!! [FAILSAFE] MẤT TÍN HIỆU TỪ APP. XE TỰ ĐỘNG PHANH GẤP !!!");
                }
            }

            // ĐẨY DỮ LIỆU CẢM BIẾN (DELTA THRESHOLD NHƯ CŨ)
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

        // Tối ưu: Giảm Delay từ 500ms xuống 100ms để Echo Ping mượt hơn, độ trễ tay cầm thấp nhất có thể.
        vTaskDelay(pdMS_TO_TICKS(100)); 
    }
}

void hardResetWiFi() {
    Serial.println("!!! [MẠNG] Đang xóa bộ nhớ WiFi...");
    wm.resetSettings(); 
    delay(1000);
    Serial.println("!!! [MẠNG] Khởi động lại hệ thống...");
    ESP.restart();      
}