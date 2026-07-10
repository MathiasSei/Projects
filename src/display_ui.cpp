#include "display_ui.h"
#include <SPI.h>
#include <Fonts/FreeSans9pt7b.h>       
#include <Fonts/FreeSans12pt7b.h>     
#include <Fonts/FreeSansBold12pt7b.h> 
#include <Preferences.h>

GxEPD2_BW<GxEPD2_154_D67, GxEPD2_154_D67::HEIGHT> display(
    GxEPD2_154_D67(EINK_CS, EINK_DC, EINK_RES, EINK_BUSY)
);

extern Preferences prefs;

void initDisplay() {
    SPI.begin(EINK_SCL, -1, EINK_SDA, EINK_CS); 
    display.init(115200, rtcIsFirstBoot, 10, false);
    display.setRotation(3); 
}

int getBatteryPercentage() {
    analogSetPinAttenuation(BATTERY_PIN, ADC_11db); 

    uint32_t rawSum = 0;
    for(int i = 0; i < 15; i++) {
        rawSum += analogReadMilliVolts(BATTERY_PIN);
        delay(5);
    }
    double measuredMv = rawSum / 15.0;
    double batV = (measuredMv * 2.0) / 1000.0; 

    double minV = 3.3;
    double maxV = 4.1;
    if(batV > maxV) batV = maxV;
    if(batV < minV) batV = minV;
    int instantPct = (int)((batV - minV) / (maxV - minV) * 100.0);

    if (rtcIsFirstBoot || rtcBatteryReadingCount == 0) {
        for(int i = 0; i < 4; i++) rtcBatteryHistory[i] = instantPct;
        rtcBatteryReadingCount = 4;
        return instantPct;
    }

    rtcBatteryHistory[rtcTickCounter % 4] = instantPct;
    int sum = 0;
    for(int i = 0; i < 4; i++) sum += rtcBatteryHistory[i];
    return sum / 4;
}

void drawLayout(const char* stepMsg) {
    display.fillScreen(GxEPD_WHITE);
    
    // --- TOP TELEMETRY STATUS BAR ---
    display.drawFastHLine(0, 32, display.width(), GxEPD_BLACK);
    display.setFont(&FreeSans12pt7b); // Bumped up top bar font size
    display.setTextColor(GxEPD_BLACK);
    
    // 1. Get current local time string (Left-Adjusted at X=5)
    struct tm timeinfo;
    char timeBuff[16] = "--:--";
    if (getLocalTime(&timeinfo)) {
        strftime(timeBuff, sizeof(timeBuff), "%H:%M", &timeinfo);
    }
    display.setCursor(5, 24);
    display.print(timeBuff);

    // 2. Get Page Tracker String (Strictly Center-Adjusted based on 2-digit assumptions)
    char pageTracker[16];
    snprintf(pageTracker, sizeof(pageTracker), "%02d/%02d", (int)rtcCurrentPageIndex + 1, (int)rtcPageCount);
    
    int16_t p_x1, p_y1;
    uint16_t p_w, p_h;
    display.getTextBounds(pageTracker, 0, 0, &p_x1, &p_y1, &p_w, &p_h);
    // Centered alignment ensures it stays put regardless of single/double digit changes
    display.setCursor((display.width() - p_w) / 2, 24);
    display.print(pageTracker);

    // 3. Get Battery Percentage String (Right-Adjusted)
    int batPct = getBatteryPercentage();
    char batBuff[16];
    snprintf(batBuff, sizeof(batBuff), "%d%%", batPct);
    
    int16_t b_x1, b_y1;
    uint16_t b_w, b_h;
    display.getTextBounds(batBuff, 0, 0, &b_x1, &b_y1, &b_w, &b_h);
    display.setCursor(display.width() - b_w - 5, 24);
    display.print(batBuff);
    
    // --- CENTRAL MENU COMPONENT GENERATION ---
    if (stepMsg != NULL && strlen(stepMsg) > 0) {
        display.setFont(&FreeSans12pt7b);
        display.setCursor(10, 110);
        display.print(stepMsg);
    } else {
        char pageKey[24];
        snprintf(pageKey, sizeof(pageKey), "p_%d_cnt", (int)rtcCurrentPageIndex);
        
        prefs.begin("dash_pages", true);
        int itemsInPage = prefs.getInt(pageKey, 0);

        // Shifted baseline up from 65 to 48 to remove the excess whitespace cushion
        int yStart = 48; 
        for (int i = 0; i < itemsInPage; i++) {
            char kStr[32] = "";
            char vStr[64] = "";
            
            snprintf(pageKey, sizeof(pageKey), "p_%d_k_%d", (int)rtcCurrentPageIndex, i);
            prefs.getString(pageKey, kStr, sizeof(kStr));
            
            snprintf(pageKey, sizeof(pageKey), "p_%d_v_%d", (int)rtcCurrentPageIndex, i);
            prefs.getString(pageKey, vStr, sizeof(vStr));

            snprintf(pageKey, sizeof(pageKey), "p_%d_s_%d", (int)rtcCurrentPageIndex, i);
            int fontSize = prefs.getInt(pageKey, 2); 

            // Assign fonts and apply proportional vertical step offsets
            if (fontSize == 1) {
                display.setFont(&FreeSans9pt7b);
                yStart += 22; 
            } else if (fontSize == 3) {
                display.setFont(&FreeSansBold12pt7b);
                yStart += 35;
            } else {
                display.setFont(&FreeSans12pt7b); 
                yStart += 28;
            }

            // Create full text payload string without the colon symbol
            char fullLine[128];
            snprintf(fullLine, sizeof(fullLine), "%s %s", kStr, vStr);

            // --- DYNAMIC CENTER ADJUSTMENT LOGIC ---
            int16_t t_x1, t_y1;
            uint16_t t_w, t_h;
            display.getTextBounds(fullLine, 0, 0, &t_x1, &t_y1, &t_w, &t_h);

            int xTarget = (display.width() - t_w) / 2;

            // Safety Guard 1: Clamp text to a left margin of 5px if it is too wide
            if (xTarget < 5) {
                xTarget = 5;
            }
            
            // Safety Guard 2: Prevent running into the bottom-right overlay block
            if (yStart >= (display.height() - 40) && (xTarget + t_w) > (display.width() - 100)) {
                xTarget = 5; 
            }

            display.setCursor(xTarget, yStart);
            display.print(fullLine);
        }
        prefs.end();
    }

    // --- BOTTOM RIGHT LOOP & SYNC OVERLAY ---
    display.setFont(&FreeSans9pt7b); // Left this at 9pt so it doesn't crowd main text
    
    char loopBuff[24];
    snprintf(loopBuff, sizeof(loopBuff), "Loop: %u/%u", rtcCurrentCycleCount + 1, rtcMaxCycles);
    
    char syncBuff[24];
    snprintf(syncBuff, sizeof(syncBuff), "Last: %s", rtcLastSyncTime);

    // Render loop and time indicators right-aligned at the lower footer edge
    display.setCursor(display.width() - 95, display.height() - 25);
    display.print(loopBuff);
    display.setCursor(display.width() - 95, display.height() - 8);
    display.print(syncBuff);
}

void updateDisplay(const char* stepMsg) {
    if (rtcTriggerFullRefresh) {
        display.setFullWindow();
        drawLayout(stepMsg);
        display.display(false);
    } else {
        display.setPartialWindow(0, 0, display.width(), display.height());
        drawLayout(stepMsg);
        display.display(true);
    }
}