#pragma once
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include "Display.h"
#include "Touch.h"

#define MAX_BLE_DEVICES 20

struct BLEDeviceInfo {
    char name[32];
    char mac[18];
    int rssi;
    bool isAirTag;
};

BLEDeviceInfo bleDevices[MAX_BLE_DEVICES];
int bleDeviceCount = 0;
bool bleScanning = false;
BLEScan* pBLEScan = NULL;

// AirTag detection (Apple Find My network)
bool checkAirTag(BLEAdvertisedDevice& device) {
    // AirTags use specific service UUID
    if (device.haveServiceUUID()) {
        BLEUUID serviceUUID = device.getServiceUUID();
        // Apple Find My service: 0xFD44 or specific manufacturer data
        if (serviceUUID.toString().find("fd44") != std::string::npos) {
            return true;
        }
    }
    
    // Check manufacturer data for Apple (0x004C)
    if (device.haveManufacturerData()) {
        std::string mfgData = device.getManufacturerData();
        if (mfgData.length() >= 2) {
            uint16_t companyId = (uint8_t)mfgData[0] | ((uint8_t)mfgData[1] << 8);
            if (companyId == 0x004C) {  // Apple Inc.
                // Check for AirTag specific payload
                if (mfgData.length() >= 4) {
                    uint8_t type = mfgData[2];
                    if (type == 0x12 || type == 0x10) {  // Find My types
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

class BLEScanCallback : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
        // Check if already in list
        for (int i = 0; i < bleDeviceCount; i++) {
            if (strcmp(bleDevices[i].mac, advertisedDevice.getAddress().toString().c_str()) == 0) {
                bleDevices[i].rssi = advertisedDevice.getRSSI();
                return;
            }
        }
        
        // Add new device
        if (bleDeviceCount < MAX_BLE_DEVICES) {
            memset(&bleDevices[bleDeviceCount], 0, sizeof(BLEDeviceInfo));
            
            if (advertisedDevice.haveName()) {
                strncpy(bleDevices[bleDeviceCount].name, 
                       advertisedDevice.getName().c_str(), 31);
            } else {
                strcpy(bleDevices[bleDeviceCount].name, "Unknown");
            }
            
            strncpy(bleDevices[bleDeviceCount].mac, 
                   advertisedDevice.getAddress().toString().c_str(), 17);
            
            bleDevices[bleDeviceCount].rssi = advertisedDevice.getRSSI();
            bleDevices[bleDeviceCount].isAirTag = checkAirTag(advertisedDevice);
            
            bleDeviceCount++;
        }
    }
};

void initBLE() {
    BLEDevice::init("CYD-MultiTool");
    pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new BLEScanCallback());
    pBLEScan->setActiveScan(true);
    pBLEScan->setInterval(1349);
    pBLEScan->setWindow(449);
}

void startBLEScan() {
    bleDeviceCount = 0;
    bleScanning = true;
    pBLEScan->start(5, false);  // Scan for 5 seconds
}

void stopBLEScan() {
    bleScanning = false;
    pBLEScan->stop();
}

void drawBLEScanResults() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(30, 40);
    tft.print("BLE Scanner");
    
    if (bleScanning) {
        tft.setTextSize(1);
        tft.setTextColor(TFT_YELLOW, TFT_BLACK);
        tft.setCursor(200, 45);
        tft.print("SCANNING...");
    }
    
    tft.setTextSize(1);
    for (int i = 0; i < bleDeviceCount && i < 15; i++) {
        int y = 70 + i * 26;
        
        // AirTag highlight
        if (bleDevices[i].isAirTag) {
            tft.fillRect(0, y, 320, 24, TFT_MAROON);
        }
        
        // Name
        tft.setTextColor(bleDevices[i].isAirTag ? TFT_RED : TFT_WHITE, TFT_BLACK);
        tft.setCursor(10, y);
        tft.print(bleDevices[i].name);
        
        // MAC
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.setCursor(10, y + 10);
        tft.print(bleDevices[i].mac);
        
        // RSSI
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.setCursor(240, y);
        char buf[8];
        sprintf(buf, "%d", bleDevices[i].rssi);
        tft.print(buf);
    }
    
    if (bleDeviceCount == 0) {
        tft.setTextSize(2);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(50, 200);
        tft.print("No devices found");
    }
    
    drawBottomBar();
}

// AirTag detector screen
void drawAirTagDetector() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(20, 50);
    tft.print("AirTag Detector");
    
    int airTagCount = 0;
    for (int i = 0; i < bleDeviceCount; i++) {
        if (bleDevices[i].isAirTag) airTagCount++;
    }
    
    tft.setTextSize(3);
    if (airTagCount > 0) {
        tft.setTextColor(TFT_RED, TFT_BLACK);
        tft.setCursor(80, 150);
        tft.print("FOUND!");
        tft.setTextSize(2);
        tft.setCursor(50, 200);
        char buf[32];
        sprintf(buf, "%d AirTag(s) nearby", airTagCount);
        tft.print(buf);
    } else {
        tft.setTextColor(TFT_GREEN, TFT_BLACK);
        tft.setCursor(60, 150);
        tft.print("CLEAR");
        tft.setTextSize(2);
        tft.setCursor(50, 200);
        tft.print("No trackers found");
    }
    
    // List AirTags
    tft.setTextSize(1);
    int y = 280;
    for (int i = 0; i < bleDeviceCount && y < 450; i++) {
        if (bleDevices[i].isAirTag) {
            tft.setTextColor(TFT_RED, TFT_BLACK);
            tft.setCursor(20, y);
            tft.print(bleDevices[i].name);
            tft.setCursor(200, y);
            tft.print(bleDevices[i].mac);
            y += 20;
        }
    }
    
    drawBottomBar();
}

// BLE Advertise test
void startBLEAdvertise() {
    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    
    // Fast pair data
    BLEAdvertisementData advData;
    advData.setFlags(0x06);
    advData.setName("CYD-FastPair");
    
    // Google Fast Pair service UUID
    BLEUUID fastPairUUID((uint16_t)0xFE2C);
    advData.setCompleteServices(fastPairUUID);
    
    pAdvertising->setAdvertisementData(advData);
    pAdvertising->start();
}

void stopBLEAdvertise() {
    BLEDevice::getAdvertising()->stop();
}

void drawBLEAdvertise() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(30, 80);
    tft.print("BLE Advertise");
    
    tft.setTextSize(1);
    tft.setCursor(30, 140);
    tft.print("Service: Google Fast Pair");
    tft.setCursor(30, 160);
    tft.print("UUID: 0xFE2C");
    tft.setCursor(30, 180);
    tft.print("Name: CYD-FastPair");
    
    tft.setTextSize(2);
    tft.setTextColor(TFT_GREEN, TFT_BLACK);
    tft.setCursor(50, 250);
    tft.print("ADVERTISING...");
    
    tft.setTextSize(1);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setCursor(30, 320);
    tft.print("Visible to nearby devices");
    
    drawBottomBar();
}
