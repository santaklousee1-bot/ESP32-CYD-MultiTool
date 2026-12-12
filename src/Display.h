#pragma once
#include <TFT_eSPI.h>
#include <SPI.h>

TFT_eSPI tft = TFT_eSPI();

// ST7796 320x480 CYD - Rotation 0 = Portrait, fills screen
void initDisplay() {
    tft.init();
    tft.setRotation(0);           // 0 = Portrait 320x480 (not mirrored)
    tft.fillScreen(TFT_BLACK);
    
    // Backlight ON
    pinMode(TFT_BL, OUTPUT);
    digitalWrite(TFT_BL, HIGH);
    
    // RGB LEDs (Active LOW)
    pinMode(RED_LED, OUTPUT);
    pinMode(GREEN_LED, OUTPUT);
    pinMode(BLUE_LED, OUTPUT);
    digitalWrite(RED_LED, HIGH);   // OFF
    digitalWrite(GREEN_LED, HIGH); // OFF
    digitalWrite(BLUE_LED, HIGH);  // OFF
    
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setTextSize(2);
}

void setBrightness(uint8_t level) {
    // level 0-255, simple PWM
    ledcSetup(0, 5000, 8);
    ledcAttachPin(TFT_BL, 0);
    ledcWrite(0, level);
}

void rgbLED(bool r, bool g, bool b) {
    digitalWrite(RED_LED, r ? LOW : HIGH);
    digitalWrite(GREEN_LED, g ? LOW : HIGH);
    digitalWrite(BLUE_LED, b ? LOW : HIGH);
}

void flashRedLED() {
    digitalWrite(RED_LED, LOW);
    delay(50);
    digitalWrite(RED_LED, HIGH);
}
