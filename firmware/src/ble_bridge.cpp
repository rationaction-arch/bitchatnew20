#include "ble_bridge.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

static BLEServer* pServer = NULL;
static BLECharacteristic* pCharacteristic = NULL;
static BlePacketCallback packetCallback = NULL;
static uint8_t connectedClients = 0;
static bool deviceConnected = false;
static uint8_t localNodeID[8];

// Receive buffer for accumulating writes from clients
static uint8_t rxBuffer[1024];
static uint16_t rxBufferLen = 0;

// ----- Server Callbacks -----

class BridgeServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer* pServer) override {
        connectedClients++;
        deviceConnected = true;
        Serial.printf("[BLE] Client connected (total: %d)\n", connectedClients);

        // Continue advertising for more connections
        BLEDevice::startAdvertising();
    }

    void onDisconnect(BLEServer* pServer) override {
        if (connectedClients > 0) connectedClients--;
        if (connectedClients == 0) deviceConnected = false;
        Serial.printf("[BLE] Client disconnected (total: %d)\n", connectedClients);

        // Restart advertising
        BLEDevice::startAdvertising();
    }
};

// ----- Characteristic Callbacks -----

class BridgeCharCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic* pCharacteristic) override {
        String value = pCharacteristic->getValue();
        uint16_t len = value.length();

        if (len == 0) return;

        const uint8_t* data = (const uint8_t*)value.c_str();

        Serial.printf("[BLE] RX %d bytes from phone\n", len);

        // Forward to callback
        if (packetCallback) {
            packetCallback(data, len);
        }
    }
};

// ----- Public API -----

bool bleInit(const uint8_t nodeID[8], BlePacketCallback onPacket) {
    memcpy(localNodeID, nodeID, 8);
    packetCallback = onPacket;

    Serial.println("[BLE] Initializing...");

    // Initialize BLE
    BLEDevice::init(BLE_DEVICE_NAME);

    // Set MTU
    BLEDevice::setMTU(517);

    // Create GATT server
    pServer = BLEDevice::createServer();
    pServer->setCallbacks(new BridgeServerCallbacks());

    // Create service with Bitchat UUID
    BLEService* pService = pServer->createService(BLE_SERVICE_UUID);

    // Create characteristic with same properties as Android app
    pCharacteristic = pService->createCharacteristic(
        BLE_CHARACTERISTIC_UUID,
        BLECharacteristic::PROPERTY_READ |
        BLECharacteristic::PROPERTY_WRITE |
        BLECharacteristic::PROPERTY_WRITE_NR |
        BLECharacteristic::PROPERTY_NOTIFY
    );

    // Add CCCD descriptor for notifications
    pCharacteristic->addDescriptor(new BLE2902());

    // Set write callback
    pCharacteristic->setCallbacks(new BridgeCharCallbacks());

    // Start service
    pService->start();

    // Configure advertising
    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06); // Connection interval hint
    pAdvertising->setMaxPreferred(0x12);

    // Include node ID in manufacturer data so phones can identify us
    // Format: 2 bytes company ID (0xFFFF = test) + 8 bytes node ID
    uint8_t mfgData[10];
    mfgData[0] = 0xFF;
    mfgData[1] = 0xFF;
    memcpy(mfgData + 2, nodeID, 8);

    BLEAdvertisementData scanResponse;
    scanResponse.setManufacturerData(String((char*)mfgData, 10));
    pAdvertising->setScanResponseData(scanResponse);

    // Start advertising
    BLEDevice::startAdvertising();

    Serial.printf("[BLE] Ready - advertising as '%s'\n", BLE_DEVICE_NAME);
    Serial.printf("[BLE] Service UUID: %s\n", BLE_SERVICE_UUID);
    Serial.printf("[BLE] Node ID: %02X%02X%02X%02X%02X%02X%02X%02X\n",
                  nodeID[0], nodeID[1], nodeID[2], nodeID[3],
                  nodeID[4], nodeID[5], nodeID[6], nodeID[7]);

    return true;
}

bool bleSendToClients(const uint8_t* data, uint16_t len) {
    if (!deviceConnected || !pCharacteristic) {
        return false;
    }

    Serial.printf("[BLE] TX %d bytes to %d client(s)\n", len, connectedClients);

    // Set value and notify
    pCharacteristic->setValue((uint8_t*)data, len);
    pCharacteristic->notify();

    return true;
}

uint8_t bleGetClientCount() {
    return connectedClients;
}

bool bleIsConnected() {
    return deviceConnected;
}

void bleLoop() {
    // BLE events are handled via callbacks, nothing needed here
    // Could add periodic cleanup or connection health checks
}

void bleStartAdvertising() {
    BLEDevice::startAdvertising();
    Serial.println("[BLE] Advertising started");
}

void bleStopAdvertising() {
    BLEDevice::getAdvertising()->stop();
    Serial.println("[BLE] Advertising stopped");
}
