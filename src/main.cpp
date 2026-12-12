#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <SD.h>
#include <SPI.h>

#include "Display.h"
#include "Touch.h"
#include "UI.h"
#include "WiFiSniffer.h"
#include "WiFiAttacks.h"
#include "BLESuite.h"
#include "IRSuite.h"

// SD card
bool sdOK = false;
File pcapFile;

// Settings
bool enableRGB = true;
uint8_t brightness = 255;

// App state
enum AppState {
    STATE_MENU,
    STATE_SCANNING,
    STATE_ATTACKING,
    STATE_SETTINGS,
    STATE_EXIT
};

AppState appState = STATE_MENU;
unsigned long lastUpdate = 0;

// Settings screen
void drawSettings() {
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(50, 40);
    tft.print("Settings");
    
    // Channel lock
    tft.setCursor(20, 100);
    tft.print("Channel Lock: ");
    tft.print(channelLock ? "ON" : "OFF");
    if (channelLock) {
        tft.setCursor(200, 100);
        char buf[8];
        sprintf(buf, "CH%d", lockedChannel);
        tft.print(buf);
    }
    
    // RGB LED
    tft.setCursor(20, 140);
    tft.print("RGB LED: ");
    tft.print(enableRGB ? "ON" : "OFF");
    
    // PCAP save
    tft.setCursor(20, 180);
    tft.print("Save PCAP: ");
    tft.print(savePCAP ? "ON" : "OFF");
    
    // Brightness
    tft.setCursor(20, 220);
    tft.print("Brightness: ");
    tft.print(brightness);
    
    // Buttons
    tft.fillRoundRect(20, 280, 130, 40, 5, TFT_DARKGREY);
    tft.setCursor(35, 290);
    tft.print("CH Lock");
    
    tft.fillRoundRect(170, 280, 130, 40, 5, TFT_DARKGREY);
    tft.setCursor(185, 290);
    tft.print("RGB");
    
    tft.fillRoundRect(20, 340, 130, 40, 5, TFT_DARKGREY);
    tft.setCursor(35, 350);
    tft.print("PCAP");
    
    tft.fillRoundRect(170, 340, 130, 40, 5, TFT_DARKGREY);
    tft.setCursor(185, 350);
    tft.print("BRT+");
    
    tft.fillRoundRect(20, 400, 130, 40, 5, TFT_DARKGREY);
    tft.setCursor(35, 410);
    tft.print("BRT-");
    
    tft.fillRoundRect(170, 400, 130, 40, 5, TFT_RED);
    tft.setTextColor(TFT_WHITE, TFT_RED);
    tft.setCursor(185, 410);
    tft.print("EXIT");
    
    drawBottomBar();
}

void handleSettingsTouch(int x, int y) {
    if (y > 480 - BOTTOM_H) {
        appState = STATE_MENU;
        showMenu(MENU_MAIN);
        return;
    }

    // CH Lock toggle
    if (x >= 20 && x <= 150 && y >= 280 && y <= 320) {
        channelLock = !channelLock;
        if (channelLock) {
            lockedChannel = currentChannel;
            setChannel(lockedChannel);
        }
        drawSettings();
        return;
    }
    
    // RGB toggle
    if (x >= 170 && x <= 300 && y >= 280 && y <= 320) {
        enableRGB = !enableRGB;
        if (!enableRGB) {
            digitalWrite(RED_LED, HIGH);
            digitalWrite(GREEN_LED, HIGH);
            digitalWrite(BLUE_LED, HIGH);
        }
        drawSettings();
        return;
    }
    
    // PCAP toggle
    if (x >= 20 && x <= 150 && y >= 340 && y <= 380) {
        savePCAP = !savePCAP;
        drawSettings();
        return;
    }
    
    // Brightness +
    if (x >= 170 && x <= 300 && y >= 340 && y <= 380) {
        brightness = min(255, brightness + 32);
        setBrightness(brightness);
        drawSettings();
        return;
    }
    
    // Brightness -
    if (x >= 20 && x <= 150 && y >= 400 && y <= 440) {
        brightness = max(32, brightness - 32);
        setBrightness(brightness);
        drawSettings();
        return;
    }
    
    // Exit to launcher
    if (x >= 170 && x <= 300 && y >= 400 && y <= 440) {
        tft.fillScreen(TFT_BLACK);
        tft.setTextSize(2);
        tft.setTextColor(TFT_WHITE, TFT_BLACK);
        tft.setCursor(50, 200);
        tft.print("Rebooting...");
        tft.setCursor(30, 240);
        tft.print("Back to Launcher");
        delay(1500);
        ESP.restart();
        return;
    }
}

