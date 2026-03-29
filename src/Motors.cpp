#include "Motors.h"
#include "Config.h"
#include <Arduino.h>

void initMotors() {
    pinMode(IN1, OUTPUT);
    pinMode(IN2, OUTPUT);
    pinMode(IN3, OUTPUT);
    pinMode(IN4, OUTPUT);
    stopMotors(); // Đảm bảo an toàn lúc khởi động
}

void moveForward() {
    analogWrite(IN1, MOTOR_SPEED); analogWrite(IN2, 0);
    analogWrite(IN3, MOTOR_SPEED); analogWrite(IN4, 0);
}

void moveBackward() {
    analogWrite(IN1, 0); analogWrite(IN2, MOTOR_SPEED);
    analogWrite(IN3, 0); analogWrite(IN4, MOTOR_SPEED);
}

void turnLeft() {
    analogWrite(IN1, 0); analogWrite(IN2, MOTOR_SPEED);
    analogWrite(IN3, MOTOR_SPEED); analogWrite(IN4, 0);
}

void turnRight() {
    analogWrite(IN1, MOTOR_SPEED); analogWrite(IN2, 0);
    analogWrite(IN3, 0); analogWrite(IN4, MOTOR_SPEED);
}

void stopMotors() {
    // Dùng analogWrite(0) để ép Timer của ESP32 ngắt hoàn toàn xung PWM
    analogWrite(IN1, 0); analogWrite(IN2, 0);
    analogWrite(IN3, 0); analogWrite(IN4, 0);
}