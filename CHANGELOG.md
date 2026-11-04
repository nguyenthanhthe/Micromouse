# CHANGELOG

Nhật ký dự án Micromouse, cập nhật 03/11/2026. Chỉ ghi kết quả đã kiểm tra được; số đo trên xe thật sẽ thêm khi có.

## Đã làm

### Phần cứng
- PCB 2 lớp, nguồn tách động lực và logic, DRV8833, 2 động cơ N20 có encoder, Black Pill STM32F411 đã lắp.
- 4 ToF VL53L0X (±10°, ±40°) và IMU MPU-6050 đọc ổn định trên xe.
- SW3 (PB5): đo 3,27 V khi nhả, 0,0 V khi bấm. Mạch nút hoạt động đúng (active-low), phần cứng không hỏng.

### Firmware
- Sửa dấu thành phần D trong `motor_pid.c`, khóa ngắt lồng được trong `odometry.c`.
- ToF lùi 50 ms khi I2C lỗi thật, không lùi khi cảm biến chỉ chưa có mẫu (`sensor_hub.c`).
- Đồng bộ USART1 và công cụ về 9600 baud: BLE là đường điều khiển chính nên ưu tiên ổn định. Lệnh 30 Hz và telemetry 10 Hz đều dùng dưới 30 % băng thông.
- Lần chạy thứ hai trở đi trong cùng một lần bật nguồn không còn rơi ngay vào RECOVERY với lý do `tracker stalled` (`step_run`).
- Giữ SW3 trong MANUAL giờ quay về ARMED, trước đây không có phản hồi nào (`step_manual`).
- Đã build ARM; chưa nạp hai sửa đổi SW3 và 9600 baud lên xe tại thời điểm ghi mục này.
- Lệnh MODE nhị phân (CMD 6) cho RUN/ARM/MANUAL/RESUME/CAL_GYRO: có token, xe trả ACK trong telemetry, mỗi token chạy đúng một lần (`binlink.c`). `HUB_START_ENABLE = 1` cho phép bắt đầu và chạy tiếp từ Hub, không phụ thuộc `LINK_BENCH_MODE`.
- Telemetry 17 → 20 byte: thêm bộ đếm khung uplink, ACK lệnh MODE, số khung downlink bị mất (xe đếm theo SEQ).
- Failsafe 500 ms chỉ dừng xe ở MANUAL. Trước đây Hub gửi `$RUN` thì ngưng heartbeat khoảng 0,66 s, failsafe phanh, xe vào RECOVERY với lý do `remote brake` ngay trong lúc đếm ngược.
- Khi Hub đang chốt E-STOP (gửi BRAKE liên tục), xe từ chối mọi lệnh chạy, kể cả giữ SW3, và báo `# RUN refused`. Trước đây xe vào START_DELAY rồi rơi ngay vào RECOVERY.
- LED đếm ngược (400/100 ms) khác LED lỗi RECOVERY (50/50 ms); log `# SW3 down` khi bấm và `# RUN request from <nguồn>`.
- ToF trong telemetry: sửa ngưỡng 254 mm thành 255 cm (trước đây vật xa hơn 25 cm hiện 255 = không có mục tiêu).
- Build ARM sạch (ROM 54,3 KB, RAM 45,3 KB, không heap); chưa nạp lên xe.

