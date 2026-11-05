# Kế hoạch các giai đoạn tiếp theo

Lập ngày 04/11/2026. **Thi cuối kỳ ngày 01/12/2026.** Lịch ngược nằm ở mục Chiến lược ngay dưới đây; các giai đoạn phía sau là chi tiết từng việc. Mỗi việc xong thì chạy test liên quan, ghi `CHANGELOG.md`, commit và push lên `main`.

## Chiến lược đến ngày thi (lập 05/11/2026, còn 26 ngày)

### Mục tiêu đo được

"Về đích hoàn hảo" nghĩa là một lượt: cả xe qua đích, không chạm khối, không bánh nào ra hẳn ngoài vạch, không chỉnh xe, ở 10 cm/s. Điểm khoảng 265-270 (185 vật cản + 40 đích + 30-35 tốc độ + 10 sạch).

Không thử nghiệm nào chứng minh được 100 %. Số lượt đạt liên tiếp chỉ cho biết tỉ lệ thành công thật ít nhất là bao nhiêu (độ tin cậy 95 %):

| Đạt liên tiếp | Tỉ lệ thật ít nhất |
|---:|---:|
| 5 | 55 % |
| 10 | 74 % |
| 20 | 86 % |
| 30 | 90 % |

Vì vậy cổng 5 lượt cũ quá lỏng. Cổng trước ngày thi là **20 lượt liên tiếp** trên sân giống sân thi, đo bằng thước, kèm phương án giảm thiệt hại khi vẫn hỏng (tuần 3).

### Vì sao chưa thể yên tâm

- Mới chạy 130 cm trên sân đồ gia dụng, sạch đúng 1 lượt. Đường thi dài khoảng 270 cm, có 17 khối.
- `xte_max` và `end` là điều xe tự tin về mình, không đo được trôi thật. Chưa lượt nào đo bằng thước.
- Trên đường golden, tâm xe cách mặt khối ít nhất 8,2 cm, trừ nửa thân 4,1 cm còn 4,1 cm mỗi bên. Điểm xa nhất cách chỗ xuất phát khoảng 150 cm, nên chỉ lệch hướng 1,5° là hết khoảng này. Chưa đo được trôi gyro sau cả lượt.
- `tof_fix` là thứ duy nhất kéo xe về khi lệch. Theo log 04/11: 3/3 lượt đầu sau khi lái mẫu có sửa (n = 36, 53, 11); 6/6 lượt còn lại n=0, gồm 4 lượt cố ý đặt lệch và 2 lượt từ đồ gá sau khi bật lại nguồn. Chưa từng chạy lượt 2 từ đồ gá trong cùng một lần bật, nên chưa phân biệt được "do bật lại nguồn" với "chỉ lượt đầu mới sửa".

### Vật ngẫu nhiên: chọn đường né sẵn 3 trong 4 vị trí

Tính trên lưới 1 cm với tọa độ giả định (`random_candidates_measured = false`): khe rộng nhất cho tâm xe là 8,5 cm mỗi bên khi chỉ có 17 khối tĩnh, và vẫn 8,5 cm khi thêm cùng lúc (155,105), (135,65), (125,35). Chỉ (165,55) mới làm khe tụt còn 5,0 cm, tức dư 0,9 cm: **không nên lái một đường né cả 4**.

Cách làm: lái mẫu qua nhánh né sẵn 3 vị trí đó, nên 3/4 khả năng bốc thăm không cần vòng. Còn 1/4 là (165,55), dựa vào đường vòng hoặc nhánh dự phòng, phải thử riêng. Phép tính này bỏ qua bán kính quay của xe, và hỏng nếu tọa độ thật khác: đo 4 dấu thật ngay khi thấy sân.

### Lịch

