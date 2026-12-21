# ESP32 Alarm System - Hardware Design Guide

## Overview

This document describes the hardware connections and schematics for the ESP32 Alarm System.

## Supported ESP32 Variants

| Variant | Module | Flash | PSRAM | Notes |
|---------|--------|-------|-------|-------|
| ESP32-WROOM-32 | 4/8/16MB | 0/2/8MB | Dual core, BT/WiFi |
| ESP32-WROVER | 4/8/16MB | 2/8MB | Dual core, BT/WiFi, PSRAM |
| ESP32-S2-WROOM | 4MB | 0 | Single core, USB OTG |
| ESP32-S3-WROOM | 4/8/16MB | 0/2/8/16MB | Dual core, USB OTG, BT 5 |
| ESP32-C6-WROOM | 4/8/16MB | 512KB | RISC-V, Zigbee/Thread |
| ESP32-H2-WROOM | 4MB | 320KB | RISC-V, Zigbee/Thread, no WiFi |
| ESP32-P4 | Ext | 16/32MB | Dual RISC-V, no WiFi, 2x ETH |

## Pin Mapping (Default ESP32-WROOM)

### Core Pins (Non-Configurable)

| Function | GPIO | Notes |
|----------|------|-------|
| Siren Output | 2 | LEDC PWM, hardware-pinned |
| Wiegand D0 | 34 | Input only, interrupt |
| Wiegand D1 | 35 | Input only, interrupt |
| CAN TX | 5 | TWAI controller |
| CAN RX | 4 | TWAI controller |
| RS-485 TX | 17 | UART1 |
| RS-485 RX | 16 | UART1 |
| RS-485 DE/RE | 18 | GPIO output |
| RF CS | 15 | SPI CS for CC1101 |
| RF GDO0 | 27 | Interrupt from CC1101 |
| Expansor SPI CLK | 18 | Shared VSPI |
| Expansor SPI MISO | 19 | Shared VSPI |
| Expansor SPI MOSI | 23 | Shared VSPI |
| RTC SPI CS | 5 | For DS3234/PCF2129 |
| RTC I2C SDA | 21 | For DS3231 |
| RTC I2C SCL | 22 | For DS3231 |
| Ethernet MDC | 23 | LAN8720 |
| Ethernet MDIO | 18 | LAN8720 |
| Mains Detect | -1 | Use ADC on expansor |

### Board Variants

Define `BOARD_VARIANT_FORTIS_V1` or `BOARD_VARIANT_FORTIS_V2` in CMakeLists.txt for custom PCBs.

## Expansor Modules

### MCP23S17 (16 GPIO Expansor)

```
ESP32          MCP23S17
────────────────────────
SPI CLK (18)  → SCK (12)
SPI MOSI (23) → SI (13)
SPI MISO (19) ← SO (14)
GPIO (CS)     → CS (11)
3.3V          → VDD (18)
GND           → VSS (9)
              → A0,A1,A2 (15,16,17) = Address 0-7
              → RESET (10) = 3.3V or GPIO
GPB0-GPB7     → Zone inputs 1-8 (with EOL)
GPA0-GPA7     → Zone inputs 9-16 or Relay outputs
```

**EOL Wiring for Zone Input:**
```
3.3V ── 4k7 (pullup) ── ADC_IN ── 4k7 (EOL) ── GND
                    │
                MCP23S17 GPx (configured as ADC via MCP3008)
```

Actually, MCP23S17 is digital only. For EOL, use MCP3008 ADC expansor.

### MCP3008/MCP3208 (8-Channel ADC Expansor)

```
ESP32          MCP3008
────────────────────────
SPI CLK (18)  → CLK (13)
SPI MOSI (23) → DIN (11)
SPI MISO (19) ← DOUT (12)
GPIO (CS)     → CS/SHDN (10)
3.3V          → VDD (16), VREF (15)
GND           → VSS (9), AGND (14)
CH0-CH7       → Zone EOL circuits
```

