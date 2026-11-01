"""Khởi chạy Micromouse Agentic Control Hub.

  python main.py              # GUI cockpit + BLE + IPC server
  python main.py --headless   # chỉ BLE + IPC (không GUI) — cho server / AI Agent
  python main.py --mock       # robot ảo thay BLE thật (không cần phần cứng)
"""
from __future__ import annotations

import argparse
import logging
import sys
import time

if sys.stdout.encoding != "utf-8":
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass


def main() -> None:
    ap = argparse.ArgumentParser(description="Micromouse Agentic Control Hub")
    ap.add_argument("--headless", action="store_true", help="không mở GUI, chỉ BLE + IPC")
    ap.add_argument("--mock", "--sim", dest="mock", action="store_true",
                    help="xe ảo chạy trong sa bàn chữ U của sim/ (không cần BLE/xe thật)")
    ap.add_argument("--mac", help="địa chỉ BLE override (mặc định lấy từ config.py)")
    ap.add_argument("--ipc-port", type=int, help="cổng IPC override")
    ap.add_argument("--verbose", action="store_true")
    args = ap.parse_args()

    logging.basicConfig(level=logging.DEBUG if args.verbose else logging.INFO,
                        format="%(asctime)s %(levelname)-5s %(name)s: %(message)s")

    import config
    if args.mac:
        config.BLE_MAC = args.mac
    if args.ipc_port:
        config.IPC_PORT = args.ipc_port

    from core.ble_engine import BleEngine
    from core.ipc import serve as ipc_serve

    engine = BleEngine(ipc_server=ipc_serve, mock=args.mock)
    engine.start()

    if args.headless:
        mode = "MOCK ROBOT" if args.mock else config.BLE_MAC
        print(f"[hub] headless — {mode}, IPC {config.IPC_HOST}:{config.IPC_PORT}")
        try:
            while True:
                time.sleep(1.0)
                s = engine.status_dict()["ble"]
                arena = f" score={engine.sim.snapshot()['score']['score']:.0f}" if engine.sim else ""
                print(f"\r[hub] {s['state']:<10} tx={s['tx_frames']} rx={s['rx_frames']}"
                      f"{arena}    ", end="", flush=True)
        except KeyboardInterrupt:
            pass
        finally:
            engine.stop()
            print("\n[hub] đã dừng")
        return

    from PyQt6.QtWidgets import QApplication

    from ui.main_window import MainWindow

    app = QApplication([])
    win = MainWindow(engine)
    win.resize(1440, 920)
    win.show()
    app.exec()


if __name__ == "__main__":
    main()
