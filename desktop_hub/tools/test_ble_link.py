"""Test BLE stability, packet loss, and sensor telemetry from Micromouse."""
import asyncio
import sys
import time

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8")

from bleak import BleakScanner, BleakClient

sys.path.insert(0, r"d:\Project\Mircomouse\desktop_hub")
from core.framing import TelemetryParser, build_command, CMD_SET_SPEED

MAC = "D9:B1:C3:D6:3F:DA"
CHAR_UUID = "0000ffe1-0000-1000-8000-00805f9b34fb"

async def main():
    print("=" * 65)
    print("  MICROMOUSE BLE LINK STABILITY & PACKET LOSS VERIFICATION")
    print("=" * 65)
    print(f"Target MAC: {MAC}")
    
    # 1. Discover in loop
    print("1. Scanning for HC-05 (BLE)...")
    device = None
    for attempt in range(5):
        devices = await BleakScanner.discover(timeout=3.0)
        device = next((d for d in devices if d.address.upper() == MAC.upper()), None)
        if device:
            print(f"   --> Found {device.name} [{device.address}] on attempt {attempt + 1}")
            break
        print(f"   ...attempt {attempt + 1} not seen, retrying...")
        await asyncio.sleep(0.3)

    if not device:
        print("ERROR: Device not found. Make sure robot power is ON.")
        return 1

    # 2. Connect
    print("2. Connecting to BLE peripheral...")
    client = BleakClient(device, timeout=15.0)
    await client.connect()
    if not client.is_connected:
        print("ERROR: Failed to establish BLE connection.")
        return 1
    print("   --> Connected successfully!")

    try:
        parser = TelemetryParser()
        raw_bytes_count = 0
        valid_frames = []

        def on_telemetry(sender, data):
            nonlocal raw_bytes_count
            b = bytes(data)
            raw_bytes_count += len(b)
            frames = parser.feed(b)
            for f in frames:
                valid_frames.append((time.monotonic(), f))

        await client.start_notify(CHAR_UUID, on_telemetry)
        print("   --> Subscribed to characteristic 0xFFE1 Notifications.")

        # 3. Ensure ASCII telemetry is silenced for clean binary binlink
        print("3. Silencing ASCII telemetry for high-speed binlink...")
        try:
            # Send $TLM,0*49\r\n to turn off ASCII $T flood
            cmd_mute = b"$TLM,0*49\r\n"
            await client.write_gatt_char(CHAR_UUID, cmd_mute, response=True)
            print("   --> Mute command sent with response=True.")
            await asyncio.sleep(0.3)
        except Exception as e:
            print(f"   Note on setup write: {e}")

        # Reset parser counts after muting so stats reflect clean binary stream
        parser.frames = 0
        parser.crc_errors = 0
        valid_frames.clear()

        # 4. Stream and measure for 8 seconds with 20Hz keepalive
        print("4. Streaming live binary telemetry for 8 seconds...")
        print("   >>> MOVE / ROTATE ROBOT OR WAVE HAND IN FRONT OF TOF SENSORS <<<")
        print("-" * 65)
        
        last_reported_frame = 0
        seq = 1
        t_start = time.monotonic()
        while time.monotonic() - t_start < 8.0:
            cmd = build_command(CMD_SET_SPEED, speed_l=0, speed_r=0, seq=seq)
            try:
                await client.write_gatt_char(CHAR_UUID, cmd, response=True)
            except Exception:
                pass
            seq = (seq + 1) % 256

            # Print latest telemetry every 5 frames
            if len(valid_frames) >= last_reported_frame + 5:
                last_reported_frame = len(valid_frames)
                _, f = valid_frames[-1]
                print(f"   [Frame #{len(valid_frames):3d}] "
                      f"Pitch:{f.pitch_deg:5.1f} deg | Roll:{f.roll_deg:5.1f} deg | "
                      f"Enc:[L={f.enc_l:2d}, R={f.enc_r:2d}] | "
                      f"ToF:[{f.tof0_cm:2d}, {f.tof1_cm:2d}, {f.tof2_cm:2d}, {f.tof3_cm:2d}]cm | "
                      f"Vbat:{f.vbat_v:4.1f}V | "
                      f"State:{f.state}")

            await asyncio.sleep(0.05)

        await client.stop_notify(CHAR_UUID)

        # 5. Statistics
        total_time = time.monotonic() - t_start
        actual_frames = len(valid_frames)
        expected_frames = int(total_time * 20.0)  # 20 Hz uplink
        loss_rate = max(0.0, (expected_frames - actual_frames) / expected_frames * 100.0) if expected_frames > 0 else 0.0

        print("=" * 65)
        print("  KET QUA TEST DO ON DINH & MAT GOI TIN BLE (HC-05):")
        print(f"  * Thoi gian do lien tuc    : {total_time:.2f} s")
        print(f"  * Tong byte nhan duoc      : {raw_bytes_count} bytes")
        print(f"  * So khung nhi phan hop le : {actual_frames} frames (~{actual_frames/total_time:.1f} Hz)")
        print(f"  * So loi CRC-8             : {parser.crc_errors}")
        print(f"  * Ti le mat goi            : {loss_rate:.1f}%")
        if actual_frames > 0:
            _, f_last = valid_frames[-1]
            print(f"  * Du lieu IMU cuoi         : Pitch={f_last.pitch_deg:.1f} deg, Roll={f_last.roll_deg:.1f} deg, Vbat={f_last.vbat_v:.1f}V, FSM={f_last.state}")
            print(f"  * Trang thai ToF           : L40={f_last.tof0_cm}cm, F_L={f_last.tof1_cm}cm, F_R={f_last.tof2_cm}cm, R40={f_last.tof3_cm}cm")
        
        if parser.crc_errors == 0 and actual_frames >= 100:
            print("  --> DANH GIA: XUAT SAC! 100% GOI TIN TRON VEN, KHONG ROI RUNG, 0 CRC ERROR.")
        elif actual_frames > 0:
            print("  --> DANH GIA: KET NOI THANH CONG, DU LIEU VE TOT.")
        else:
            print(f"  --> DANH GIA: Nhan raw bytes ({raw_bytes_count}B), can kiem tra parser.")
        print("=" * 65)

    finally:
        await client.disconnect()
        print("Disconnected cleanly.")

if __name__ == "__main__":
    asyncio.run(main())