**EOL Circuit per Channel (Single EOL):**
```
3.3V ── R_pullup (4k7) ── CHx ── R_EOL (4k7) ── GND
                              │
                         Sensor (NC contact)
                              │
                             GND (when closed)
```

**DEOL Circuit (Two Resistors):**
```
3.3V ── R_pullup (4k7) ── CHx ── R1 (2k2) ──┬── R2 (2k2) ── GND
                                           │
                                      Sensor (at R2 junction)
                                           │
                                          GND (when closed)
```

### MAX31855 (Thermocouple for Fire Sensors)

```
ESP32          MAX31855
────────────────────────
SPI CLK       → SCK (2)
SPI MISO      ← SO (1)
GPIO (CS)     → CS (3)
3.3V          → VCC (4)
GND           → GND (5)
              → T+, T- = Thermocouple
```

## RTC Modules

### DS3231 (I2C)

```
ESP32          DS3231
────────────────────────
I2C SDA (21)  → SDA
I2C SCL (22)  → SCL
3.3V          → VCC
GND           → GND
              → 32K (32kHz output)
              → SQW (Square wave/alarms)
              → BAT (Backup battery 3V coin cell)
```

### DS3234 (SPI)

```
ESP32          DS3234
────────────────────────
SPI CLK       → SCLK (2)
SPI MOSI      → MOSI (3)
SPI MISO      ← MISO (1)
GPIO (CS)     → CE (4)
3.3V          → VCC (8)
GND           → GND (5,6)
              → 32K (7) = 32kHz output
              → SQW (9) = Square wave
              → VBAT (10) = Backup battery
```

### PCF2129 (SPI)

```
ESP32          PCF2129
────────────────────────
SPI CLK       → SCLK (2)
SPI MOSI      → MOSI (3)
SPI MISO      ← MISO (1)
GPIO (CS)     → CE (4)
3.3V          → VDD (8)
GND           → VSS (5)
              → CLKOE (6) = 32kHz output enable
              → CLKOUT (7) = 32kHz output
              → VBAT (10) = Backup battery
```

## Communication Interfaces

### CAN Bus (TWAI)

```
ESP32          CAN Transceiver (MCP2551/SN65HVD230)
──────────────────────────────────────────────────
GPIO 5 (TX)   → TXD
GPIO 4 (RX)   ← RXD
GPIO (Term)   → RS (Termination control, optional)
3.3V          → VDD
GND           → GND
              → CANH, CANL = Bus lines
              → 120Ω termination at each end
```

### RS-485 (Modbus RTU)

```
ESP32          MAX485/SN65HVD7x
────────────────────────────────────────────
UART1 TX (17) → DI (Driver Input)
UART1 RX (16) ← RO (Receiver Output)
GPIO 18 (DE/RE) → DE, RE (tied together)
3.3V          → VCC
GND           → GND
              → A, B = Bus lines (twisted pair)
              → 120Ω termination at ends
```

### RF 433/868 MHz (CC1101)

```
ESP32          CC1101
────────────────────────
SPI CLK (18)  → SCK
SPI MOSI (23) → MOSI
SPI MISO (19) ← MISO
GPIO 15 (CS)  → CSN
GPIO 27 (GDO0) → GDO0 (Interrupt)
GPIO (GDO2)   → GDO2 (Optional)
3.3V          → VDD
GND           → GND
              → ANT = Antenna (1/4 wave: 16.5cm @ 433MHz, 8.2cm @ 868MHz)
              → GDO0 = Packet received interrupt
```

### Wiegand Interface

```
ESP32          Wiegand Reader
────────────────────────────────
GPIO 34 (D0)  ← D0 (Data 0)
GPIO 35 (D1)  ← D1 (Data 1)
3.3V          → VCC (if 3.3V reader)
GND           → GND
              → LED/Beeper control (optional)
```

**Wiegand Timing:**
- Pulse width: ~100μs
- Inter-bit gap: ~1ms
- Card gap: ~50ms

## Power Supply

### Main Power (12V/24V Battery Backup)

