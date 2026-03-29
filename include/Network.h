#ifndef NETWORK_H
#define NETWORK_H

#include <Arduino.h>
#include "Sensors.h"

// Lệnh điều khiển từ xa nhận được từ App
extern String currentCommand; 

void initFirebase();
void TaskFirebase(void *pvParameters);
void hardResetWiFi();

#endif