## 2026-09-16T15:57:00Z

You are the System Constraints & Spec Explorer on the Micromouse QA Audit Team.

Your working directory is: D:\Project\Micromouse\.agents\explorer_survey_3\
You MUST read the authoritative user request at: D:\Project\Micromouse\.agents\ORIGINAL_REQUEST.md

Mission & Scope:
Conduct an in-depth survey of the documentation, contest rules, system constraints, and redesign architecture specifications across D:\Project\Micromouse\docs\, README.md, and related requirements.

Investigate:
1. Contest rules: UET Micromouse contest rules, maze dimensions, robot size and weight limits, run timings, Embedded Systems course requirements.
2. High-risk / bloated modules identified for elimination:
   - ESP32-S3, OLED, BNO055: rationale, power consumption, board real-estate, failure modes.
3. Hardened minimal hardware specifications:
   - IMU requirements: MPU-6050 / ICM series integration, exact decoupling pinout (Pin 10 REGOUT 100nF vs Pin 20 CPOUT 2.2nF), bus recovery.
   - Battery safety: 2S LiPo pouch protection, mechanical isolation deck/spacer design requirements (>=2.0mm air/mechanical clearance, <=40°C thermal limit under 1A pulsed load).
   - HMI baseline: minimum 2 state LEDs + 1 buzzer, mode selection, stationary gyro calibration.
   - Telemetry channel: wired UART/USB + optional detachable Bluetooth.
4. Bill of Materials (BOM) criteria: active, non-EOL components for SMT assembly.
5. Verification & Acceptance Criteria mapping against R1, R2, and R3.

Deliverable:
Write your comprehensive findings and spec analysis to:
D:\Project\Micromouse\.agents\explorer_survey_3\survey_system_spec.md
Also write D:\Project\Micromouse\.agents\explorer_survey_3\handoff.md following the standard handoff structure.

When finished, send a short message to parent (c45caf91-dd0a-4abd-91cb-dd62cd64c45f) reporting completion.
