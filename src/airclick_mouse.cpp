/* -------------------------------------------------
AirClick - Bluetooth MPU6050

I2C pins are configured via macros SDA_PIN / SCL_PIN
(now set to SDA=GPIO32, SCL=GPIO33)
No buttons connected yet - focus on basic functionality
-------------------------------------------------*/

#include <BleMouse.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLEAdvertising.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <esp_sleep.h>

#define SPEED 10
#define HEARTBEAT_LED 2  // Built-in LED on ESP32

// Pointer dynamics (deadzone, smoothing, acceleration)
#define GYRO_DEADZONE 0.050f    // increased deadzone for hand-held stability
#define SPEED_SCALE   10.5f     // slightly slower base speed for accuracy
#define POINTER_ACCEL 1.3f      // gentler acceleration
#define LPF_ALPHA     0.18f     // smoother filtering (lower alpha = smoother)
#define MAX_STEP      40        // clamp per report to avoid jumps

// Gyroscope bias calibration
#define CALIBRATION_SAMPLES 100 // samples for bias calculation
#define CALIBRATION_DELAY   50  // ms between samples

// Optional complementary filter for long-term drift correction
#define USE_COMPLEMENTARY_FILTER true
#define COMP_FILTER_ALPHA    0.98f  // Trust gyro more (0.98), accel less (0.02)

// Scroll mode via right-click hold - Fractional values + rate limiter → discrete ticks
#define SCROLL_HOLD_THRESHOLD   500    // ms to hold button before entering scroll mode
#define SCROLL_BASE_SPEED       1      // minimum scroll speed
#define SCROLL_GAIN_FACTOR      3.0f   // gentler sensitivity (was 8.0f)
#define SCROLL_EXPO_FACTOR      1.2f   // closer to linear (was 1.5f)
#define SCROLL_TILT_DEADZONE    0.08f  // radians - slightly smaller deadzone for responsiveness
#define SCROLL_MAX_SPEED        8      // reduced max for click-by-click feel (was 15)
#define SCROLL_SMOOTHING_ALPHA  0.3f   // low-pass filter for smooth scroll transitions

// Buttons (use internal pullups; connect other side to GND)
#define BTN_LEFT   14
#define BTN_RIGHT  25
#define BTN_MIDDLE 27  // Third button - corrected to match actual wiring

// (Scrolling disabled)

Adafruit_MPU6050 mpu;
BleMouse bleMouse("AirClick", "AirClick", 100);

bool sleepMPU = true;
bool mpuAvailable = false;
long mpuDelayMillis;
unsigned long lastHeartbeat = 0;
unsigned long bootStartMs = 0;

// Gyroscope bias calibration variables
float gyroBiasX = 0.0f;
float gyroBiasY = 0.0f;
float gyroBiasZ = 0.0f;
bool gyroCalibrated = false;

// Complementary filter variables (for drift correction)
float compFilterAngleX = 0.0f;
float compFilterAngleY = 0.0f;
unsigned long lastFilterTime = 0;

// Scroll mode state variables
bool scrollMode = false;
unsigned long rightClickPressTime = 0;
bool rightClickWasPressed = false;
float scrollCenterX = 0.0f;  // neutral tilt angle X (pitch)
float scrollCenterY = 0.0f;  // neutral tilt angle Y (roll)
bool scrollCenterSet = false;

// Scroll smoothing variables
float smoothScrollVertical = 0.0f;

// Multi-mode middle button state variables
enum MiddleButtonState {
  MIDDLE_IDLE,
  MIDDLE_FIRST_TAP,
  MIDDLE_GESTURE_MODE,
  MIDDLE_PRECISION_MODE
};
MiddleButtonState middleState = MIDDLE_IDLE;
unsigned long middleFirstPressTime = 0;
bool middleWasPressed = false;

// Reliable double-tap detection
int tapCount = 0;
unsigned long lastTapTime = 0;

// Pending single tap (prevents unwanted middle click on double-tap + hold)
bool pendingSingleTap = false;
unsigned long singleTapTime = 0;
float gestureCenterX = 0.0f;  // neutral tilt angle X (pitch) for gesture mode  
float gestureCenterY = 0.0f;  // neutral tilt angle Y (roll) for gesture mode
bool gestureCenterSet = false;
bool gestureBackTriggered = false;   // prevent multiple Back triggers per hold
bool gestureForwardTriggered = false; // prevent multiple Forward triggers per hold

// Precision mode state
bool precisionMode = false;
float originalSpeedScale = SPEED_SCALE;
float originalDeadzone = GYRO_DEADZONE;

// Cached tilt for button handlers even if a read fails
float cachedTiltX = 0.0f; // pitch
float cachedTiltY = 0.0f; // roll