- Chạy tự hành không cần map (04/11/2026): `$REC,STOP` làm mượt và lấy mẫu lại đường đã lái ngay trên chip, lưu vào flash sector 7; `$RUN`, START và giữ SW3 chạy lại đường này, không cần nạp lại. Trong lượt chạy đường đã lái, bỏ khối chính thức, chỉnh theo tường, bypass và A*; xe chỉ dừng vì vật nằm trong dải 13 cm phía trước trên đường. Thêm `$REC,INFO`, `$REC,CLEAR`; dòng `# FINISH` có `xte_max` và `end`. Đã kiểm tra: `test_path_rec` 24/24, host matrix 12/12, `check_firmware` khớp, build ARM sạch (ROM 59,6 KB, RAM 54,1 KB, không heap). Đã nạp lên xe, Hub bản mới đang chạy. Trên xe, xe không di chuyển: khởi động bình thường (`reset=SOFT` sau khi nạp), `$REC,INFO` trả lời, `$REC,START` rồi `$REC,STOP` khi chưa lái thì từ chối đúng (`too short`, `NAK,REC,BUILD`) và xe về ARMED. Lần lái mẫu đầu tiên: ghi flash được (73 điểm, 144 cm, `flash ok`, không reset). Lần chạy lại đầu ở 10 cm/s: xe bám hướng đường đến 78 cm (yaw -29° so với -29° của đường), rồi dừng vì một vật thật trước mặt bên trái (ToF trước-trái 10 cm, chéo trái 8 cm, đứng yên suốt 3 lần lùi thử), vào RECOVERY `blocked`, không va chạm; chưa xong đường. Nếu xe đúng trên đường thì điểm chạm ToF chỉ cách đường đã lái 1,9 cm, nên hoặc xe lệch so với lúc lái, hoặc vật đã đổi chỗ, chưa phân định được. Làm mượt chỉ dời đường tối đa 4 cm so với đường gốc. Lần lái mẫu thứ hai, êm hơn (đổi hướng gắt nhất 36° so với 74°), xe dừng sớm hơn, ở 44 cm: cảm biến chéo trái đọc 8 cm vào hộp giấy bên cạnh (trước-trái còn trống tới 110 cm), điểm chạm cách đường phía trước 5,6 cm, lọt dải 6,5 cm. Đó là dừng oan: xe đang đi qua hộp, không lao vào hộp. Đã sửa: khi chạy đường đã lái, chỉ 2 cảm biến phía trước mới báo chặn và dải hẹp còn 5 cm mỗi bên (thân xe 4,1 cm); cảm biến chéo vẫn còn ngưỡng 28 mm. Build sạch, **chưa nạp**, chưa thử. **Chưa thử:** về đích, lặp lại 5 lần, tắt bật nguồn để đọc lại flash. Chưa có: đường vòng quanh vật ngẫu nhiên, đặt lại xe theo Điều 5.

