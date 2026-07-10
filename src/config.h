#pragma once
#include <Arduino.h>

// --- Pin Definitions ---
#define EINK_SCL   4   
#define EINK_SDA   6   
#define EINK_CS    10  
#define EINK_DC    2   
#define EINK_RES   3   
#define EINK_BUSY  1   
#define BATTERY_PIN 0

// --- Global Shared Non-Volatile States ---
extern size_t rtcPageCount;
extern size_t rtcCurrentPageIndex;
extern uint32_t rtcPageDelaySec; 
extern uint32_t rtcTickCounter;
extern uint32_t rtcFailCount;
extern bool rtcHasValidData;
extern bool rtcIsFirstBoot;
extern bool rtcTriggerFullRefresh; 
extern char rtcErrorMessage[64]; 
extern char statusIcon; 

// --- Offline Multi-Cycle & Sync Trackers ---
extern uint32_t rtcCurrentCycleCount; 
extern uint32_t rtcMaxCycles;         
extern char rtcLastSyncTime[16];

// --- Battery Moving Average Tracker ---
extern int rtcBatteryHistory[4];
extern int rtcBatteryReadingCount;

extern const char* awsEndpoint;

// --- Shared Core Helpers ---
void loadStateFromFlash();
void saveStateToFlash();
void handleError(const char* conceptualError);