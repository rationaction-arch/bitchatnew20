#ifndef POWER_MGMT_H
#define POWER_MGMT_H

#include <Arduino.h>

// Power modes
enum PowerMode {
    POWER_NORMAL,      // Full performance
    POWER_SAVE,        // Reduced scanning
    POWER_ULTRA_LOW    // Minimal activity
};

// Initialize power management
void powerInit();

// Set power mode
void powerSetMode(PowerMode mode);

// Get current power mode
PowerMode powerGetMode();

// Enter light sleep for specified milliseconds
void powerLightSleep(uint32_t ms);

// Check if it's time to sleep based on activity
bool powerShouldSleep();

// Record activity (resets idle timer)
void powerRecordActivity();

// Get idle time in milliseconds
uint32_t powerGetIdleTime();

#endif // POWER_MGMT_H
