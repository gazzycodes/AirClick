# AirClick Hardware Troubleshooting Guide

## 🔍 Issue Identified: MPU6050 Not Receiving Power

Based on the serial monitor output and multimeter readings, the root cause is clear: **your MPU6050 is not getting any power**.

## 📊 Diagnostic Results

### What We Found:
- ✅ ESP8266 works correctly
- ✅ I2C communication works (intermittently detects MPU6050)
- ✅ TP4056 module is connected
- ❌ **MPU6050 VCC/GND shows 0V on multimeter**

### Serial Monitor Evidence:
```
Accel X: 13312 | Y: 0 | Z: 0
Gyro  X: 0 | Y: 0 | Z: 0
```
This shows the MPU6050 is responding but only when it has power (hence the crashes when power drops).

## 🔧 Step-by-Step Fix

### Step 1: Verify TP4056 Output
1. **Unplug USB** from TP4056
2. **Measure TP4056 output pins** (where wires go to ESP8266/MPU6050):
   - Should read ~3.7V (LiPo voltage) or 0V (if no battery)
3. **If 0V**: Check LiPo battery connection and TP4056 soldering

### Step 2: Check Wiring Continuity
Using multimeter in continuity mode:
1. **TP4056 OUT+** → **ESP8266 VCC** → **MPU6050 VCC**
2. **TP4056 OUT-** → **ESP8266 GND** → **MPU6050 GND**
3. **ESP8266 GPIO4** → **MPU6050 SDA**
4. **ESP8266 GPIO5** → **MPU6050 SCL**

### Step 3: Power MPU6050 Directly
If TP4056 wiring is good but MPU6050 still gets no power:
1. **Disconnect** MPU6050 from current power source
2. **Connect directly**:
   - MPU6050 VCC → 3.3V from Arduino/another power source
   - MPU6050 GND → Ground from same source
3. **Test** with multimeter - should now read 3.3V

### Step 4: Test with Debug Firmware
I've created diagnostic firmware. To upload:

```bash
# Test ESP8266 GPIO power delivery
python -m platformio run --environment power_test --target upload --upload-port COM3

# Test I2C bus scanning
python -m platformio run --environment i2c_scanner --target upload --upload-port COM3

# Test MPU6050 with direct GPIO power
python -m platformio run --environment mpu_power_test --target upload --upload-port COM3
```

### Step 5: Alternative Power Solution
If TP4056 has issues, temporarily power the MPU6050 from ESP8266 GPIO:
- Connect MPU6050 VCC to ESP8266 GPIO12
- Connect MPU6050 GND to ESP8266 GPIO13
- Upload `mpu_power_test` environment - it powers MPU6050 directly from ESP8266 pins

## 🎯 Expected Results After Fix

Once MPU6050 gets power, you should see:
```
✅ SUCCESS: MPU6050 connected successfully!
MPU6050 address: 0x68
Device ID: 0x68
Accel: ~0, ~0, ~16384  (when flat)
Gyro: ~0, ~0, ~0        (when still)
Tilt X: 0.0° | Y: 0.0°
```

## 🚨 Common Issues & Solutions

### Issue: ESP8266 Keeps Crashing
**Cause**: Power instability when MPU6050 draws current
**Solution**: Stable power supply required

### Issue: Device ID shows 0x34 instead of 0x68
**Cause**: Possible MPU6050 variant or I2C communication issue
**Solution**: Both 0x68 and 0x34 are valid MPU6050 IDs

### Issue: Intermittent Detection
**Cause**: Unstable power causing MPU6050 to reset
**Solution**: Fix power supply stability

## 🛠️ Tools Needed
- Multimeter (essential for voltage testing)
- Soldering iron (if connections need fixing)
- Jumper wires (for testing alternative connections)

## 📞 Next Steps
1. **Check TP4056 output voltage** - this is likely the issue
2. **Verify all wiring continuity**
3. **Try direct power connection** if TP4056 is faulty
4. **Report back** what voltage you measure on TP4056 output

Once MPU6050 gets stable power, we'll immediately proceed with Bluetooth HID mouse implementation! 🎮

