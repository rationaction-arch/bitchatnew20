#ifndef BLE_BRIDGE_H
#define BLE_BRIDGE_H

#include <Arduino.h>
#include "config.h"

// Callback type for when a BLE packet is received from a phone
typedef void (*BlePacketCallback)(const uint8_t* data, uint16_t len);

// Initialize BLE with GATT server (peripheral role).
// The ESP32 advertises the Bitchat service UUID so phones can connect.
bool bleInit(const uint8_t nodeID[8], BlePacketCallback onPacket);

// Send data to all connected BLE clients via notification
bool bleSendToClients(const uint8_t* data, uint16_t len);

// Get number of currently connected BLE clients
uint8_t bleGetClientCount();

// Check if any BLE client is connected
bool bleIsConnected();

// Process BLE events (call from loop)
void bleLoop();

// Start advertising
void bleStartAdvertising();

// Stop advertising
void bleStopAdvertising();

#endif // BLE_BRIDGE_H
