"""Test live telemetry reception from Micromouse over BLE."""
import asyncio
import sys
import time
from bleak import BleakScanner, BleakClient

sys.path.insert(0, r"d:\Project\Mircomouse\desktop_hub")
from core.framing import TelemetryParser, build_command, CMD_SET_SPEED

MAC = "D9:B1:C3:D6:3F:DA"
CHAR_UUID = "0000ffe1-0000-1000-8000-00805f9b34fb"

async def main():
    print(f"Scanning for HC-05 ({MAC})...")
    device = None
    for attempt in range(5):
        devices = await BleakScanner.discover(timeout=4.0)
        device = next((d for d in devices if d.address.upper() == MAC.upper()), None)
        if device:
            print(f"Found {device.name} on attempt {attempt + 1}!")
            break
        print(f"Attempt {attempt + 1} not seen, retrying...")
        await asyncio.sleep(0.5)

    if not device:
        print("Device not found after 5 attempts.")
        sys.exit(1)

    print("Connecting to BLE peripheral...")
    client = None
    for c_att in range(3):
        try:
            client = BleakClient(device, timeout=15.0)
            await client.connect()
            if client.is_connected:
                print(f"Connected: {client.is_connected} on attempt {c_att+1}")
                break
        except Exception as e:
            print(f"Connect attempt {c_att+1} note: {e}")
            await asyncio.sleep(1.0)
    else:
        print("Failed to connect after 3 attempts.")
        sys.exit(1)

    try:
        parser = TelemetryParser()
        raw_bytes = bytearray()
        packet_count = 0

        def on_telemetry(sender, data):
            nonlocal packet_count
            b = bytes(data)
            raw_bytes.extend(b)
            if len(raw_bytes) <= 500:
                print(f"[RAW chunk len={len(b)}] {b.decode('latin1', errors='replace')!r} | hex: {b.hex(' ')}")
            frames = parser.feed(b)
            for t in frames:
                packet_count += 1
                print(f"[{packet_count:3d}] "
                      f"Pitch: {t.pitch_deg:5.1f}° | "
                      f"Roll: {t.roll_deg:5.1f}° | "
                      f"Enc: [L={t.enc_l:3d}, R={t.enc_r:3d}] | "
                      f"ToF: [L40={t.tof0_cm:2d}, L10={t.tof1_cm:2d}, R10={t.tof2_cm:2d}, R40={t.tof3_cm:2d}] cm | "
                      f"Vbat: {t.vbat_v:4.1f}V | "
                      f"FSM: {t.state}")

        await client.start_notify(CHAR_UUID, on_telemetry)
        print("Subscribed to telemetry (0xFFE1).")

        # Also send a gentle 0-speed keepalive command to trigger downlink ACK
        cmd_pkt = build_command(CMD_SET_SPEED, speed_l=0, speed_r=0, seq=1)
        try:
            await client.write_gatt_char(CHAR_UUID, cmd_pkt, response=True)
            print(f"Sent keepalive command ({list(cmd_pkt)})")
        except Exception as e:
            print(f"Write note: {e}")

        print("\nStreaming live telemetry for 10 seconds... (Rotate board or turn wheels!)")
        t0 = time.monotonic()
        while time.monotonic() - t0 < 10.0:
            await asyncio.sleep(0.5)

        await client.stop_notify(CHAR_UUID)
        print("\n" + "="*60)
        print(f"Test complete! Total raw bytes received: {len(raw_bytes)}")
        print(f"Total valid telemetry packets parsed: {packet_count}")
        print(f"CRC errors: {parser.crc_errors}")
        print("="*60)
    finally:
        await client.disconnect()
        print("Disconnected cleanly.")

if __name__ == "__main__":
    asyncio.run(main())