```
Mains 220V AC
     │
  ┌──┴──┐
  │ PSU │ 12V/2A or 24V/1A
  └──┬──┘
     │
  ┌──┴──┐
  │Bat. │ 12V 7Ah SLA or 24V 3.5Ah
  │ Chg.│
  └──┬──┘
     │
  ┌──┴──────────┐
  │             │
  ▼             ▼
12V/24V      5V Buck
Distribution  Converter
  │             │
  ▼             ▼
Siren/       ESP32 + 
Relays       Expansors
```

### Mains Monitoring

**Option 1: Optocoupler (Recommended)**
```
Mains 220V ── 100k/1W ── Optocoupler LED ── 100k/1W ── Mains
                              │
                    3.3V ── 4k7 ── Collector ── GPIO (Input w/ pullup)
                              │
                             Emitter ── GND
```

**Option 2: Voltage Divider on ADC**
```
12V Battery ── 100k ── ADC_CH ── 10k ── GND
                   │
              (3.3V max at ADC)
```

### Battery Voltage Monitoring

```
12V Battery ── 100k ── ADC_CH ── 10k ── GND
                  (Divider ratio = 11x)
                  
ADC Reading: 0-3.3V = 0-36.3V battery
```

### Siren Driver

```
ESP32 GPIO 2 ──► MOSFET Gate (IRLZ44N or similar)
                    │
         12V ──────┼──► Siren + 
                    │
                   Source ── GND
                   
Flyback diode across siren (1N4007)
Optional: Current sense resistor + ADC for tamper detection
```

## Ethernet (LAN8720)

```
ESP32          LAN8720
────────────────────────
GPIO 21 (MDC)  → MDC
GPIO 22 (MDIO) ← MDIO
GPIO 0 (CLK)   ← nINT/REFCLK (50MHz out from LAN8720)
GPIO 23 (TXD0) → TXD0
GPIO 22 (TXD1) → TXD1
GPIO 18 (RXD0) ← RXD0
GPIO 19 (RXD1) ← RXD1
GPIO 17 (CRS)  ← CRS_DV
3.3V           → VDDIO, VDDA
GND            → GND
                → LED0, LED1 (Link/Activity)
                → RXER (optional)
                → 25MHz crystal or use ESP32 clock out
```

## Enclosure Considerations

- **Tamper Switch**: NC switch on enclosure lid → dedicated zone (24H type)
- **Grounding**: Metal enclosure connected to earth ground
- **EMC**: Ferrite beads on all external cables
- **Surge Protection**: TVS diodes on all external inputs
- **Battery**: Secure mounting, ventilation for SLA

## Bill of Materials (Typical Small System)

| Component | Qty | Part Number | Notes |
|-----------|-----|-------------|-------|
| ESP32 DevKitC | 1 | ESP32-WROOM-32 | Or custom PCB |
| MCP3008 | 1-4 | MCP3008-I/P | 8-ch ADC per 8 zones |
| MCP23S17 | 1-2 | MCP23S17-E/SP | For relays/digital zones |
| DS3231 | 1 | DS3231MZ+ | I2C RTC with battery |
| LAN8720 | 1 | LAN8720A-CP-TR | Ethernet PHY |
| CC1101 | 1 | CC1101 | RF module (optional) |
| MAX485 | 1 | MAX485ESA | RS-485 (optional) |
| Siren | 1 | 12V 100dB | Piezo or speaker |
| Battery | 1 | 12V 7Ah SLA | Backup power |
| PSU | 1 | 12V 2A | Mean Well or similar |
| Enclosure | 1 | IP66 box | With tamper switch |

## Wiring Best Practices

1. **Twisted Pair**: Use for RS-485, CAN, Wiegand
2. **Shielding**: Shielded cable for long runs (>10m)
3. **Separation**: Keep sensor wiring away from mains/siren
4. **Labeling**: Label all wires at both ends
5. **Testing**: Verify EOL resistance at panel before connecting sensors
6. **Documentation**: Record zone wiring in installation log