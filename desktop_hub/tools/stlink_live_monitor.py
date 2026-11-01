"""Công cụ đọc trực tiếp cảm biến Micromouse qua ST-Link SWD (Hot-plug mode).
Không làm gián đoạn MCU, đọc trực tiếp từ SRAM của STM32F411.
"""
import math
import struct
import subprocess
import sys
import time

CLI_PATH = r"C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.202603051304\tools\bin\STM32_Programmer_CLI.exe"

def read_ram(addr: int, size: int) -> bytes:
    cmd = [CLI_PATH, "-c", "port=SWD", "mode=HOTPLUG", "-r32", hex(addr), str(size)]
    res = subprocess.run(cmd, capture_output=True, text=True)
    words = []
    for line in res.stdout.splitlines():
        line = line.strip()
        if ":" in line and line.startswith("0x"):
            parts = line.split(":")[1].split()
            for p in parts:
                try:
                    words.append(int(p, 16))
                except ValueError:
                    pass
    raw = b"".join(struct.pack("<I", w) for w in words)
    return raw[:size]

def get_telemetry():
    # 0x20000C70: s_accel_g (12B), s_gyro_z (4B), s_imu_int (1B), s_imu_ok (1B)
    raw_imu = read_ram(0x20000C70, 20)
    ax, ay, az, gz = struct.unpack("<ffff", raw_imu[:16])
    imu_ok = raw_imu[17] == 1

    # 0x20000C88: s_tof_next (1B), s_tof_mask (1B), fill (2B), s_tof_samples (4B)
    raw_tof_meta = read_ram(0x20000C88, 8)
    tof_mask = raw_tof_meta[1]
    tof_samples = struct.unpack("<I", raw_tof_meta[4:8])[0]

    # 0x20000CB0: s_range (4 x uint16)
    raw_ranges = read_ram(0x20000CB0, 8)
    t0, t1, t2, t3 = struct.unpack("<HHHH", raw_ranges)

    # 0x20000BAC: s_enc_total_r (4B), s_enc_total_l (4B)
    raw_enc = read_ram(0x20000BAC, 8)
    enc_r, enc_l = struct.unpack("<ii", raw_enc)

    # 0x20000024: s_vbat (4B float)
    raw_vbat = read_ram(0x20000024, 4)
    vbat = struct.unpack("<f", raw_vbat)[0]

    # 0x20000B64: s_state (1B)
    raw_state = read_ram(0x20000B64, 4)
    state = raw_state[0]

    # Calculate Pitch & Roll
    denom = max(0.05, abs(az))
    pitch = math.atan2(ax, denom) * 57.29578
    roll = math.atan2(ay, denom) * 57.29578

    return {
        "imu_ok": imu_ok, "ax": ax, "ay": ay, "az": az, "gz": gz,
        "pitch": pitch, "roll": roll,
        "tof_mask": tof_mask, "tof_samples": tof_samples,
        "tof": [t0, t1, t2, t3],
        "enc_l": enc_l, "enc_r": enc_r,
        "vbat": vbat, "state": state
    }

if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    t = get_telemetry()
    state_names = ["ARMED", "START_DELAY", "RUN", "RECOVERY", "FINISHED", "MANUAL", "CALIBRATE"]
    st_name = state_names[t["state"]] if t["state"] < len(state_names) else f"UNKNOWN({t['state']})"

    print("=" * 60)
    print("🚀 BÁO CÁO THÔNG SỐ CẢM BIẾN ROBOT MICROMOUSE (VIA ST-LINK)")
    print("=" * 60)
    print(f"Trạng thái FSM:     {st_name} (Code: {t['state']})")
    print(f"Điện áp VBAT:       {t['vbat']:.2f} V (Nguồn USB / Bench)")
    print("-" * 60)
    print(f"📦 1. IMU MPU-6050: {'[OK]' if t['imu_ok'] else '[ERROR]'}")
    print(f"   • Gia tốc (g):   X = {t['ax']:+.3f} g | Y = {t['ay']:+.3f} g | Z = {t['az']:+.3f} g")
    print(f"   • Góc nghiêng:   Pitch = {t['pitch']:+.1f}° | Roll = {t['roll']:+.1f}°")
    print(f"   • Vận tốc góc:   Gyro Z = {t['gz']:+.4f} rad/s")
    print("-" * 60)
    print(f"🎯 2. ToF Khoảng cách (VL53L0X) [Mask: {t['tof_mask']:#04x}]:")
    print(f"   • [0] Diag-L  (Trái chéo):  {t['tof'][0]} mm ({t['tof'][0]/10:.1f} cm)")
    print(f"   • [1] Front-L (Trước trái): {t['tof'][1]} mm ({t['tof'][1]/10:.1f} cm)")
    print(f"   • [2] Front-R (Trước phải): {t['tof'][2]} mm ({t['tof'][2]/10:.1f} cm)")
    print(f"   • [3] Diag-R  (Phải chéo):  {t['tof'][3]} mm ({t['tof'][3]/10:.1f} cm)")
    print(f"   • Tổng số mẫu quét:         {t['tof_samples']:,} mẫu")
    print("-" * 60)
    print("🔄 3. Encoder Quang Bánh Xe:")
    print(f"   • Bánh trái (Left):         {t['enc_l']} xung")
    print(f"   • Bánh phải (Right):        {t['enc_r']} xung")
    print("=" * 60)
