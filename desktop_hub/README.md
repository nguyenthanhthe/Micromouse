# Micromouse Agentic Control Hub & CLI-Anything Harness

Cổng giao tiếp duy nhất giữa Laptop và xe Micromouse (STM32F401RCT6 + module
BLE HM-10/AT-09 trên header J10, USART1 115200). Cung cấp hai giao diện song
song trên **một** kết nối BLE:

- **Cockpit GUI** (PyQt6): HUD tay cầm Xbox 360 phát neon, đồ thị Pitch/Roll
  pyqtgraph, bảng tinh chỉnh tốc độ/expo/PID, E-Stop ưu tiên tuyệt đối.
- **CLI harness** (`cli/micromouse_cli.py`): chuẩn JSON cho AI Agent
  (GLM/Claude/Antigravity), không đụng BLE trực tiếp.

## Khởi chạy

```bash
cd desktop_hub
pip install PyQt6 bleak pyqtgraph pygame-ce   # bleak thường đã có

python main.py             # GUI + BLE + IPC server (127.0.0.1:7742)
python main.py --headless  # chỉ BLE + IPC, cho server/agent
python main.py --mac D9:B1:C3:D6:3F:DA --ipc-port 7742   # override
```

## CLI cho Agent

```bash
python cli/micromouse_cli.py status --json            # kết nối, pin, RSSI, thống kê khung
python cli/micromouse_cli.py telemetry --snapshot     # MPU tilt + ToF + encoder
python cli/micromouse_cli.py drive --speed 50 --duration 1.5   # tối đa 5 s, hết giờ tự phanh
python cli/micromouse_cli.py tune --kp 0.045 --ki 0.5 --kd 0.0
python cli/micromouse_cli.py set-speed --percent 70
python cli/micromouse_cli.py estop | release | calib
python cli/micromouse_cli.py flash --firmware ../fw.elf   # openocd/st-flash qua ST-Link
```

Exit code: `0` OK · `2` hub không chạy hoặc từ chối · `3` lỗi tác vụ · `4` flash lỗi.
Agent khác có thể nói thẳng với hub qua TCP `127.0.0.1:7742`: một dòng JSON
`{"cmd":"drive","speed":50,"duration":1.0}` → một dòng JSON response.

## Kiến trúc chống nghẽn BLE (vấn đề gốc: module HM-10 nghẽn buffer khi bấm liên tục)

| Lớp | File | Biện pháp |
|---|---|---|
| Trọng tài | `core/arbitrator.py` | E-Stop (nút B) > tay cầm > Agent > heartbeat; lệnh Agent hết hạn 5 s tự phanh |
| Hàng đợi | `core/link_policy.py` | Single-element drop-tail: lệnh mới ghi đè lệnh cũ, không bao giờ đầy |
| Tần suất | `core/link_policy.py` | Rate limiter 30 Hz, không tích luỹ burst |
| Đóng gói | `core/framing.py` | Khung nhị phân 8 byte + CRC8 (poly 0x07), không gửi ký tự rời rạc |
| Kết nối | `core/ble_engine.py` | Backoff 0.15→1.0 s, quét lại theo MAC rồi theo tên, đọc RSSI phát hiện link chết |
| Failsafe | firmware `app/binlink.c` | 500 ms không nhận khung hợp lệ → ngắt PWM, kéo phanh (CONTROL_BRAKE) |

## Giao thức

Downlink 8 byte @30 Hz: `[AA 55 | CMD SL SR FLAGS SEQ | CRC8]` — CRC8 trên 5
byte CMD..SEQ. CMD: 0x01 DRIVE, 0x02 BRAKE, 0x03 SET_SPEED, 0x04 CALIB_IMU,
0x05 SET_PID (SL/SR/FLAGS = raw kp/ki/kd, thang 0.005/0.05/0.005).

Uplink 14 byte @20 Hz: `[55 AA | PH PH RL RL EL ER T1 T2 T3 VB ST | CRC8]` —
CRC8 trên 11 byte dữ liệu; pitch/roll int16 0.1°, encoder int8 xung/50 ms,
ToF cm (0xFF = không có target), VBAT 0.1 V, STATUS bit0 failsafe, bit1 link,
bit2 auto, bit3 pin yếu, bits4–6 FSM.

Hai phía đối xứng: Python `core/framing.py` ↔ firmware `app/binlink.c`, đã
cross-verify bằng test host (`D:\Temp\m3build\test_binlink.c`).

Giao thức ASCII `$` cũ (link.c) vẫn sống chung: khi không có session nhị phân,
mọi byte không phải sync vẫn đi vào parser ASCII như trước.

## Test

```bash
cd desktop_hub && python -m pytest tests -q      # 22 test: CRC, framing,
                                                 # stress 50 lần bấm, IPC, failsafe
```

Phím tắt GUI: `Space` = E-Stop · nút `B` tay cầm = E-Stop (chốt) · `A` = nhả.
