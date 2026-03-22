#ifndef LORA_RADIO_H
#define LORA_RADIO_H

#include <Arduino.h>
#include "config.h"

// Initialize the LoRa radio module. Returns true on success.
bool loraInit();

// Send raw data over LoRa.
// If data exceeds LORA_MAX_PACKET_SIZE, it will be fragmented.
// Returns true if all fragments sent successfully.
bool loraSend(const uint8_t* data, uint16_t len);

// Check for incoming LoRa packet.
// Returns packet size if available, 0 if none.
// Data is written to *outData (caller must free).
uint16_t loraReceive(uint8_t** outData);

// Get RSSI of last received packet
int loraGetLastRSSI();

// Get SNR of last received packet
float loraGetLastSNR();

// Put LoRa module into sleep mode
void loraSleep();

// Wake LoRa module from sleep
void loraWake();

#endif // LORA_RADIO_H
