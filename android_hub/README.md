# Micromouse Hub — Native Android Cockpit

Zero-Gradle, ~48 KB native Android cockpit for the **UET Team 16 Micromouse** robot, built for effortless 1-handed driving and reliable Always-Connect BLE telemetry on Galaxy A03s (Android 8–13+, API 26+).

## Architecture

- **Zero-Gradle Toolchain:** Pure Java 17 compiled directly with `javac` → `d8` (min API 26) → `aapt2` → `zipalign` → `apksigner`. Zero third-party dependencies, zero Gradle daemon overhead.
- **Raycast GetDesign Aesthetic:** Implemented in [`UiKit.java`](src/com/micromouse/hub/UiKit.java) using dark DTCG tokens (`#07080A` canvas, `#0D0D0D` surface, `#121212` card, `#242728` hairline, `#57C1FF` blue, `#59D499` green, `#FFC533` yellow, `#FF6161` red) with crisp monospace readouts.
- **Always-Connect BLE Service:** [`BleLinkService.java`](src/com/micromouse/hub/BleLinkService.java) runs as a `connectedDevice` Foreground Service with `PARTIAL_WAKE_LOCK` and Samsung Doze whitelist targeting **`UET-Team16`** (`00:35:FF:19:73:FE`, HM-10 `FFE0`/`FFE1`/`FFE2`). Includes 1-op-in-flight GATT queueing, 30 Hz binary downlink, ACK-retried `ModeChannel`, and automatic 500ms–2000ms backoff + MAC-filtered scan recovery after GATT 133 errors.

## 1-Hand Controls

- **Analog Virtual Joystick:** Single-view, zero-allocation thumb stick ([`JoystickView.java`](src/com/micromouse/hub/JoystickView.java)) with 8% deadzone, 1.6x steering expo, tank mixing, and dead-man 0% brake on release.
- **Tap-to-Toggle `⚡ TURBO`:** Tap once to engage/disengage full turbo boost with clear yellow highlight; auto-resets to OFF on E-STOP or `ARM` for safety.
- **Speed Cap Pills:** One-tap `20%`, `40%`, `70%`, `100%` caps synced with firmware (`CMD_SET_SPEED`).
- **Blind Hardware E-STOP:** Physical **Volume-Down** key or top-right `■ E-STOP` button latches brake immediately, even while typing in the console.
- **Tactile Haptics:** Crisp haptic feedback on E-STOP, mode buttons, speed caps, and Turbo toggle.

## 3 Cockpit Tabs

1. **`▶ LÁI XE` (Drive):** `ARM / MANUAL / RUN / RESUME` mode row, speed caps + `⚡ TURBO` toggle, and full-height thumb joystick.
2. **`◎ CẢM BIẾN` (Sensors):** Live 4× VL53L0X ToF bars, MPU-6050 Pitch/Roll/Yaw + wheel encoders + `SW3`, ITR1502 line sensor (`SENS1 PB0`), quick calibration/recording (`$CAL`, `$REC`, `$SAVE`), and BLE link diagnostics.
3. **`≡ THAM SỐ & LOG` (Params & Console):** One-tap presets, dynamic `$GET` / `$SAVE` / `$DEF` dark-themed parameter list with tap-to-edit `$SET` dialogs, filterable live console (`Tất cả` / `ACK` / `Lỗi`), quick chips (`$PING`, `$STAT`, `$STOP`), and custom `$` command input.

## Build & Deploy

One-line compile, sign, install, Doze-whitelist, and launch over ADB:

```powershell
.\build.ps1
```

Optional custom ADB device serial or Wi-Fi target:

```powershell
.\build.ps1 -Device 192.168.1.188:5555
```