// Init SD card
void initSD() {
    SPIClass spiSD(VSPI);
    spiSD.begin(SD_SCLK, SD_MISO, SD_MOSI, SD_CS);
    
    if (SD.begin(SD_CS, spiSD)) {
        sdOK = true;
        uint64_t cardSize = SD.cardSize() / (1024 * 1024);
        Serial.printf("SD Card: %lluMB\n", cardSize);
    } else {
        sdOK = false;
        Serial.println("SD Card: FAILED");
    }
}

// PCAP file handling
void startPCAP() {
    if (!sdOK || !savePCAP) return;
    
    char filename[32];
    sprintf(filename, "/capture_%lu.pcap", millis());
    pcapFile = SD.open(filename, FILE_WRITE);
    
    if (pcapFile) {
        uint32_t magic = 0xa1b2c3d4;
        uint16_t versionMajor = 2;
        uint16_t versionMinor = 4;
        uint32_t thiszone = 0;
        uint32_t sigfigs = 0;
        uint32_t snaplen = 65535;
        uint32_t network = 105;
        
        pcapFile.write((uint8_t*)&magic, 4);
        pcapFile.write((uint8_t*)&versionMajor, 2);
        pcapFile.write((uint8_t*)&versionMinor, 2);
        pcapFile.write((uint8_t*)&thiszone, 4);
        pcapFile.write((uint8_t*)&sigfigs, 4);
        pcapFile.write((uint8_t*)&snaplen, 4);
        pcapFile.write((uint8_t*)&network, 4);
        pcapFile.flush();
    }
}

void stopPCAP() {
    if (pcapFile) {
        pcapFile.close();
    }
}

// Handle menu navigation
void handleMenuTouch(int iconIndex) {
    if (iconIndex == -2) {  // BACK
        if (currentMenu != MENU_MAIN) {
            showMenu(MENU_MAIN);
        }
        return;
    }
    
    if (iconIndex == -3) {  // HOME
        if (currentMenu != MENU_MAIN) {
            showMenu(MENU_MAIN);
        }
        return;
    }
    
    if (iconIndex < 0) return;
    
    MenuItem* items = NULL;
    int count = 0;
    
    switch(currentMenu) {
        case MENU_MAIN:
            items = mainMenu;
            count = 6;
            break;
        case MENU_WIFI_SNIFF:
            items = wifiSniffMenu;
            count = 6;
            break;
        case MENU_WIFI_ATTACK:
            items = wifiAttackMenu;
            count = 5;
            break;
        case MENU_BLE:
            items = bleMenu;
            count = 4;
            break;
        case MENU_IR:
            items = irMenu;
            count = 3;
            break;
        default:
            return;
    }
    
    if (iconIndex >= count) return;
    
    MenuID selected = items[iconIndex].id;
    currentMenu = selected;
    
    switch(selected) {
        case MENU_WIFI_SNIFF:
            showMenu(MENU_WIFI_SNIFF);
            break;
        case MENU_WIFI_ATTACK:
            showMenu(MENU_WIFI_ATTACK);
            break;
        case MENU_BLE:
            showMenu(MENU_BLE);
            break;
        case MENU_IR:
            showMenu(MENU_IR);
            break;
        case MENU_SETTINGS:
            appState = STATE_SETTINGS;
            drawSettings();
            break;
        case MENU_EXIT:
            tft.fillScreen(TFT_BLACK);
            tft.setTextSize(3);
            tft.setTextColor(TFT_WHITE, TFT_BLACK);
            tft.setCursor(40, 180);
            tft.print("Goodbye!");
            tft.setTextSize(2);
            tft.setCursor(30, 240);
            tft.print("Rebooting...");
            delay(1500);
            ESP.restart();
            break;
            
        // WiFi Sniffer actions
        case MENU_SCAN_AP:
            appState = STATE_SCANNING;
            apCount = 0;
            staCount = 0;
            selectedAP = -1;
            selectedSTA = -1;
            drawScanResults();
            break;
        case MENU_BEACON_SNIFF:
            appState = STATE_SCANNING;
            drawScanResults();
            break;
        case MENU_PACKET_MON:
            appState = STATE_SCANNING;
            memset(graphData, 0, sizeof(graphData));
            graphPos = 0;
            pktCount = 0;
            deauthCount = 0;
            drawPacketMonitor();
            break;
        case MENU_CHANNEL_ANALYZER:
            appState = STATE_SCANNING;
            drawChannelAnalyzer();
            break;
        case MENU_DEAUTH_DETECT:
            appState = STATE_SCANNING;
            deauthDetected = false;
            deauthCount = 0;
            drawDeauthDetector();
            break;
            
        // WiFi Attack actions
        case MENU_SELECT_TARGET:
            appState = STATE_SCANNING;
            drawTargetSelect();
            break;
        case MENU_DEAUTH_ATTACK:
            if (selectedAP >= 0 && selectedSTA >= 0) {
                appState = STATE_ATTACKING;
                attackRunning = true;
                attackPacketsSent = 0;
                setDeauthTarget(apList[selectedAP].bssid, staList[selectedSTA].mac);
                drawAttackScreen("Deauth Attack");
            } else {
                showMenu(MENU_WIFI_ATTACK);
            }
            break;
        case MENU_ASSOC_SLEEP:
            if (selectedAP >= 0 && selectedSTA >= 0) {
                appState = STATE_ATTACKING;
                attackRunning = true;
                attackPacketsSent = 0;
                setSleepTarget(apList[selectedAP].bssid, staList[selectedSTA].mac);
                drawAttackScreen("Assoc Sleep");
            } else {
                showMenu(MENU_WIFI_ATTACK);
            }
            break;
        case MENU_BEACON_SPAM:
            appState = STATE_SCANNING;
            drawBeaconSpamConfig();
            break;
            
        // BLE actions
        case MENU_BLE_SCAN:
            appState = STATE_SCANNING;
            startBLEScan();
            drawBLEScanResults();
            break;
        case MENU_AIRTAG_DETECT:
            appState = STATE_SCANNING;
            startBLEScan();
            drawAirTagDetector();
            break;
        case MENU_BLE_ADV:
            appState = STATE_SCANNING;
            startBLEAdvertise();
            drawBLEAdvertise();
            break;
            
        // IR actions
        case MENU_TV_BGONE:
            appState = STATE_SCANNING;
            drawTVBGone();
            break;
        case MENU_UNIVERSAL_REMOTE:
            appState = STATE_SCANNING;
            drawUniversalRemote();
            break;
            
        case MENU_MAIN:
            showMenu(MENU_MAIN);
            break;
        default:
            break;
    }
}