// Click stability - prevent cursor jumps during button press/release
unsigned long clickFreezeUntil = 0;
#define CLICK_FREEZE_DURATION 120  // ms to freeze cursor movement after click starts

// Double-click reliability - timing control for natural click feel
unsigned long lastClickReleaseTime = 0;
#define MINIMUM_CLICK_GAP 50  // ms minimum gap between click release and next press

// Small tilt rate limiter (prevents flooding at minimal tilt)
unsigned long lastSmallScrollTime = 0;
#define SMALL_SCROLL_RATE_LIMIT 250  // ms between small scroll steps

// Multi-mode middle button configuration
#define MIDDLE_TAP_THRESHOLD     300    // ms - hold longer than this enters gesture mode
#define MIDDLE_DOUBLE_TAP_WINDOW 400    // ms - window for detecting double tap
#define MIDDLE_QUICK_TAP_THRESHOLD 150  // ms - immediate middle click for very quick taps
#define GESTURE_TILT_THRESHOLD   0.15f  // radians (~8.5°) - threshold for Back/Forward gestures  
#define GESTURE_DEADZONE         0.05f  // radians (~3°) - deadzone to prevent accidental triggers

// Precision mode settings
#define PRECISION_SPEED_SCALE    3.5f   // reduced speed for precision mode (normal is 10.5f)
#define PRECISION_DEADZONE       0.080f // increased deadzone for precision mode (normal is 0.050f)

// Ensure advertising restarts on disconnect (Windows often caches state)
class RestartAdvCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) override {}
  void onDisconnect(BLEServer* pServer) override {
    // Small delay then resume advertising
    delay(200);
    BLEDevice::startAdvertising();
  }
};

// Gyroscope bias calibration function
void calibrateGyroscope() {
  Serial.println("🔧 Starting gyroscope bias calibration...");
  Serial.println("   Keep device perfectly still for 5 seconds!");
  
  float sumX = 0.0f, sumY = 0.0f, sumZ = 0.0f;
  int validSamples = 0;
  
  // LED blink pattern during calibration
  digitalWrite(HEARTBEAT_LED, HIGH);
  
  for (int i = 0; i < CALIBRATION_SAMPLES; i++) {
    sensors_event_t a, g, temp;
    if (mpu.getEvent(&a, &g, &temp)) {
      sumX += g.gyro.x;
      sumY += g.gyro.y;
      sumZ += g.gyro.z;
      validSamples++;
      
      // Visual feedback during calibration
      if (i % 20 == 0) {
        digitalWrite(HEARTBEAT_LED, !digitalRead(HEARTBEAT_LED));
        Serial.printf("   Calibration progress: %d%%\n", (i * 100) / CALIBRATION_SAMPLES);
      }
    }
    delay(CALIBRATION_DELAY);
  }
  
  if (validSamples > (CALIBRATION_SAMPLES * 0.8)) { // At least 80% valid samples
    gyroBiasX = sumX / validSamples;
    gyroBiasY = sumY / validSamples;
    gyroBiasZ = sumZ / validSamples;
    gyroCalibrated = true;
    
    Serial.println("✅ Gyroscope calibration completed!");
    Serial.printf("   Bias offsets - X: %.4f, Y: %.4f, Z: %.4f rad/s\n", 
                  gyroBiasX, gyroBiasY, gyroBiasZ);
  } else {
    Serial.println("❌ Gyroscope calibration failed - insufficient valid samples");
    gyroCalibrated = false;
  }
  
  digitalWrite(HEARTBEAT_LED, LOW);
}

// Precision mode control functions
void activatePrecisionMode() {
  if (!precisionMode) {
    precisionMode = true;
    Serial.printf("   Speed: %.1f → %.1f | Deadzone: %.3f → %.3f\n", 
                  originalSpeedScale, PRECISION_SPEED_SCALE, 
                  originalDeadzone, PRECISION_DEADZONE);
  }
}

void deactivatePrecisionMode() {
  if (precisionMode) {
    precisionMode = false;
    // Debug message handled in state machine for clarity
  }
}

// Get current speed scale based on precision mode
float getCurrentSpeedScale() {
  return precisionMode ? PRECISION_SPEED_SCALE : originalSpeedScale;
}

// Get current deadzone based on precision mode and button press state
float getCurrentDeadzone() {
  float baseDeadzone = precisionMode ? PRECISION_DEADZONE : originalDeadzone;
  
  // Bonus: Increase deadzone by 2× while any button is held for extra stability
  bool anyButtonPressed = (digitalRead(BTN_LEFT) == LOW) || 
                         (digitalRead(BTN_RIGHT) == LOW) || 
                         (digitalRead(BTN_MIDDLE) == LOW);
  
  return anyButtonPressed ? (baseDeadzone * 2.0f) : baseDeadzone;
}

