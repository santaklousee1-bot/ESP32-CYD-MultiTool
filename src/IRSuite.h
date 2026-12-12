#pragma once
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include "Display.h"
#include "Touch.h"

IRsend irSend(IR_TX_PIN);

// Common TV brands
#define TV_BRAND_COUNT 5

struct TVCode {
    const char* name;
    uint32_t necCode;
    uint32_t sonyCode;
    uint16_t address;
};

TVCode tvCodes[TV_BRAND_COUNT] = {
    {"Samsung", 0xE0E040BF, 0x0, 0x0707},
    {"LG",      0x20DF10EF, 0x0, 0x20DF},
    {"Sony",    0x0,        0xA90, 0x0},
    {"TCL",     0x20DF10EF, 0x0, 0x20DF},
    {"Philips", 0x0,        0x0, 0x0}
};

int currentTVBrand = 0;
bool tvBGoneRunning = false;
uint32_t tvBGoneStart = 0;

void initIR() {
    irSend.begin();
}

void sendNECPower(uint32_t code) {
    irSend.sendNEC(code, 32);
}

void sendSonyPower(uint16_t code) {
    irSend.sendSony(code, 12);
}

void sendSamsungPower() {
    // Samsung power: NEC extended
    irSend.sendNEC(0xE0E040BF, 32);
}

void sendLGPower() {
    irSend.sendNEC(0x20DF10EF, 32);
}

void sendSonyPowerCode() {
    irSend.sendSony(0xA90, 12);
    delay(40);
    irSend.sendSony(0xA90, 12);
}

void sendTCLPower() {
    irSend.sendNEC(0x20DF10EF, 32);
}

void sendAllTVPower() {
    // Cycle through all brands
    sendSamsungPower();
    delay(200);
    sendLGPower();
    delay(200);
    sendSonyPowerCode();
    delay(200);
    sendTCLPower();
    delay(200);
}

// TV-B-Gone mode
void runTVBGone() {
    tvBGoneRunning = true;
    tvBGoneStart = millis();
    
    // Send power codes for all brands
    for (int i = 0; i < 3; i++) {  // Repeat 3 times
        sendAllTVPower();
        delay(500);
    }
    
    tvBGoneRunning = false;
}

void drawTVBGone() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(3);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.setCursor(40, 100);
    tft.print("TV-B-Gone");
    
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(30, 180);
    tft.print("Sending power codes...");
    
    tft.setTextSize(1);
    tft.setCursor(30, 230);
    tft.print("Samsung | LG | Sony | TCL");
    
    if (tvBGoneRunning) {
        tft.setTextSize(2);
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.setCursor(80, 300);
        tft.print("RUNNING");
        
        // Progress bar
        uint32_t elapsed = millis() - tvBGoneStart;
        int progress = map(elapsed, 0, 5000, 0, 200);
        progress = constrain(progress, 0, 200);
        tft.drawRect(60, 350, 200, 20, TFT_WHITE);
        tft.fillRect(60, 350, progress, 20, TFT_GREEN);
    } else {
        tft.setTextSize(2);
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.setCursor(60, 300);
        tft.print("Tap to START");
    }
    
    drawBottomBar();
}

// Universal Remote UI
void drawUniversalRemote() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(50, 40);
    tft.print("Universal Remote");
    
    // Brand selector
    tft.setTextSize(1);
    tft.setCursor(20, 80);
    tft.print("Brand: ");
    tft.print(tvCodes[currentTVBrand].name);
    
    // Button grid
    // Power (big red)
    tft.fillCircle(160, 140, 35, TFT_RED);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_RED);
    tft.setCursor(145, 132);
    tft.print("PWR");
    
    // Volume buttons
    tft.fillRoundRect(30, 200, 80, 50, 8, TFT_BLUE);
    tft.setTextColor(TFT_WHITE, TFT_BLUE);
    tft.setCursor(45, 215);
    tft.print("VOL+");
    
    tft.fillRoundRect(30, 270, 80, 50, 8, TFT_BLUE);
    tft.setCursor(45, 285);
    tft.print("VOL-");
    
    // Channel buttons
    tft.fillRoundRect(210, 200, 80, 50, 8, TFT_GREEN);
    tft.setTextColor(TFT_WHITE, TFT_GREEN);
    tft.setCursor(225, 215);
    tft.print("CH+");
    
    tft.fillRoundRect(210, 270, 80, 50, 8, TFT_GREEN);
    tft.setCursor(225, 285);
    tft.print("CH-");
    
    // Mute
    tft.fillRoundRect(110, 350, 100, 50, 8, TFT_ORANGE);
    tft.setTextColor(TFT_BLACK, TFT_ORANGE);
    tft.setCursor(125, 365);
    tft.print("MUTE");
    
    // Brand cycle button
    tft.fillRoundRect(20, 420, 100, 40, 8, TFT_DARKGREY);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
    tft.setCursor(30, 430);
    tft.print("BRAND");
    
    drawBottomBar();
}

void handleUniversalRemoteTouch(int x, int y) {
    // Power button
    int dx = x - 160;
    int dy = y - 140;
    if (dx*dx + dy*dy < 35*35) {
        // Send power for current brand
        switch(currentTVBrand) {
            case 0: sendSamsungPower(); break;
            case 1: sendLGPower(); break;
            case 2: sendSonyPowerCode(); break;
            case 3: sendTCLPower(); break;
            case 4: sendLGPower(); break;  // Philips uses RC5, fallback to NEC
        }
        flashRedLED();
        return;
    }
    
    // VOL+
    if (x >= 30 && x <= 110 && y >= 200 && y <= 250) {
        // Samsung: 0xE0E0E01F, LG: 0x20DF40BF
        if (currentTVBrand == 0) irSend.sendNEC(0xE0E0E01F, 32);
        else irSend.sendNEC(0x20DF40BF, 32);
        return;
    }
    
    // VOL-
    if (x >= 30 && x <= 110 && y >= 270 && y <= 320) {
        if (currentTVBrand == 0) irSend.sendNEC(0xE0E0D02F, 32);
        else irSend.sendNEC(0x20DFC03F, 32);
        return;
    }
    
    // CH+
    if (x >= 210 && x <= 290 && y >= 200 && y <= 250) {
        if (currentTVBrand == 0) irSend.sendNEC(0xE0E048B7, 32);
        else irSend.sendNEC(0x20DF00FF, 32);
        return;
    }
    
    // CH-
    if (x >= 210 && x <= 290 && y >= 270 && y <= 320) {
        if (currentTVBrand == 0) irSend.sendNEC(0xE0E008F7, 32);
        else irSend.sendNEC(0x20DF807F, 32);
        return;
    }
    
    // Mute
    if (x >= 110 && x <= 210 && y >= 350 && y <= 400) {
        if (currentTVBrand == 0) irSend.sendNEC(0xE0E0F00F, 32);
        else irSend.sendNEC(0x20DF906F, 32);
        return;
    }
    
    // Brand cycle
    if (x >= 20 && x <= 120 && y >= 420 && y <= 460) {
        currentTVBrand = (currentTVBrand + 1) % TV_BRAND_COUNT;
        drawUniversalRemote();
        return;
    }
}
