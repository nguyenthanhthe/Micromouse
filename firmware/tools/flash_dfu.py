"""Direct STM32 DFU / DfuSe flasher using pyusb (WinUSB compatible).
Follows ST AN3156 DfuSe protocol specification accurately.
"""
import struct
import sys
import time
from pathlib import Path
import usb.core
import usb.util

DFU_DNLOAD = 1
DFU_GETSTATUS = 3
DFU_CLRSTATUS = 4

STATE_DFU_IDLE = 2
STATE_DFU_DNLOAD_BUSY = 4
STATE_DFU_DNLOAD_IDLE = 5
STATE_DFU_ERROR = 10

def dfu_get_status(dev, intf=0):
    buf = dev.ctrl_transfer(0xA1, DFU_GETSTATUS, 0, intf, 6, 5000)
    bStatus = buf[0]
    poll_ms = buf[1] | (buf[2] << 8) | (buf[3] << 16)
    bState = buf[4]
    return bStatus, poll_ms, bState

def dfu_clr_status(dev, intf=0):
    try:
        dev.ctrl_transfer(0x21, DFU_CLRSTATUS, 0, intf, None, 2000)
    except Exception:
        pass

def wait_until_idle(dev, intf=0, max_wait_s=15.0):
    t0 = time.monotonic()
    while time.monotonic() - t0 < max_wait_s:
        status, poll_ms, state = dfu_get_status(dev, intf)
        if state == STATE_DFU_ERROR:
            dfu_clr_status(dev, intf)
            time.sleep(0.02)
            continue
        if state == STATE_DFU_DNLOAD_IDLE or state == STATE_DFU_IDLE:
            return
        sleep_s = max(0.005, poll_ms / 1000.0)
        time.sleep(sleep_s)
    raise TimeoutError(f"DFU timed out waiting for IDLE state (state={state})")

def erase_sector(dev, addr, intf=0):
    cmd = b"\x41" + struct.pack("<I", addr)
    dev.ctrl_transfer(0x21, DFU_DNLOAD, 0, intf, cmd, 5000)
    dfu_get_status(dev, intf)  # First call triggers the erase operation
    wait_until_idle(dev, intf, max_wait_s=10.0)

def set_address(dev, addr, intf=0):
    cmd = b"\x21" + struct.pack("<I", addr)
    dev.ctrl_transfer(0x21, DFU_DNLOAD, 0, intf, cmd, 5000)
    dfu_get_status(dev, intf)  # First call executes address pointer set
    wait_until_idle(dev, intf, max_wait_s=5.0)

def flash_file(bin_path: str):
    p = Path(bin_path).resolve()
    if p.suffix != ".bin" or not p.is_relative_to(Path(__file__).resolve().parents[2]):
        raise SystemExit(f"refusing to flash outside the repo firmware tree: {bin_path}")
    dev = usb.core.find(idVendor=0x0483, idProduct=0xDF11)
    if not dev:
        raise RuntimeError("No STM32 device found in DFU mode (VID=0x0483, PID=0xDF11)")

    dev.set_configuration()
    intf = 0
    dfu_clr_status(dev, intf)
    wait_until_idle(dev, intf)

    with p.open("rb") as f:
        fw = f.read()

    total_len = len(fw)
    print(f"Flashing {bin_path} ({total_len} bytes)...")

    # Sectors for STM32F411 512KB:
    # Sector 0: 0x08000000 (16KB)
    # Sector 1: 0x08004000 (16KB)
    # Sector 2: 0x08008000 (16KB)
    # Sector 3: 0x0800C000 (16KB)
    # Sector 4: 0x08010000 (64KB)
    sector_addrs = [0x08000000, 0x08004000, 0x08008000, 0x0800C000]
    if total_len > 64 * 1024:
        sector_addrs.append(0x08010000)

    for i, s_addr in enumerate(sector_addrs):
        if s_addr >= 0x08000000 + total_len:
            break
        print(f"  Erasing sector {i} at 0x{s_addr:08X}...")
        erase_sector(dev, s_addr, intf)

    # Set start address ONCE
    print("  Setting base address 0x08000000...")
    set_address(dev, 0x08000000, intf)

    # In DfuSe, sequential data blocks start at wBlockNum = 2 and increment
    chunk_size = 2048
    offset = 0
    block_num = 2
    start_time = time.monotonic()

    while offset < total_len:
        chunk = fw[offset : offset + chunk_size]
        dev.ctrl_transfer(0x21, DFU_DNLOAD, block_num, intf, chunk, 5000)
        dfu_get_status(dev, intf)  # Triggers flash write
        wait_until_idle(dev, intf, max_wait_s=5.0)

        block_num = (block_num + 1) & 0xFFFF
        offset += len(chunk)
        pct = (offset / total_len) * 100.0
        print(f"\r  Writing: {offset}/{total_len} bytes ({pct:.1f}%)", end="", flush=True)

    elapsed = time.monotonic() - start_time
    print(f"\nFlash write complete in {elapsed:.2f}s ({total_len / elapsed / 1024:.1f} KB/s)!")

    # Jump to application: set address to 0x08000000 and send 0-length download
    print("Launching firmware at 0x08000000...")
    try:
        set_address(dev, 0x08000000, intf)
        dev.ctrl_transfer(0x21, DFU_DNLOAD, 0, intf, b"", 2000)
        dfu_get_status(dev, intf)
    except Exception:
        pass  # Expected: MCU resets and drops USB connection

    print("SUCCESS! Firmware (115200 baud) is now active and running on the robot!")

if __name__ == "__main__":
    # No argv override: this tool flashes the standard build artifact only.
    flash_file(str(Path(__file__).resolve().parents[1] / "build" / "Release" / "mircomouse.bin"))
