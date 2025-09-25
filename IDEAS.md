# AirClick – Ideas and Future Enhancements

## Centering / Comfort Position
- **Clutch button (preferred)**
  - Hold button → stop sending mouse deltas; on release, set current pose as new neutral.
  - Pros: explicit, predictable; zero overhead when not used.
  - Mapping: any GPIO; also allow BLE command to simulate clutch for units without a button.

- **Auto‑recentre on stillness**
  - If gyro magnitude < very small threshold for ~1–2 s, slowly bias baseline toward current pose.
  - Use very slow drift (e.g., 0.005–0.02/s) so it never fights intentional movement.
  - Pros: no buttons; reduces “shake to centre”.
  - Cons: requires careful tuning to avoid moving during micro‑aiming.

- **Long‑press steady gesture to re‑zero**
  - Detect stability + duration; single action to re‑zero without a dedicated button.

- **Bias estimator (high‑pass)**
  - Maintain a slow high‑pass on gyro to remove habitual offset over minutes.

## Configurability
- **BLE Settings Service (no Wi‑Fi)**
  - Expose characteristics: invert Y, speed scale, deadzone, accel, max step.
  - Save in NVS so settings persist.
  - Pair with a lightweight Web Bluetooth page (hosted anywhere) for UX.

- **Profiles**
  - Three profiles (Low/Med/High) with separate gains.
  - Optional quick switch via double‑tap or long‑press gesture.

## Input Extensions
- **Buttons**: left/right/scroll‑click on GPIOs.
- **Scroll**: refine with gyro‑Z integration + smoothing, optional kinetic scroll.
- **Joystick**: map to additional HID (media or arrow keys) when connected.

## Power & Robustness
- **Battery**: larger Li‑ion; sleep when idle, quick wake on motion.
- **Motion wake**: enable wake on IMU interrupt to reduce idle draw.
- **Watchdog/health**: periodic self‑test of IMU/I2C, auto‑recover.

## Manufacturing/UX Notes
- Keep I2C on GPIO32/33; avoid strap pins (0/2/12/15) and input‑only (34/35) for outputs.
- Provide a tiny paper quick‑start: power on → pair "AirClick Mouse" → tilt to move.
- Optional LED patterns: advertising, connected, low battery.

---
Priorities for V1.1
1) Clutch/auto‑recentre
2) BLE settings service + NVS
3) Buttons + scroll refinement

