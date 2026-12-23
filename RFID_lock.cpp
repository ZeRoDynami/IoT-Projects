#include <Arduino.h>
#include <MFRC522.h>   // Library for RFID module
#include <Servo.h>     // Library for servo motor
#include <EEPROM.h>
#include <string.h>

#define SS_PIN 10       // Define the slave select pin for the RFID module
#define RST_PIN 9       // Define the reset pin for the RFID module
#define LED_PIN 13      // Define the pin for the status LED
#define SERVO_PIN 7     // Define the pin for the servo motor
#define PROVISION_PIN 8 // LOW: physical write-enable for UID provisioning

MFRC522 mfrc522(SS_PIN, RST_PIN);  // Create an instance of the RFID module
Servo servo;                       // Create an instance of the servo motor

#define AUTH_UID_SIZE_ADDR 0
#define AUTH_UID_ADDR 1
#define AUTH_SECRET_ADDR 11
#define AUTH_KEY_ADDR 27
#define AUTH_UID_MARKER_ADDR 33
#define AUTH_UID_MARKER 0xA5
#define AUTH_SECRET_SIZE 16
#define AUTH_KEY_SIZE 6
#define AUTH_SECTOR_TRAILER_BLOCK 7
#define AUTH_DATA_BLOCK 4

void provisionAuthorizedCard() {
  byte authorizedSize = EEPROM.read(AUTH_UID_SIZE_ADDR);
  if (EEPROM.read(AUTH_UID_MARKER_ADDR) != AUTH_UID_MARKER ||
      authorizedSize < 4 || authorizedSize > 10) {
    Serial.println("No authorized card configured.");
    Serial.println("Set the provisioning jumper to enable secure card configuration.");
  } else {
    Serial.println("Authorized secure card loaded.");
  }
}

bool parseHexBytes(const String &text, byte output[], byte expectedSize) {
  if (text.length() != expectedSize * 2) {
    return false;
  }

  for (byte i = 0; i < expectedSize; i++) {
    char hex[] = {text.charAt(i * 2), text.charAt(i * 2 + 1), '\0'};
    if (!isxdigit(hex[0]) || !isxdigit(hex[1])) {
      return false;
    }
    output[i] = (byte)strtoul(hex, NULL, 16);
  }
  return true;
}

void processProvisioningCommand() {
  if (digitalRead(PROVISION_PIN) != LOW) {
    return;
  }

  if (!Serial.available()) {
    return;
  }

  String command = Serial.readStringUntil('\n');
  command.trim();
  if (!command.startsWith("P ")) {
    return;
  }

  int uidSeparator = command.indexOf(' ', 2);
  int keySeparator = uidSeparator < 0 ? -1 : command.indexOf(' ', uidSeparator + 1);
  if (keySeparator < 0) {
    Serial.println("Invalid provisioning command.");
    return;
  }

  String uidText = command.substring(2, uidSeparator);
  String keyText = command.substring(uidSeparator + 1, keySeparator);
  String secretText = command.substring(keySeparator + 1);
  secretText.trim();

  if (uidText.length() < 8 || uidText.length() > 20 ||
      uidText.length() % 2 != 0) {
    Serial.println("Invalid UID; provision 4-10 bytes.");
    return;
  }

  byte uid[10];
  byte uidSize = uidText.length() / 2;
  byte key[AUTH_KEY_SIZE];
  byte secret[AUTH_SECRET_SIZE];
  if (!parseHexBytes(uidText, uid, uidSize) ||
      !parseHexBytes(keyText, key, AUTH_KEY_SIZE) ||
      !parseHexBytes(secretText, secret, AUTH_SECRET_SIZE)) {
    Serial.println("Invalid UID, key, or secret.");
    return;
  }

  if (!mfrc522.PICC_IsNewCardPresent() ||
      !mfrc522.PICC_ReadCardSerial()) {
    Serial.println("Present the card to provision.");
    return;
  }
  if (mfrc522.uid.size != uidSize) {
    Serial.println("Presented card UID does not match provisioning UID.");
    mfrc522.PICC_HaltA();
    return;
  }
  for (byte i = 0; i < uidSize; i++) {
    if (mfrc522.uid.uidByte[i] != uid[i]) {
      Serial.println("Presented card UID does not match provisioning UID.");
      mfrc522.PICC_HaltA();
      return;
    }
  }

  MFRC522::MIFARE_Key sectorKey;
  memcpy(sectorKey.keyByte, key, AUTH_KEY_SIZE);
  MFRC522::StatusCode status =
    mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A,
                             AUTH_SECTOR_TRAILER_BLOCK,
                             &sectorKey,
                             &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    Serial.println("Card sector authentication failed.");
    mfrc522.PICC_HaltA();
    return;
  }

  status = mfrc522.MIFARE_Write(AUTH_DATA_BLOCK, secret, AUTH_SECRET_SIZE);
  if (status != MFRC522::STATUS_OK) {
    Serial.println("Could not write card secret.");
    mfrc522.PCD_StopCrypto1();
    mfrc522.PICC_HaltA();
    return;
  }

  byte verifiedSecret[18];
  byte verifiedSize = sizeof(verifiedSecret);
  status = mfrc522.MIFARE_Read(AUTH_DATA_BLOCK, verifiedSecret, &verifiedSize);
  if (status != MFRC522::STATUS_OK ||
      verifiedSize < AUTH_SECRET_SIZE ||
      memcmp(verifiedSecret, secret, AUTH_SECRET_SIZE) != 0) {
    Serial.println("Card secret verification failed.");
    mfrc522.PCD_StopCrypto1();
    mfrc522.PICC_HaltA();
    return;
  }

  mfrc522.PCD_StopCrypto1();
  mfrc522.PICC_HaltA();

  EEPROM.update(AUTH_UID_MARKER_ADDR, 0);
  for (byte i = 0; i < uidSize; i++) {
    EEPROM.update(AUTH_UID_ADDR + i, uid[i]);
  }
  for (byte i = 0; i < AUTH_SECRET_SIZE; i++) {
    EEPROM.update(AUTH_SECRET_ADDR + i, secret[i]);
  }
  for (byte i = 0; i < AUTH_KEY_SIZE; i++) {
    EEPROM.update(AUTH_KEY_ADDR + i, key[i]);
  }
  EEPROM.update(AUTH_UID_SIZE_ADDR, uidSize);
  EEPROM.update(AUTH_UID_MARKER_ADDR, AUTH_UID_MARKER);
  Serial.println("Authorized secure card configured.");
}

