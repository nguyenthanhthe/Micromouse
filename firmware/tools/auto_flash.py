import sys
import time
import usb.core

sys.path.insert(0, r"d:\Project\Mircomouse\firmware\tools")
import pydfu

def main():
    bin_path = r"d:\Project\Mircomouse\firmware\build\Release\mircomouse.bin"
    with open(bin_path, "rb") as f:
        fw_data = f.read()

    print(f"Firmware size: {len(fw_data)} bytes.")
    print("Waiting for STM32 DFU device (0x0483:0xDF11)...")

    dev = None
    for i in range(600):
        dev = usb.core.find(idVendor=0x0483, idProduct=0xDF11)
        if dev:
            print("STM32 DFU device detected!")
            break
        time.sleep(0.5)
    else:
        print("Timeout waiting for DFU device.")
        sys.exit(1)

    time.sleep(0.5)
    pydfu.init()

    elem = {"addr": 0x08000000, "size": len(fw_data), "data": fw_data}
    print(f"Programming {len(fw_data)} bytes to 0x08000000...")
    pydfu.write_elements([elem], mass_erase_used=False, progress=pydfu.cli_progress)
    print("\nProgramming complete! Launching application...")

    try:
        pydfu.exit_dfu()
    except Exception as e:
        print(f"Application started (device disconnected from DFU: {e})")

    print("\n==========================================")
    print("FLASH SUCCESSFUL! Firmware is now running!")
    print("==========================================")

if __name__ == "__main__":
    main()
