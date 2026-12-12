#pragma once
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_wifi_types.h>
#include "Display.h"
#include "Touch.h"

// PCAP buffer for SD saving
#define MAX_PKT_SIZE 512
uint8_t pcapBuffer[2048];
int pcapLen = 0;
bool savePCAP = false;

// Channel lock
int currentChannel = 1;
bool channelLock = false;
int lockedChannel = 1;

// Deauth detection
bool deauthDetected = false;
uint32_t deauthCount = 0;

// AP/STA scan results
typedef struct {
    uint8_t bssid[6];
    char ssid[33];
    int rssi;
    int channel;
    bool selected;
} APInfo;

typedef struct {
    uint8_t mac[6];
    uint8_t apBSSID[6];
    bool selected;
} STAInfo;

#define MAX_APS 30
#define MAX_STAS 50

APInfo apList[MAX_APS];
STAInfo staList[MAX_STAS];
int apCount = 0;
int staCount = 0;
int selectedAP = -1;
int selectedSTA = -1;

// Promiscuous callback
void wifi_sniffer_cb(void* buf, wifi_promiscuous_pkt_type_t type) {
    wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t*)buf;
    uint8_t *frame = pkt->payload;
    uint16_t len = pkt->rx_ctrl.sig_len;
    
    // Check for deauth frame (type 0xC0)
    if (frame[0] == 0xC0) {
        deauthDetected = true;
        deauthCount++;
        flashRedLED();
    }
    
    // Extract MAC addresses
    if (len >= 24) {
        // To DS / From DS
        uint8_t toDS = (frame[1] & 0x01);
        uint8_t fromDS = (frame[1] & 0x02);
        
        uint8_t addr1[6], addr2[6], addr3[6];
        memcpy(addr1, &frame[4], 6);
        memcpy(addr2, &frame[10], 6);
        memcpy(addr3, &frame[16], 6);
        
        // Beacon/Probe (type 0x80 or 0x40)
        if (frame[0] == 0x80 || frame[0] == 0x40) {
            // Extract SSID
            if (len > 36) {
                uint8_t ssidLen = frame[37];
                if (ssidLen > 0 && ssidLen <= 32 && len >= 38 + ssidLen) {
                    char ssid[33];
                    memcpy(ssid, &frame[38], ssidLen);
                    ssid[ssidLen] = 0;
                    
                    // Add to AP list if new
                    bool found = false;
                    for (int i = 0; i < apCount; i++) {
                        if (memcmp(apList[i].bssid, addr3, 6) == 0) {
                            found = true;
                            break;
                        }
                    }
                    if (!found && apCount < MAX_APS) {
                        memcpy(apList[apCount].bssid, addr3, 6);
                        strncpy(apList[apCount].ssid, ssid, 32);
                        apList[apCount].rssi = pkt->rx_ctrl.rssi;
                        apList[apCount].channel = pkt->rx_ctrl.channel;
                        apCount++;
                    }
                }
            }
        }
        
        // Data frame - extract STA
        if (frame[0] == 0x08 || frame[0] == 0x88) {
            uint8_t *staMac = toDS ? addr2 : addr1;
            uint8_t *apMac = toDS ? addr1 : addr2;
            
            bool found = false;
            for (int i = 0; i < staCount; i++) {
                if (memcmp(staList[i].mac, staMac, 6) == 0) {
                    found = true;
                    break;
                }
            }
            if (!found && staCount < MAX_STAS) {
                memcpy(staList[staCount].mac, staMac, 6);
                memcpy(staList[staCount].apBSSID, apMac, 6);
                staCount++;
            }
        }
    }
}

void initSniffer() {
    WiFi.mode(WIFI_MODE_NULL);
    esp_wifi_init(NULL);
    esp_wifi_set_mode(WIFI_MODE_NULL);
    esp_wifi_start();
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(wifi_sniffer_cb);
    esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
}

void setChannel(int ch) {
    if (ch >= 1 && ch <= 13) {
        currentChannel = ch;
        esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    }
}

void channelHop() {
    static uint32_t lastHop = 0;
    if (millis() - lastHop > 300) {
        lastHop = millis();
        currentChannel++;
        if (currentChannel > 13) currentChannel = 1;
        esp_wifi_set_channel(currentChannel, WIFI_SECOND_CHAN_NONE);
    }
}

