#include "mesh_relay.h"
#include <string.h>

// ----- Deduplication cache -----

struct DedupEntry {
    uint32_t hash;
    uint32_t timestamp;
    bool     active;
};

static DedupEntry dedupCache[DEDUP_CACHE_SIZE];
static uint16_t dedupIndex = 0;
static uint8_t myNodeID[8];

// Stats
static uint32_t forwardCount = 0;
static uint32_t dropCount = 0;
static uint32_t duplicateCount = 0;

// ----- Public API -----

void relayInit(const uint8_t nodeID[8]) {
    memcpy(myNodeID, nodeID, 8);
    memset(dedupCache, 0, sizeof(dedupCache));
    dedupIndex = 0;
    forwardCount = 0;
    dropCount = 0;
    duplicateCount = 0;
    Serial.println("[RELAY] Initialized");
}

bool relayIsDuplicate(const uint8_t* data, uint16_t len) {
    uint32_t hash = packetHash(data, len);
    uint32_t now = millis();

    // Check existing entries
    for (uint16_t i = 0; i < DEDUP_CACHE_SIZE; i++) {
        if (dedupCache[i].active &&
            dedupCache[i].hash == hash &&
            (now - dedupCache[i].timestamp) < DEDUP_CACHE_TTL_MS) {
            duplicateCount++;
            return true;
        }
    }

    // Add to cache (circular buffer)
    dedupCache[dedupIndex].hash = hash;
    dedupCache[dedupIndex].timestamp = now;
    dedupCache[dedupIndex].active = true;
    dedupIndex = (dedupIndex + 1) % DEDUP_CACHE_SIZE;

    return false;
}

bool relayIsForUs(const BitchatPacket* pkt) {
    if (!pkt->hasRecipient) return false;

    // Check if recipient matches our node ID
    return memcmp(pkt->recipientID, myNodeID, SENDER_ID_SIZE) == 0;
}

bool relayShouldForward(const BitchatPacket* pkt) {
    // Don't relay our own packets
    if (memcmp(pkt->senderID, myNodeID, SENDER_ID_SIZE) == 0) {
        Serial.println("[RELAY] Drop: own packet");
        dropCount++;
        return false;
    }

    // Don't relay if TTL exhausted
    if (pkt->ttl == 0) {
        Serial.println("[RELAY] Drop: TTL=0");
        dropCount++;
        return false;
    }

    // Don't relay packets addressed specifically to us
    if (relayIsForUs(pkt)) {
        Serial.println("[RELAY] Drop: addressed to us");
        dropCount++;
        return false;
    }

    // Don't relay sync requests (TTL=0 by design)
    if (pkt->type == MSG_TYPE_REQUEST_SYNC) {
        return false;
    }

    return true;
}

uint16_t relayPrepareForward(const BitchatPacket* pkt, uint8_t** outData) {
    // Create a modified copy with decremented TTL
    BitchatPacket fwd;
    memcpy(&fwd, pkt, sizeof(BitchatPacket));

    fwd.ttl = pkt->ttl - 1;

    // For raw forwarding, just modify the TTL byte in the raw data
    if (pkt->rawData && pkt->rawSize > 2) {
        *outData = (uint8_t*)malloc(pkt->rawSize);
        if (!*outData) return 0;

        memcpy(*outData, pkt->rawData, pkt->rawSize);
        // TTL is at offset 2 (version=0, type=1, ttl=2)
        (*outData)[2] = pkt->ttl - 1;

        forwardCount++;
        Serial.printf("[RELAY] Forward: type=0x%02X, TTL %d->%d\n",
                      pkt->type, pkt->ttl, pkt->ttl - 1);
        return pkt->rawSize;
    }

    // Fallback: re-encode
    fwd.payload = pkt->payload; // Share pointer, don't copy
    fwd.rawData = NULL;         // Don't copy raw
    uint16_t len = packetEncode(&fwd, outData);
    if (len > 0) {
        forwardCount++;
        Serial.printf("[RELAY] Forward (re-encoded): type=0x%02X, TTL %d->%d\n",
                      pkt->type, pkt->ttl, pkt->ttl - 1);
    }
    return len;
}

void relayCleanup() {
    uint32_t now = millis();
    uint16_t cleaned = 0;

    for (uint16_t i = 0; i < DEDUP_CACHE_SIZE; i++) {
        if (dedupCache[i].active &&
            (now - dedupCache[i].timestamp) > DEDUP_CACHE_TTL_MS) {
            dedupCache[i].active = false;
            cleaned++;
        }
    }

    if (cleaned > 0) {
        Serial.printf("[RELAY] Cleaned %d expired dedup entries\n", cleaned);
    }
}

uint32_t relayGetForwardCount() { return forwardCount; }
uint32_t relayGetDropCount() { return dropCount; }
uint32_t relayGetDuplicateCount() { return duplicateCount; }