### Desktop Hub
- Nút LÁI MẪU, LƯU ĐƯỜNG, CHẠY, CHẠY TIẾP, ARMED trên dashboard; `GET /api/status`; `cli/car.py` để kỹ sư và coding agent điều khiển và đọc cảm biến qua Hub đang chạy, ghi `logs/run_<giờ>.csv` và in tổng kết. Đã thử trên xe, xe không di chuyển: `watch` đọc telemetry, `send $PING` có ACK, `run` từ chối khi xe không ở ARMED. Hub tests 83/83.
- Chẩn đoán failsafe 04/11/2026: 19:28:45-19:36:20 báo failsafe dồn dập kèm ghi GATT timeout, cả khi xe đứng yên ở ARMED và không có reset nào, nên không phải mất nguồn. Sau khi khởi động lại laptop, Hub và xe thì sạch (90 s ARMED, 0 failsafe), chủ xe lái thử sau đó báo ổn định. Nguyên nhân cụ thể phía laptop chưa rõ.
- Tay cầm Xbox 360 60 Hz, lệnh 30 Hz khung 8 byte có CRC-8, telemetry 17 byte qua BLE HM-10.
- Trọng tài lệnh: B dừng khẩn, A nhả, Y/START đổi ARMED và MANUAL, `$RUN` qua `/api/cmd` và CLI.
- Token lệnh MODE trên 100 bị `build_command` kẹp về 100 như tốc độ. Xe chạy lệnh đầu rồi trả ACK 100, Hub không khớp token nên báo `timeout`, và các lệnh sau (Y, START, X) bị xe coi là bản lặp nên mất hết đến khi token quay vòng về 1. Token khởi đầu ngẫu nhiên nên khoảng 21 % số lần mở Hub gặp lỗi này ngay từ đầu. Hệ số PID trên 100 bị kẹp theo cùng cách. Trước khi sửa, trên xe đo được `ack` = 100, 5 timeout, 0 ok. Sau khi sửa, xe trả ACK đủ các token 101..127 rồi quay vòng về 1..4 (77 ok; 5 timeout đều rơi vào lúc xe khởi động lại, xem mục dưới).
- Chưa giải quyết: vi điều khiển khởi động lại nhiều lần khi đang dùng (khoảng 23:21, 23:24, 23:26, 23:27 ngày 03/11), mỗi lần telemetry im khoảng 10-18 s, rồi xe về ARMED với `ack` = 0. Lần 23:53 bắt được khi đang lái, không có dây ST-Link: xe khởi động lại đúng lúc telemetry dừng và BLE cũng mất theo. Bằng chứng nghiêng về sụt nguồn chung (động cơ, HM-10 và vi điều khiển cùng đi qua SW1, Q1, buck 5 V), chưa chốt.
- Firmware báo nguyên nhân mỗi lần reset: khi Hub đã nối, xe gửi `# boot: reset=IWDG|BROWNOUT|POWER-ON|NRST|SOFT` ba lần rồi xóa cờ từ lúc khởi động, nên mỗi dòng chỉ nói về đúng lần reset đó. Đã nạp lên xe; ngay sau khi nạp, Hub ghi `reset=SOFT`.
- Sau khi đã nhận khung nhị phân hợp lệ, xe không nhận phím ASCII một byte nữa cho đến lần khởi động sau (`binlink_seen`). Trước đây khi phiên nhị phân tạm ngắt, byte rác lúc BLE vừa nối lọt thành phím lái: log có 51 và 58 dòng `# MAPPING DONE` (byte `X`), các phím W/A/S/D cũng có thể bị kích hoạt theo cách đó. Còn hở: byte rác trước khung đầu tiên sau khi khởi động, xe đang ở ARMED nên chỉ có `m`/`M` tác dụng. Công cụ bàn thử dùng phím (`hardware_bringup.py`) vẫn chạy khi chưa có Hub nối vào. Đã nạp lên xe; một lần restart Hub khi xe ở MANUAL không còn dòng này. Nguồn của byte rác chưa rõ.
- Đo trên xe: nạp firmware (chỉ reset vi điều khiển) lúc Hub đang nối thì BLE không ngắt và telemetry quay lại sau khoảng 2 s, khác với các lần lỗi khi lái (im 10-18 s, BLE mất theo).
- Kết quả 04/11/2026, 00:20: khi đang lái có pin, không dây ST-Link, xe mất telemetry và báo `# boot: reset=POWER-ON` (boot khoảng 00:20:11, đúng lúc telemetry dừng). Lần 00:21:52 cũng báo `POWER-ON`, và người lái xác nhận không gạt công tắc. Vậy không phải watchdog hay HardFault: điện áp 3,3 V của vi điều khiển đã tụt xuống dưới ngưỡng cấp nguồn lại. Đây là lỗi nguồn phần cứng; nghi vấn ban đầu gồm SW1, jack pin, Q1, buck 5 V và pin sụt khi động cơ kẹt.
- Nguyên nhân mất nguồn (04/11/2026, người lái xác định): đuôi xe bị lật khi chạy làm pin lỏng. Đã chèn xốp để giữ pin. Log Hub không còn `reset=POWER-ON` từ 01:02 đến khi mất kết nối lúc 01:36 (khoảng 34 phút), trong khi từ 00:20 đến 01:02 có 10 lần khởi động `POWER-ON` (có thể gồm cả lần người lái tự bật lại xe). Telemetry cuối báo 5,7 V, chưa đo lại bằng đồng hồ.
- Thanh cảnh báo mất telemetry không còn khuyên tắt/bật nguồn, vì Hub tự nối lại và tắt nguồn làm mất dấu vết.
- Đã xác nhận trên xe (03/11/2026, sau khi khởi động lại Hub): pygame đọc cần ổn định, encoder hai bánh chạy theo cần (tiến, lùi, xoay tại chỗ), mất khung xuống xe khoảng 2 %.
- Tay cầm rút ra hoặc ngủ giờ được phát hiện và tự gắn lại (`xbox_engine.py`). Trước đây đối tượng cũ đọc ra 0 mãi ở 60 Hz, Hub vẫn báo đã kết nối; với ưu tiên pygame, lỗi này khiến cần lái chết hẳn đến khi khởi động lại Hub. Có test mô phỏng rút/cắm (60/60 đạt); chưa thử rút/cắm thật trên xe.
- `$RUN`, `$ARM`, `$MAN`, `$RESUME[,n]`, `$CAL,GYRO` đi qua hàng đợi MODE (`ModeChannel`): gửi lại cùng token mỗi 150 ms đến khi có ACK, tối đa 3 s, kết quả hiện ở chip log (`# hub: RUN ok/refused/timeout`).
- Dashboard web và Qt hiện số khung mất ↑ (uplink) / ↓ (downlink), số lệnh ok, số lần gửi lại, số lần hết giờ.
- Android bridge khi nghẽn chỉ bỏ khung DRIVE cũ, không bỏ lệnh MODE, BRAKE hay ASCII.
- Tay cầm: trước đây mỗi lần bấm được xử lý hai lần (trình duyệt và server), nên Y đổi ARMED/MANUAL rồi đổi ngược lại ngay; cùng tay cầm còn được đọc qua cả pygame lẫn trình duyệt, nên cần lái nhảy giữa hai giá trị. Giờ chỉ server xử lý nút và chỉ dùng một nguồn (ưu tiên pygame); tay cầm im lặng quá 0,5 s thì coi như thả cần.
- Nút gọn lại: Y = ARMED ⇄ MANUAL (trạng thái khác về ARMED), START = chạy / chạy tiếp, cần lái kéo xe từ RECOVERY sang MANUAL (trước đây bị bỏ qua, tay cầm trông như chết sau mỗi lần dừng lượt chạy).
- Dashboard có thanh gợi ý lý do xe không theo tay cầm; log server ghi ra `desktop_hub/logs/hub_<ngày>.log`, gồm dòng `#` của xe, kết quả lệnh và đổi trạng thái FSM.
- `server.py` mặc định nối thẳng HM-10 từ laptop (Bleak). Android bridge chỉ còn là tùy chọn `--bridge`, vì nó chỉ cần cho module HC-05 clone cũ.

