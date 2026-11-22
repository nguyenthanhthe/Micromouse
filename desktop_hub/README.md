# Micromouse Agentic Control Hub & CLI-Anything Harness

Cổng giao tiếp duy nhất giữa Laptop và xe Micromouse (STM32F411CEU6 + module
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
python main.py --mock      # = --sim: xe ảo chạy trong sa bàn chữ U của sim/
python main.py --mac D9:B1:C3:D6:3F:DA --ipc-port 7742   # override
```

## Chế độ không phần cứng (mock/sim + keyboard)

- `--mock` (alias `--sim`): xe ảo chạy trong **sa bàn chữ U 180×120 cm thật** lấy
  thẳng từ `sim/arena.py` + `sim/layouts/official_2026-10-12.json`: 17 khối tĩnh
  10×10 chặn đường (SAT), vùng "CẤM ĐI TẮT" chặn cứng, bánh cán ra ngoài băng
  dính đen → `sim.rules.Scorer` trừ điểm, ToF đọc bằng `sim.sensors` đúng gá
  cảm biến PCB. Telemetry 20 Hz như xe thật.
- Không có tay cầm → tự chuyển sang **bàn phím + joystick ảo**: `W/S` hoặc `↑/↓` = ga
  ±50 %, `A/D` hoặc `←/→` = lái, `Space` = E-Stop, `R` = nhả phanh. Joystick ảo kéo
  chuột (thả tự về 0) + thanh trượt "Trần ga ảo" nằm ở cột phải GUI.
- Agent vẫn lái song song: `python cli/micromouse_cli.py drive --speed 40 --duration 2`.

## Sa bàn chữ U + trọng tài (`ui/widgets/arena_view.py`)

Widget vẽ trực tiếp hình học từ `sim.arena`: 5 tấm sàn 60×60, vùng cấm, băng dính
đen mép lan, vạch xuất phát/đích, 24 vạch chia phần tím, 17 khối tĩnh (cam) + khối
ngẫu nhiên (hồng), xe (thân/bánh/mũi hướng) theo toạ độ cm thật + vệt đường đi.
Bảng điểm đúng `sim.rules`: +10 khối tĩnh, +15 khối ngẫu nhiên, +40 về đích,
thưởng tốc độ, +10 chạy sạch, −5 cán vạch, −5 đổ khối, −10 chỉnh xe. Nút
**Reset Run** đưa xe về vạch xuất phát. CLI/IPC: `arena --get`, `arena --reset`.

## Hộp đen CSV (`core/telemetry_logger.py`)

`record --start` tạo `logs/flight_YYYYMMDD_HHMMSS.csv`, ghi 20 Hz đủ 13 cột
`timestamp, pitch, roll, encoder_trai, encoder_phai, tof1..3, vbat, speed_l, speed_r, flags,
trang_thai_may`. GUI: nút [🔴 Record] ↔ [⏹ Stop Recording] kèm số gói + thời gian.

## CLI cho Agent

```bash
python cli/micromouse_cli.py status --json            # kết nối, pin, RSSI, thống kê khung
python cli/micromouse_cli.py telemetry --snapshot     # MPU tilt + ToF + encoder
python cli/micromouse_cli.py drive --speed 50 --duration 1.5   # tối đa 5 s, hết giờ tự phanh
python cli/micromouse_cli.py arena --get | --reset    # điểm trọng tài + toạ độ xe (mock/sim)
python cli/micromouse_cli.py record --start | --stop  # hộp đen CSV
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
| Failsafe | firmware `app/binlink.c` | 500 ms không nhận khung hợp lệ → ngắt PWM, kéo phanh (DK_PHANH) |

## Web Dashboard + Hub CLI (localhost:8080)

```bash
cd desktop_hub
python server.py            # http://localhost:8080 — laptop nối thẳng HM-10 (MAC trong config.py)
python server.py --mock     # xe ảo trong sa bàn sim/ — không cần phần cứng
python server.py --bridge   # qua Android BLE bridge (chỉ khi laptop không nối thẳng được HM-10)
```

Một backend duy nhất (`server.py`): BLE nền (BleEngine) + tay cầm Xbox 60 Hz
(Arbitrator, B = E-Stop) + WebSocket `/ws` 20 Hz + `/api/cmd` nhận lệnh từ ô
CLI của dashboard hoặc coding agent. Frontend `web/index.html` (zero dependency,
sáng/tối) có 4 trang: **Chạy xe** (bản đồ có thể bật tắt 17 khối, 4 ô ngẫu nhiên,
đường đã lái, đường golden, vạch chia phần; các bước lái mẫu và chạy lại; kết quả
lượt gần nhất), **Cảm biến** (ToF, bánh xe, tay cầm, tư thế 3D, đường truyền),
**Nhật ký** (mọi dòng xe gửi lên, ô lệnh có lịch sử ↑↓) và **Tham số**. E-STOP nằm ở
thanh trên mọi trang. Khi Hub chết hoặc BLE ngắt, trang báo rõ và làm mờ số cũ.

**Tay cầm Xbox 360** (xử lý một lần duy nhất ở `core/arbitrator.py`):

| Nút | Tác dụng |
|---|---|
| Cần trái / cần phải | Lái. Xe đang ARMED, RECOVERY hoặc FINISHED tự vào MANUAL |
| B / A | E-STOP (chốt, xe từ chối mọi lệnh chạy) / nhả |
| Y | ARMED ⇄ MANUAL; ở trạng thái khác thì về ARMED |
| START | Chạy tự động (từ ARMED) / chạy tiếp (từ RECOVERY) |
| X | Hiệu chuẩn gyro, yaw = 0 (từ ARMED) |
| BACK | Lái mẫu: bắt đầu ghi (từ ARMED) / lưu đường (từ MANUAL); trạng thái khác bỏ qua |
| LB / RB / RT | Trần tốc độ −5 % / +5 % / turbo |

Tay cầm đọc bằng pygame (chạy cả khi cửa sổ trình duyệt không được chọn). Chỉ
khi pygame không thấy tay cầm mới dùng Web Gamepad API của trình duyệt, lúc đó
phải giữ tab dashboard được chọn. Không có cập nhật trong 0,5 s thì coi như
thả cần. Thanh vàng dưới HUD ghi lý do xe không theo tay cầm (E-STOP chốt,
BLE mất, xe đang tự chạy...). Log server ghi cả ra
`desktop_hub/logs/hub_<ngày>.log`, gồm các dòng `#` của xe, kết quả lệnh và
mỗi lần FSM đổi trạng thái.

CLI-Anything cho AI agent (tự mở kết nối BLE riêng, tắt server/GUI trước khi chạy):

```bash
python -m cli.hub_cli status --json     # telemetry đầy đủ dạng JSON
python -m cli.hub_cli run|stop|arm|man  # $RUN/$STOP/$ARM/$MAN
python -m cli.hub_cli cal gyro          # $CAL,GYRO
python -m cli.hub_cli drive --speed 30 --turn 0 --duration 1.0
```

## Giao thức

Downlink 8 byte @30 Hz: `[AA 55 | CMD SL SR FLAGS SEQ | CRC8]` — CRC8 trên 5
byte CMD..SEQ. CMD: 0x01 DRIVE, 0x02 BRAKE, 0x03 SET_SPEED, 0x04 CALIB_IMU,
0x05 SET_PID (SL/SR/FLAGS = raw kp/ki/kd, thang 0.005/0.05/0.005),
0x06 MODE (SL = 1 RUN, 2 ARM, 3 MANUAL, 4 RESUME, 5 CAL_GYRO; SR = token
1..127; FLAGS = tham số, vd vạch chia phần của RESUME). SEQ tăng mỗi khung:
xe đếm số bị hở thành "mất ↓".

Uplink 20 byte @10 Hz: `[55 AA | PH PH RL RL EL ER T0 T1 T2 T3 VB ST YW YW TS AK LO | CRC8]` —
CRC8 trên 17 byte dữ liệu; pitch/roll/yaw int16 0.1° (yaw ±180°, fusion gyro
MPU-6050 trong odometry), encoder int8 xung/100 ms, ToF cm ×4 theo XSHUT_1..4
(Diag-L +40°, Front-L +10°, Front-R -10°, Diag-R -40°; 0xFF = không có
target hoặc ≥ 255 cm), VBAT 0.1 V, STATUS bit0 failsafe, bit1 link, bit2 auto,
bit3 pin yếu, bits4–6 FSM, bit7 SW3 đang giữ. TS = bộ đếm khung uplink (Hub
đếm số bị hở thành "mất ↑"), AK = token MODE vừa xử lý (bit7 = bị từ chối),
LO = số khung downlink xe đếm là mất. 20 byte vừa đúng một notification HM-10.

**Lệnh đổi trạng thái không mất gói:** `$RUN`, `$ARM`, `$MAN`, `$RESUME[,n]`,
`$CAL,GYRO` (từ ô lệnh web, CLI hay nút Y/START/X) không đi ASCII nữa mà vào
hàng đợi MODE (`core/link_policy.py: ModeChannel`). Hub gửi lại cùng token mỗi
150 ms đến khi AK trả về (tối đa 3 s), xe chạy mỗi token đúng một lần, nên gửi
lại không thể khởi động hai lượt chạy. Kết quả hiện ở chip log:
`# hub: RUN ok`, `# hub: RUN refused (xe đang MANUAL)` hoặc `# hub: RUN timeout`.

**Failsafe 500 ms** chỉ dừng xe khi đang MANUAL. Lượt tự chạy không bị hủy khi
BLE chập chờn; muốn dừng thì bấm B (BRAKE). Khi E-STOP đang chốt (Hub gửi BRAKE
liên tục), xe từ chối mọi lệnh chạy, kể cả giữ SW3, và báo
`# RUN refused (...): hub E-STOP latched`; nhấn A để nhả.

Hai phía đối xứng: Python `core/framing.py` ↔ firmware `app/binlink.c`, đã
cross-verify bằng test host `firmware/tools/test_binlink.c` (khung C in ra
được giải mã lại trong `tests/test_framing.py::test_frame_from_firmware_c`).

Giao thức ASCII `$` cũ (bluetooth.c) vẫn sống chung cho `$SET`, `$STOP`, `$TEST`...:
byte `$` ở lúc rảnh frame được `hub_nhan_byte` nhường cho parser ASCII.

## Test

```bash
cd desktop_hub && python -m pytest tests -q      # 45 test: CRC, framing 15 byte,
                                                 # stress bấm, IPC, failsafe, ArenaSim
                                                 # (sa bàn U, trọng tài), mock robot, CSV
```

Phím tắt GUI: `Space` = E-Stop · `R` = nhả phanh · nút `B` tay cầm = E-Stop (chốt) ·
nút `A` = nhả.