void setup() {
  Serial.begin(9600);               // Initialize serial communication
  SPI.begin();                      // Initialize SPI communication
  mfrc522.PCD_Init();               // Initialize RFID module
  servo.attach(SERVO_PIN);          // Attach the servo motor to the specified pin
  pinMode(LED_PIN, OUTPUT);          // Set the LED pin as an output
  pinMode(PROVISION_PIN, INPUT_PULLUP);
  lockDoor();                       // Start in fail-closed state
  provisionAuthorizedCard();
}

void loop() {
  processProvisioningCommand();

  // Look for new RFID cards
  if (mfrc522.PICC_IsNewCardPresent() && mfrc522.PICC_ReadCardSerial()) {
    // Print UID (unique identifier) of the card/tag
    Serial.print("Card UID: ");
    for (byte i = 0; i < mfrc522.uid.size; i++) {
      Serial.print(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " ");
      Serial.print(mfrc522.uid.uidByte[i], HEX);
    }
    Serial.println();

    // Check if the card is authorized (replace this with your own authorized card UID)
    if (isAuthorizedCard(mfrc522.uid.uidByte)) {
      Serial.println("Access granted!");
      unlockDoor();  // Unlock the door
      delay(5000);   // Keep the door unlocked for 5 seconds (adjust as needed)
      lockDoor();    // Lock the door
    } else {
      Serial.println("Access denied!");
    }

    // Halt the RFID module to avoid reading the same card multiple times
    mfrc522.PICC_HaltA();
  }
}

bool isAuthorizedCard(byte cardUID[]) {
  byte authorizedSize = EEPROM.read(AUTH_UID_SIZE_ADDR);
  if (EEPROM.read(AUTH_UID_MARKER_ADDR) != AUTH_UID_MARKER ||
      authorizedSize < 4 || authorizedSize > 10) {
    return false;
  }

  if (mfrc522.uid.size != authorizedSize) {
    return false;
  }

  for (byte i = 0; i < authorizedSize; i++) {
    if (cardUID[i] != EEPROM.read(AUTH_UID_ADDR + i)) {
      return false;
    }
  }

  MFRC522::MIFARE_Key sectorKey;
  for (byte i = 0; i < AUTH_KEY_SIZE; i++) {
    sectorKey.keyByte[i] = EEPROM.read(AUTH_KEY_ADDR + i);
  }

  MFRC522::StatusCode status =
    mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A,
                             AUTH_SECTOR_TRAILER_BLOCK,
                             &sectorKey,
                             &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    mfrc522.PCD_StopCrypto1();
    return false;
  }

  byte storedSecret[18];
  byte storedSize = sizeof(storedSecret);
  status = mfrc522.MIFARE_Read(AUTH_DATA_BLOCK, storedSecret, &storedSize);
  mfrc522.PCD_StopCrypto1();
  if (status != MFRC522::STATUS_OK ||
      storedSize < AUTH_SECRET_SIZE) {
    return false;
  }

  for (byte i = 0; i < AUTH_SECRET_SIZE; i++) {
    if (storedSecret[i] != EEPROM.read(AUTH_SECRET_ADDR + i)) {
      return false;
    }
  }
  return true;
}

void unlockDoor() {
  servo.write(90);       // Open the door (adjust the angle as needed)
  digitalWrite(LED_PIN, HIGH);  // Turn on the status LED
}

void lockDoor() {
  servo.write(0);        // Close the door (adjust the angle as needed)
  digitalWrite(LED_PIN, LOW);   // Turn off the status LED
}
