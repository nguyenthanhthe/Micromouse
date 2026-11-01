import subprocess, time

CLI = r"C:\ST\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.202603051304\tools\bin\STM32_Programmer_CLI.exe"

def read_word(addr):
    cmd = [CLI, "-c", "port=SWD", "mode=HOTPLUG", "-r32", hex(addr), "4"]
    res = subprocess.run(cmd, capture_output=True, text=True)
    for line in res.stdout.splitlines():
        if line.startswith(f"0x{addr:08X}") or line.startswith(f"0x{addr:X}"):
            parts = line.split(":")[-1].strip().split()
            return int(parts[0], 16)
    return None

a_idr = read_word(0x40020010)
b_idr = read_word(0x40020410)

print(f"GPIOA->IDR: 0x{a_idr:08X}" if a_idr is not None else "Failed A")
print(f"GPIOB->IDR: 0x{b_idr:08X}" if b_idr is not None else "Failed B")
if a_idr is not None and b_idr is not None:
    print(f"PA15 logic level = {(a_idr >> 15) & 1}")
    print(f"PB5  logic level = {(b_idr >> 5) & 1}")