| Tuần | Việc | Cổng qua tuần |
|---|---|---|
| **1: 05-11/11** | Dựng sân đúng 180 × 120 với 18 khối 10 cm đúng tọa độ. Làm rõ `tof_fix` n=0: lái mẫu, chạy, chạy, tắt nguồn, chạy. Đo gyro, quãng đường, quay (2B). Lái mẫu cả chữ U rồi chạy lại, đo cuối đường bằng thước. Hỏi giảng viên. | 3 lượt cả chữ U về đích; biết số đo trôi thật |
| **2: 12-18/11** | So taught với golden, mỗi bên 10 lượt ở 10 cm/s, chọn bên chính theo số đo; dự kiến taught chính, golden dự phòng. Đọc từng lý do dừng. | 10 lượt liên tiếp của bên chính, cuối đường lệch ≤ 3 cm |
| **3: 19-25/11** | Đủ 4 vị trí vật ngẫu nhiên, ưu tiên (165,55). Làm xong chỉnh xe Điều 5 trên đường đã lái. SW3 khởi động 10/10. Bản build thi. | Cả 4 vị trí đạt; đặt lại xe sau vạch rồi chạy tiếp được |
| **4: 26-30/11** | **Đóng băng code 28/11**, sau đó chỉ sửa lỗi có log chứng minh. Diễn tập đủ quy trình trong đồng hồ thật. | 20 lượt liên tiếp, 3 lần diễn tập đạt |

### Không làm cho tới khi qua cổng tuần 3

Tăng tốc độ: giữa 10 và 28 cm/s chỉ chênh tối đa 2,8 điểm, còn một lần ra vạch mất 15. Nếu điểm tốc độ có trần 30 thì không chênh gì. Không thêm A* cho đường đã lái, không thêm thuật toán mới nếu số đo chưa cho thấy cần.

### Việc cần chủ xe quyết hoặc hỏi

- **Mua lại ITR1502 ngay:** khuyến nghị đặt trong tuần này (giao khoảng 1 tuần), chỉ lắp nếu tuần 2 vẫn thấy xe vượt vạch. Đặt muộn hơn thì không kịp.
- **Hỏi giảng viên, càng sớm càng tốt:**
  1. Tọa độ 4 vị trí ngẫu nhiên.
  2. Có được dùng đồ gá đặt xe rồi rút ra trước khi khóa xe không.
  3. Sau khi khóa xe, Hub có được gửi kết quả bốc thăm xuống xe không. Nếu được, xe chọn đúng nhánh mà không cần tự phát hiện.
  4. Hub có được khởi động Lượt 2 không.
  5. Điểm tốc độ có trần 30 không.
  6. Trên đường đã lái, chỉnh xe theo Điều 5 có cần đặt đúng vạch chia phần không.

## Nguyên tắc chọn việc

Golden path dài 272 cm. Điểm tốc độ là (240 − t) ÷ 6, nên chênh lệch giữa các tốc độ rất nhỏ so với một lỗi:

| CRUISE | Thời gian ước tính (chỉ tính quãng đường) | Điểm tốc độ |
|---|---|---:|
| 28 cm/s | 10 s | 38,3 |
| 15 cm/s | 18 s | 37,0 |
| 10 cm/s | 27 s | 35,5 |

Một bánh ra vạch mất 5 điểm và mất luôn 10 điểm chạy sạch, tức 15 điểm. Con số này lớn hơn 5 lần toàn bộ khoảng chênh giữa 10 và 28 cm/s. Vì vậy, xe chạy chậm và chắc: bắt đầu ở 10 cm/s, và không cần vượt 15–20 cm/s chỉ để lấy điểm tốc độ.

Khe hở nhỏ nhất trong mô phỏng là 3,9 cm, và sa bàn không có tường để hiệu chỉnh lại vị trí. Sai số tích lũy trên cả đường phải nằm trong khe này, tương đương khoảng 1,4 % quãng đường. Vì thế đo đạc và hiệu chuẩn là việc quan trọng nhất của giai đoạn 2.

## Giai đoạn 1: lái tay (xong)

- Pad lái được trên xe thật, `crc err` = 0, `mất ↑` = 0.
- Lỗi tự mất nguồn: đuôi xe bị lật làm pin lỏng. Sau khi chèn xốp, log không còn `reset=POWER-ON` từ 01:02 đến khi mất kết nối lúc 01:36, khoảng 34 phút.

### Chức năng các nút pad

