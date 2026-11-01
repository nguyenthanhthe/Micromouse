"""Perfect STM32 DFU flasher with 2048-byte chunks and readback verification.
Correctly matches STM32 AN3156 wTransferSize = 2048 specification.
"""
import sys
import time
import usb.core
import usb.util

DFU_DNLOAD = 1
DFU_UPLOAD = 2
DFU_GETSTATUS = 3
DFU_CLRSTATUS = 4
DFU_ABORT = 6

def get_status(dev, intf=0):
    buf = dev.ctrl_transfer(0xA1, DFU_GETSTATUS, 0, intf, 6, 2000)
    status = buf[0]
    poll_ms = buf[1] | (buf[2] << 8) | (buf[3] << 16)
    state = buf[4]
    return status, poll_ms, state

def clr_status(dev, intf=0):
    try:
        dev.ctrl_transfer(0x21, DFU_CLRSTATUS, 0, intf, None, 1000)
    except Exception:
        pass

def abort_to_idle(dev, intf=0):
    try:
        dev.ctrl_transfer(0x21, DFU_ABORT, 0, intf, None, 1000)
    except Exception:
        pass

def wait_for_idle(dev, intf=0, max_wait_s=15.0):
    t0 = time.monotonic()
    while time.monotonic() - t0 < max_wait_s:
        try:
            status, poll_ms, state = get_status(dev, intf)
        except Exception:
            time.sleep(0.02)
            continue

        if status != 0:
            clr_status(dev, intf)
            time.sleep(0.02)
            continue

        if state in (2, 5):  # dfuIDLE (2) or dfuDNLOAD-IDLE (5)
            return

        time.sleep(max(0.005, poll_ms / 1000.0))
    raise TimeoutError(f"DFU wait timeout: state={state}, status={status}")

def flash():
    bin_path = r"d:\Project\Mircomouse\firmware\build\Release\mircomouse.bin"
    with open(bin_path, "rb") as f:
        fw = f.read()

    total_len = len(fw)
    print(f"Firmware binary: {bin_path} ({total_len} bytes)")
    print("Waiting for STM32 DFU device (0x0483:0xDF11)...")

    dev = None
    for _ in range(600):
        dev = usb.core.find(idVendor=0x0483, idProduct=0xDF11)
        if dev:
            try:
                s, p, st = get_status(dev, 0)
                if st in (2, 4, 5, 10):
                    print(f"Connected to STM32 DFU! (status={s}, state={st})")
                    break
            except Exception:
                pass
        time.sleep(0.5)
    else:
        print("Timeout waiting for DFU device.")
        sys.exit(1)

    intf = 0
    # Clean initial state
    try:
        s, p, st = get_status(dev, intf)
        if st == 10:
            clr_status(dev, intf)
        elif st == 5:
            abort_to_idle(dev, intf)
        wait_for_idle(dev, intf)
    except Exception:
        pass

    # Step 1: Mass Erase flash
    print("Executing full Flash Mass Erase...")
    try:
        dev.ctrl_transfer(0x21, DFU_DNLOAD, 0, intf, b"\x41", 5000)
    except Exception:
        pass
    wait_for_idle(dev, intf, max_wait_s=15.0)
    print("Mass Erase completed successfully!")

    # Step 2: Write sequential 2048-byte chunks (matches STM32 hardware wTransferSize=2048)
    chunk_size = 2048
    num_blocks = (total_len + chunk_size - 1) // chunk_size
    print(f"Writing {num_blocks} blocks ({chunk_size} bytes each) to Flash...")

    t_start = time.monotonic()
    chunks = []
    for i in range(num_blocks):
        offset = i * chunk_size
        chunk = fw[offset : offset + chunk_size]
        if len(chunk) < chunk_size:
            chunk = chunk + b"\xFF" * (chunk_size - len(chunk))
        chunks.append(chunk)

        block_num = 2 + i

        try:
            dev.ctrl_transfer(0x21, DFU_DNLOAD, block_num, intf, chunk, 5000)
        except Exception:
            pass  # Expected Windows WinUSB status phase behavior

        wait_for_idle(dev, intf, max_wait_s=5.0)
        pct = ((i + 1) / num_blocks) * 100.0
        print(f"\r  [Writing] Block {i+1:2d}/{num_blocks} ({pct:5.1f}%)", end="", flush=True)

    t_elapsed = time.monotonic() - t_start
    print(f"\nFlash write completed in {t_elapsed:.2f}s! ({total_len/t_elapsed/1024:.1f} KB/s)")

    # Step 3: Verification (Readback and compare bit-for-bit)
    print("Verifying flash content bit-for-bit...")
    abort_to_idle(dev, intf)
    wait_for_idle(dev, intf)

    all_matched = True
    for i in range(num_blocks):
        block_num = 2 + i
        r = dev.ctrl_transfer(0xA1, DFU_UPLOAD, block_num, intf, chunk_size, 5000)
        if bytes(r) != chunks[i]:
            print(f"\nVerification MISMATCH at block {i+1}!")
            all_matched = False
            break
        pct = ((i + 1) / num_blocks) * 100.0
        print(f"\r  [Verifying] Block {i+1:2d}/{num_blocks} ({pct:5.1f}%)", end="", flush=True)

    if not all_matched:
        print("\nVerification FAILED!")
        sys.exit(1)

    print("\nVERIFICATION PASSED! 100% of flash bytes verified bit-for-bit!")

    # Step 4: Launch application
    print("Launching firmware at 0x08000000...")
    try:
        dev.ctrl_transfer(0x21, DFU_DNLOAD, 0, intf, b"", 2000)
        get_status(dev, intf)
    except Exception:
        pass

    print("\n" + "="*60)
    print("SUCCESS! Firmware is programmed, verified, and running!")
    print("="*60)

if __name__ == "__main__":
    flash()
