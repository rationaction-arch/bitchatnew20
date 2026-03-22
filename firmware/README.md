# Bitchat BLE-to-LoRa Bridge Firmware

ESP32 firmware that bridges Bluetooth Low Energy (BLE) and LoRa to extend the Bitchat mesh network to long-range communication.

## Architecture

```
┌──────────┐         ┌──────────────────┐         ┌──────────────────┐         ┌──────────┐
│  Phone A │◄──BLE──►│  ESP32 + SX1278  │◄──LoRa──►│  ESP32 + SX1278  │◄──BLE──►│  Phone B │
│ (Bitchat)│  ~30m   │    (Node A)      │  ~2-5km  │    (Node B)      │  ~30m   │ (Bitchat)│
└──────────┘         └──────────────────┘          └──────────────────┘         └──────────┘
                              │                            │
                              └────── LoRa Multi-hop ──────┘
                               (via intermediate ESP32s)
```

**How it works:**
1. Phone sends a message via BLE to nearby ESP32
2. ESP32 receives the raw Bitchat packet via BLE GATT
3. ESP32 broadcasts the packet over LoRa (433 MHz)
4. Another ESP32 receives the LoRa packet
5. That ESP32 sends it via BLE notification to connected phones
6. Intermediate ESP32 nodes relay packets (multi-hop mesh)

## Pin Connections: ESP32 ↔ SX1278

```
ESP32 Pin    SX1278 Pin    Wire Color (suggestion)
─────────    ──────────    ──────────────────────
GPIO 18      SCK           Yellow
GPIO 19      MISO          Orange
GPIO 23      MOSI          Green
GPIO  5      NSS (CS)      Blue
GPIO 14      RST           White
GPIO  2      DIO0 (IRQ)    Purple
3.3V         VCC           Red
GND          GND           Black
```

**Important:**
- SX1278 is 3.3V only! Do NOT connect to 5V
- Keep the antenna wire/connector attached — transmitting without antenna damages the module
- Use short wires (under 10cm) for SPI connections

```
    ┌────────────────────────────┐
    │          ESP32             │
    │                            │
    │  3V3 ─────── VCC  ┐       │
    │  GND ─────── GND  │ SX1278│
    │  G18 ─────── SCK  │       │
    │  G19 ─────── MISO │       │
    │  G23 ─────── MOSI │       │
    │  G5  ─────── NSS  │       │
    │  G14 ─────── RST  │       │
    │  G2  ─────── DIO0 ┘       │
    │                            │
    └────────────────────────────┘
```

## Packet Structure

The firmware uses the exact same binary protocol as the Bitchat Android app for full compatibility.

### Header (13 bytes for v1, 15 bytes for v2)

```
Offset  Size   Field          Description
──────  ─────  ─────────────  ──────────────────────────────────
0       1      Version        0x01 (v1) or 0x02 (v2)
1       1      Type           Message type (see below)
2       1      TTL            Hops remaining (default: 7)
3       8      Timestamp      Milliseconds, big-endian
11      1      Flags          Bit flags (recipient, signature, etc.)
12      2/4    PayloadLength  2 bytes (v1) or 4 bytes (v2), big-endian
```

### After Header

```
Offset      Size   Field        Condition
──────      ─────  ──────────   ─────────────────────
header+0    8      SenderID     Always present
header+8    8      RecipientID  Only if FLAG_HAS_RECIPIENT (0x01)
variable    N      Payload      Message content
variable    64     Signature    Only if FLAG_HAS_SIGNATURE (0x02)
```

### Message Types

| Code | Name             | Description                    |
|------|------------------|--------------------------------|
| 0x01 | ANNOUNCE         | Peer discovery / presence      |
| 0x02 | MESSAGE          | Text messages (private/public) |
| 0x03 | LEAVE            | Peer disconnect                |
| 0x10 | NOISE_HANDSHAKE  | Encrypted session setup        |
| 0x11 | NOISE_ENCRYPTED  | Encrypted message transport    |
| 0x20 | FRAGMENT         | Fragmented large packet        |
| 0x21 | REQUEST_SYNC     | State sync (local only)        |
| 0x22 | FILE_TRANSFER    | File/voice transfer            |

### Flags (Bitmask)

| Bit | Value | Meaning          |
|-----|-------|------------------|
| 0   | 0x01  | Has recipient ID |
| 1   | 0x02  | Has signature    |
| 2   | 0x04  | Is compressed    |
| 3   | 0x08  | Has route (v2)   |

## Message Flow

### BLE → LoRa (Phone sends message)

```
1. Phone app creates Bitchat binary packet
2. Phone writes packet to BLE characteristic
3. ESP32 BLE callback fires (onBlePacketReceived)
4. Packet is added to dedup cache
5. Raw packet bytes are sent over LoRa
6. Other ESP32 nodes receive via LoRa
```

### LoRa → BLE (Remote message arrives)

```
1. LoRa radio receives packet
2. Check dedup cache (drop if duplicate)
3. Parse packet header for validity
4. Send raw bytes to all connected BLE phones via notification
5. If TTL > 0 and not addressed to us: relay via LoRa (multi-hop)
```

### Multi-Hop Relay

