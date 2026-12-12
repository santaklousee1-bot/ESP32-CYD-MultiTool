#pragma once
#include <XPT2046_Touchscreen.h>
#include <SPI.h>

#ifndef TFT_CS
#define TFT_CS 15
#endif

// Gunakan HSPI yang sama dengan layar ST7796 (SCLK=14, MISO=12, MOSI=13)
// Tanpa pin IRQ agar GPIO 36 yang floating tidak memicu sentuhan palsu
SPIClass touchSPI(HSPI);
XPT2046_Touchscreen ts(TOUCH_CS);

uint16_t touchX = 0, touchY = 0;
bool touched = false;

// Kalibrasi 320x480 ST7796 CYD 3.5"
#define TS_MINX 220
#define TS_MAXX 3850
#define TS_MINY 220
#define TS_MAXY 3850

void initTouch() {
    pinMode(TOUCH_CS, OUTPUT);
    digitalWrite(TOUCH_CS, HIGH);
    touchSPI.begin(14, 12, 13, TOUCH_CS);
    ts.begin(touchSPI);
    ts.setRotation(1); // Sesuaikan orientasi portrait 320x480 tanpa menukar sumbu X/Y
}

bool getTouch() {
    digitalWrite(TFT_CS, HIGH); // Pastikan layar tidak menahan jalur SPI
    if (ts.touched()) {
        TS_Point p = ts.getPoint();
        
        // Abaikan sinyal noise atau pembacaan kosong (0 / 4095)
        if (p.z < 350 || p.x <= 50 || p.x >= 4050 || p.y <= 50 || p.y >= 4050) {
            touched = false;
            return false;
        }
        
        touchX = map(p.x, TS_MINX, TS_MAXX, 0, 320);
        touchY = map(p.y, TS_MINY, TS_MAXY, 0, 480);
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
