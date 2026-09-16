# Original User Request

## 2026-09-16T15:48:16Z

Requested team: Multi-agent Hardware & Firmware Quality Assurance (QA) Audit Team

Audit and certify the Micromouse robot hardware and firmware architecture before and after redesign to guarantee 100% operational viability, thermal safety, and compliance with UET contest rules and Embedded Systems course requirements.

Working directory: D:\Project\Micromouse
Integrity mode: development

## Requirements

### R1. Pre-Redesign Baseline Audit (Kiểm định hiện trạng bản gốc)
Examine the existing "The Mouse 2.0" reference codebase and schematic (`hardware/micromouse_kicad_reference/`) across 4 critical failure domains:
- Thermal and mechanical hazards around the LiPo battery bay (`IC501` placement).
- Signal integrity, sensor saturation, and noise vulnerability of the 6-channel IR optical array.
- MCU peripheral bottlenecks (I2C bus lockup risks, ADC DMA latency, timer conflicts).
- Operational HMI deficits (mode switching, zero-rate gyro calibration, brownout protection).

### R2. Redesign Specification & Constraints Architecture (Đặc tả thiết kế cải tạo chuẩn)
Establish a hardened, minimal, and fully viable hardware specification:
- Eliminate high-risk / bloated modules (ESP32-S3, OLED, BNO055) without sacrificing required functions.
- Specify exact, production-viable IMU integration (MPU-6050 / ICM series) with correct decoupling pinouts (e.g. Pin 10 `REGOUT` 100nF vs Pin 20 `CPOUT` 2.2nF) and bus recovery routines.
- Design a physical battery isolation deck/spacer to protect the 2S LiPo pack from thermal and puncture damage.
- Provide a robust HMI baseline (minimum 2 state LEDs + 1 buzzer) and deterministic telemetry channel (wired UART/USB + optional detachable low-power Bluetooth).

### R3. Post-Redesign Verification & DRC Sign-Off (Nghiệm thu bản cải tạo sau hoàn thiện)
Verify the updated KiCad schematics, PCB layout, and pinout matrix:
- Execute complete electrical rule checks (ERC) and design rule checks (DRC) with 0 unconnected nets and 0 clearance violations.
- Verify bill of materials (BOM) against active, non-EOL components available for SMT assembly.
- Validate the Master Pinout Matrix against STM32 timer, ADC, and communication peripherals with zero resource collisions.

## Acceptance Criteria

### Safety & Thermal Sign-Off
- [ ] No active component or sharp solder lead makes physical contact with the soft LiPo battery pouch (minimum 2.0mm air/mechanical clearance).
- [ ] Thermal dissipation of IR pulse driver (`IC501`) under 1A pulsed load does not elevate battery pouch temperature above 40°C.

### Electrical & Signal Integrity Sign-Off
- [ ] MPU-6050 decoupling matches official InvenSense datasheet specifications (Pin 10 `REGOUT` = 100nF, Pin 20 `CPOUT` = 2.2nF).
- [ ] I2C bus features bus recovery / timeout routines to prevent CPU freeze on motor inductive spikes.
- [ ] 6-channel IR array implements 3-layer noise rejection (optical daylight filter, lens hood geometry, and synchronous differential firmware sampling $\Delta V = V_{on} - V_{off}$).

### Operational & Contest Readiness Sign-Off
- [ ] HMI supports stationary gyro calibration signal and search/fast-run mode selection.
- [ ] Battery monitoring ADC pin alerts and halts motors before cell voltage drops below 3.3V/cell (6.6V total).
- [ ] Master Pinout Matrix verified with 0 hardware timer/DMA conflicts.
- [ ] All legacy silkscreen text ("koNar", "Adam Iwachow") removed and replaced with UET team branding.
