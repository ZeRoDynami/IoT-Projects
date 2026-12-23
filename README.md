# IoT Projects

Arduino and electronics experiments covering access control, motion sensing,
robotics, and sensor-driven switching. This repository contains working
sketches as well as project notes and build ideas; not every project described
below has source code checked in.

## Projects

| Project | Source | Status |
| --- | --- | --- |
| RFID servo lock | [`RFID_Lock/RFID_Lock.ino`](RFID_Lock/RFID_Lock.ino) | Arduino sketch; experimental |
| PIR motion monitor | [`PIR_Motion/PIR_Motion.ino`](PIR_Motion/PIR_Motion.ino) | Arduino sketch; reports motion over Serial |
| Line-following robot | — | Project notes and media only |
| Light-controlled relay | — | Project notes only |

## RFID servo lock

The RFID example reads a MIFARE Classic card, authenticates sector 1, compares
a 16-byte card secret with the provisioned secret in EEPROM, and operates a
servo only when the configured UID and secret match. It starts with the servo
in the locked position. The status LED is on pin 13.

### Hardware

- Arduino Uno or compatible board
- MFRC522 reader (SPI): SDA/SS to pin 10, RST to pin 9; connect the remaining
  SPI pins to the board's SPI pins
- Servo signal to pin 7
- Provisioning enable: connect pin 8 to GND only while provisioning
- Suitable power for the servo; do not power a high-current servo from the
  Arduino 5 V pin

### Build and provision

Install the **MFRC522** and **Servo** libraries, open the
`RFID_Lock/RFID_Lock.ino` sketch in the Arduino IDE, select the target board
and port, then compile and upload. `SPI` and `EEPROM` are provided by the
Arduino core.

Provisioning requires physical access to the pin-8 jumper and the USB Serial
connection. With the authorized card present, send this line at 9600 baud:

```text
P <UID_HEX> <SECTOR_KEY_A_HEX> <CARD_SECRET_HEX>
```

Use an exact 4-10 byte UID, a 6-byte Key A, and a 16-byte secret, written as
contiguous hexadecimal pairs (no separators within a value). Example format:

```text
P 0123456789ABCDEF FFFFFFFFFFFF 00112233445566778899AABBCCDDEEFF
```

The card must already be configured so Key A authenticates sector 1 and can
write data block 4. The sketch verifies the secret after writing it and only
then saves the configuration to EEPROM. Remove the jumper after provisioning.
If the configuration is missing or invalid, the sketch denies access.

### Security limitations

This is a learning example, **not suitable for protecting a real door or
valuable property**. MIFARE Classic uses legacy cryptography and is vulnerable
to practical attacks; matching a UID and sector secret does not provide
modern-grade authentication. The sector key and comparison secret are also
stored in plaintext in the microcontroller's EEPROM, and provisioning data is
sent over serial. Use a modern card/reader with well-reviewed mutual
authentication (for example, an appropriately configured DESFire EV3/AES
system), protected key storage, and a security-reviewed access-control design
for real deployments. The servo position is not a safety-rated lock.

## PIR motion monitor

[`PIR_Motion/PIR_Motion.ino`](PIR_Motion/PIR_Motion.ino) reads a digital PIR
sensor on pin 2 and reports its state once per second over Serial at 9600
baud. Connect the sensor output to pin 2 and use the sensor module's specified
supply voltage and wiring.

## Project notes without source

The repository also includes historical notes and media for a line-following
robot and a light-controlled relay. Their Arduino implementations are not
currently included; the descriptions are project ideas, not instructions for
a tested or deployable build.