### Kiểm thử trên PC
- `check_firmware`: tham số firmware và mô phỏng khớp nhau.
- Test matrix `host_sim` 12/12: 10 kịch bản về đích, 2 kịch bản dừng an toàn bằng ToF.
- `test_a_star` đạt toàn bộ; test Desktop Hub 53/53 (thêm khung C ↔ Python, đếm mất gói, kênh MODE mất 30 % gói cả hai chiều: 300/300 lệnh tới đúng một lần).
- `test_binlink` (mới) 21/21; `test_link` 82/82.
- `sim.main --quick` 4/4 vị trí về đích, sau khi sửa bộ bám đường bị kẹt ở vị trí 4 `(125,35)`.
- Monte Carlo 40 lượt mỗi vị trí: 158/160 về đích, 143/160 chạy sạch.

### Tài liệu
- Slide giữa kỳ: thêm kiến trúc hệ thống, phần mềm 5 tầng, nhịp thời gian, hiện trạng; cập nhật số liệu theo firmware.
- Sửa 3 lỗi hiển thị trên dashboard (vòng điều khiển trên xe không bị ảnh hưởng vì dùng tổng `int32`):
  - **Encoder tràn:** byte `int8` chỉ chứa ±127 xung/100 ms (±15,2 cm/s), nên ở 28 cm/s đẩy cần tới lại hiện khoảng −22. Giờ mỗi đơn vị là 4 xung (`BINLINK_ENC_SCALE`), đủ tới 60 cm/s; phần chưa gửi được chuyển sang khung sau nên tổng không trôi.
  - **Tính đôi:** `integrate()` cộng cùng một khung telemetry 10 Hz hai lần vì chạy theo `/ws` 20 Hz. Giờ mỗi khung chỉ cộng một lần, theo `tseq`.
  - **Lệch hướng 90°:** vào MANUAL hoặc RUN, `odom.th` là 90° nhưng telemetry gửi thẳng số đó, nên dashboard vẽ xe quay ngang. Giờ `yaw` tính từ hướng xuất phát, và đặt đúng ngay từ lúc khởi động.
  - **Đã kiểm tra:** `test_binlink` 28/28, test Hub 64/64, `check_firmware` khớp, build ARM sạch (ROM 54,4 KB, RAM 45,3 KB, không heap). Trên Hub mock: dashboard báo 28,0 cm/s, đi −28,01 cm và +14,00 cm so với mô phỏng −28 cm và +14 cm. Đã nạp lên xe và khởi động lại Hub (04/11/2026, 02:07): telemetry 10,0 Hz, `crc err` 0, `yaw` = 0,0 lúc khởi động. Lái thật 60 s (02:24, pin 8,2 V): encoder đạt 508 xung/100 ms (mức tối đa của khung, 60,8 cm/s), 244/254 khung đẩy cần đúng dấu. 10 khung sai dấu có thể do trễ khi đổi chiều, chưa kiểm chứng. Chưa đo đẩy xe đúng 1 m, nên độ chính xác quãng đường trên xe thật chưa được xác nhận.
  - **Phải đổi cùng lúc:** nạp firmware rồi khởi động lại Hub. Nếu chỉ đổi một bên, encoder hiển thị sai 4 lần.
