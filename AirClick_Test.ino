// AirClick - ESP32 MPU6050 Connection Test
// Tests I2C communication with MPU6050 sensor
// SDA = GPIO 2 (D2), SCL = GPIO 1 (D1)

#include <Wire.h>
#include <MPU6050.h>

// MPU6050 object
MPU6050 mpu;

// I2C pins for ESP32
#define SDA_PIN 2  // D2
#define SCL_PIN 1  // D1

// MPU6050 I2C address (default: 0x68)
#define MPU6050_ADDR 0x68

void setup() {
  // Initialize serial communication
  Serial.begin(115200);
  Serial.println("\n\n=== AirClick Hardware Test ===");
  Serial.println("Testing ESP32-MPU6050 I2C Connection");
  Serial.println("SDA: GPIO 2 (D2), SCL: GPIO 1 (D1)");
  Serial.println("================================\n");

  // Initialize I2C with custom pins
  Wire.begin(SDA_PIN, SCL_PIN);
  Serial.println("I2C initialized with custom pins");

  // Test I2C bus
  testI2CBus();

  // Initialize MPU6050
  Serial.println("\nInitializing MPU6050...");
  mpu.initialize();

  // Verify connection
  Serial.println("Testing MPU6050 connection...");
  bool mpuConnected = mpu.testConnection();

  if (mpuConnected) {
    Serial.println("✅ SUCCESS: MPU6050 connected successfully!");
    Serial.println("MPU6050 address: 0x68");

    // Get device information
    Serial.println("\n=== MPU6050 Device Info ===");
    Serial.print("Device ID: 0x");
    Serial.println(mpu.getDeviceID(), HEX);
    Serial.print("Full Scale Gyro Range: ±");
    Serial.print(mpu.getFullScaleGyroRange());
    Serial.println("°/s");
    Serial.print("Full Scale Accel Range: ±");
    Serial.print(mpu.getFullScaleAccelRange());
    Serial.println("g");

    // Test sensor readings
    testSensorReadings();

  } else {
    Serial.println("❌ FAILED: MPU6050 connection failed!");
    Serial.println("Possible issues:");
    Serial.println("- Check wiring (SDA=D2, SCL=D1)");
    Serial.println("- Verify MPU6050 power connections");
    Serial.println("- Check I2C address (should be 0x68)");
    Serial.println("- Test with I2C scanner");
  }

  Serial.println("\n=== Hardware Test Complete ===");
}

void loop() {
  // Continuous sensor reading test
  if (mpu.testConnection()) {
    // Read accelerometer and gyroscope data
    int16_t ax, ay, az, gx, gy, gz;

    mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

    // Display sensor data
    Serial.println("\n=== Live Sensor Data ===");
    Serial.print("Accel X: "); Serial.print(ax);
    Serial.print(" | Y: "); Serial.print(ay);
    Serial.print(" | Z: "); Serial.println(az);

    Serial.print("Gyro  X: "); Serial.print(gx);
    Serial.print(" | Y: "); Serial.print(gy);
    Serial.print(" | Z: "); Serial.println(gz);

    // Calculate tilt angles (basic)
    float accelX = ax / 16384.0; // Convert to g (for ±2g range)
    float accelY = ay / 16384.0;
    float accelZ = az / 16384.0;

    float tiltX = atan2(accelY, accelZ) * 180.0 / PI;
    float tiltY = atan2(-accelX, sqrt(accelY*accelY + accelZ*accelZ)) * 180.0 / PI;

    Serial.print("Tilt X: "); Serial.print(tiltX, 1); Serial.print("°");
    Serial.print(" | Y: "); Serial.print(tiltY, 1); Serial.println("°");

  } else {
    Serial.println("❌ MPU6050 connection lost!");
  }

  delay(1000); // Update every second
}

void testI2CBus() {
  Serial.println("\n=== I2C Bus Scan ===");

  byte error, address;
  int deviceCount = 0;

  Serial.println("Scanning I2C bus...");

  for(address = 1; address < 127; address++) {
    Wire.beginTransmission(address);
    error = Wire.endTransmission();

    if (error == 0) {
      Serial.print("📍 Device found at 0x");
      if (address < 16) Serial.print("0");
      Serial.print(address, HEX);
      Serial.println();

      if (address == MPU6050_ADDR) {
        Serial.println("   ↑ This is the MPU6050!");
      }
      deviceCount++;
    }
  }

  if (deviceCount == 0) {
    Serial.println("❌ No I2C devices found!");
    Serial.println("Check wiring and power connections");
  } else {
    Serial.print("✅ Found ");
    Serial.print(deviceCount);
    Serial.println(" device(s) on I2C bus");
  }
}

void testSensorReadings() {
  Serial.println("\n=== Sensor Reading Test ===");

  // Read a few samples to verify data
  for (int i = 0; i < 3; i++) {
    int16_t ax, ay, az, gx, gy, gz;
    mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

    Serial.print("Sample "); Serial.print(i+1); Serial.println(":");
    Serial.print("  Accel: "); Serial.print(ax); Serial.print(", "); Serial.print(ay); Serial.print(", "); Serial.println(az);
    Serial.print("  Gyro:  "); Serial.print(gx); Serial.print(", "); Serial.print(gy); Serial.print(", "); Serial.println(gz);
    Serial.println();

    delay(100);
  }

  Serial.println("✅ Sensor reading test completed");
}