| Nút | Tác dụng |
|---|---|
| Cần trái, cần phải | Lái; xe ở ARMED, RECOVERY hoặc FINISHED sẽ tự vào MANUAL |
| B / A | Chốt E-STOP / nhả E-STOP |
| Y | ARMED ⇄ MANUAL; từ trạng thái khác thì về ARMED |
| START | Chạy tự động (ARMED), chạy tiếp (RECOVERY) |
| X | Hiệu chuẩn gyro (ARMED) |
| LB / RB | Giảm / tăng trần tốc độ 5 %, trong khoảng 15–80 %. Tốc độ tối đa = 40 cm/s × trần. Mặc định 70 % = 28 cm/s, và về lại 70 % khi khởi động lại Hub |
| RT (bóp quá 25 %) | Turbo: trần × 1,6 (tối đa 80 %), gốc tăng lên 60 cm/s. Ở trần 70 %, xe chạy tới 48 cm/s |
| BACK | Bật cờ AUTO, nhưng firmware bỏ qua cờ này nên không có tác dụng trên xe |
| LT, bấm LS/RS, GUIDE, D-pad | Chưa dùng |

Dashboard chưa hiện trần tốc độ, nên bấm LB/RB không thấy phản hồi gì ngoài tốc độ xe. Mục 2A sẽ sửa điểm này.

## Giai đoạn 2A: dọn nền trước khi chạy tự động

| # | Việc | Nơi làm | Xong khi |
|---|---|---|---|
| 0 | **Đã sửa; `$RUN` hết quay qua lại, chờ chạy hết đường trên sàn trống:** kênh bánh trái và phải bị đảo so với xe thật, nên `$RUN` quay qua lại tại chỗ | `drv8833.c`, `control_task.c`, `arbitrator.py` | Lái tay vẫn đúng chiều; `yaw` và encoder cùng dấu; `$RUN` ở 10 cm/s đi tới, không quay qua lại |
| 1 | Đo pin bằng đồng hồ rồi sạc. Telemetry cuối lúc 01:36 báo 5,7 V, dưới mức 3,0 V/cell. Telemetry sau đó báo 8,2 V sau khi thay pin | Xe | Pin đạt 8,4 V sau sạc; nếu đo dưới 6,0 V thì kiểm tra cell trước khi dùng tiếp |
| 2 | Đã sửa trong code, chờ nạp: tràn encoder trong telemetry trên 15,2 cm/s | `binlink.c`, `framing.py`, test | Chạy trên 15,2 cm/s vẫn đúng dấu và đúng độ lớn |
| 3 | Đã sửa trong code, chờ nạp: dashboard tính đôi `v` và quãng đường, lệch hướng 90° | `index.html`, `binlink.c` | Đẩy xe 1 m, dashboard báo 1 m ± 2 cm, đúng hướng |
| 4 | Hiện trần tốc độ trên dashboard; bỏ hoặc đổi chức năng nút BACK | `index.html`, `arbitrator.py` | Bấm LB/RB thấy số đổi |
| 5 | Thêm lệnh đo `$TEST,MOVE,<cm>` và `$TEST,TURN,<độ>` cho vòng kín, vì hiện chưa có lệnh nào chạy một quãng hoặc quay một góc định sẵn | `app_fsm.c`, test | Lệnh tự dừng, phanh được bằng E-STOP |
| 6 | Cố định pin bằng dây dán thay miếng xốp; kiểm tra vì sao đuôi xe bị lật | Xe | Lắc xe và chạy đề-pa không làm pin xê dịch; `pitch` đề-pa dưới 35° |
| 7 | Đo lại khung xe sau khi chèn xốp | Xe | Nằm gọn trong khung dưỡng 15 × 10 cm; cập nhật `BODY_REAR` trong `sim/params.py` nếu đổi |

Mục 6 quan trọng cho cả chạy tự động: trong RUN, xe nghiêng quá 35° trong 150 ms sẽ vào RECOVERY với lý do `picked up`.

## Giai đoạn 2B: hiệu chuẩn trên sàn thật

Mỗi phép đo làm ít nhất 3 lần, cả hai chiều, và ghi số đo vào `CHANGELOG.md`. Các ngưỡng dưới đây là mục tiêu đề xuất, suy ra từ khe hở 3,9 cm, chưa phải số đã đo.