- Rà lỗi ẩn trong repo (04/11/2026), sửa các lỗi đã tái hiện được hoặc đọc code xác nhận. Đã nạp và khởi động lại Hub lúc 18:56: telemetry 10,0 Hz, `tof_mask=0xF`, `i2c_err=0`, lệnh `$STAT` và `$PING` có trả lời (xe chạy bằng nguồn ST-Link, bánh đứng yên). **Chưa thử khi xe chạy**, nên các bản sửa A*, Điều 5 và E-STOP mới được kiểm tra trên máy tính:
  - **Tìm đường vòng A* gần như không chạy được:** đích là cuối golden path, nằm sau vạch đích và ngoài vùng lưới. Trên map chính thức chỉ 2/24 vị trí tìm được đường, đúng với `# REPLAN: no route` đã thấy trên xe. Khi đặt đích vào trong sân, 14/22 đường lại cắt qua giữa chữ U vì vùng cấm chưa được chặn. Giờ đi được từ mọi điểm trên golden path, không đường nào cắt vùng cấm (`nav_bridge.cpp`).
  - **Chỉnh xe theo Điều 5 sai hướng:** luật đặt mũi xe theo chiều làn, firmware lại giả định theo hướng golden path, lệch tới 41° ở vạch 5, nên xe tin sai hướng ngay khi chạy tiếp. Giờ dùng `path_lane_heading()`, và xe in tọa độ cần đặt tâm trục khi chọn vạch.
  - **Bản thi (`LINK_BENCH_MODE = 0`):** chọn vạch bằng SW3 không có tác dụng vì giữ SW3 luôn chạy từ vạch 0, mà SW4 đã hỏng. Giờ giữ SW3 chạy từ vạch đã chọn. `app_fsm.c` biên dịch sạch với cấu hình thi.
  - **Vạch mặc định sau khi đã tìm đường vòng** tính theo quãng đường của đường vòng, nên báo vạch quá sớm. Giờ chiếu vị trí xe lên golden path.
  - **E-STOP trên Hub:** nhấn rồi nhả B trong lúc gửi lệnh ASCII (khoảng 0,76 s) hoặc 2 s đầu sau khi kết nối thì bị mất hẳn. `$RUN` gửi khi đang chốt E-STOP nằm chờ trong hàng đợi, và **xe tự chạy ngay khi nhả**. Giờ nút luôn được đọc, phanh không chờ, và lệnh chờ bị hủy kèm thông báo.
  - **Lệnh `$` không thấy trả lời sau 100 dòng log** vì deque đầy nên `len()` không tăng nữa, mỗi lệnh còn phải chờ đủ 2 s.
  - **Byte cuối khung telemetry in được dính vào đầu dòng kế tiếp**, làm mất dòng `$RP` khi kéo đường lái mẫu và tạo dòng `$# boot` đã thấy trong log.
  - **Lỗi nhỏ:** `yaw` tự trôi ở ARMED và RECOVERY do giữ tốc độ gyro cũ; `path_vmax_at` tại s < 2 cm đọc độ cong cuối đường do tràn `uint16`; hàm tường ToF dùng sin 45° cho cảm biến 40°; điểm kiểm tra của `path_smooth` lệch đơn vị 10 lần; dashboard không đặt lại vị trí khi bắt đầu lượt mới; bảng trạng thái guard trong `mm_link.py` sai từ số 5; chu kỳ xuất đường tăng lên 50 ms để không sát giới hạn 9600 baud.
  - **Đã kiểm tra:** test Hub 81/81 (6 test mới), `test_a_star` (4 kiểm tra mới), `test_path_smooth`, `test_binlink` 28/28, `test_path_rec` 9/9, host matrix 12/12, `check_firmware` khớp, build ARM sạch (ROM 56,0 KB, RAM 47,4 KB, không heap). Vị trí ToF và mắt dò vạch trên PCB khớp `robot_config.h`, không bị đảo như động cơ.
  - **Phạm vi:** đã đọc firmware, lõi Hub, dashboard và luật chấm điểm. Chưa rà kỹ `scripts/` (206 script KiCad dùng một lần), giao diện Qt, Android bridge và các công cụ nạp DFU. `BridgeService.java` còn MAC của module cũ, chỉ cần đổi nếu dùng `--bridge`.
