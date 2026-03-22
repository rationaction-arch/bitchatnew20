#ifndef MESH_RELAY_H
#define MESH_RELAY_H

#include <Arduino.h>
#include "config.h"
#include "packet.h"

// Initialize the relay/mesh subsystem
void relayInit(const uint8_t nodeID[8]);

// Check if a packet has been seen before (deduplication).
// If not seen, adds it to the cache and returns false.
// If already seen, returns true (duplicate).
bool relayIsDuplicate(const uint8_t* data, uint16_t len);

// Determine if this packet should be relayed.
// Checks: not from us, TTL > 0, not duplicate, broadcast or not addressed to us.
bool relayShouldForward(const BitchatPacket* pkt);

// Prepare a packet for relay: decrement TTL, update raw data.
// Returns new raw data length (caller must free *outData).
uint16_t relayPrepareForward(const BitchatPacket* pkt, uint8_t** outData);

// Clean up expired entries from dedup cache
void relayCleanup();

// Get stats
uint32_t relayGetForwardCount();
uint32_t relayGetDropCount();
uint32_t relayGetDuplicateCount();

// Check if a packet is addressed to this node
bool relayIsForUs(const BitchatPacket* pkt);

#endif // MESH_RELAY_H
