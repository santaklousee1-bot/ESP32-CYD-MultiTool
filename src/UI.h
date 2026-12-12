#pragma once
#include "Display.h"
#include "Touch.h"

#define GRID_COLS 2
#define GRID_ROWS 4
#define ICON_W 140
#define ICON_H 90
#define ICON_GAP 10
#define GRID_X 10
#define GRID_Y 50
#define STATUS_H 30
#define BOTTOM_H 40

// Menu IDs
enum MenuID {
    MENU_MAIN,
    MENU_WIFI_SNIFF,
    MENU_WIFI_ATTACK,
    MENU_BLE,
    MENU_IR,
    MENU_SETTINGS,
    MENU_SCAN_AP,
    MENU_SCAN_STA,
    MENU_BEACON_SNIFF,
    MENU_PACKET_MON,
    MENU_CHANNEL_ANALYZER,
    MENU_DEAUTH_DETECT,
    MENU_SELECT_TARGET,
    MENU_DEAUTH_ATTACK,
    MENU_ASSOC_SLEEP,
    MENU_BEACON_SPAM,
    MENU_BLE_SCAN,
    MENU_AIRTAG_DETECT,
    MENU_BLE_ADV,
    MENU_TV_BGONE,
    MENU_UNIVERSAL_REMOTE,
    MENU_SETTINGS_PAGE,
    MENU_EXIT
};

struct MenuItem {
    const char* name;
    MenuID id;
    uint16_t color;
};

// Main Menu - 8 items (2x4 grid)
MenuItem mainMenu[] = {
    {"WiFi Sniffers", MENU_WIFI_SNIFF, TFT_CYAN},
    {"WiFi Attack", MENU_WIFI_ATTACK, TFT_RED},
    {"BLE Suite", MENU_BLE, TFT_BLUE},
    {"IR Remote", MENU_IR, TFT_ORANGE},
    {"Settings", MENU_SETTINGS, TFT_GREEN},
    {"Exit", MENU_EXIT, TFT_WHITE},
    {"", MENU_MAIN, TFT_BLACK}, // Empty slot
    {"", MENU_MAIN, TFT_BLACK}  // Empty slot
};

MenuItem wifiSniffMenu[] = {
    {"Scan AP/STA", MENU_SCAN_AP, TFT_CYAN},
    {"Beacon Sniff", MENU_BEACON_SNIFF, TFT_YELLOW},
    {"Packet Mon", MENU_PACKET_MON, TFT_GREEN},
    {"Channel Anlyz", MENU_CHANNEL_ANALYZER, TFT_MAGENTA},
    {"Deauth Detect", MENU_DEAUTH_DETECT, TFT_RED},
    {"BACK", MENU_MAIN, TFT_WHITE}
};

MenuItem wifiAttackMenu[] = {
    {"Select Target", MENU_SELECT_TARGET, TFT_CYAN},
    {"Deauth", MENU_DEAUTH_ATTACK, TFT_RED},
    {"Assoc Sleep", MENU_ASSOC_SLEEP, TFT_ORANGE},
    {"Beacon Spam", MENU_BEACON_SPAM, TFT_YELLOW},
    {"BACK", MENU_MAIN, TFT_WHITE}
};

MenuItem bleMenu[] = {
    {"BLE Scanner", MENU_BLE_SCAN, TFT_BLUE},
    {"AirTag Detect", MENU_AIRTAG_DETECT, TFT_CYAN},
    {"BLE Advertise", MENU_BLE_ADV, TFT_GREEN},
    {"BACK", MENU_MAIN, TFT_WHITE}
};

MenuItem irMenu[] = {
    {"TV-B-Gone", MENU_TV_BGONE, TFT_RED},
    {"Universal", MENU_UNIVERSAL_REMOTE, TFT_ORANGE},
    {"BACK", MENU_MAIN, TFT_WHITE}
};

MenuID currentMenu = MENU_MAIN;
int selectedItem = -1;

void drawStatusBar(int ch, int freeRAM, bool sdOK) {
    tft.fillRect(0, 0, 320, STATUS_H, TFT_DARKGREY);
    tft.setTextSize(1);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
    
    char buf[64];
    sprintf(buf, "CH:%02d", ch);
    tft.setCursor(5, 8);
    tft.print(buf);
    
    sprintf(buf, "RAM:%dK", freeRAM);
    tft.setCursor(80, 8);
    tft.print(buf);
    
    sprintf(buf, "SD:%s", sdOK ? "OK" : "NO");
    tft.setCursor(180, 8);
    tft.print(buf);
    
    // Battery/Time placeholder
    tft.setCursor(260, 8);
    tft.print("3.5\" CYD");
}

void drawBottomBar() {
    tft.fillRect(0, 480 - BOTTOM_H, 320, BOTTOM_H, TFT_DARKGREY);
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREY);
    tft.setCursor(20, 480 - BOTTOM_H + 10);
    tft.print("BACK");
    tft.setCursor(240, 480 - BOTTOM_H + 10);
    tft.print("HOME");
}

void drawGrid(MenuItem* items, int count) {
    tft.fillScreen(TFT_BLACK);
    drawStatusBar(1, ESP.getFreeHeap() / 1024, true); // TODO: pass real values
    drawBottomBar();
    
    for (int i = 0; i < count && i < GRID_COLS * GRID_ROWS; i++) {
        int col = i % GRID_COLS;
        int row = i / GRID_COLS;
        int x = GRID_X + col * (ICON_W + ICON_GAP);
        int y = GRID_Y + row * (ICON_H + ICON_GAP);
        
        // Draw icon box
        tft.fillRoundRect(x, y, ICON_W, ICON_H, 8, items[i].color);
        tft.drawRoundRect(x, y, ICON_W, ICON_H, 8, TFT_WHITE);
        
        // Text
        tft.setTextSize(2);
        tft.setTextColor(TFT_BLACK, items[i].color);
        int textW = strlen(items[i].name) * 12;
        int textX = x + (ICON_W - textW) / 2;
        int textY = y + (ICON_H - 16) / 2;
        tft.setCursor(textX, textY);
        tft.print(items[i].name);
    }
}

int getTouchedIcon() {
    if (!getTouch()) return -1;
    
    int x = getX();
    int y = getY();
    
    // Check bottom bar
    if (y > 480 - BOTTOM_H) {
        if (x < 160) return -2; // BACK
        else return -3;         // HOME
    }
    
    // Check grid
    for (int col = 0; col < GRID_COLS; col++) {
        for (int row = 0; row < GRID_ROWS; row++) {
            int ix = GRID_X + col * (ICON_W + ICON_GAP);
            int iy = GRID_Y + row * (ICON_H + ICON_GAP);
            if (x >= ix && x < ix + ICON_W && y >= iy && y < iy + ICON_H) {
                return row * GRID_COLS + col;
            }
        }
    }
    return -1;
}

void showMenu(MenuID menu) {
    currentMenu = menu;
    switch(menu) {
        case MENU_MAIN:
            drawGrid(mainMenu, 6);
            break;
        case MENU_WIFI_SNIFF:
            drawGrid(wifiSniffMenu, 6);
            break;
        case MENU_WIFI_ATTACK:
            drawGrid(wifiAttackMenu, 5);
            break;
        case MENU_BLE:
            drawGrid(bleMenu, 4);
            break;
        case MENU_IR:
            drawGrid(irMenu, 3);
            break;
        default:
            // Sub-menus handled by their modules
            break;
    }
}