- Lái mẫu ở Lượt 1 (ý tưởng của chủ dự án), đã có code nhưng chưa thử bằng một đường lái thật:
  - **Firmware:** `$REC,START` (về gốc tọa độ, vào MANUAL), `$REC,STOP`, `$REC,DUMP[,từ]`. Module `path_rec.c` lưu 1 điểm mỗi 2 cm, tối đa 512 điểm (10 m) trong RAM. Khi xuất, mỗi 40 ms in một dòng để không tràn UART 9600.
  - **Hub:** gõ `path pull` để kéo đường về `logs/taught_*.json`; thiếu dòng thì tự xin lại từ điểm thiếu đầu tiên.
  - **Công cụ PC:** `gen_golden_path.py --taught <file>`: từ chối đường có đoạn lùi, chưa qua hẳn vạch đích, quá sát khối hoặc băng dính, hoặc không chạy sạch trong mô phỏng với mỗi vị trí ngẫu nhiên. Đường hợp lệ thì làm mượt và sinh đường né như golden path. Bỏ `--taught` để quay về đường của bộ giải; đầu ra không đổi so với bản trong repo.
  - **Đã kiểm tra:** `test_path_rec` 9/9, test Hub 75/75, `test_binlink` 28/28, `check_firmware` khớp, `sim.main --quick` 4/4, build ARM sạch (ROM 55,1 KB, RAM 47,4 KB, không heap). Trên xe (03:15, bánh đứng yên): `$REC,START`, `$REC,STOP`, `path pull` chạy trọn vòng và lưu đúng 1 điểm. **Chưa lái thật và chạy lại đường đã ghi.**
- Kế hoạch: thêm đề xuất lái mẫu ở Lượt 1.
- `docs/KE_HOACH_CAC_GIAI_DOAN.md` (mới): kế hoạch từ giai đoạn 2 đến ngày thi, có cổng qua từng giai đoạn và bảng chức năng nút pad. Chỉ là tài liệu, chưa đổi code; `check_firmware` và `sim.main --quick` 4/4 vẫn đạt.

## Đang làm
- Lái tay bằng tay cầm đã hoạt động trên xe. Việc tiếp theo theo `docs/KE_HOACH_CAC_GIAI_DOAN.md`, bắt đầu từ Giai đoạn 2A.
- Map test đã dựng băng dính chữ U. Đồ vật hiện có chưa đúng hình dạng và vị trí trong luật.