// One-shot mouse button click helper with natural timing for reliable double-clicks
inline void mouseClick(uint8_t button) {
  // Enforce minimum gap between clicks for natural feel
  unsigned long timeSinceLastRelease = millis() - lastClickReleaseTime;
  if (timeSinceLastRelease < MINIMUM_CLICK_GAP) {
    delay(MINIMUM_CLICK_GAP - timeSinceLastRelease);
  }
  
  bleMouse.press(button);
  delay(35);                // increased dwell time for OS compatibility (was 25ms)
  bleMouse.release(button);
  
  lastClickReleaseTime = millis();  // track release time for next click spacing
}

// Multi-mode middle button state machine with reliable double-tap detection
void handleMiddleButtonStateMachine(bool middleDown, unsigned long currentTime, float currentTiltX, float currentTiltY) {
  // Detect button press events
  if (middleDown && !middleWasPressed) {
    // Button just pressed - freeze cursor for stability
    middleWasPressed = true;
    clickFreezeUntil = millis() + CLICK_FREEZE_DURATION;  // freeze cursor on middle button press
    unsigned long gap = currentTime - lastTapTime;
    
    // Count taps within double-tap window
    if (gap <= MIDDLE_DOUBLE_TAP_WINDOW) {
      tapCount++;
    } else {
      tapCount = 1; // fresh start
    }
    lastTapTime = currentTime;
    
    Serial.printf("TAP #%d (gap: %lums)\n", tapCount, gap);
    
    if (tapCount == 2) {
      // Cancel any pending single tap and enter precision mode (ONLY place we cancel for double-tap)
      pendingSingleTap = false; // cancel single tap - double-tap detected
      middleState = MIDDLE_PRECISION_MODE;
      activatePrecisionMode();
      Serial.printf("🎯 Precision Mode ON (double-tap + hold - gap: %lums)\n", gap);
    } else {
      // First tap - prepare for potential gesture mode or single click
      middleState = MIDDLE_FIRST_TAP;
      middleFirstPressTime = currentTime;
      gestureCenterSet = false;
      gestureBackTriggered = false;
      gestureForwardTriggered = false;
    }
    
  } else if (!middleDown && middleWasPressed) {
    // Button just released
    middleWasPressed = false;
    
    if (middleState == MIDDLE_PRECISION_MODE) {
      // Exit precision mode
      deactivatePrecisionMode();
      middleState = MIDDLE_IDLE;
      Serial.println("🎯 Precision Mode OFF (release)");
      tapCount = 0; // Reset after precision mode
      // NOTE: Do NOT clear pendingSingleTap here - it's unrelated to precision mode
    } else if (middleState == MIDDLE_GESTURE_MODE) {
      // Exit gesture mode
      middleState = MIDDLE_IDLE;
      gestureCenterSet = false;
      Serial.println("🔄 Exiting Gesture Mode");
      // NOTE: Do NOT clear pendingSingleTap here - it's unrelated to gesture mode
    } else if (tapCount == 1) {
      // Single tap - handle immediate vs delayed middle click
      unsigned long holdTime = currentTime - middleFirstPressTime;
      if (holdTime < MIDDLE_TAP_THRESHOLD) {
        if (holdTime < MIDDLE_QUICK_TAP_THRESHOLD) {
          // Very quick tap - immediate middle click (no double-tap risk)
          mouseClick(MOUSE_MIDDLE);
          Serial.printf("🖱️ Middle Click (instant - %lums tap)\n", holdTime);
        } else {
          // Uncertain timing - delay middle click until double-tap window closes
          pendingSingleTap = true;
          singleTapTime = currentTime;
          Serial.printf("⏳ Pending Middle Click (single tap - %lums) - waiting for confirmation\n", holdTime);
        }
        middleState = MIDDLE_IDLE;
      }
    }
    
    // Reset tap count after handling double-tap sequence
    if (tapCount >= 2) {
      tapCount = 0;
    }
  }
  
  // Handle ongoing button hold states
  if (middleDown && middleWasPressed) {
    if (middleState == MIDDLE_FIRST_TAP) {
      // Check if hold time exceeds threshold to enter gesture mode
      unsigned long holdTime = currentTime - middleFirstPressTime;
      if (holdTime >= MIDDLE_TAP_THRESHOLD) {
        middleState = MIDDLE_GESTURE_MODE;
        gestureCenterX = currentTiltX;
        gestureCenterY = currentTiltY;
        gestureCenterSet = true;
        gestureBackTriggered = false;
        gestureForwardTriggered = false;
        Serial.printf("👆 Gesture Mode Activated (center Y=%.3f) - tilt left/right for Back/Forward\n", gestureCenterY);
        Serial.printf("   Hold time: %lums | Threshold: %dms | Tilt needed: %.1f°\n", holdTime, MIDDLE_TAP_THRESHOLD, GESTURE_TILT_THRESHOLD * 180.0f / PI);
      }
    } else if (middleState == MIDDLE_GESTURE_MODE && gestureCenterSet) {
      // Handle gesture detection (left/right tilt for Back/Forward)
      float tiltDeltaY = currentTiltY - gestureCenterY;  // Roll (left/right)
      
      // Apply deadzone
      if (fabsf(tiltDeltaY) > GESTURE_DEADZONE) {
        if (tiltDeltaY > GESTURE_TILT_THRESHOLD && !gestureForwardTriggered) {
          // Tilted right - Forward
          mouseClick(MOUSE_FORWARD);
          gestureForwardTriggered = true;
          Serial.printf("➡️ Forward (ΔY=%.3f rad = %.1f°)\n", tiltDeltaY, tiltDeltaY * 180.0f / PI);
        } else if (tiltDeltaY < -GESTURE_TILT_THRESHOLD && !gestureBackTriggered) {
          // Tilted left - Back  
          mouseClick(MOUSE_BACK);
          gestureBackTriggered = true;
          Serial.printf("⬅️ Back (ΔY=%.3f rad = %.1f°)\n", tiltDeltaY, tiltDeltaY * 180.0f / PI);
        }
      }
    }
    // Note: MIDDLE_PRECISION_MODE just continues in precision mode until release
  }
  
  // Timeout handling: Reset tap count if too much time has passed without a second tap
  if (tapCount == 1 && !middleDown && (currentTime - lastTapTime) > MIDDLE_DOUBLE_TAP_WINDOW) {
    tapCount = 0;
    // NOTE: Do NOT clear pendingSingleTap here - let it complete naturally via its own timeout
    Serial.println("TAP TIMEOUT - Reset tap count (pending single tap will resolve independently)");
  }
}

