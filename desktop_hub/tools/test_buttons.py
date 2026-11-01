"""Công cụ kiểm tra 2 nút bấm START (PA15) và MODE (PB5) qua ST-Link Hot-plug."""
import sys
import time
import subprocess
import struct

CLI_PATH = r"C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.202603051304\tools\bin\STM32_Programmer_CLI.exe"

def read_idr():
    cmd = [CLI_PATH, "-c", "port=SWD", "mode=HOTPLUG", "-r32", "0x40020010", "4", "-r32", "0x40020410", "4"]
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
    if len(words) >= 2:
        pa15 = (words[0] >> 15) & 1
        pb5 = (words[1] >> 5) & 1
        return pa15, pb5
    return None, None

if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    print("=" * 60)
    print("🔘 TEST 2 NÚT BẤM MICROMOUSE: START (PA15) & MODE (PB5)")
    print("=" * 60)
    print("Nhấn Ctrl+C để dừng.\n")
    
    last_btn = None
    for _ in range(5):
        pa15, pb5 = read_idr()
        if pa15 is not None:
            st_start = "ĐANG NHẤN (LOW)" if pa15 == 0 else "NHẢ (HIGH)"
            st_mode = "ĐANG NHẤN (LOW)" if pb5 == 0 else "NHẢ (HIGH)"
            print(f"Trạng thái: Nút START (PA15) = {st_start} | Nút MODE (PB5) = {st_mode}")
        time.sleep(0.5)
