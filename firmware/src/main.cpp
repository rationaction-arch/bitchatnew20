/*
 * Bitchat BLE-to-LoRa Bridge Firmware
 * ====================================
 * Hardware: ESP32 + SX1278 LoRa Module
 *
 * This firmware bridges BLE (phone communication) and LoRa (long-range).
 * - Phones connect via BLE using the Bitchat app
 * - Messages received from BLE are forwarded over LoRa
 * - Messages received from LoRa are forwarded to BLE-connected phones
 * - Multi-hop mesh relay with deduplication and TTL
 *
 * Flow:
 *   Phone <--BLE--> ESP32 Node A <--LoRa--> ESP32 Node B <--BLE--> Phone
 */

#include <Arduino.h>
#include "config.h"
#include "packet.h"
#include "ble_bridge.h"
#include "lora_radio.h"
#include "mesh_relay.h"
#include "power_mgmt.h"

// ============================================================
// Node Identity
// ============================================================

static uint8_t nodeID[8] = {
    NODE_ID_BYTE0, NODE_ID_BYTE1, NODE_ID_BYTE2, NODE_ID_BYTE3,
    NODE_ID_BYTE4, NODE_ID_BYTE5, NODE_ID_BYTE6, NODE_ID_BYTE7
};

// ============================================================
// Timing
// ============================================================

static uint32_t lastAnnounce = 0;
static uint32_t lastCleanup = 0;
static uint32_t lastStatusPrint = 0;

#define CLEANUP_INTERVAL_MS  30000
#define STATUS_INTERVAL_MS   60000

// ============================================================
// Statistics
// ============================================================

static uint32_t bleToLoraCount = 0;
static uint32_t loraToBleCount = 0;
static uint32_t loraRelayCount = 0;

// ============================================================
// BLE -> LoRa Bridge
// ============================================================

// Called when a BLE packet arrives from a connected phone
void onBlePacketReceived(const uint8_t* data, uint16_t len) {
    Serial.printf("\n[BRIDGE] BLE->LoRa: %d bytes\n", len);
    powerRecordActivity();

    // Parse the packet to check validity and log info
    BitchatPacket pkt;
    if (packetDecode(data, len, &pkt)) {
        Serial.printf("[BRIDGE] Type: 0x%02X, TTL: %d, Sender: %02X%02X%02X%02X\n",
                      pkt.type, pkt.ttl,
                      pkt.senderID[0], pkt.senderID[1],
                      pkt.senderID[2], pkt.senderID[3]);

        // Add to dedup cache so we don't echo it back
        relayIsDuplicate(data, len);

        // Check if this is an emergency/SOS message (prioritize)
        bool isEmergency = false;
        if (pkt.type == MSG_TYPE_MESSAGE && pkt.payloadSize >= 4) {
            // Check for "SOS" prefix in payload
            if (pkt.payload[0] == 'S' && pkt.payload[1] == 'O' && pkt.payload[2] == 'S') {
                isEmergency = true;
                Serial.println("[BRIDGE] *** EMERGENCY SOS MESSAGE ***");
            }
        }

        packetFree(&pkt);
    }

    // Forward the raw packet over LoRa
    if (loraSend(data, len)) {
        bleToLoraCount++;
        Serial.println("[BRIDGE] BLE->LoRa: sent successfully");
    } else {
        Serial.println("[BRIDGE] BLE->LoRa: send FAILED");
    }
}

// ============================================================
// LoRa -> BLE Bridge
// ============================================================

void processLoRaPacket(const uint8_t* data, uint16_t len) {
    Serial.printf("\n[BRIDGE] LoRa->Processing: %d bytes\n", len);
    powerRecordActivity();

    // Check for duplicates
    if (relayIsDuplicate(data, len)) {
        Serial.println("[BRIDGE] LoRa: duplicate, ignoring");
        return;
    }

    // Parse the packet
    BitchatPacket pkt;
    if (!packetDecode(data, len, &pkt)) {
        Serial.println("[BRIDGE] LoRa: invalid packet, ignoring");
        return;
    }

    Serial.printf("[BRIDGE] Type: 0x%02X, TTL: %d, Sender: %02X%02X%02X%02X\n",
                  pkt.type, pkt.ttl,
                  pkt.senderID[0], pkt.senderID[1],
                  pkt.senderID[2], pkt.senderID[3]);

    // Forward to connected BLE phones
    if (bleIsConnected()) {
        if (bleSendToClients(data, len)) {
            loraToBleCount++;
            Serial.printf("[BRIDGE] LoRa->BLE: sent to %d client(s)\n",
                          bleGetClientCount());
        }
    } else {
        Serial.println("[BRIDGE] LoRa->BLE: no clients connected (store-and-forward TODO)");
    }

    // Multi-hop relay: forward via LoRa if TTL allows
    if (relayShouldForward(&pkt)) {
        uint8_t* fwdData = NULL;
        uint16_t fwdLen = relayPrepareForward(&pkt, &fwdData);
        if (fwdLen > 0 && fwdData) {
            // Small delay to avoid collision with other relays
            delay(random(50, 200));

            if (loraSend(fwdData, fwdLen)) {
                loraRelayCount++;
                Serial.println("[BRIDGE] LoRa relay: forwarded");
            }
            free(fwdData);
        }
    }

    packetFree(&pkt);
}