| Phép đo | Cách làm | Mục tiêu | Tham số chỉnh |
|---|---|---|---|
| Gyro đứng yên | Để yên 60 s, đọc `yaw` | Trôi ≤ 0,1°/s | Bias, `IMU_GYRO_Z_SIGN` |
| Quãng đường | `$TEST,MOVE,100`, đo bằng thước | Sai ≤ 1 cm | `WHEEL_RADIUS_CM` |
| Đi thẳng | Như trên, đo độ lệch ngang | Lệch ≤ 1,5 cm | PI tốc độ, cân bằng hai bánh |
| Quay | `$TEST,TURN,360` | Sai ≤ 2° | `WHEEL_TRACK_CM`, tỉ lệ gyro |
| PI tốc độ | Theo Chương 3 của `FIELD_BRINGUP_AND_TUNING_GUIDE.md` | `v` bám lệnh, không rung, vượt dưới 10 % | `KP`, `KI`, `SLEW` |
| ToF | Đặt khối 10 cm ở 10, 20, 30, 50 cm, đo cả 4 cảm biến | Sai ≤ 1,5 cm đến 30 cm | Gá cảm biến, ngưỡng |

Các đồ vật hiện có trên map dùng tốt cho phép đo ToF: so sánh khối hộp với chai tròn, ấm kim loại và cuộn băng dính thấp để biết vật nào cảm biến khó thấy.

**Cổng sang 2C:** đạt các mục tiêu trên, hoặc đã ghi rõ mức đo được và đánh giá khe hở còn lại. Nếu sai số vẫn vượt ngân sách, quyết định mua lại ITR1502 (đặt hàng khoảng 1 tuần) hoặc dùng ToF so với khối đã biết để hiệu chỉnh vị trí.

## Giai đoạn 2C: chạy golden path, chưa có vật ngẫu nhiên

### Dựng map

Map hiện tại có khoảng 10 đồ vật khác hình dạng và không nằm ở vị trí trong luật, trong khi firmware đã nạp đúng 17 tọa độ chính thức. Khuyến nghị thay bằng 18 khối hộp 10 × 10 × 10 cm đặt đúng tọa độ: không phải sinh lại đường, và thử đúng dữ liệu sẽ dùng khi thi. Nếu muốn giữ đồ vật hiện có, phải đo tâm từng vật, tạo layout riêng trong `sim/layouts/`, chạy `gen_golden_path.py --layout`, và nhớ sinh lại bản chính thức trước khi thi.

Trước tiên đo lại băng dính: sân 180 × 120 cm, mép trong tính từ gốc, khối cấm giữa x 60–120, y 0–60. Sai lệch thì chỉnh map, không chỉnh firmware.

Tâm 17 khối (cm), gốc ở góc dưới-trái mép trong băng dính, nguồn `sim/layouts/official_2026-10-12.json`:

| Ô | Tọa độ tâm |
|---|---|
| Ô 1, nhánh trái | (5, 15), (55, 25), (30, 35), (55, 45), (5, 55) |
| Ô 2, góc trái | (5, 75), (35, 90), (45, 115) |
| Ô 3, giữa | (65, 75), (75, 65), (85, 100), (95, 65), (115, 115) |
| Ô 4, góc phải | (125, 85) |
| Ô 5, đích | (145, 45), (175, 25), (145, 15) |

Đặt xe: tâm trục cách mép trái làn 19,5 cm, mũi xe sau vạch xuất phát 0,7 cm, thẳng theo chiều làn.

### Thang tốc độ

Chỉ lên bậc sau khi bậc hiện tại đạt 3 lần liên tiếp không chạm khối, không ra vạch, không vào RECOVERY.

| Bậc | CRUISE | Ghi lại mỗi lần |
|---|---|---|
| 1 | 10 cm/s | Thời gian, lý do dừng trong log Hub, sai lệch vị trí cuối đường so với điểm cuối golden path |
| 2 | 15 cm/s | Như trên |
| 3 | 20 cm/s, chỉ khi cần | Như trên |