## Vấn đề mở
- **ToF Diag-L (+40°) không khởi động được một lần:** sau khi nạp lúc 02:07, log báo `tof_mask=0xE`, `i2c_err=1`, trong khi lần 00:14 báo `0xF`, `i2c_err=0`. Lúc đó xe chạy bằng nguồn ST-Link (`vbat` 2,7 V). Sau khi bật bằng pin, cả 4 cảm biến đều đo được vật (người lái xác nhận, telemetry 02:24 cũng thấy vật gần nhất 5, 13, 9, 5 cm), nên tạm coi là lỗi nhất thời khi chạy bằng ST-Link. Chưa rõ nguyên nhân nên cần để ý nếu lặp lại.
- **Xe khựng và quay qua lại trong RUN (04/11/2026, video `test run.mp4`):** 5 lần `$RUN` từ 02:27 đến 02:32 đều không về đích và đều phải dừng bằng E-STOP, sau khoảng 9, 39, 8, 30 và 60 s. Golden path dài 272 cm, đáng lẽ khoảng 10 s; log không có `# RECOVERY (blocked)` hay `# REPLAN`, nên nghi vấn không nằm ở ToF. Đo khi lái tay (02:40): tốc độ quay theo `yaw` và theo encoder ngược dấu nhau, 4/4 khung, hệ số −0,99. Vì vậy bộ bám đường đang hiệu chỉnh ngược hướng. Ghi chú 02/11 cũng cho thấy Hub đã đổi dấu lái để tay cầm đúng, nên lỗi này không lộ ra khi lái tay. Xoay xe ngược chiều kim đồng hồ bằng tay thì `yaw` tăng, nên gyro đúng: kênh động cơ và encoder mà PCB ghi là trái lại nối với bánh phải của xe. Đã sửa trong code: đảo kênh ở `drv8833_set()` và `control_tick()`, bỏ phần đổi dấu lái ở `arbitrator.py`, nên tay cầm vẫn lái đúng chiều như cũ. `$TEST,MOTOR,L` và phím A/D trong firmware giờ cũng đúng bên. Đã kiểm tra: test Hub 65/65 (test mới fail với code Hub cũ), `test_binlink` 28/28, host matrix 12/12, `sim.main --quick` 4/4, `check_firmware` khớp, build ARM sạch. Đã nạp và khởi động lại Hub lúc 02:54 (`tof_mask=0xF`, `i2c_err=0`). Trên xe (02:58, pin 8,0 V): `yaw` và encoder **cùng dấu 168/168 khung, hệ số 0,98** (trước khi sửa là 0/4, −0,99). `$RUN` ở 10 cm/s (03:02): hết quay qua lại, xe bám đường, dashboard báo lệch khoảng 0,6 cm và 2° so với golden path tại y = 40 cm (số ước tính từ odometry, chưa đo bằng thước). Xe gặp vật ở 10 cm mà map chính thức không có, dừng, lùi thử lại, `# REPLAN: no route`, rồi vào `RECOVERY (blocked)`. Đây là đúng thiết kế, không phải lỗi. Lần 03:07 xe chạy 30 s, tới vạch chia phần 17/24 rồi `RECOVERY (blocked)`. Chưa chạy hết đường. Firmware và Hub phải đổi cùng lúc; lệch nhau thì tay cầm lái ngược.
- **SW3 giữ 1,5 s không chạy:** điện áp nút đúng (3,27 V / 0 V), nên lỗi nằm ở firmware hoặc Hub. Nghi vấn: firmware trên xe là bản cũ, Hub đang chốt E-STOP, hoặc failsafe khi gửi `$RUN` (hai lỗi sau đã sửa). Firmware mới in `# SW3 down`, `# RUN request from SW3` hoặc `# RECOVERY (<lý do>)` nên lần thử tới sẽ chỉ ra nguyên nhân. Luật yêu cầu bấm nút trên xe khi có hiệu lệnh, nên SW3 vẫn phải chạy được; Hub là đường dự phòng.
- **ITR1502:** 2 cảm biến bị mất nên chưa lắp, `LINE_GUARD_ENABLE = 0`. Đặt lại mất khoảng 1 tuần. Mô phỏng 100 lượt mỗi mức sai số: ×1 chênh 0 điểm, ×2 chênh −0,3, ×3 chênh +8,3, ×4 chênh +6,1, nên tạm chưa mua; chỉ cân nhắc nếu đã chỉnh odometry mà sai số vẫn ở mức ×3.
- **SW4 (PA15):** chân đọc 0 V, nghi chập xuống GND, firmware đang bỏ qua nút này.
- **Khởi động Lượt 2 từ Hub:** chưa xác nhận luật có cho phép không; cần hỏi giảng viên.
- **`LINK_BENCH_MODE`:** khởi động từ Hub giờ dùng lệnh MODE theo `HUB_START_ENABLE`, nên có thể đặt `LINK_BENCH_MODE = 0` khi thi mà Hub vẫn khởi động được. Chỉ `$RUN` dạng ASCII còn bị khóa.
- **Host sim trên Linux:** `golden_path.c` và `tof_ray.c` dùng `NULL` mà không include `<stddef.h>`. Build trên Linux phải thêm `-include stddef.h`.
