#ifndef SMART_PLANT_FACE_H
#define SMART_PLANT_FACE_H

#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// Đã thêm biểu cảm LAUGH (Cười lớn)
enum Mood { CHILL, HAPPY, LAUGH, ANGRY, SAD, CRY, SURPRISED, SCARED, TICKLED };

struct FaceParams {
    float eye_x, eye_y, eye_w, eye_h;
    float mouth_w, mouth_h;
    int mouth_type; // 0: Line, 1: Smile, 2: Sad, 3: Circle/Dot, 4: Há hốc (Oval)
};

extern Mood currentMood; 
extern bool isBlinking;
void initFaceTask(); 

#endif