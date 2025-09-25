// MPU6050 Power Test for AirClick
// Tests if MPU6050 gets proper power from ESP8266

#include <Wire.h>

// Power pins for MPU6050
#define MPU_VCC_PIN 12   // GPIO12 will provide 3.3V to MPU6050 VCC
#define MPU_GND_PIN 13   // GPIO13 will provide GND to MPU6050 GND

// I2C pins for ESP8266
#define SDA_PIN 4        // GPIO4 (D2)
#define SCL_PIN 5        // GPIO5 (D1)

// MPU6050 I2C address
#define MPU6050_ADDR 0x68

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n\n=== AirClick MPU6050 Power Test ===");
  Serial.println("Testing MPU6050 power delivery");
  Serial.println("=================================\n");

  // Configure power pins
  pinMode(MPU_VCC_PIN, OUTPUT);
  pinMode(MPU_GND_PIN, OUTPUT);

  Serial.printf("Power Configuration:\n");
  Serial.printf("MPU_VCC_PIN (GPIO%d): OUTPUT → MPU6050 VCC\n", MPU_VCC_PIN);
  Serial.printf("MPU_GND_PIN (GPIO%d): OUTPUT → MPU6050 GND\n", MPU_GND_PIN);
  Serial.println();

  // Step 1: Connect GND first
  Serial.println("Step 1: Connecting GND...");
  digitalWrite(MPU_GND_PIN, LOW);
  Serial.println("✅ MPU_GND_PIN set to LOW (GND connected)");
  delay(500);

  // Step 2: Connect VCC
  Serial.println("Step 2: Connecting VCC...");
  digitalWrite(MPU_VCC_PIN, HIGH);
  Serial.println("✅ MPU_VCC_PIN set to HIGH (3.3V connected)");
  Serial.println("🔍 Check multimeter on MPU6050 VCC pin - should read ~3.3V");
  delay(1000);

  // Step 3: Initialize I2C
  Serial.println("\nStep 3: Initializing I2C bus...");
  Wire.begin(SDA_PIN, SCL_PIN);
  Serial.println("✅ I2C initialized");

  // Step 4: Test I2C communication
  Serial.println("\nStep 4: Testing I2C communication...");
  testMPUConnection();

  Serial.println("\n=== Power Test Complete ===");
  Serial.println("Instructions:");
  Serial.println("1. Connect MPU6050 VCC to ESP8266 GPIO12");
  Serial.println("2. Connect MPU6050 GND to ESP8266 GPIO13");
  Serial.println("3. Connect MPU6050 SDA to ESP8266 GPIO4 (D2)");
  Serial.println("4. Connect MPU6050 SCL to ESP8266 GPIO5 (D1)");
  Serial.println("5. Check multimeter on MPU6050 VCC - should read 3.3V");
  Serial.println("6. If voltage present but no I2C response, MPU6050 may be damaged");
}

void loop() {
  // Continuous power and connection testing
  Serial.println("\n--- Continuous Testing ---");

  // Test voltage (we can't measure it directly, but we can test I2C)
  testMPUConnection();

  delay(3000);
}

void testMPUConnection() {
  // Try to communicate with MPU6050
  Wire.beginTransmission(MPU6050_ADDR);
  byte error = Wire.endTransmission();

  if (error == 0) {
    Serial.println("✅ MPU6050 responded on I2C bus!");
    Serial.printf("   Address: 0x%02X\n", MPU6050_ADDR);

    // Try to read WHO_AM_I register (0x75)
    Wire.beginTransmission(MPU6050_ADDR);
    Wire.write(0x75); // WHO_AM_I register
    Wire.endTransmission(false);

    Wire.requestFrom(MPU6050_ADDR, 1);
    if (Wire.available()) {
      byte whoAmI = Wire.read();
      Serial.printf("   WHO_AM_I register: 0x%02X ", whoAmI);
      if (whoAmI == 0x68 || whoAmI == 0x34) {
        Serial.println("(valid MPU6050 ID)");
      } else {
        Serial.println("(unexpected ID - check MPU6050)");
      }
    }

  } else {
    Serial.printf("❌ No response from MPU6050 (Error: %d)\n", error);
    Serial.println("   Possible causes:");
    Serial.println("   - No power to MPU6050");
    Serial.println("   - Wiring issues");
    Serial.println("   - MPU6050 damaged");
    Serial.println("   - I2C address wrong (try 0x69)");
  }
}

