#pragma once
#include <XPT2046_Touchscreen.h>
#include <SPI.h>

XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);
uint16_t touchX = 0, touchY = 0;
bool touched = false;

// Calibration for 320x480 ST7796 CYD
#define TS_MINX 200
#define TS_MAXX 3800
#define TS_MINY 200
#define TS_MAXY 3800

void initTouch() {
    ts.begin();
    ts.setRotation(0); // Match display rotation
}

bool getTouch() {
    if (ts.touched()) {
        TS_Point p = ts.getPoint();
        // Map to 320x480
        touchX = map(p.x, TS_MINX, TS_MAXX, 0, 320);
        touchY = map(p.y, TS_MINY, TS_MAXY, 0, 480);
        // Clamp
        touchX = constrain(touchX, 0, 319);
        touchY = constrain(touchY, 0, 479);
        touched = true;
        return true;
    }
    touched = false;
    return false;
}

bool isTouched() { return touched; }
uint16_t getX() { return touchX; }
uint16_t getY() { return touchY; }
