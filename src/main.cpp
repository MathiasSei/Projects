#include "config.h"
#include "display_ui.h"
#include "network_time.h"
#include <WiFi.h>
#include <Preferences.h>
#include <time.h>

Preferences prefs;

// Global instantiation declarations
size_t rtcPageCount = 0;
size_t rtcCurrentPageIndex = 0;
uint32_t rtcPageDelaySec = 60; 
uint32_t rtcTickCounter = 0;
uint32_t rtcFailCount = 0;
bool rtcHasValidData = false;
bool rtcIsFirstBoot = true;
bool rtcTriggerFullRefresh = true; 
char rtcErrorMessage[64] = "No Error"; 
char statusIcon = 'F'; 
const char* awsEndpoint = "https://lowbd437e3.execute-api.eu-north-1.amazonaws.com/v1/data";

// Offline Cycle & Sync Counters 
uint32_t rtcCurrentCycleCount = 0;
uint32_t rtcMaxCycles = 3; // Default fallback to 3 loops
char rtcLastSyncTime[16] = "--:--";

int rtcBatteryHistory[4] = {0, 0, 0, 0};
int rtcBatteryReadingCount = 0;

void setup() {
    Serial.begin(115200);
    delay(1000); 
    
    Serial.println("\n--- ESP32-C3 Modular Boot Sequential Mode ---");
    loadStateFromFlash(); 

    // Get the hardware reason for why the chip is turning on right now
    esp_reset_reason_t reason = esp_reset_reason();
    Serial.printf("[Hardware] Reset Reason Code: %d\n", reason);

    analogSetAttenuation(ADC_11db);
    analogSetPinAttenuation(BATTERY_PIN, ADC_11db);

    setenv("TZ", "CET-1CEST-2,M3.5.0/02:00:00,M10.5.0/03:00:00", 1);
    tzset();
    
    initDisplay();

    // --- NEW: FORCE WI-FI ON PHYSICAL RESET BUTTON PRESS ---
    // ESP_RST_POWERON = First battery plug-in
    // ESP_RST_EXT     = Physical RST button press on the board
    if (reason == ESP_RST_POWERON || reason == ESP_RST_EXT) {
        Serial.println("[Button] Physical Reset detected! Forcing immediate Wi-Fi Sync...");
        rtcHasValidData = false;         // Flags system that cache is stale
        rtcCurrentCycleCount = rtcMaxCycles; // Forces network gateway pipeline open
        rtcTriggerFullRefresh = true;    // Clear the screen crisp
    }

    if (rtcIsFirstBoot) {
        rtcIsFirstBoot = false;
        rtcHasValidData = false;
        rtcCurrentPageIndex = 0;
        rtcCurrentCycleCount = 0;
        rtcTickCounter = 0;
        rtcFailCount = 0;
        rtcTriggerFullRefresh = true; 
        strlcpy(rtcLastSyncTime, "--:--", sizeof(rtcLastSyncTime));
        strlcpy(rtcErrorMessage, "None", sizeof(rtcErrorMessage));
        saveStateToFlash();
    }

    // --- SMART NETWORK CHECK GATED PIPELINE ---
    if (!rtcHasValidData || rtcPageCount == 0) {
        if (rtcFailCount > 0) statusIcon = 'R'; 
        
        Serial.println("[System] Wi-Fi Gate Triggered. Connecting...");
        if (!connectWiFi()) {
            handleError("WiFi Link Timeout");
        }
        
        syncTime();
        statusIcon = 'F';

        struct tm timeinfo;
        if (getLocalTime(&timeinfo)) {
            strftime(rtcLastSyncTime, sizeof(rtcLastSyncTime), "%H:%M", &timeinfo);
        }
        
        uint32_t rawSum = 0;
        for(int i = 0; i < 15; i++) { 
            rawSum += analogReadMilliVolts(BATTERY_PIN); 
            delay(5); 
        }
        double measuredMv = rawSum / 15.0;
        double batV = (measuredMv * 2.0) / 1000.0; 
        int currentPct = getBatteryPercentage();   

        sendBatteryLogs(batV, currentPct);
        
        updateDisplay("Fetching API...");
        if (rtcTriggerFullRefresh) { rtcTriggerFullRefresh = false; }

        if (!fetchAPIData()) {
            Serial.println("[ERROR] Core data fetch execution routine dropped!");
        }
        
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        
        rtcHasValidData = true;
        rtcCurrentPageIndex = 0; 
        rtcCurrentCycleCount = 0; 
        rtcFailCount = 0;
        saveStateToFlash();
    } else {
        Serial.printf("[System] Offline Loop: Cycle %d of %d\n", rtcCurrentCycleCount + 1, rtcMaxCycles);
    }

    statusIcon = 'W'; 
    updateDisplay(""); 

    rtcCurrentPageIndex++;
    rtcTickCounter += 10; 

    if (rtcCurrentPageIndex >= rtcPageCount) {
        rtcCurrentPageIndex = 0; 
        rtcCurrentCycleCount++; 
        
        if (rtcCurrentCycleCount >= rtcMaxCycles) {
            rtcHasValidData = false;         
            rtcTriggerFullRefresh = true;    
        }
    }

    saveStateToFlash(); 

    statusIcon = 'S';
    esp_sleep_enable_timer_wakeup(rtcPageDelaySec * 1000000ULL);
    Serial.flush();
    esp_deep_sleep_start();
}