**Cổng sang 2D:** bậc 15 cm/s đạt 3 lần liên tiếp, sai lệch vị trí cuối đường ≤ 3 cm.

## Lái mẫu ở Lượt 1: chạy không cần map (có code, chưa thử trên xe)

Đường đã lái chính là map: xe chạy lại đúng đường đó bằng chính odometry đã đo nó, không cần tọa độ khối, không cần nạp lại firmware. Có đường đã lái thì `$RUN`, nút START trên tay cầm và giữ SW3 đều chạy đường này; `$REC,CLEAR` quay về golden path.

| Bước | Nút trên Hub | CLI | Lệnh |
|---|---|---|---|
| 1. Đặt xe ở vạch, đánh dấu chỗ đặt, ARMED, giữ yên 5 giây | CAL GYRO | (`teach start` tự làm) | `$CAL,GYRO` |
| 2. Ghi đường, rồi lái tay cầm qua hẳn đích, không lùi | LÁI MẪU | `car.py teach start` | `$REC,START` |
| 3. Dừng xe, lưu | LƯU ĐƯỜNG | `car.py teach stop` | `$REC,STOP` |
| 4. Đặt xe lại đúng chỗ cũ rồi chạy | CHẠY | `car.py run --cruise 10` | `$SET,CRUISE,10`, `$RUN` |
| 5. Nếu xe vào RECOVERY: dọn vật cản, chạy tiếp từ chỗ đang đứng | CHẠY TIẾP | `car.py send '$RESUME'` | `$RESUME` |

`$REC,STOP` dựng đường và lưu vào flash (xe đứng im 1-2 s): mất điện vẫn còn, lần bật sau log có `# taught path loaded`. Lùi xe khi lái thì đường bị từ chối, đường cũ giữ nguyên. Khi chạy đường này, xe chỉ dừng khi 2 cảm biến phía trước thấy vật nằm trên dải rộng 10 cm dọc đường phía trước; vật bên cạnh đường và vật lúc lái mẫu đã thấy ở cùng chỗ (chênh dưới 6 cm) được bỏ qua, nên không cần biết đồ vật ở đâu. Cảm biến chéo chỉ còn ngưỡng 15 mm (golden path vẫn 28 mm).

Sửa vị trí theo ToF: lúc lái, xe ghi số đo 2 cảm biến chéo tại từng điểm trên đường (chỉ các số trong khoảng 3-50 cm). Lúc chạy lại, chênh lệch so với số đã ghi cho biết xe lệch ngang bao nhiêu, và xe chỉnh dần odometry theo đó. Bỏ qua khi chênh trên 6 cm (có thể là vật khác), ở mép vật, khi xe lệch hướng quá 15° hoặc đang đứng; tổng mức sửa tối đa 4 cm mỗi lượt. Dòng `# FINISH` và `# RECOVERY` báo `tof_fix` (tổng mức sửa) và `n` (số lần sửa). Đường cũ không còn đọc được sau khi đổi định dạng flash: phải lái mẫu lại, nếu không `$RUN` sẽ chạy golden path.

Các giá trị trong phần này chỉnh được bằng nút THAM SỐ trên Hub, không cần nạp lại: đổi xong là có tác dụng ngay ở lượt sau, bấm Lưu vào xe để giữ qua lần tắt nguồn, hoặc lưu thành hồ sơ trên máy tính để đổi qua lại. Xe phải dừng thì mới đổi được; bản thi `LINK_BENCH_MODE = 0` khóa việc đổi.

Khi đang ghi, tốc độ lái bị giới hạn 15 cm/s. Khi chạy lại, nếu 2 cảm biến phía trước thấy vật trên đường ở 15-25 cm mà lúc lái mẫu không thấy, xe vòng ngay khi đang chạy (log `# DETOUR ... rolling`). Hàng rào ảo: đường vòng không được cách đường đã lái quá 15 cm, và đang chạy mà lệch quá 18 cm thì vào RECOVERY `fence`. Hàng rào dựa vào odometry nên không phát hiện được xe đã đặt lệch từ đầu.