// Calculate scroll speed from tilt angle delta - Mouse wheel notch feel with rate limiting
float calculateScrollSpeed(float tiltDelta) {
  float absTilt = fabsf(tiltDelta);
  
  // Apply deadzone - no scroll for tiny tilts
  if (absTilt < SCROLL_TILT_DEADZONE) {
    return 0;
  }
  
  // Remove deadzone offset
  float activeTilt = absTilt - SCROLL_TILT_DEADZONE;
  
  // Mouse wheel notch behavior (fractional → discrete via smoothing + rate limiting):
  // Small tilts (0.08-0.3 rad / ~5-17°): 0.7-1.0 steps, rate limited to 250ms intervals
  // Medium tilts (0.3-0.8 rad / ~17-45°): 1-2 steps, continuous (no rate limit)
  // Large tilts (>0.8 rad / >45°): 3-8 steps max, continuous (no rate limit)
  float rawSpeed;
  
  if (activeTilt <= 0.3f) {
    // Small tilts: responsive but discrete (higher minimum)
    rawSpeed = 0.7f + (activeTilt * 0.8f);               // ~0.7-1.0 steps
  } else if (activeTilt <= 0.8f) {
    // Medium tilts: smooth but controlled (unchanged)
    rawSpeed = 1.0f + ((activeTilt - 0.3f) * 2.0f);      // ~1-2 steps
  } else {
    // Large tilts: strong and fast (unchanged)
    rawSpeed = 3.0f + ((activeTilt - 0.8f) * 8.0f);      // ~3-8 steps
  }
  
  // Clamp to maximum speed (preserve fractional values for smoothing)
  float clampedSpeed = constrain(rawSpeed, 0.1f, (float)SCROLL_MAX_SPEED);
  
  // Return fractional value - smoothing will convert to discrete steps
  return tiltDelta < 0 ? -clampedSpeed : clampedSpeed;
}

