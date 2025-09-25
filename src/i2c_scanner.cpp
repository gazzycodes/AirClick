// Basic I2C Scanner for AirClick
// Tests I2C bus without MPU6050 library dependencies

#include <Wire.h>

// I2C pins for ESP8266
#define SDA_PIN 4  // GPIO4 (D2)
#define SCL_PIN 5  // GPIO5 (D1)

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n\n=== AirClick Basic I2C Scanner ===");
  Serial.println("Testing I2C bus communication");
  Serial.printf("SDA: GPIO%d, SCL: GPIO%d\n", SDA_PIN, SCL_PIN);
  Serial.println("=================================\n");

  // Initialize I2C with explicit pins
  Serial.println("Initializing I2C bus...");
  Wire.begin(SDA_PIN, SCL_PIN);
  Serial.println("✅ I2C initialized");

  // Test I2C bus by scanning all addresses
  scanI2CBus();

  Serial.println("\n=== I2C Scan Complete ===");
  Serial.println("If no devices found, check:");
  Serial.println("- Wiring connections");
  Serial.println("- Power to I2C devices");
  Serial.println("- Pull-up resistors on SDA/SCL (4.7kΩ recommended)");
}

void loop() {
  // Continuous scanning every 5 seconds
  delay(5000);
  Serial.println("\n--- Continuous I2C Scan ---");
  scanI2CBus();
}

void scanI2CBus() {
  byte error, address;
  int deviceCount = 0;

  Serial.println("Scanning I2C addresses 1-127...");

  for(address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();

    if (error == 0) {
      Serial.printf("📍 Device found at 0x%02X", address);
      if (address < 16) Serial.print(" ");

      // Check if it's a known device
      if (address == 0x68) {
        Serial.print(" ← MPU6050 default address!");
      } else if (address == 0x69) {
        Serial.print(" ← MPU6050 alternative address!");
      } else if (address >= 0x50 && address <= 0x57) {
        Serial.print(" ← EEPROM!");
      } else if (address >= 0x20 && address <= 0x27) {
        Serial.print(" ← I/O Expander!");
      }

      Serial.println();
      deviceCount++;
    }
    else if (error == 4) {
      Serial.printf("❌ Unknown error at 0x%02X\n", address);
    }
  }

  Serial.printf("\nScan complete: %d device(s) found\n", deviceCount);

  if (deviceCount == 0) {
    Serial.println("⚠️  No I2C devices detected!");
    Serial.println("Possible causes:");
    Serial.println("- No power to I2C devices");
    Serial.println("- Wiring issues (SDA/SCL connections)");
    Serial.println("- Missing pull-up resistors");
    Serial.println("- I2C device addresses incorrect");
  }
}