// Draw AP/STA list on screen
void drawScanResults() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(1);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    
    // Header
    tft.setCursor(5, 35);
    tft.print("APs:");
    tft.setCursor(200, 35);
    tft.print("STAs:");
    
    // Draw AP list (left side)
    for (int i = 0; i < apCount && i < 15; i++) {
        int y = 50 + i * 18;
        if (i == selectedAP) {
            tft.fillRect(0, y, 155, 16, TFT_DARKCYAN);
        }
        tft.setCursor(5, y);
        char buf[64];
        sprintf(buf, "%02X:%02X:%02X:%02X:%02X:%02X", 
                apList[i].bssid[0], apList[i].bssid[1], apList[i].bssid[2],
                apList[i].bssid[3], apList[i].bssid[4], apList[i].bssid[5]);
        tft.print(buf);
        tft.setCursor(5, y + 8);
        tft.print(apList[i].ssid);
    }
    
    // Draw STA list (right side)
    for (int i = 0; i < staCount && i < 15; i++) {
        int y = 50 + i * 18;
        if (i == selectedSTA) {
            tft.fillRect(160, y, 155, 16, TFT_DARKCYAN);
        }
        tft.setCursor(165, y);
        char buf[64];
        sprintf(buf, "%02X:%02X:%02X:%02X:%02X:%02X", 
                staList[i].mac[0], staList[i].mac[1], staList[i].mac[2],
                staList[i].mac[3], staList[i].mac[4], staList[i].mac[5]);
        tft.print(buf);
    }
    
    // Bottom bar
    tft.fillRect(0, 480 - BOTTOM_H, 320, BOTTOM_H, TFT_DARKGREY);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
    tft.setCursor(10, 480 - BOTTOM_H + 10);
    tft.print("BACK");
    tft.setCursor(120, 480 - BOTTOM_H + 10);
    tft.print("SELECT");
    tft.setCursor(240, 480 - BOTTOM_H + 10);
    tft.print("HOME");
}

// Channel analyzer - bar graph
void drawChannelAnalyzer() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(50, 40);
    tft.print("Channel Analyzer");
    
    // Count APs per channel
    int chCount[14] = {0};
    for (int i = 0; i < apCount; i++) {
        if (apList[i].channel >= 1 && apList[i].channel <= 13) {
            chCount[apList[i].channel]++;
        }
    }
    
    // Draw bars
    int barW = 20;
    int barMaxH = 300;
    int startX = 10;
    int baseY = 400;
    
    for (int ch = 1; ch <= 13; ch++) {
        int h = map(chCount[ch], 0, 10, 0, barMaxH);
        int x = startX + (ch - 1) * (barW + 4);
        
        // Color based on congestion
        uint16_t color = TFT_GREEN;
        if (chCount[ch] > 3) color = TFT_YELLOW;
        if (chCount[ch] > 6) color = TFT_RED;
        
        tft.fillRect(x, baseY - h, barW, h, color);
        tft.drawRect(x, baseY - h, barW, h, TFT_WHITE);
        
        // Label
        tft.setTextSize(1);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(x + 5, baseY + 5);
        char buf[4];
        sprintf(buf, "%d", ch);
        tft.print(buf);
        
        // Count
        tft.setCursor(x + 5, baseY - h - 12);
        sprintf(buf, "%d", chCount[ch]);
        tft.print(buf);
    }
    
    drawBottomBar();
}

// Packet monitor - simple traffic graph
#define GRAPH_W 300
#define GRAPH_H 200
uint8_t graphData[GRAPH_W];
int graphPos = 0;
uint32_t pktCount = 0;
uint32_t lastPktTime = 0;

void drawPacketMonitor() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(30, 40);
    tft.print("Packet Monitor");
    
    // Channel indicator
    tft.setCursor(200, 40);
    char buf[16];
    sprintf(buf, "CH:%02d", currentChannel);
    tft.print(buf);
    
    // Draw graph area
    tft.drawRect(10, 80, GRAPH_W, GRAPH_H, TFT_WHITE);
    
    // Draw graph line
    for (int i = 0; i < GRAPH_W - 1; i++) {
        int idx = (graphPos + i) % GRAPH_W;
        int nextIdx = (graphPos + i + 1) % GRAPH_W;
        int y1 = 80 + GRAPH_H - (graphData[idx] * GRAPH_H / 255);
        int y2 = 80 + GRAPH_H - (graphData[nextIdx] * GRAPH_H / 255);
        tft.drawLine(10 + i, y1, 10 + i + 1, y2, TFT_GREEN);
    }
    
    // Stats
    tft.setTextSize(1);
    tft.setCursor(10, 300);
    sprintf(buf, "Packets: %lu", pktCount);
    tft.print(buf);
    tft.setCursor(10, 320);
    sprintf(buf, "Deauths: %lu", deauthCount);
    tft.print(buf);
    
    drawBottomBar();
}

void updatePacketGraph() {
    uint32_t now = millis();
    if (now - lastPktTime < 100) {
        graphData[graphPos] = min(255, graphData[graphPos] + 10);
    } else {
        graphData[graphPos] = max(0, graphData[graphPos] - 5);
    }
    lastPktTime = now;
    pktCount++;
    graphPos = (graphPos + 1) % GRAPH_W;
}

// Deauth detector screen
void drawDeauthDetector() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(3);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(30, 100);
    tft.print("Deauth Detect");
    
    tft.setTextSize(2);
    tft.setCursor(50, 180);
    tft.print("Monitoring...");
    
    tft.setTextSize(4);
    tft.setTextColor(deauthDetected ? TFT_RED : TFT_GREEN, TFT_BLACK);
    tft.setCursor(100, 250);
    if (deauthDetected) {
        tft.print("ALERT!");
    } else {
        tft.print("SAFE");
    }
    
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(50, 350);
    char buf[32];
    sprintf(buf, "Count: %lu", deauthCount);
    tft.print(buf);
    
    drawBottomBar();
}