void setup() {
  // CRITICAL: Disable ALL sleep modes immediately
  esp_sleep_disable_wifi_wakeup();
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_ON);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_ON);
  esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_ON);

  Serial.begin(115200);
  delay(200); // Longer delay for stability

  // CRITICAL: Ensure proper boot configuration BEFORE anything else
  pinMode(0, INPUT_PULLUP);   // GPIO0 must be HIGH for normal boot
  pinMode(2, INPUT_PULLUP);   // GPIO2 pullup for stability
  pinMode(SDA_PIN, INPUT);    // SDA pin - let Wire library handle this
  pinMode(SCL_PIN, INPUT);    // SCL pin - let Wire library handle this

  // Setup heartbeat LED as FIRST indicator
  pinMode(HEARTBEAT_LED, OUTPUT);
  digitalWrite(HEARTBEAT_LED, HIGH); // Turn on LED immediately to show we're alive

  // Quick LED blink to show we're in setup
  digitalWrite(HEARTBEAT_LED, LOW);
  delay(100);
  digitalWrite(HEARTBEAT_LED, HIGH);
  delay(100);

  // Set custom I2C pins AFTER GPIO setup
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(100000); // Slow I2C clock for stability

  // Buttons
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_MIDDLE, INPUT_PULLUP);

  Serial.println("\n=== AirClick Bluetooth HID Mouse ===");
  Serial.println("Using Adafruit MPU6050 + BleMouse");
  Serial.printf("SDA: GPIO%d, SCL: GPIO%d\n", SDA_PIN, SCL_PIN);
  Serial.printf("Buttons: L=%d, R=%d, M=%d\n", BTN_LEFT, BTN_RIGHT, BTN_MIDDLE);
  Serial.println("===============================================\n");

  // Initialize BLE Mouse
  Serial.println("Initializing Bluetooth HID Mouse...");
  BLEDevice::init("AirClick Mouse");  // Mouse device name
  
  // Force a fresh advertising instance and callbacks for robust reconnects
  BLEServer* server = BLEDevice::createServer();
  server->setCallbacks(new RestartAdvCallbacks());
  BLEAdvertising* advertising = BLEDevice::getAdvertising();
  advertising->setScanResponse(true);
  advertising->setMinPreferred(0x06);  // Helps Android/Windows discoverability
  advertising->setMinPreferred(0x12);
  advertising->start();

  // Initialize BLE Mouse
  bleMouse.begin();
  Serial.println("✅ BLE Mouse initialized");

  // Print boot diagnostic info
  Serial.printf("ESP32 Chip ID: %d\n", ESP.getChipRevision());
  Serial.printf("Flash Size: %d bytes\n", ESP.getFlashChipSize());
  Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());

  delay(1000);

  // Try to initialize MPU!
  Serial.println("Initializing MPU6050...");
  if (!mpu.begin()) {
    Serial.println("❌ Failed to find MPU6050 chip");
    mpuAvailable = false;
    // Don't hang in a loop, just continue without sensor
    Serial.println("⚠️ Continuing without MPU6050 - device will still advertise BLE");
  } else {
    Serial.println("✅ MPU6050 Found!");
    mpuAvailable = true;
    
    // Perform gyroscope calibration while device is still
    Serial.println("📍 Place device on flat surface for calibration...");
    delay(2000); // Give user time to place device
    calibrateGyroscope();
    
    //Sleep MPU library till Bluetooth is connected as it seems to interrupt connection
    Serial.println("Putting MPU6050 to sleep until Bluetooth connects...");
    mpu.enableSleep(sleepMPU);
  }

  // EXTRA sleep protection - disable everything that could cause reset
  esp_sleep_disable_wifi_wakeup();
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_ON);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_ON);
  esp_sleep_pd_config(ESP_PD_DOMAIN_XTAL, ESP_PD_OPTION_ON);

  Serial.println("✅ Boot protection enabled - device will stay awake");
  Serial.println("✅ AirClick Mouse is ready! Pair with 'AirClick Mouse' via Bluetooth");
  bootStartMs = millis();
}

