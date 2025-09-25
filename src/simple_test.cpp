// Simple AirClick MPU6050 Test
// Basic connection test without complex I2C scanning

#include <Wire.h>
#include <MPU6050.h>

// MPU6050 object
MPU6050 mpu;

// I2C pins for ESP8266
#define SDA_PIN 4  // GPIO4 (D2) - MPU SDA
#define SCL_PIN 5  // GPIO5 (D1) - MPU SCL

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("\n\n=== Simple AirClick MPU6050 Test ===");
  Serial.println("Basic sensor test - ESP8266 + MPU6050");
  Serial.printf("SDA: GPIO%d (D2), SCL: GPIO%d (D1)\n", SDA_PIN, SCL_PIN);
  Serial.println("=====================================\n");

  // Initialize I2C
  Serial.println("Initializing I2C bus...");
  Wire.begin(SDA_PIN, SCL_PIN);
  Serial.println("✅ I2C initialized");

  // Initialize MPU6050
  Serial.println("Initializing MPU6050...");
  mpu.initialize();

  // Test connection
  Serial.println("Testing MPU6050 connection...");
  bool connected = mpu.testConnection();

  if (connected) {
    Serial.println("✅ SUCCESS: MPU6050 connected!");
    Serial.println("Device ID: 0x" + String(mpu.getDeviceID(), HEX));
  } else {
    Serial.println("❌ FAILED: MPU6050 not responding");
  }

  Serial.println("\n=== Setup Complete ===");
}

void loop() {
  // Simple sensor reading every 2 seconds
  static unsigned long lastRead = 0;

  if (millis() - lastRead >= 2000) {
    lastRead = millis();

    if (mpu.testConnection()) {
      // Read accelerometer and gyroscope data
      int16_t ax, ay, az, gx, gy, gz;
      mpu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

      Serial.println("\n=== Sensor Data ===");
      Serial.printf("Accel: X=%d, Y=%d, Z=%d\n", ax, ay, az);
      Serial.printf("Gyro:  X=%d, Y=%d, Z=%d\n", gx, gy, gz);

      // Simple tilt calculation
      float tiltX = atan2(ay, az) * 180.0 / PI;
      float tiltY = atan2(-ax, sqrt(ay*ay + az*az)) * 180.0 / PI;

      Serial.printf("Tilt: X=%.1f°, Y=%.1f°\n", tiltX, tiltY);
    } else {
      Serial.println("❌ Sensor not responding");
    }
  }

  // Feed watchdog
  yield();
}