// Handle touch in scanning state
void handleScanningTouch(int x, int y) {
    if (y > 480 - BOTTOM_H) {
        appState = STATE_MENU;
        stopBLEScan();
        stopBLEAdvertise();
        attackRunning = false;
        showMenu(MENU_MAIN);
        return;
    }
    
    switch(currentMenu) {
        case MENU_SCAN_AP:
            if (x < 160 && y > 50 && y < 350) {
                int idx = (y - 50) / 18;
                if (idx >= 0 && idx < apCount) {
                    selectedAP = idx;
                    drawScanResults();
                }
            }
            else if (x >= 160 && y > 50 && y < 350) {
                int idx = (y - 50) / 18;
                if (idx >= 0 && idx < staCount) {
                    selectedSTA = idx;
                    drawScanResults();
                }
            }
            break;
            
        case MENU_SELECT_TARGET:
            if (y >= 100 && y < 280) {
                int idx = (y - 100) / 20;
                if (idx >= 0 && idx < apCount && idx < 8) {
                    selectedAP = idx;
                    drawTargetSelect();
                }
            }
            else if (y >= 300 && y < 450) {
                int idx = (y - 300) / 20;
                if (idx >= 0 && idx < staCount && idx < 6) {
                    selectedSTA = idx;
                    drawTargetSelect();
                }
            }
            break;
            
        case MENU_PACKET_MON:
            if (y > 80 && y < 280) {
                int newCh = map(x, 10, 310, 1, 13);
                setChannel(newCh);
                drawPacketMonitor();
            }
            break;
            
        case MENU_UNIVERSAL_REMOTE:
            handleUniversalRemoteTouch(x, y);
            break;
            
        case MENU_TV_BGONE:
            if (!tvBGoneRunning) {
                runTVBGone();
                drawTVBGone();
            }
            break;
            
        case MENU_BEACON_SPAM:
            if (x >= 80 && x <= 240 && y >= 420 && y <= 460) {
                appState = STATE_ATTACKING;
                attackRunning = true;
                attackPacketsSent = 0;
                drawAttackScreen("Beacon Spam");
            }
            break;
            
        default:
            break;
    }
}

