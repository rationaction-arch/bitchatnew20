#include "packet.h"
#include <string.h>
#include <stdlib.h>

// ---------- Big-endian helpers ----------

void writeBE16(uint8_t* buf, uint16_t val) {
    buf[0] = (val >> 8) & 0xFF;
    buf[1] = val & 0xFF;
}

void writeBE32(uint8_t* buf, uint32_t val) {
    buf[0] = (val >> 24) & 0xFF;
    buf[1] = (val >> 16) & 0xFF;
    buf[2] = (val >> 8) & 0xFF;
    buf[3] = val & 0xFF;
}

void writeBE64(uint8_t* buf, uint64_t val) {
    for (int i = 7; i >= 0; i--) {
        buf[i] = val & 0xFF;
        val >>= 8;
    }
}

uint16_t readBE16(const uint8_t* buf) {
    return ((uint16_t)buf[0] << 8) | buf[1];
}

uint32_t readBE32(const uint8_t* buf) {
    return ((uint32_t)buf[0] << 24) | ((uint32_t)buf[1] << 16) |
           ((uint32_t)buf[2] << 8) | buf[3];
}

uint64_t readBE64(const uint8_t* buf) {
    uint64_t val = 0;
    for (int i = 0; i < 8; i++) {
        val = (val << 8) | buf[i];
    }
    return val;
}

// ---------- Packet lifecycle ----------

void packetInit(BitchatPacket* pkt) {
    memset(pkt, 0, sizeof(BitchatPacket));
    pkt->version = PROTOCOL_VERSION_V1;
    pkt->ttl = DEFAULT_TTL;
    pkt->payload = NULL;
    pkt->rawData = NULL;
}

void packetFree(BitchatPacket* pkt) {
    if (pkt->payload) {
        free(pkt->payload);
        pkt->payload = NULL;
    }
    if (pkt->rawData) {
        free(pkt->rawData);
        pkt->rawData = NULL;
    }
}

// ---------- Decode ----------

bool packetDecode(const uint8_t* data, uint16_t len, BitchatPacket* pkt) {
    packetInit(pkt);

    if (len < HEADER_SIZE_V1) {
        Serial.println("[PKT] Too short for header");
        return false;
    }

    uint16_t pos = 0;

    // Version
    pkt->version = data[pos++];
    if (pkt->version != PROTOCOL_VERSION_V1 && pkt->version != PROTOCOL_VERSION_V2) {
        Serial.printf("[PKT] Unknown version: 0x%02X\n", pkt->version);
        return false;
    }

    // Type
    pkt->type = data[pos++];

    // TTL
    pkt->ttl = data[pos++];

    // Timestamp (8 bytes big-endian)
    pkt->timestamp = readBE64(data + pos);
    pos += 8;

    // Flags
    pkt->flags = data[pos++];
    pkt->hasRecipient = (pkt->flags & FLAG_HAS_RECIPIENT) != 0;
    pkt->hasSignature = (pkt->flags & FLAG_HAS_SIGNATURE) != 0;
    pkt->isCompressed = (pkt->flags & FLAG_IS_COMPRESSED) != 0;

    // Payload length
    if (pkt->version == PROTOCOL_VERSION_V1) {
        if (pos + 2 > len) return false;
        pkt->payloadLength = readBE16(data + pos);
        pos += 2;
    } else {
        if (pos + 4 > len) return false;
        pkt->payloadLength = readBE32(data + pos);
        pos += 4;
    }

    // Sender ID (8 bytes)
    if (pos + SENDER_ID_SIZE > len) return false;
    memcpy(pkt->senderID, data + pos, SENDER_ID_SIZE);
    pos += SENDER_ID_SIZE;

    // Recipient ID (if flagged)
    if (pkt->hasRecipient) {
        if (pos + RECIPIENT_ID_SIZE > len) return false;
        memcpy(pkt->recipientID, data + pos, RECIPIENT_ID_SIZE);
        pos += RECIPIENT_ID_SIZE;
    }

    // Skip route data if present (v2 only)
    if (pkt->version == PROTOCOL_VERSION_V2 && (pkt->flags & FLAG_HAS_ROUTE)) {
        if (pos + 1 > len) return false;
        uint8_t routeCount = data[pos++];
        uint16_t routeBytes = routeCount * 8;
        if (pos + routeBytes > len) return false;
        pos += routeBytes; // Skip route data for bridge purposes
    }

    // Payload
    uint32_t remainingBeforeSig = len - pos;
    if (pkt->hasSignature) {
        if (remainingBeforeSig < SIGNATURE_SIZE) return false;
        remainingBeforeSig -= SIGNATURE_SIZE;
    }

    pkt->payloadSize = remainingBeforeSig;
    if (pkt->payloadSize > 0) {
        pkt->payload = (uint8_t*)malloc(pkt->payloadSize);
        if (!pkt->payload) return false;
        memcpy(pkt->payload, data + pos, pkt->payloadSize);
        pos += pkt->payloadSize;
    }

    // Signature
    if (pkt->hasSignature) {
        if (pos + SIGNATURE_SIZE > len) return false;
        memcpy(pkt->signature, data + pos, SIGNATURE_SIZE);
        pos += SIGNATURE_SIZE;
    }

    // Store raw data for forwarding
    pkt->rawData = (uint8_t*)malloc(len);
    if (pkt->rawData) {
        memcpy(pkt->rawData, data, len);
        pkt->rawSize = len;
    }

    return true;
}