Chạy lại bằng máy tính (`car.py`) cần Hub đang mở. Mỗi lần chạy ghi `desktop_hub/logs/run_<giờ>.csv` và in tổng kết JSON: trạng thái, quãng đường, khoảng cách ToF nhỏ nhất, pin, mất khung, dòng `# FINISH` có `xte_max` (lệch đường lớn nhất) và `end` (vị trí cuối theo odometry).

Còn thiếu:
- Đường vòng khi bị chặn: xe dừng, lùi thử như cũ (khoảng 7 giây), rồi vòng lệch ngang 12 cm và nhập lại đường đã lái, tối đa 2 lần mỗi lượt. Phía vòng: nếu số đo chéo đang đọc khác rõ số đã ghi thì đi về phía đường đã lái, nếu không thì đi phía trống hơn; phía đó phải có ít nhất 15 cm. Log có `# DETOUR`. Có code và test trên máy tính, chưa thử trên xe. Xe không thấy vạch nên đường vòng có thể vượt vạch; chưa rõ 7 giây chờ có chấp nhận được khi thi không.
- Điều 5 (đặt lại xe sau vạch chia phần): đường đã lái không biết vạch nằm đâu, nên `$RESUME` chỉ chạy tiếp từ chỗ xe đang đứng. Cần hỏi giảng viên có được đặt lại về vạch xuất phát không.

Vẫn dùng được cách cũ khi có đúng map chính thức: `path pull`, `gen_golden_path.py --taught <file>`, nạp lại. Cách này có kiểm tra khe hở và mô phỏng, nhưng từ chối mọi đường không khớp map luật.

Lái tay qua map ở Lượt 1, xe ghi lại đường đi, Hub làm mượt và sinh đường cho Lượt 2. Luật ghi rõ Lượt 1 là lái tay và được chạy nhiều lần, va chạm không bị phạt, nên cách này đúng luật; Lượt 2 xe vẫn tự chạy.

| Tiêu chí | Tự dò ở Lượt 1 | Golden path từ tọa độ luật (hiện có) | Lái mẫu |
|---|---|---|---|
| Làm được với phần cứng hiện tại | Không: chưa lắp ITR1502, xe không thấy băng dính | Có | Có |
| Khối đặt lệch so với tọa độ | Thấy được một phần | Không biết | Người lái né theo thực tế |
| Sai số bán kính bánh, độ rộng trục | Có | Có, phải hiệu chuẩn kỹ | Phần lớn tự triệt tiêu vì đo và chạy cùng một odometry |
| Lệch vị trí đặt xe, gyro trôi | Có | Có | Vẫn có |
| Né vật ngẫu nhiên | Phải làm riêng | Có sẵn | Dùng lại `plan_bypass()` trên đường đã ghi |
| Độ mượt và khe hở | Phụ thuộc thuật toán | Tốt nhất, bộ giải tối ưu | Phụ thuộc tay lái, phải kiểm tra trước khi dùng |

**Khuyến nghị:** làm lái mẫu, nhưng giữ golden path làm phương án dự phòng, và chỉ dùng đường đã ghi khi nó qua được cổng kiểm tra.

Các bước:
1. Firmware: lệnh ghi và xuất đường. Khi MANUAL, cứ 2 cm lưu `x, y` của odometry vào mảng tĩnh, vì tín hiệu BLE có thể mất khung. Không ghi vào flash của xe.
2. Công cụ PC: thêm đầu vào đường đã ghi cho `gen_golden_path.py`, dùng lại `smooth()`, `resample()`, `plan_bypass()` và các kiểm tra khe hở. Đường không đạt thì không sinh file.
3. Kiểm tra trong `sim` với đúng đường đã ghi, cả 4 vị trí ngẫu nhiên.
4. **Cổng thử ở nhà:** ghi một đường rồi chạy lại 5 lần ở 10 cm/s, không chạm khối, sai lệch cuối đường ≤ 3 cm. Nếu không đạt, dùng golden path.
5. Ngày thi: lái mẫu và đo 4 dấu trong Lượt 1, sinh đường, kiểm tra và nạp trong lúc chờ Lượt 2. Sau khi khóa xe thì không nạp được nữa, nên phải nạp xong trước đó.

