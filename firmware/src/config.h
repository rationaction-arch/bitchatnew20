#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================
// NODE CONFIGURATION
// ============================================================

// Unique 8-byte Node ID (change for each ESP32 node)
// Format: 0xXX, 0xXX, 0xXX, 0xXX, 0xXX, 0xXX, 0xXX, 0xXX
#define NODE_ID_BYTE0 0xE5
#define NODE_ID_BYTE1 0xB0
#define NODE_ID_BYTE2 0x01
#define NODE_ID_BYTE3 0xAB
#define NODE_ID_BYTE4 0xCD
#define NODE_ID_BYTE5 0xEF
#define NODE_ID_BYTE6 0x00
#define NODE_ID_BYTE7 0x01

// ============================================================
// LORA CONFIGURATION (SX1278)
// ============================================================

// Pin connections: ESP32 <-> SX1278
#define LORA_SCK   18   // SPI Clock
#define LORA_MISO  19   // SPI MISO
#define LORA_MOSI  23   // SPI MOSI
#define LORA_CS    5    // Chip Select (NSS)
#define LORA_RST   14   // Reset
#define LORA_IRQ   2    // DIO0 (Interrupt)

// Radio parameters
#define LORA_FREQUENCY     433E6   // EU433 band (433 MHz)
#define LORA_TX_POWER      17      // dBm (2-20)
#define LORA_SPREAD_FACTOR 9       // SF7-SF12 (higher = longer range, slower)
#define LORA_BANDWIDTH     125E3   // 125 kHz (standard)
#define LORA_CODING_RATE   7       // 4/7 (5-8, higher = more FEC)
#define LORA_SYNC_WORD     0xBC    // Custom sync word for Bitchat network
#define LORA_PREAMBLE      8       // Preamble length

// ============================================================
// BLE CONFIGURATION
// ============================================================

// Must match Android Bitchat app exactly
#define BLE_SERVICE_UUID        "F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C"
#define BLE_CHARACTERISTIC_UUID "A1B2C3D4-E5F6-4A5B-8C9D-0E1F2A3B4C5D"
#define BLE_DEVICE_NAME         "BitchatBridge"

// ============================================================
// PROTOCOL CONSTANTS
// ============================================================

// Packet header
#define PROTOCOL_VERSION_V1  0x01
#define PROTOCOL_VERSION_V2  0x02
#define HEADER_SIZE_V1       13    // version(1)+type(1)+ttl(1)+timestamp(8)+flags(1)+payloadLen(2)
#define HEADER_SIZE_V2       15    // version(1)+type(1)+ttl(1)+timestamp(8)+flags(1)+payloadLen(4)
#define SENDER_ID_SIZE       8
#define RECIPIENT_ID_SIZE    8
#define SIGNATURE_SIZE       64

// Flags
#define FLAG_HAS_RECIPIENT  0x01
#define FLAG_HAS_SIGNATURE  0x02
#define FLAG_IS_COMPRESSED  0x04
#define FLAG_HAS_ROUTE      0x08

// Message types
#define MSG_TYPE_ANNOUNCE        0x01
#define MSG_TYPE_MESSAGE         0x02
#define MSG_TYPE_LEAVE           0x03
#define MSG_TYPE_NOISE_HANDSHAKE 0x10
#define MSG_TYPE_NOISE_ENCRYPTED 0x11
#define MSG_TYPE_FRAGMENT        0x20
#define MSG_TYPE_REQUEST_SYNC    0x21
#define MSG_TYPE_FILE_TRANSFER   0x22

// TTL
#define DEFAULT_TTL          7
#define SYNC_TTL             0

// Broadcast address (8 bytes of 0xFF)
#define BROADCAST_ADDR_BYTE  0xFF

// Fragment constants
#define FRAGMENT_THRESHOLD   512
#define MAX_FRAGMENT_SIZE    469
#define FRAGMENT_HEADER_SIZE 13
#define FRAGMENT_TIMEOUT_MS  30000

// ============================================================
// MESH / RELAY
// ============================================================

#define DEDUP_CACHE_SIZE       128    // Max cached packet hashes
#define DEDUP_CACHE_TTL_MS     60000  // 60 seconds
#define STALE_PEER_TIMEOUT_MS  180000 // 3 minutes

// ============================================================
// POWER MANAGEMENT
// ============================================================

#define IDLE_SLEEP_MS          100    // Light sleep when idle
#define BLE_SCAN_INTERVAL_MS   8000   // Scan window
#define BLE_SCAN_PAUSE_MS      2000   // Pause between scans

// ============================================================
// LORA PACKET LIMITS
// ============================================================

// SX1278 max payload is 255 bytes
#define LORA_MAX_PACKET_SIZE   255

// LoRa packet wrapper: 1 byte type + 2 bytes length + payload
#define LORA_WRAPPER_SIZE      3

// ============================================================
// TIMING
// ============================================================

#define ANNOUNCE_INTERVAL_MS   30000  // Send announce every 30s
#define SERIAL_BAUD            115200

#endif // CONFIG_H
