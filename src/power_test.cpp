// Power and Pin Test for AirClick
// Test ESP8266 GPIO functionality and power delivery

#include <Arduino.h>

// Test pins
#define TEST_VCC_PIN 12  // Use GPIO12 as test VCC output
#define TEST_GND_PIN 13  // Use GPIO13 as test GND output
#define SDA_PIN 4        // GPIO4 (D2)
#define SCL_PIN 5        // GPIO5 (D1)

void setup() {
  Serial.begin(115200);
  Serial.println("\n\n=== AirClick Power & Pin Test ===");
  Serial.println("Testing ESP8266 GPIO functionality");
  Serial.println("===================================\n");

  // Set pins as outputs
  pinMode(TEST_VCC_PIN, OUTPUT);
  pinMode(TEST_GND_PIN, OUTPUT);
  pinMode(SDA_PIN, OUTPUT);
  pinMode(SCL_PIN, OUTPUT);

  Serial.println("GPIO Configuration:");
  Serial.printf("TEST_VCC_PIN (GPIO%d): OUTPUT\n", TEST_VCC_PIN);
  Serial.printf("TEST_GND_PIN (GPIO%d): OUTPUT\n", TEST_GND_PIN);
  Serial.printf("SDA_PIN (GPIO%d): OUTPUT\n", SDA_PIN);
  Serial.printf("SCL_PIN (GPIO%d): OUTPUT\n", SCL_PIN);
  Serial.println();

  // Test 1: Set TEST_GND_PIN LOW (GND)
  Serial.println("=== Test 1: Setting TEST_GND_PIN to LOW ===");
  digitalWrite(TEST_GND_PIN, LOW);
  Serial.println("✅ TEST_GND_PIN set to LOW (GND)");

  // Test 2: Set TEST_VCC_PIN HIGH (3.3V)
  Serial.println("=== Test 2: Setting TEST_VCC_PIN to HIGH ===");
  digitalWrite(TEST_VCC_PIN, HIGH);
  Serial.println("✅ TEST_VCC_PIN set to HIGH (3.3V)");
  Serial.println("🔍 Check multimeter between GPIO12 and GPIO13 - should read ~3.3V");

  delay(2000);

  // Test 3: Test I2C pins
  Serial.println("\n=== Test 3: I2C Pin Testing ===");
  Serial.println("Setting SDA and SCL to test patterns...");

  // Set SDA HIGH, SCL LOW
  digitalWrite(SDA_PIN, HIGH);
  digitalWrite(SCL_PIN, LOW);
  Serial.println("SDA: HIGH, SCL: LOW");
  Serial.println("🔍 Check multimeter: SDA (GPIO4) should be ~3.3V, SCL (GPIO5) should be 0V");
  delay(2000);

  // Set SDA LOW, SCL HIGH
  digitalWrite(SDA_PIN, LOW);
  digitalWrite(SCL_PIN, HIGH);
  Serial.println("SDA: LOW, SCL: HIGH");
  Serial.println("🔍 Check multimeter: SDA (GPIO4) should be 0V, SCL (GPIO5) should be ~3.3V");
  delay(2000);

  // Set both HIGH
  digitalWrite(SDA_PIN, HIGH);
  digitalWrite(SCL_PIN, HIGH);
  Serial.println("SDA: HIGH, SCL: HIGH");
  Serial.println("🔍 Check multimeter: Both SDA and SCL should be ~3.3V");
  delay(2000);

  Serial.println("\n=== Power Test Complete ===");
  Serial.println("Instructions:");
  Serial.println("1. Connect multimeter between TEST_VCC_PIN (GPIO12) and TEST_GND_PIN (GPIO13)");
  Serial.println("2. Should read approximately 3.3V");
  Serial.println("3. If no voltage, ESP8266 GPIO may have issues");
  Serial.println("4. If voltage present, connect MPU6050 VCC to GPIO12 and GND to GPIO13");
  Serial.println("5. Run MPU6050 test again");
}

void loop() {
  // Continuous voltage test
  static unsigned long lastToggle = 0;
  static bool ledState = false;

  if (millis() - lastToggle > 1000) {
    ledState = !ledState;
    digitalWrite(TEST_VCC_PIN, ledState ? HIGH : LOW);
    Serial.printf("Voltage Test - GPIO12: %s (%d)\n",
                  ledState ? "HIGH" : "LOW",
                  ledState ? 1 : 0);
    lastToggle = millis();
  }

  delay(100);
}

