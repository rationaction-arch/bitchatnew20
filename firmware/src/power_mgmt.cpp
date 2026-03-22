#include "power_mgmt.h"
#include "config.h"
#include <esp_sleep.h>
#include <esp_wifi.h>

static PowerMode currentMode = POWER_NORMAL;
static uint32_t lastActivityTime = 0;
static const uint32_t IDLE_THRESHOLD_MS = 30000; // 30 seconds idle before sleep

void powerInit() {
    currentMode = POWER_NORMAL;
    lastActivityTime = millis();

    // Disable WiFi to save power (we only use BLE + LoRa)
    esp_wifi_stop();

    Serial.println("[PWR] Power management initialized (WiFi disabled)");
}

void powerSetMode(PowerMode mode) {
    currentMode = mode;
    const char* modeStr = "NORMAL";
    if (mode == POWER_SAVE) modeStr = "SAVE";
    else if (mode == POWER_ULTRA_LOW) modeStr = "ULTRA_LOW";
    Serial.printf("[PWR] Mode: %s\n", modeStr);
}

PowerMode powerGetMode() {
    return currentMode;
}

void powerLightSleep(uint32_t ms) {
    if (ms == 0) return;

    esp_sleep_enable_timer_wakeup(ms * 1000ULL); // microseconds
    esp_light_sleep_start();
}

bool powerShouldSleep() {
    uint32_t idle = millis() - lastActivityTime;

    switch (currentMode) {
        case POWER_NORMAL:
            return idle > IDLE_THRESHOLD_MS;
        case POWER_SAVE:
            return idle > (IDLE_THRESHOLD_MS / 2);
        case POWER_ULTRA_LOW:
            return idle > (IDLE_THRESHOLD_MS / 4);
    }
    return false;
}

void powerRecordActivity() {
    lastActivityTime = millis();
}

uint32_t powerGetIdleTime() {
    return millis() - lastActivityTime;
}