void loop() {
  // CRITICAL: Feed watchdog immediately to prevent resets
  yield();

  // Heartbeat LED - blink every 2 seconds to show device is alive
  if (millis() - lastHeartbeat > 2000) {
    digitalWrite(HEARTBEAT_LED, !digitalRead(HEARTBEAT_LED));
    lastHeartbeat = millis();

    // Debug: Show we're still running every 10 seconds
    static int loopCounter = 0;
    loopCounter++;
    if (loopCounter % 5 == 0) {
      Serial.printf("🔄 Loop running (%d cycles)\n", loopCounter);
    }
  }

  if (bleMouse.isConnected()) {
    if (mpuAvailable && sleepMPU) {
      delay(3000);
      Serial.println("MPU6050 awakened!");
      sleepMPU = false;
      mpu.enableSleep(sleepMPU);
      delay(500);
      
      // Re-calibrate gyroscope after wake-up if not calibrated
      if (!gyroCalibrated) {
        Serial.println("🔄 Re-calibrating gyroscope after wake-up...");
        delay(1000); // Allow MPU to stabilize
        calibrateGyroscope();
      }
    }

    if (mpuAvailable) {
      sensors_event_t a, g, temp;
      if (mpu.getEvent(&a, &g, &temp)) {
        // Apply bias correction if calibrated
        float correctedGX = g.gyro.x - (gyroCalibrated ? gyroBiasX : 0.0f);
        float correctedGY = g.gyro.y - (gyroCalibrated ? gyroBiasY : 0.0f);
        float correctedGZ = g.gyro.z - (gyroCalibrated ? gyroBiasZ : 0.0f);
        
        // Optional complementary filter for long-term drift correction
        float finalGX = correctedGX;
        float finalGZ = correctedGZ;
        
        #if USE_COMPLEMENTARY_FILTER
        {
          unsigned long currentTime = millis();
          if (lastFilterTime > 0) {
            float dt = (currentTime - lastFilterTime) / 1000.0f; // Convert to seconds
            
            // Calculate angles from accelerometer (for drift correction)
            float accelAngleX = atan2(a.acceleration.y, a.acceleration.z);
            float accelAngleY = atan2(-a.acceleration.x, sqrt(a.acceleration.y * a.acceleration.y + a.acceleration.z * a.acceleration.z));
            
            // Complementary filter: blend gyro integration with accel angles
            compFilterAngleX = COMP_FILTER_ALPHA * (compFilterAngleX + correctedGX * dt) + (1.0f - COMP_FILTER_ALPHA) * accelAngleX;
            compFilterAngleY = COMP_FILTER_ALPHA * (compFilterAngleY + correctedGY * dt) + (1.0f - COMP_FILTER_ALPHA) * accelAngleY;
            
            // Calculate drift-corrected angular velocities
            static float prevCompFilterAngleX = 0.0f, prevCompFilterAngleY = 0.0f;
            finalGX = (compFilterAngleX - prevCompFilterAngleX) / dt;
            finalGZ = correctedGZ; // Keep Z-axis rotation as-is since it's not affected by gravity drift
            
            prevCompFilterAngleX = compFilterAngleX;
            prevCompFilterAngleY = compFilterAngleY;
          } else {
            // Initialize filter
            compFilterAngleX = atan2(a.acceleration.y, a.acceleration.z);
            compFilterAngleY = atan2(-a.acceleration.x, sqrt(a.acceleration.y * a.acceleration.y + a.acceleration.z * a.acceleration.z));
          }
          lastFilterTime = currentTime;
        }
        #endif
        
        // Debug output with bias correction and mode status
        Serial.printf("Accel: X=%.2f, Y=%.2f, Z=%.2f | ", a.acceleration.x, a.acceleration.y, a.acceleration.z);
        Serial.printf("Gyro: X=%.3f, Y=%.3f, Z=%.3f | ", finalGX, correctedGY, finalGZ);
        Serial.printf("BLE: Mouse Connected | Cal: %s", gyroCalibrated ? "✅" : "❌");
        
        // Show current mode status
        if (precisionMode) {
          Serial.printf(" | Mode: 🎯PRECISION");
        } else if (middleState == MIDDLE_GESTURE_MODE) {
          Serial.printf(" | Mode: 👆GESTURE");
        } else {
          Serial.printf(" | Mode: 🖱️NORMAL");
        }
        Serial.println();

        // Filter bias-corrected and drift-compensated gyro data
        static float filtGX = 0.0f, filtGZ = 0.0f;
        filtGX = filtGX + LPF_ALPHA * (finalGX - filtGX);
        filtGZ = filtGZ + LPF_ALPHA * (finalGZ - filtGZ);

        // Dynamic deadzone based on precision mode
        float currentDeadzone = getCurrentDeadzone();
        auto applyDeadzone = [currentDeadzone](float v) -> float {
          if (fabsf(v) <= currentDeadzone) return 0.0f;
          return v - copysignf(currentDeadzone, v);
        };
        float dzGX = applyDeadzone(filtGX);
        float dzGZ = applyDeadzone(filtGZ);

        // Pointer acceleration (nonlinear gain for large motions)
        float accelX = 1.0f + POINTER_ACCEL * fminf(fabsf(dzGZ) / 0.6f, 1.0f);
        float accelY = 1.0f + POINTER_ACCEL * fminf(fabsf(dzGX) / 0.6f, 1.0f);

        // Dynamic speed scale based on precision mode
        float currentSpeedScale = getCurrentSpeedScale();
        
        // Map to mouse deltas (keep previous axis mapping + inverted Y)
        int mouseX = (int)roundf(-dzGZ * currentSpeedScale * accelX);
        int mouseY = (int)roundf( dzGX * currentSpeedScale * accelY);

        // Clamp per report
        mouseX = constrain(mouseX, -MAX_STEP, MAX_STEP);
        mouseY = constrain(mouseY, -MAX_STEP, MAX_STEP);

        // Calculate current tilt angles for scroll mode
        float currentTiltX = atan2(a.acceleration.y, a.acceleration.z);  // Pitch (forward/back)
        float currentTiltY = atan2(-a.acceleration.x, sqrt(a.acceleration.y * a.acceleration.y + a.acceleration.z * a.acceleration.z));  // Roll (left/right)

        // Button handling with scroll mode logic
        bool leftDown   = (digitalRead(BTN_LEFT)   == LOW);
        bool rightDown  = (digitalRead(BTN_RIGHT)  == LOW);
        bool middleDown = (digitalRead(BTN_MIDDLE) == LOW);
        unsigned long currentTime = millis();

        // Left button - debounced handling with click stability
        static bool leftRawPrev = false;
        static unsigned long leftDebounceAt = 0;
        bool leftRaw = (digitalRead(BTN_LEFT) == LOW);

        // 15ms debounce for left button
        if (leftRaw != leftRawPrev && (millis() - leftDebounceAt) > 15) {
          leftDebounceAt = millis();
          leftRawPrev = leftRaw;
          
          if (leftRaw) {
            // Button pressed - enforce minimum gap then freeze cursor and press mouse button
            unsigned long timeSinceLastRelease = millis() - lastClickReleaseTime;
            if (timeSinceLastRelease < MINIMUM_CLICK_GAP) {
              delay(MINIMUM_CLICK_GAP - timeSinceLastRelease);
            }
            
            clickFreezeUntil = millis() + CLICK_FREEZE_DURATION;
            bleMouse.press(MOUSE_LEFT);
          } else {
            // Button released - release mouse button and track release time
            bleMouse.release(MOUSE_LEFT);
            lastClickReleaseTime = millis();
          }
        }

        // Update cached tilt values for button handlers
        cachedTiltX = currentTiltX;
        cachedTiltY = currentTiltY;

        // Right button - hold detection for scroll mode (delayed right-click)
        if (rightDown && !rightClickWasPressed) {
          // Right button just pressed - record time and freeze cursor
          rightClickPressTime = currentTime;
          rightClickWasPressed = true;
          scrollCenterSet = false;
          clickFreezeUntil = millis() + CLICK_FREEZE_DURATION;  // freeze cursor on right click
          // Note: No immediate bleMouse.press() to avoid context menu bug
          
        } else if (rightDown && rightClickWasPressed) {
          // Right button being held
          unsigned long holdTime = currentTime - rightClickPressTime;
          
          if (!scrollMode && holdTime >= SCROLL_HOLD_THRESHOLD) {
            // Enter scroll mode
            scrollMode = true;
            scrollCenterX = currentTiltX;  // Record neutral center
            scrollCenterY = currentTiltY;
            scrollCenterSet = true;
            
            // Note: No need to release right-click since we never sent it
            
            Serial.println("📜 Entering scroll mode - tilt to scroll!");
            Serial.printf("   Neutral center - X: %.3f, Y: %.3f\n", scrollCenterX, scrollCenterY);
          }
          
        } else if (!rightDown && rightClickWasPressed) {
          // Right button just released - determine if it was short or long press
          unsigned long holdTime = currentTime - rightClickPressTime;
          rightClickWasPressed = false;
          
          if (scrollMode) {
            // Exit scroll mode (was long press)
            scrollMode = false;
            scrollCenterSet = false;
            smoothScrollVertical = 0.0f; // Reset smoothing
            lastSmallScrollTime = 0; // Reset rate limiter
            Serial.println("🖱️ Exiting scroll mode - resuming cursor movement");
          } else if (holdTime < SCROLL_HOLD_THRESHOLD) {
            // Short press - send delayed right-click with proper timing
            unsigned long timeSinceLastRelease = millis() - lastClickReleaseTime;
            if (timeSinceLastRelease < MINIMUM_CLICK_GAP) {
              delay(MINIMUM_CLICK_GAP - timeSinceLastRelease);
            }
            
            bleMouse.press(MOUSE_RIGHT);
            delay(35); // Consistent dwell time with other clicks
            bleMouse.release(MOUSE_RIGHT);
            lastClickReleaseTime = millis();
            Serial.println("🖱️ Right-click (short press)");
          } else {
            // Long press but didn't enter scroll mode - do nothing
            Serial.println("🖱️ Long press detected - no action");
          }
        }

        // Handle motion based on current mode
        if (scrollMode && scrollCenterSet) {
          // SCROLL MODE: Use tilt deltas for scrolling
          float tiltDeltaX = currentTiltX - scrollCenterX;  // Forward/back tilt
          float tiltDeltaY = currentTiltY - scrollCenterY;  // Left/right tilt (optional)
          
          // Calculate raw scroll speeds (now fractional for smooth feel)
          float rawVerticalScroll = calculateScrollSpeed(tiltDeltaX);
          float horizontalScroll = 0.0f; // calculateScrollSpeed(tiltDeltaY); // Uncomment for horizontal scroll
          
          // Apply smoothing to vertical scroll for natural feel
          smoothScrollVertical = smoothScrollVertical + SCROLL_SMOOTHING_ALPHA * (rawVerticalScroll - smoothScrollVertical);
          
          // Convert smoothed value to integer scroll steps
          int verticalScroll = (int)roundf(smoothScrollVertical);
          
          // Rate limiter for small tilts to prevent flooding
          bool isSmallTilt = fabsf(tiltDeltaX) <= 0.3f;
          unsigned long currentTime = millis();
          bool canScrollSmall = (currentTime - lastSmallScrollTime) >= SMALL_SCROLL_RATE_LIMIT;
          
          // Send scroll events with rate limiting logic
          if (verticalScroll != 0 || (int)horizontalScroll != 0) {
            if (isSmallTilt && !canScrollSmall) {
              // Small tilt rate limited - skip this scroll event
              Serial.printf("📜 Scroll rate limited (small tilt: %.1f deg)\n", tiltDeltaX * 180.0f / PI);
            } else {
              // Send scroll event (medium/large tilts or small tilt ready)
              bleMouse.move(0, 0, verticalScroll);  // (deltaX, deltaY, scroll)
              
              // Update rate limiter timestamp for small tilts
              if (isSmallTilt) {
                lastSmallScrollTime = currentTime;
              }
              
              Serial.printf("📜 Scroll - V:%d (raw:%.2f) H:%.1f (tilt: %.1f deg) %s\n", 
                            verticalScroll, rawVerticalScroll, horizontalScroll, tiltDeltaX * 180.0f / PI,
                            isSmallTilt ? "[SMALL]" : "[MED/LARGE]");
            }
          }
          
        } else {
          // CURSOR MODE: Normal pointer movement (check for gesture mode lock and click freeze)
          bool cursorLocked = (middleState == MIDDLE_GESTURE_MODE);
          bool clickFrozen = (millis() < clickFreezeUntil);
          
          // Apply click stability - prevent cursor movement during button press/release
          if (clickFrozen) {
            mouseX = 0;
            mouseY = 0;
          }
          
          if (!cursorLocked && (abs(mouseX) > 0 || abs(mouseY) > 0)) {
            bleMouse.move(mouseX, mouseY);
          } else if (cursorLocked) {
            // Debug: Show that cursor is locked during gesture mode
            static unsigned long lastGestureLockMsg = 0;
            if (millis() - lastGestureLockMsg > 2000) {
              Serial.println("🔒 Cursor locked during Gesture Mode");
              lastGestureLockMsg = millis();
            }
          }
        }
      } else {
        Serial.println("Failed to read MPU6050 data");
        delay(100);
      }
    } else {
      // No MPU6050, but BLE is connected - device still works as mouse + keyboard
      static unsigned long lastStatus = 0;
      if (millis() - lastStatus > 5000) {
        lastStatus = millis();
        Serial.println("BLE: Mouse Connected (no MPU6050 sensor)");
      }
    }

    // --- ALWAYS RUN MIDDLE BUTTON HANDLER (even if MPU read fails) ---
    static bool midRawPrev = false;
    static unsigned long midDebounceAt = 0;
    bool midRaw = (digitalRead(BTN_MIDDLE) == LOW);

    // 15ms debounce
    if (midRaw != midRawPrev && (millis() - midDebounceAt) > 15) {
      midDebounceAt = millis();
      midRawPrev = midRaw;
      Serial.println(midRaw ? "MID RAW: DOWN" : "MID RAW: UP");
    }

    // Use cached tilts so gestures/precision still work if a read skipped
    handleMiddleButtonStateMachine(midRaw, millis(), cachedTiltX, cachedTiltY);
    
    // Handle pending single tap timeout - confirm after shorter delay for better responsiveness
    if (pendingSingleTap && (millis() - singleTapTime > (MIDDLE_DOUBLE_TAP_WINDOW / 2))) {
      mouseClick(MOUSE_MIDDLE);
      Serial.printf("🖱️ Middle Click (confirmed single tap after %dms delay)\n", MIDDLE_DOUBLE_TAP_WINDOW / 2);
      pendingSingleTap = false; // ONLY place we clear pendingSingleTap after sending the click
    }

  } else {
    if (mpuAvailable && !sleepMPU) {
      Serial.println("BLE: Disconnected - MPU6050 sleeping");
      sleepMPU = true;
      mpu.enableSleep(sleepMPU);
    }
    // Make sure advertising is on after any disconnect
    static unsigned long lastAdv = 0;
    if (millis() - lastAdv > 3000) {
      lastAdv = millis();
      BLEDevice::startAdvertising();
    }
    // Check BLE connection every 2 seconds when disconnected
    static unsigned long lastCheck = 0;
    if (millis() - lastCheck > 2000) {
      lastCheck = millis();
      Serial.println("BLE: Waiting for Mouse connection...");
    }
    delay(500);
  }

  // Prevent watchdog reset by yielding
  yield();
}