// Handle attacking state
void handleAttackingTouch(int x, int y) {
    attackRunning = false;
    appState = STATE_MENU;
    showMenu(MENU_MAIN);
}

// USB Serial Terminal Commands (115200 baud)
void handleSerialCommand() {
    if (!Serial.available()) return;
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    cmd.toLowerCase();
    if (cmd.length() == 0) return;

    Serial.print("> ");
    Serial.println(cmd);

    if (cmd == "help") {
        Serial.println("=== CYD MultiTool Commands ===");
        Serial.println("scan      - Scan WiFi AP & Station");
        Serial.println("list      - Show scanned APs & Stations");
        Serial.println("ap <idx>  - Select AP index (e.g. ap 0)");
        Serial.println("sta <idx> - Select Station index (e.g. sta 0)");
        Serial.println("ch <1-13> - Lock channel (e.g. ch 6)");
        Serial.println("deauth    - Start targeted Deauth");
        Serial.println("sleep     - Start targeted Assoc Sleep");
        Serial.println("beacon    - Start Beacon Spam");
        Serial.println("ble       - Scan BLE devices");
        Serial.println("tvbgone   - Run IR TV-B-Gone");
        Serial.println("stop      - Stop current task / Home");
        Serial.println("reboot    - Return to Launcher");
    } 
    else if (cmd == "scan") {
        currentMenu = MENU_SCAN_AP;
        appState = STATE_SCANNING;
        apCount = 0; staCount = 0;
        drawScanResults();
        Serial.println("Scanning WiFi AP/STA...");
    }
    else if (cmd == "list") {
        Serial.printf("APs (%d):\n", apCount);
        for (int i = 0; i < apCount; i++) {
            Serial.printf("  [%d] %s (CH:%d)\n", i, apList[i].ssid, apList[i].channel);
        }
        Serial.printf("Stations (%d):\n", staCount);
        for (int i = 0; i < staCount; i++) {
            Serial.printf("  [%d] %02X:%02X:%02X:%02X:%02X:%02X\n", i,
                staList[i].mac[0], staList[i].mac[1], staList[i].mac[2],
                staList[i].mac[3], staList[i].mac[4], staList[i].mac[5]);
        }
    }
    else if (cmd.startsWith("ap ")) {
        int idx = cmd.substring(3).toInt();
        if (idx >= 0 && idx < apCount) {
            selectedAP = idx;
            Serial.printf("Selected AP [%d]: %s\n", idx, apList[idx].ssid);
        }
    }
    else if (cmd.startsWith("sta ")) {
        int idx = cmd.substring(4).toInt();
        if (idx >= 0 && idx < staCount) {
            selectedSTA = idx;
            Serial.printf("Selected STA [%d]\n", idx);
        }
    }
    else if (cmd.startsWith("ch ")) {
        int ch = cmd.substring(3).toInt();
        if (ch >= 1 && ch <= 13) {
            channelLock = true;
            lockedChannel = ch;
            setChannel(ch);
            Serial.printf("Channel locked to %d\n", ch);
        }
    }
    else if (cmd == "deauth") {
        if (selectedAP >= 0 && selectedSTA >= 0) {
            currentMenu = MENU_DEAUTH_ATTACK;
            appState = STATE_ATTACKING;
            attackRunning = true;
            attackPacketsSent = 0;
            setDeauthTarget(apList[selectedAP].bssid, staList[selectedSTA].mac);
            drawAttackScreen("Deauth Attack");
            Serial.println("Targeted Deauth started!");
        } else {
            Serial.println("Select AP and STA first (use: scan, list, ap 0, sta 0)");
        }
    }
    else if (cmd == "sleep") {
        if (selectedAP >= 0 && selectedSTA >= 0) {
            currentMenu = MENU_ASSOC_SLEEP;
            appState = STATE_ATTACKING;
            attackRunning = true;
            attackPacketsSent = 0;
            setSleepTarget(apList[selectedAP].bssid, staList[selectedSTA].mac);
            drawAttackScreen("Assoc Sleep");
            Serial.println("Targeted Assoc Sleep started!");
        } else {
            Serial.println("Select AP and STA first!");
        }
    }
    else if (cmd == "beacon") {
        currentMenu = MENU_BEACON_SPAM;
        appState = STATE_ATTACKING;
        attackRunning = true;
        attackPacketsSent = 0;
        drawAttackScreen("Beacon Spam");
        Serial.println("Beacon Spam started!");
    }
    else if (cmd == "ble") {
        currentMenu = MENU_BLE_SCAN;
        appState = STATE_SCANNING;
        startBLEScan();
        drawBLEScanResults();
        Serial.println("BLE Scan started!");
    }
    else if (cmd == "tvbgone") {
        currentMenu = MENU_TV_BGONE;
        appState = STATE_SCANNING;
        drawTVBGone();
        runTVBGone();
        drawTVBGone();
        Serial.println("TV-B-Gone finished!");
    }
    else if (cmd == "stop" || cmd == "home") {
        attackRunning = false;
        stopBLEScan();
        stopBLEAdvertise();
        appState = STATE_MENU;
        showMenu(MENU_MAIN);
        Serial.println("Returned to Main Menu.");
    }
    else if (cmd == "reboot") {
        Serial.println("Rebooting to Launcher...");
        delay(300);
        ESP.restart();
    }
    else {
        Serial.println("Unknown command. Type 'help'.");
    }
}