void loop() {}

void loadStateFromFlash() {
    prefs.begin("dash_state", true); 
    rtcIsFirstBoot = prefs.getBool("firstBoot", true);
    rtcHasValidData = prefs.getBool("validData", false);
    rtcTriggerFullRefresh = prefs.getBool("fullRefresh", true); 
    rtcCurrentPageIndex = prefs.getUInt("pageIdx", 0);
    rtcPageCount = prefs.getUInt("pageCount", 0);
    rtcPageDelaySec = prefs.getUInt("delaySec", 60);
    rtcTickCounter = prefs.getUInt("tick", 0);
    rtcFailCount = prefs.getUInt("failCount", 0);
    rtcCurrentCycleCount = prefs.getUInt("cycleCount", 0);
    rtcMaxCycles = prefs.getUInt("maxCycles", 3);
    prefs.getString("lastSync", rtcLastSyncTime, sizeof(rtcLastSyncTime));
    prefs.getString("errMsg", rtcErrorMessage, sizeof(rtcErrorMessage));
    prefs.end();
}

void saveStateToFlash() {
    prefs.begin("dash_state", false); 
    prefs.putBool("firstBoot", rtcIsFirstBoot);
    prefs.putBool("validData", rtcHasValidData);
    prefs.putBool("fullRefresh", rtcTriggerFullRefresh); 
    prefs.putUInt("pageIdx", rtcCurrentPageIndex);
    prefs.putUInt("pageCount", rtcPageCount);
    prefs.putUInt("delaySec", rtcPageDelaySec);
    prefs.putUInt("tick", rtcTickCounter);
    prefs.putUInt("failCount", rtcFailCount);
    prefs.putUInt("cycleCount", rtcCurrentCycleCount);
    prefs.putUInt("maxCycles", rtcMaxCycles);
    prefs.putString("lastSync", rtcLastSyncTime);
    prefs.putString("errMsg", rtcErrorMessage);
    prefs.end();
}

void handleError(const char* conceptualError) {
    statusIcon = 'X'; rtcFailCount++; rtcHasValidData = false; rtcTriggerFullRefresh = true;
    strlcpy(rtcErrorMessage, conceptualError, sizeof(rtcErrorMessage));
    saveStateToFlash(); 
    updateDisplay("");
    esp_sleep_enable_timer_wakeup(30 * 1000000ULL);
    Serial.flush(); 
    esp_deep_sleep_start();
}