Rủi ro còn lại: đặt xe lệch 2° sẽ thành lệch khoảng 3,5 cm sau 1 m, gần bằng khe hở 3,9 cm trong mô phỏng. Cần đồ gá hoặc vạch để đặt xe lặp lại được.

## Giai đoạn 2D: vật ngẫu nhiên và chỉnh xe

- Thử cả 4 vị trí bốc thăm, mỗi vị trí 3 lần. Tọa độ hiện tại là **giả định**, vì PDF luật không cho số (`random_candidates_measured = false`).
- Thử vật đặt lệch ±2 cm và vật tĩnh lệch ±2 cm, như ma trận host sim.
- Tập thủ tục Điều 5: nhấc xe, đặt sau vạch chia phần, chọn vạch trên xe, bấm chạy tiếp. Thử trong đồng hồ thật.
- Đọc mọi `# RECOVERY (<lý do>)` trong log, xử lý từng lý do thay vì tăng ngưỡng.

**Cổng sang 3:** cả 4 vị trí đều đạt, ít nhất 10 lần chạy liên tiếp trong đó tối đa 1 lần phải chỉnh xe.

## Giai đoạn 3: cấu hình thi

| # | Việc | Xong khi |
|---|---|---|
| 1 | Xác nhận giữ SW3 1,5 s khởi động được xe trên pin. Luật bắt buộc bấm nút trên xe; SW4 đang chập GND | 10/10 lần chạy bằng SW3 |
| 2 | Hỏi giảng viên: Hub có được phép khởi động Lượt 2 không | Có câu trả lời, đặt `HUB_START_ENABLE` theo đó |
| 3 | Hỏi giảng viên: điểm tốc độ có trần 30 không. Bảng luật ghi t ≤ 60 s được +30, nhưng ví dụ Nhóm B 48 s lại được +32 | Có câu trả lời |
| 4 | Đặt `LINK_BENCH_MODE = 0`, chạy lại toàn bộ kiểm thử, kiểm tra SW3 chọn vạch chia phần | Bản build thi đã gắn tag |
| 5 | Diễn tập đủ quy trình: 3 phút lái tay, khóa xe, bốc thăm, 4 phút tự chạy, không chạm xe, tắt laptop | 3 lần liên tiếp đạt |
| 6 | Chuẩn bị đồ: pin dự phòng đã sạc, ST-Link, thước, dao, băng dính | Có danh sách đánh dấu sẵn |

## Giai đoạn 4: ngày thi

1. Đo khung xe, kiểm tra pin từ 8,0 V trở lên.
2. Lượt 1, dưới 3 phút: đặt xe vào đồ gá ở vạch, CAL GYRO, LÁI MẪU, lái qua hẳn đích, né sẵn 3 dấu vật ngẫu nhiên theo mục Chiến lược (đo dấu thật trước), LƯU ĐƯỜNG. Chưa ưng thì lái lại, đường cũ chỉ bị thay khi đường mới lưu được. Xong sớm thì thời gian dư được cộng vào Lượt 2.
3. Giữa hai lượt: không cần nạp gì. Đường đã nằm trong flash, tắt nguồn vẫn còn. Cách nạp lại theo tọa độ (`gen_golden_path.py`) chỉ là phương án dự phòng khi sân đúng tọa độ luật.
4. Lượt 2: đặt xe vào đúng đồ gá, khóa xe, bốc thăm, giữ SW3 1,5 s theo hiệu lệnh, không chạm xe trừ khi kẹt.

Quy trình này chưa diễn tập lần nào, các bước trên xe xem bảng ở mục Lái mẫu. Bản thi `LINK_BENCH_MODE = 0` khóa `$SET`, `$SAVE`, `$CAL`, nên phải đặt và lưu tham số (nhất là CRUISE) trước khi nạp bản đó, và kiểm tra nút CAL GYRO vẫn dùng được: nút này đi qua lệnh MODE.

## Câu hỏi còn mở

Xem "Việc cần chủ xe quyết hoặc hỏi" ở mục Chiến lược.
