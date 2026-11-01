"""Theo dõi liên tục chân PA15 (START) và PB5 (MODE) trong 10 giây."""
import sys
import time
import subprocess
import struct

CLI_PATH = r"C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.202603051304\tools\bin\STM32_Programmer_CLI.exe"

def read_pins():
    cmd = [CLI_PATH, "-c", "port=SWD", "mode=HOTPLUG", "-r32", "0x40020010", "4", "-r32", "0x40020410", "4"]
    res = subprocess.run(cmd, capture_output=True, text=True)
    words = []
    for line in res.stdout.splitlines():
        line = line.strip()
        if ":" in line and line.startswith("0x"):
            parts = line.split(":")[1].split()
            for p in parts:
                try: words.append(int(p, 16))
                except ValueError: pass
    if len(words) >= 2:
        return (words[0] >> 15) & 1, (words[1] >> 5) & 1
    return None, None

if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    print("Bắt đầu theo dõi 10 lần (mỗi 0.5s). Hãy thử bấm/nhả nút START và MODE...")
    for i in range(10):
        pa15, pb5 = read_pins()
        t_str = time.strftime("%H:%M:%S")
        st_a = "1 (HIGH - NHẢ)" if pa15 == 1 else "0 (LOW - NHẤN)"
        st_b = "1 (HIGH - NHẢ)" if pb5 == 1 else "0 (LOW - NHẤN)"
        print(f"[{t_str}] START (PA15): {st_a} | MODE (PB5): {st_b}")
        time.sleep(0.5)