// ---------- Encode ----------

uint16_t packetEncode(const BitchatPacket* pkt, uint8_t** outData) {
    // Calculate total size
    uint16_t headerSize = (pkt->version == PROTOCOL_VERSION_V1) ? HEADER_SIZE_V1 : HEADER_SIZE_V2;
    uint16_t totalSize = headerSize + SENDER_ID_SIZE;

    if (pkt->hasRecipient) totalSize += RECIPIENT_ID_SIZE;
    totalSize += pkt->payloadSize;
    if (pkt->hasSignature) totalSize += SIGNATURE_SIZE;

    *outData = (uint8_t*)malloc(totalSize);
    if (!*outData) return 0;

    uint16_t pos = 0;

    // Header
    (*outData)[pos++] = pkt->version;
    (*outData)[pos++] = pkt->type;
    (*outData)[pos++] = pkt->ttl;
    writeBE64(*outData + pos, pkt->timestamp);
    pos += 8;
    (*outData)[pos++] = pkt->flags;

    if (pkt->version == PROTOCOL_VERSION_V1) {
        writeBE16(*outData + pos, (uint16_t)pkt->payloadSize);
        pos += 2;
    } else {
        writeBE32(*outData + pos, pkt->payloadSize);
        pos += 4;
    }

    // Sender ID
    memcpy(*outData + pos, pkt->senderID, SENDER_ID_SIZE);
    pos += SENDER_ID_SIZE;

    // Recipient
    if (pkt->hasRecipient) {
        memcpy(*outData + pos, pkt->recipientID, RECIPIENT_ID_SIZE);
        pos += RECIPIENT_ID_SIZE;
    }

    // Payload
    if (pkt->payloadSize > 0 && pkt->payload) {
        memcpy(*outData + pos, pkt->payload, pkt->payloadSize);
        pos += pkt->payloadSize;
    }

    // Signature
    if (pkt->hasSignature) {
        memcpy(*outData + pos, pkt->signature, SIGNATURE_SIZE);
        pos += SIGNATURE_SIZE;
    }

    return pos;
}

// ---------- Build helpers ----------

uint16_t packetBuildMessage(
    const uint8_t nodeID[8],
    const char* text,
    uint8_t ttl,
    uint8_t** outData
) {
    BitchatPacket pkt;
    packetInit(&pkt);

    pkt.version = PROTOCOL_VERSION_V1;
    pkt.type = MSG_TYPE_MESSAGE;
    pkt.ttl = ttl;
    pkt.timestamp = (uint64_t)millis(); // Simplified timestamp
    pkt.flags = 0; // Broadcast, no signature, no compression

    memcpy(pkt.senderID, nodeID, SENDER_ID_SIZE);
    pkt.hasRecipient = false;

    uint16_t textLen = strlen(text);
    pkt.payload = (uint8_t*)malloc(textLen);
    if (!pkt.payload) return 0;
    memcpy(pkt.payload, text, textLen);
    pkt.payloadSize = textLen;

    uint16_t encoded = packetEncode(&pkt, outData);
    free(pkt.payload);
    pkt.payload = NULL;
    return encoded;
}

uint16_t packetBuildAnnounce(const uint8_t nodeID[8], uint8_t** outData) {
    BitchatPacket pkt;
    packetInit(&pkt);

    pkt.version = PROTOCOL_VERSION_V1;
    pkt.type = MSG_TYPE_ANNOUNCE;
    pkt.ttl = 1; // Announce is local only
    pkt.timestamp = (uint64_t)millis();
    pkt.flags = 0;

    memcpy(pkt.senderID, nodeID, SENDER_ID_SIZE);
    pkt.hasRecipient = false;
    pkt.payloadSize = 0;
    pkt.payload = NULL;

    return packetEncode(&pkt, outData);
}

// ---------- Utility ----------

uint32_t packetHash(const uint8_t* data, uint16_t len) {
    // FNV-1a 32-bit hash
    uint32_t hash = 2166136261u;
    for (uint16_t i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 16777619u;
    }
    return hash;
}

bool packetIsBroadcast(const BitchatPacket* pkt) {
    if (!pkt->hasRecipient) return true;
    for (int i = 0; i < RECIPIENT_ID_SIZE; i++) {
        if (pkt->recipientID[i] != BROADCAST_ADDR_BYTE) return false;
    }
    return true;
}

bool packetDecrementTTL(BitchatPacket* pkt) {
    if (pkt->ttl == 0) return false;
    pkt->ttl--;
    return true;
}