void setup() {
    Serial.begin(115200);
    Serial.println("CYD MultiTool Starting...");
    
    initDisplay();
    
    // Splash screen
    tft.fillScreen(TFT_BLACK);
    tft.setTextSize(3);
    tft.setTextColor(TFT_CYAN, TFT_BLACK);
    tft.setCursor(40, 150);
    tft.print("CYD MultiTool");
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(35, 220);
    tft.print("Marauder + Hale Hound");
    tft.setTextSize(1);
    tft.setCursor(80, 280);
    tft.print("ESP32-3248S035R");
    tft.setCursor(90, 300);
    tft.print("ST7796 320x480");
    
    initTouch();
    initSD();
    delay(800);
    
    initSniffer();
    initBLE();
    initIR();
    
    if (savePCAP) startPCAP();
    
    appState = STATE_MENU;
    showMenu(MENU_MAIN);
    
    Serial.println("Ready! Type 'help' for USB terminal commands.");
}

void loop() {
    unsigned long now = millis();
    
    // Baca perintah dari USB Serial Terminal
    handleSerialCommand();
    
    // Baca sentuhan layar HSPI
    if (getTouch()) {
        int x = getX();
        int y = getY();
        Serial.printf("Touch: x=%d, y=%d\n", x, y);
        
        switch(appState) {
            case STATE_MENU:
                handleMenuTouch(getTouchedIcon());
                break;
            case STATE_SCANNING:
                handleScanningTouch(x, y);
                break;
            case STATE_ATTACKING:
                handleAttackingTouch(x, y);
                break;
            case STATE_SETTINGS:
                handleSettingsTouch(x, y);
                break;
            default:
                break;
        }
        
        delay(220); // Debounce agar tidak terpencet ganda
    }
    
    // Update layar scanning tanpa kedip berlebihan
    if (appState == STATE_SCANNING) {
        if (!channelLock) {
            channelHop();
        }
        
        unsigned long refreshInterval = (currentMenu == MENU_PACKET_MON) ? 250 : 1500;
        if (now - lastUpdate > refreshInterval) {
            lastUpdate = now;
            
            switch(currentMenu) {
                case MENU_SCAN_AP:
                case MENU_BEACON_SNIFF:
                    drawScanResults();
                    break;
                case MENU_PACKET_MON:
                    updatePacketGraph();
                    drawPacketMonitor();
                    break;
                case MENU_CHANNEL_ANALYZER:
                    drawChannelAnalyzer();
                    break;
                case MENU_DEAUTH_DETECT:
                    drawDeauthDetector();
                    break;
                case MENU_BLE_SCAN:
                    drawBLEScanResults();
                    break;
                case MENU_AIRTAG_DETECT:
                    drawAirTagDetector();
                    break;
                default:
                    break;
            }
        }
    }
    
    // Kirim paket serangan & perbarui angka saja tanpa hapus seluruh layar
    if (appState == STATE_ATTACKING && attackRunning) {
        if (now - lastUpdate > 150) {
            lastUpdate = now;
            
            switch(currentMenu) {
                case MENU_DEAUTH_ATTACK:
                    sendDeauthBurst(10);
                    break;
                case MENU_ASSOC_SLEEP:
                    sendSleepBurst(10);
                    break;
                case MENU_BEACON_SPAM:
                    sendBeaconSpam();
                    break;
                default:
                    break;
            }

            tft.fillRect(80, 300, 220, 40, TFT_BLACK);
            tft.setTextSize(4);
            tft.setTextColor(TFT_GREEN, TFT_BLACK);
            tft.setCursor(80, 300);
            tft.print(attackPacketsSent);
        }
    }
    
    delay(10);
}
