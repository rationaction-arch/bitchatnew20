#include "lora_radio.h"
#include <SPI.h>
#include <LoRa.h>

static int lastRSSI = 0;
static float lastSNR = 0.0;

bool loraInit() {
    Serial.println("[LORA] Initializing SX1278...");

    // Configure SPI pins
    SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_CS);

    // Set LoRa module pins
    LoRa.setPins(LORA_CS, LORA_RST, LORA_IRQ);

    // Initialize at configured frequency
    if (!LoRa.begin(LORA_FREQUENCY)) {
        Serial.println("[LORA] FAILED - check wiring!");
        return false;
    }

    // Configure radio parameters
    LoRa.setSpreadingFactor(LORA_SPREAD_FACTOR);
    LoRa.setSignalBandwidth(LORA_BANDWIDTH);
    LoRa.setCodingRate4(LORA_CODING_RATE);
    LoRa.setSyncWord(LORA_SYNC_WORD);
    LoRa.setPreambleLength(LORA_PREAMBLE);
    LoRa.setTxPower(LORA_TX_POWER);

    // Enable CRC checking
    LoRa.enableCrc();

    Serial.printf("[LORA] Ready - %.1f MHz, SF%d, BW%.0f kHz, CR4/%d, TX %ddBm\n",
                  LORA_FREQUENCY / 1E6,
                  LORA_SPREAD_FACTOR,
                  LORA_BANDWIDTH / 1E3,
                  LORA_CODING_RATE,
                  LORA_TX_POWER);

    return true;
}

bool loraSend(const uint8_t* data, uint16_t len) {
    if (len == 0) return false;

    // If packet fits in single LoRa frame, send directly
    if (len <= LORA_MAX_PACKET_SIZE) {
        Serial.printf("[LORA] TX %d bytes\n", len);

        LoRa.beginPacket();
        LoRa.write(data, len);
        int result = LoRa.endPacket();

        if (result == 0) {
            Serial.println("[LORA] TX failed");
            return false;
        }

        Serial.println("[LORA] TX success");
        return true;
    }

    // Fragment large packets for LoRa transmission
    // LoRa fragment format: [0x7F magic][1 byte fragID][1 byte index][1 byte total][payload]
    uint8_t fragID = (uint8_t)(millis() & 0xFF);
    uint16_t maxPayload = LORA_MAX_PACKET_SIZE - 4; // magic + fragID + index + total
    uint16_t totalFrags = (len + maxPayload - 1) / maxPayload;

    if (totalFrags > 255) {
        Serial.println("[LORA] Packet too large to fragment");
        return false;
    }

    Serial.printf("[LORA] TX %d bytes in %d fragments\n", len, totalFrags);

    for (uint16_t i = 0; i < totalFrags; i++) {
        uint16_t offset = i * maxPayload;
        uint16_t chunkLen = min((uint16_t)maxPayload, (uint16_t)(len - offset));

        LoRa.beginPacket();
        LoRa.write(0x7F);             // Magic byte: fragmented packet
        LoRa.write(fragID);
        LoRa.write((uint8_t)i);
        LoRa.write((uint8_t)totalFrags);
        LoRa.write(data + offset, chunkLen);
        int result = LoRa.endPacket();

        if (result == 0) {
            Serial.printf("[LORA] TX fragment %d/%d failed\n", i + 1, totalFrags);
            return false;
        }

        // Small delay between fragments to avoid collision
        delay(50);
    }

    Serial.printf("[LORA] TX all %d fragments sent\n", totalFrags);
    return true;
}

uint16_t loraReceive(uint8_t** outData) {
    int packetSize = LoRa.parsePacket();
    if (packetSize == 0) return 0;

    lastRSSI = LoRa.packetRssi();
    lastSNR = LoRa.packetSnr();

    *outData = (uint8_t*)malloc(packetSize);
    if (!*outData) return 0;

    uint16_t bytesRead = 0;
    while (LoRa.available() && bytesRead < packetSize) {
        (*outData)[bytesRead++] = LoRa.read();
    }

    Serial.printf("[LORA] RX %d bytes (RSSI: %d, SNR: %.1f)\n",
                  bytesRead, lastRSSI, lastSNR);

    return bytesRead;
}

int loraGetLastRSSI() {
    return lastRSSI;
}

float loraGetLastSNR() {
    return lastSNR;
}

void loraSleep() {
    LoRa.sleep();
    Serial.println("[LORA] Sleep mode");
}

void loraWake() {
    LoRa.idle();
    Serial.println("[LORA] Wake from sleep");
}