```
1. Receive LoRa packet
2. Check: not duplicate, not from us, TTL > 0
3. Decrement TTL by 1
4. Random delay (50-200ms) to reduce collisions
5. Re-transmit modified packet over LoRa
6. Also deliver to local BLE clients
```

## Setup & Flashing

### Prerequisites

1. Install [PlatformIO](https://platformio.org/install):
   - VS Code Extension: Install "PlatformIO IDE" from marketplace
   - Or CLI: `pip install platformio`

2. Connect ESP32 via USB

### Flash the Firmware

```bash
# Navigate to firmware directory
cd firmware

# Build
pio run

# Upload to ESP32
pio run --target upload

# Monitor serial output
pio device monitor --baud 115200
```

Or all at once:
```bash
pio run --target upload && pio device monitor --baud 115200
```

### Configure Your Node

Edit [src/config.h](src/config.h) before flashing:

1. **Node ID** — Change for each ESP32 (must be unique):
   ```c
   #define NODE_ID_BYTE0 0xE5
   #define NODE_ID_BYTE1 0xB0
   // ... change these to unique values per node
   ```

2. **LoRa Frequency** — Default is EU433, change if needed:
   ```c
   #define LORA_FREQUENCY 433E6  // EU433
   // #define LORA_FREQUENCY 868E6  // EU868
   // #define LORA_FREQUENCY 915E6  // US915
   ```

3. **LoRa TX Power** — Range 2-20 dBm:
   ```c
   #define LORA_TX_POWER 17
   ```

4. **Pin Mapping** — If your wiring differs:
   ```c
   #define LORA_CS   5
   #define LORA_RST  14
   #define LORA_IRQ  2
   ```

## Testing

### Serial Monitor Output

When the firmware boots successfully:
```
============================================
  Bitchat BLE-to-LoRa Bridge
  ESP32 + SX1278 Firmware v1.0
============================================
  Node ID: E5B001ABCDEF0001
============================================

[PWR] Power management initialized (WiFi disabled)
[LORA] Ready - 433.0 MHz, SF9, BW125 kHz, CR4/7, TX 17dBm
[BLE] Ready - advertising as 'BitchatBridge'
[BLE] Service UUID: F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C
[RELAY] Initialized
[BRIDGE] System ready! Waiting for connections...
```

### Test Steps

1. **Flash two ESP32 nodes** with different Node IDs
2. **Open Bitchat app** on two phones
3. **Connect each phone** to its nearest ESP32 via BLE (the app should auto-discover the bridge)
4. **Send a message** from Phone A
5. **Verify** Phone B receives it

### Status Report (every 60 seconds)

```
========== BRIDGE STATUS ==========
  Node ID:      E5B001ABCDEF0001
  BLE Clients:  1
  LoRa RSSI:    -67 dBm
  BLE->LoRa:    5 packets
  LoRa->BLE:    3 packets
  LoRa Relayed: 2 packets
  Relay Drops:  1
  Duplicates:   0
  Uptime:       120 sec
  Free Heap:    142580 bytes
====================================
```

## File Structure

```
firmware/
├── platformio.ini       # Build configuration & dependencies
├── README.md            # This file
└── src/
    ├── main.cpp         # Entry point, bridge logic, setup/loop
    ├── config.h         # All configuration constants
    ├── packet.h/.cpp    # Bitchat binary protocol encode/decode
    ├── ble_bridge.h/.cpp    # BLE GATT server (phone communication)
    ├── lora_radio.h/.cpp    # LoRa SX1278 transmit/receive
    ├── mesh_relay.h/.cpp    # Deduplication, TTL, relay logic
    └── power_mgmt.h/.cpp   # Sleep modes, WiFi disable
```

## Android App Compatibility

The firmware uses the **exact same BLE UUIDs and binary protocol** as the Bitchat Android app:

- **Service UUID:** `F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C`
- **Characteristic UUID:** `A1B2C3D4-E5F6-4A5B-8C9D-0E1F2A3B4C5D`
- **Protocol:** Bitchat binary v1/v2 with big-endian encoding

The Bitchat app should automatically discover and connect to the ESP32 bridge as if it were another phone running Bitchat. No app modifications needed for basic operation.

### Optional App Enhancements

To improve UX with the LoRa bridge:
1. **Show bridge icon** — Detect when connected peer is a bridge node (by Node ID prefix or manufacturer data)
2. **Signal strength** — Display LoRa RSSI from bridge to show link quality
3. **Bridge status** — Show "via LoRa" badge on messages that arrived through the bridge
4. **Range indicator** — Estimate distance based on RSSI

## Future Upgrades

- **Meshtastic compatibility** — Add Meshtastic protocol support for interop with existing Meshtastic networks
- **GPS integration** — Add GPS module for location-tagged messages and geofencing
- **Solar power** — Add solar charging circuit for permanent outdoor nodes
- **Store-and-forward** — Use ESP32 SPIFFS/LittleFS to cache messages for offline phones
- **Encryption** — Implement Noise Protocol handshake over LoRa (currently relies on app-level encryption)
- **OTA updates** — Add over-the-air firmware update capability
- **Channel hopping** — Frequency hopping for better interference resistance
