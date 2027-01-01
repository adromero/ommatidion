# Hardware notes

- ESP32-S3, 16 MB flash, 8 MB PSRAM, native USB
- Buttons: POWER upper left (1 s on, 6 s off), BOOT lower left (GPIO0), RST right side between USB-C and SD
- Display: CO5300 AMOLED 410x502, QSPI. D0-D3 = 38, 39, 42, 45; SCK 40; CS 41; RST 37; TE 6
- Display power: AXP2101 ALDO2 (3.3 V), shared with touch. Enable through XL9555 pin 7
- I2C: SDA 3, SCL 2. Touch 0x1A, expander 0x20, BHI260AP 0x28, AXP2101 0x34, PCF85063 0x51, DRV2605 0x5A
- SPI (LoRa and SD): SCK 35, MISO 33, MOSI 34. LoRa CS 36, RST 47, BUSY 48, IRQ 14. SD CS 21
- GNSS: RX 44, TX 43

## Learned the hard way
- Panel: pulse GPIO37 at start, then wait 120 ms after sleep-out before display-on. Without a reset it can stay black.
- Panel pulse (TE) works only while the panel is awake.
- Touch chip never reports a lift. Reports come at most 20 ms apart while touching, so a lift is assumed after 30 ms.
- Motion sensor: load its firmware at 1 MHz only on the first start. Every later start needs 400 kHz. At 1 MHz it stops answering after several seconds of normal use.
- Motion sensor firmware has no any-motion trigger, so raise to wake polls it.
- SD card and LoRa chip share wires. With the LoRa chip unpowered, about 7 % of card reads fail at 20 MHz. Power it while the card is in use.
- The battery gauge has no current reading, and its percentage is not usable: it stayed still for hours, and once showed 0 at 3.97 V. `gauge.c` works the level out from the voltage.
- LoRa antenna switch (XL9555 pin 11): high is the built-in antenna. Measured 8 to 10 dB stronger than low on 870 to 892 MHz cell signals.
- GNSS sends each second's position first and the satellites after it. Read the whole burst before sleeping.
