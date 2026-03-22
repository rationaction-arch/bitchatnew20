#ifndef PACKET_H
#define PACKET_H

#include <Arduino.h>
#include "config.h"

// Parsed packet structure
struct BitchatPacket {
    uint8_t  version;
    uint8_t  type;
    uint8_t  ttl;
    uint64_t timestamp;
    uint8_t  flags;
    uint32_t payloadLength;

    uint8_t  senderID[SENDER_ID_SIZE];
    uint8_t  recipientID[RECIPIENT_ID_SIZE];
    bool     hasRecipient;
    bool     hasSignature;
    bool     isCompressed;

    uint8_t* payload;
    uint32_t payloadSize;

    uint8_t  signature[SIGNATURE_SIZE];

    // Raw bytes for forwarding
    uint8_t* rawData;
    uint16_t rawSize;
};

// Initialize a packet struct to safe defaults
void packetInit(BitchatPacket* pkt);

// Free dynamically allocated packet data
void packetFree(BitchatPacket* pkt);

// Decode raw bytes into a BitchatPacket. Returns true on success.
bool packetDecode(const uint8_t* data, uint16_t len, BitchatPacket* pkt);

// Encode a BitchatPacket to raw bytes. Caller must free *outData.
// Returns encoded length, or 0 on failure.
uint16_t packetEncode(const BitchatPacket* pkt, uint8_t** outData);

// Build a simple text message packet
uint16_t packetBuildMessage(
    const uint8_t nodeID[8],
    const char* text,
    uint8_t ttl,
    uint8_t** outData
);

// Build an announce packet
uint16_t packetBuildAnnounce(const uint8_t nodeID[8], uint8_t** outData);

// Compute a 32-bit hash of a packet for deduplication
uint32_t packetHash(const uint8_t* data, uint16_t len);

// Check if packet is a broadcast (recipient all 0xFF or no recipient)
bool packetIsBroadcast(const BitchatPacket* pkt);

// Decrement TTL. Returns false if TTL was already 0.
bool packetDecrementTTL(BitchatPacket* pkt);

// Write big-endian uint16
void writeBE16(uint8_t* buf, uint16_t val);

// Write big-endian uint32
void writeBE32(uint8_t* buf, uint32_t val);

// Write big-endian uint64
void writeBE64(uint8_t* buf, uint64_t val);

// Read big-endian uint16
uint16_t readBE16(const uint8_t* buf);

// Read big-endian uint32
uint32_t readBE32(const uint8_t* buf);

// Read big-endian uint64
uint64_t readBE64(const uint8_t* buf);

#endif // PACKET_H
