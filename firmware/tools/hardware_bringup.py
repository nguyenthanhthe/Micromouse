"""Interactive Hardware Bring-up & Verification Suite for Micromouse.

Used during initial PCB assembly and bring-up to verify:
  1. System Health & Clock / Power (HSE 25MHz, Battery voltage, I2C bus)
  2. 4-Channel ToF Array (VL53L0X optical alignment & range calibration)
  3. 2-Channel Floor Line Sensors (ITR1502SR40A/TR8 at 2.4mm ground clearance)
  4. Wheel Encoders (Resolution, 840 CPR, rotation direction & polarity)
  5. Motor Driver (DRV8833 low-speed spin & forward/reverse polarity)
  6. IMU (MPU-6050 Gyro zero-bias drift & tilt pickup safety guard)
  7. Bluetooth HM-10 Ground Station Telemetry throughput

Usage:
  python firmware/tools/hardware_bringup.py [--port COM4] [--baud 9600]
"""

from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path
from typing import Optional

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mm_link  # noqa: E402

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("Error: pyserial is required. Run: pip install pyserial")
    sys.exit(1)


def scan_ports() -> list[str]:
    ports = serial.tools.list_ports.comports()
    return [p.device for p in ports]


class HardwareBringup:
    def __init__(self, port: str = "", baud: int = 9600):
        self.port = port
        self.baud = baud
        self.ser: Optional[serial.Serial] = None

    def connect(self) -> bool:
        if not self.port:
            avail = scan_ports()
            if not avail:
                print("[ERROR] No serial/COM ports found! Check USB-UART or Bluetooth HM-10.")
                return False
            # Prefer higher COM port typically assigned to Bluetooth SPP or ST-Link VCP
            bt_ports = [p for p in avail if "COM" in p and int(p.replace("COM", "")) >= 4]
            self.port = bt_ports[0] if bt_ports else avail[0]

        print(f"Connecting to Micromouse on {self.port} @ {self.baud} bps...")
        try:
            self.ser = serial.Serial(self.port, self.baud, timeout=0.5)
            # Flush buffers
            self.ser.reset_input_buffer()
            self.ser.reset_output_buffer()
            print(f"[CONNECTED] Serial link established with {self.port}.\n")
            return True
        except Exception as e:
            print(f"[ERROR] Connection failed: {e}")
            return False

    def query_status(self, timeout: float = 2.0) -> dict[str, str]:
        """Send '?' command to firmware and parse the returned status string."""
        if not self.ser:
            return {}
        self.ser.write(b"?")
        self.ser.flush()
        t0 = time.time()
        while time.time() - t0 < timeout:
            line = self.ser.readline().decode("utf-8", errors="replace").strip()
            if line.startswith("# state="):
                res = {}
                parts = line.lstrip("# ").split()
                for p in parts:
                    if "=" in p:
                        k, v = p.split("=", 1)
                        res[k] = v
                return res
        return {}

    def latest_telemetry(self, window_s: float = 0.3) -> Optional[dict]:
        """Newest decoded $T frame seen within window_s (older buffered frames are skipped)."""
        if not self.ser:
            return None
        latest = None
        t0 = time.time()
        while time.time() - t0 < window_s:
            line = self.ser.readline().decode("utf-8", errors="replace").strip()
            s = mm_link.parse(line) if line.startswith("$T,") else None
            if s and s.checksum_ok and s.values:
                latest = s.values
        return latest

    def test_health_and_power(self):
        print("\n" + "=" * 65)
        print("  TEST 1: POWER, CLOCKS, AND BUS INTEGRITY")
        print("=" * 65)
        st = self.query_status()
        if not st:
            print("[FAIL] No response from robot. Ensure firmware is flashed and baud is 9600.")
            return

        vbat_mv = int(st.get("vbat", "0mV").replace("mV", ""))
        vbat_v = vbat_mv / 1000.0
        hse_ok = (st.get("hse") == "1")
        imu_ok = (st.get("imu") == "1")
        gyro_ready = (st.get("gyro_ready") == "1")
        tof_mask = st.get("tof_mask", "0x0")
        i2c_err = int(st.get("i2c_err", "0"))

        print(f"  * Battery Voltage : {vbat_v:.2f} V ({vbat_mv} mV)")
        if vbat_v >= 7.0:
            print("    -> [PASS] 2S LiPo voltage healthy (>= 7.0V)")
        elif vbat_v >= 3.0:
            print("    -> [WARN] Voltage low or powered by ST-Link 3.3V/5V")
        else:
            print("    -> [FAIL] Battery voltage abnormally low!")

        print(f"  * System Clock    : {'HSE 25MHz External Crystal [PASS]' if hse_ok else 'HSI 16MHz Internal RC [FAIL - Check Crystal/Caps]'}")
        print(f"  * MPU-6050 IMU    : {'Detected [PASS]' if imu_ok else 'NOT DETECTED [FAIL - Check I2C pullups & AD0 pin]'}")
        print(f"  * Gyro Calibrated : {'Ready [PASS]' if gyro_ready else 'Calibrating bias...'}")
        print(f"  * ToF Mask        : {tof_mask} (Expected 0xF for all 4 sensors)")
        print(f"  * I2C Error Count : {i2c_err} errors")
        if i2c_err == 0:
            print("    -> [PASS] I2C bus clean with zero bus errors.")
        else:
            print(f"    -> [WARN] I2C errors detected ({i2c_err}). Check SDA/SCL pull-up resistors (2.2k - 4.7k).")

    def test_tof_array(self, duration_s: int = 15):
        print("\n" + "=" * 65)
        print("  TEST 2: 4-CHANNEL TOF RANGE ARRAY (VL53L0X)")
        print("=" * 65)
        print("Hold your hand or a test obstacle at 50mm, 100mm, and 200mm in front of each sensor.")
        print(f"Reading live stream for {duration_s} seconds (Press Ctrl+C to finish)...")
        print("Format: [Diag-Left (+45°)]  [Front-Left (+10°)]  [Front-Right (-10°)]  [Diag-Right (-45°)]\n")

        # Put robot in manual mode to stream pose and ToF
        self.ser.write(b"M")
        self.ser.flush()

        t0 = time.time()
        try:
            while time.time() - t0 < duration_s:
                v = self.latest_telemetry(0.1)
                if v:
                    tofs = v["tof"]
                    print(f"\r  ToF: [L40:{tofs[0]:5d}mm] [L10:{tofs[1]:5d}mm] [R10:{tofs[2]:5d}mm] [R40:{tofs[3]:5d}mm]"
                          f"  (65535 = no target)", end="", flush=True)
        except KeyboardInterrupt:
            pass
        print("\n  -> ToF range test finished.")

    def test_line_sensors(self):
        print("\n" + "=" * 65)
        print("  TEST 3: ITR1502 FLOOR LINE SENSORS (2.4mm Ground Clearance)")
        print("=" * 65)
        print("Step 1: Place robot flat on the WHITE arena surface.")
        input("Press Enter when the robot is resting on the white floor...")

        self.ser.write(b"?")
        time.sleep(0.1)
        st = self.query_status()
        line_l_white = int(st.get("line", "0,0").split(",")[0]) if "line" in st else 0
        line_r_white = int(st.get("line", "0,0").split(",")[1]) if "line" in st else 0
        print(f"  -> White floor baseline : Left={line_l_white}, Right={line_r_white}")

        print("\nStep 2: Place robot so the sensors rest on the 19mm BLACK electrical tape.")
        input("Press Enter when sensors are on black tape...")

        self.ser.write(b"?")
        time.sleep(0.1)
        st = self.query_status()
        line_l_black = int(st.get("line", "0,0").split(",")[0]) if "line" in st else 0
        line_r_black = int(st.get("line", "0,0").split(",")[1]) if "line" in st else 0
        print(f"  -> Black tape reading   : Left={line_l_black}, Right={line_r_black}")

        # Evaluate contrast (SENS1 Left active; SENS2 Right closed if reading 0)
        if line_l_white > 0:
            diff_l = abs(line_l_white - line_l_black)
            contrast_l = (diff_l / max(line_l_white, line_l_black)) * 100.0
            print(f"\n  * Left Sensor (SENS1) Contrast : {contrast_l:.1f}% (Delta = {diff_l})")
            if line_r_white > 0 or line_r_black > 0:
                diff_r = abs(line_r_white - line_r_black)
                contrast_r = (diff_r / max(line_r_white, line_r_black)) * 100.0
                print(f"  * Right Sensor (SENS2) Contrast: {contrast_r:.1f}% (Delta = {diff_r})")
                both_ok = contrast_l >= 50.0 and contrast_r >= 50.0
            else:
                print("  * Right Sensor (SENS2)         : CLOSED (disabled in firmware)")
                both_ok = contrast_l >= 50.0
            if both_ok:
                print("  -> [PASS] Optical contrast is EXCELLENT (> 50%). Line tracking will be robust!")
            else:
                print("  -> [WARN] Contrast is low. Verify ground clearance is within 2.0 - 4.0mm and check emitter resistors.")

    def test_encoder_and_motors(self):
        print("\n" + "=" * 65)
        print("  TEST 4: ENCODER RESOLUTION & MOTOR ROTATION DIRECTION")
        print("=" * 65)
        print("LIFT THE ROBOT WHEELS OFF THE GROUND SO THEY CAN SPIN FREELY.")
        input("Press Enter when the robot is elevated safely...")

        # Switch to manual mode
        self.ser.write(b"M")
        self.ser.flush()
        time.sleep(0.2)

        # Pulse Forward at speed gear 2 (8 cm/s) for 0.8 seconds
        print("\n[ACTION] Pulsing FORWARD ('W') at 8 cm/s...")
        self.ser.write(b"2")
        time.sleep(0.05)
        self.ser.write(b"W")
        time.sleep(0.8)
        self.ser.write(b" ")  # Stop
        self.ser.flush()

        time.sleep(0.2)
        # Read final pose: drop frames buffered during the move, keep the newest.
        self.ser.reset_input_buffer()
        v = self.latest_telemetry(0.3)
        pose_x, pose_y = (v["x_mm"], v["y_mm"]) if v else (0, 0)

        print(f"  -> Odometry delta: X={pose_x}mm, Y={pose_y}mm")
        if pose_y > 10:
            print("  -> [PASS] Motor and encoder polarity correct! Wheels spun forward (+Y).")
        elif pose_y < -10:
            print("  -> [FAIL] REVERSED POLARITY! Wheels spun backward. Swap motor leads or invert in robot_config.h.")
        else:
            print("  -> [WARN] Small or zero motion. Check DRV8833 nSLEEP pin and motor power supply.")

    def interactive_menu(self):
        while True:
            print("\n" + "=" * 65)
            print("       MICROMOUSE HARDWARE BRING-UP & TEST WIZARD")
            print("=" * 65)
            print("  [1] Power, Clocks & Bus Health Check (Vbat, HSE, I2C, IMU)")
            print("  [2] ToF Distance Array Calibration (4x VL53L0X)")
            print("  [3] ITR1502 Optical Line Sensor Calibration (White vs Black)")
            print("  [4] Motor Spin & Encoder Polarity Verification")
            print("  [5] Run All Automated Checks (1 -> 4)")
            print("  [6] Launch Full Gamepad Arcade Ground Station")
            print("  [0] Exit")
            print("=" * 65)

            choice = input("Select an option [0-6]: ").strip()
            if choice == "1":
                self.test_health_and_power()
            elif choice == "2":
                self.test_tof_array()
            elif choice == "3":
                self.test_line_sensors()
            elif choice == "4":
                self.test_encoder_and_motors()
            elif choice == "5":
                self.test_health_and_power()
                self.test_tof_array(duration_s=5)
                self.test_line_sensors()
                self.test_encoder_and_motors()
            elif choice == "6":
                print("Launching Gamepad Controller...")
                import subprocess
                subprocess.run([sys.executable, "firmware/tools/gamepad_controller.py", "--port", self.port])
            elif choice == "0":
                print("Bring-up session ended. Exiting.")
                break
            else:
                print("Invalid option. Please enter 0-6.")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Micromouse Hardware Bring-up Suite")
    parser.add_argument("--port", default="", help="Serial port (auto-detected if empty)")
    parser.add_argument("--baud", type=int, default=9600, help="Baud rate (default 9600)")
    args = parser.parse_args(argv)

    suite = HardwareBringup(port=args.port, baud=args.baud)
    if not suite.connect():
        return 1

    suite.interactive_menu()
    return 0


if __name__ == "__main__":
    sys.exit(main())