// ============================================================
// Periodic Tasks
// ============================================================

void sendAnnounce() {
    uint8_t* data = NULL;
    uint16_t len = packetBuildAnnounce(nodeID, &data);
    if (len > 0 && data) {
        // Send announce over LoRa so other ESP32 nodes know we exist
        loraSend(data, len);

        // Also notify connected BLE clients
        if (bleIsConnected()) {
            bleSendToClients(data, len);
        }

        Serial.println("[BRIDGE] Announce sent");
        free(data);
    }
}

void printStatus() {
    Serial.println("\n========== BRIDGE STATUS ==========");
    Serial.printf("  Node ID:      %02X%02X%02X%02X%02X%02X%02X%02X\n",
                  nodeID[0], nodeID[1], nodeID[2], nodeID[3],
                  nodeID[4], nodeID[5], nodeID[6], nodeID[7]);
    Serial.printf("  BLE Clients:  %d\n", bleGetClientCount());
    Serial.printf("  LoRa RSSI:    %d dBm\n", loraGetLastRSSI());
    Serial.printf("  BLE->LoRa:    %lu packets\n", bleToLoraCount);
    Serial.printf("  LoRa->BLE:    %lu packets\n", loraToBleCount);
    Serial.printf("  LoRa Relayed: %lu packets\n", loraRelayCount);
    Serial.printf("  Relay Drops:  %lu\n", relayGetDropCount());
    Serial.printf("  Duplicates:   %lu\n", relayGetDuplicateCount());
    Serial.printf("  Uptime:       %lu sec\n", millis() / 1000);
    Serial.printf("  Free Heap:    %lu bytes\n", ESP.getFreeHeap());
    Serial.println("====================================\n");
}

// ============================================================
// Arduino Setup & Loop
// ============================================================

void setup() {
    Serial.begin(SERIAL_BAUD);
    delay(1000); // Wait for serial monitor

    Serial.println("\n");
    Serial.println("============================================");
    Serial.println("  Bitchat BLE-to-LoRa Bridge");
    Serial.println("  ESP32 + SX1278 Firmware v1.0");
    Serial.println("============================================");
    Serial.printf("  Node ID: %02X%02X%02X%02X%02X%02X%02X%02X\n",
                  nodeID[0], nodeID[1], nodeID[2], nodeID[3],
                  nodeID[4], nodeID[5], nodeID[6], nodeID[7]);
    Serial.println("============================================\n");

    // Initialize power management first (disables WiFi)
    powerInit();

    // Initialize LoRa radio
    if (!loraInit()) {
        Serial.println("[FATAL] LoRa initialization failed!");
        Serial.println("[FATAL] Check wiring: SCK=18, MISO=19, MOSI=23, CS=5, RST=14, IRQ=2");
        while (1) {
            delay(1000); // Halt
        }
    }

    // Initialize BLE with our packet handler
    if (!bleInit(nodeID, onBlePacketReceived)) {
        Serial.println("[FATAL] BLE initialization failed!");
        while (1) {
            delay(1000); // Halt
        }
    }

    // Initialize mesh relay
    relayInit(nodeID);

    // Send initial announce
    sendAnnounce();
    lastAnnounce = millis();

    Serial.println("\n[BRIDGE] System ready! Waiting for connections...\n");
}

void loop() {
    uint32_t now = millis();

    // --- Check for incoming LoRa packets ---
    uint8_t* loraData = NULL;
    uint16_t loraLen = loraReceive(&loraData);
    if (loraLen > 0 && loraData) {
        processLoRaPacket(loraData, loraLen);
        free(loraData);
    }

    // --- BLE event processing ---
    bleLoop();

    // --- Periodic announce ---
    if (now - lastAnnounce >= ANNOUNCE_INTERVAL_MS) {
        sendAnnounce();
        lastAnnounce = now;
    }

    // --- Periodic cleanup ---
    if (now - lastCleanup >= CLEANUP_INTERVAL_MS) {
        relayCleanup();
        lastCleanup = now;
    }

    // --- Periodic status ---
    if (now - lastStatusPrint >= STATUS_INTERVAL_MS) {
        printStatus();
        lastStatusPrint = now;
    }

    // --- Power management ---
    if (powerShouldSleep() && !bleIsConnected()) {
        powerLightSleep(IDLE_SLEEP_MS);
    } else {
        delay(1); // Yield to FreeRTOS
    }
}
