#include <MFRC522.h>   // Library for RFID module
#include <Servo.h>     // Library for servo motor
#include <EEPROM.h>

#define SS_PIN 10       // Define the slave select pin for the RFID module
#define RST_PIN 9       // Define the reset pin for the RFID module
#define LED_PIN 13      // Define the pin for the status LED
#define SERVO_PIN 7     // Define the pin for the servo motor
#define PROVISION_PIN 8 // LOW: physical write-enable for UID provisioning

MFRC522 mfrc522(SS_PIN, RST_PIN);  // Create an instance of the RFID module
Servo servo;                       // Create an instance of the servo motor

#define AUTH_UID_SIZE_ADDR 0
#define AUTH_UID_ADDR 1
#define AUTH_UID_MARKER_ADDR 11
#define AUTH_UID_MARKER 0xA5

void provisionAuthorizedCard() {
  byte authorizedSize = EEPROM.read(AUTH_UID_SIZE_ADDR);
  if (EEPROM.read(AUTH_UID_MARKER_ADDR) != AUTH_UID_MARKER ||
      authorizedSize < 4 || authorizedSize > 10) {
    Serial.println("No authorized card configured.");
    Serial.println("Set the provisioning jumper to enable UID configuration.");
  } else {
    Serial.println("Authorized card UID loaded.");
  }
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

  byte uid[10];
  byte uidSize = 0;
  int start = 2;

  while (start < command.length()) {
    while (start < command.length() && command[start] == ' ') {
      start++;
    }
    if (start >= command.length()) {
      break;
    }

    int next = command.indexOf(' ', start);
    if (next < 0) {
      next = command.length();
    }
    String token = command.substring(start, next);
    if (token.length() != 2) {
      Serial.println("Invalid UID; provisioning cancelled.");
      return;
    }

    char high = token.charAt(0);
    char low = token.charAt(1);
    if (!isxdigit(high) || !isxdigit(low)) {
      Serial.println("Invalid UID; provisioning cancelled.");
      return;
    }

    if (uidSize >= sizeof(uid)) {
      Serial.println("Invalid UID; maximum 10 bytes.");
      return;
    }

    char hex[] = {high, low, '\0'};
    uid[uidSize++] = (byte)strtoul(hex, NULL, 16);
    start = next + 1;
  }

  if (uidSize < 4) {
    Serial.println("Invalid UID; provision at least 4 bytes.");
    return;
  }

  EEPROM.update(AUTH_UID_MARKER_ADDR, 0);
  for (byte i = 0; i < uidSize; i++) {
    EEPROM.update(AUTH_UID_ADDR + i, uid[i]);
  }
  EEPROM.update(AUTH_UID_SIZE_ADDR, uidSize);
  EEPROM.update(AUTH_UID_MARKER_ADDR, AUTH_UID_MARKER);
  Serial.println("Authorized card UID configured.");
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
  return true;       // Card is authorized
}

void unlockDoor() {
  servo.write(90);       // Open the door (adjust the angle as needed)
  digitalWrite(LED_PIN, HIGH);  // Turn on the status LED
}

void lockDoor() {
  servo.write(0);        // Close the door (adjust the angle as needed)
  digitalWrite(LED_PIN, LOW);   // Turn off the status LED
}
