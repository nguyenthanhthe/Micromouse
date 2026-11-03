# CHANGELOG

Nhật ký dự án Micromouse, cập nhật 03/11/2026. Chỉ ghi kết quả đã kiểm tra được; số đo trên xe thật sẽ thêm khi có.

## Đã làm

### Phần cứng
- PCB 2 lớp, nguồn tách động lực và logic, DRV8833, 2 động cơ N20 có encoder, Black Pill STM32F411 đã lắp.
- 4 ToF VL53L0X (±10°, ±40°) và IMU MPU-6050 đọc ổn định trên xe.
- SW3 (PB5): mạch kéo lên đo được 3,14 V khi nhả nút, đúng thiết kế.

### Firmware
- Sửa dấu thành phần D trong `motor_pid.c`, khóa ngắt lồng được trong `odometry.c`.
- ToF lùi 50 ms khi I2C lỗi thật, không lùi khi cảm biến chỉ chưa có mẫu (`sensor_hub.c`).
- Đồng bộ USART1 và công cụ về 9600 baud: BLE là đường điều khiển chính nên ưu tiên ổn định. Lệnh 30 Hz và telemetry 10 Hz đều dùng dưới 30 % băng thông.
- Lần chạy thứ hai trở đi trong cùng một lần bật nguồn không còn rơi ngay vào RECOVERY với lý do `tracker stalled` (`step_run`).
- Giữ SW3 trong MANUAL giờ quay về ARMED, trước đây không có phản hồi nào (`step_manual`).
- Đã build ARM; chưa nạp hai sửa đổi SW3 và 9600 baud lên xe tại thời điểm ghi mục này.

### Desktop Hub
- Tay cầm Xbox 360 60 Hz, lệnh 30 Hz khung 8 byte có CRC-8, telemetry 17 byte qua BLE HM-10.
- Trọng tài lệnh: B dừng khẩn, A nhả, Y/START đổi ARMED và MANUAL, `$RUN` qua `/api/cmd` và CLI.

### Kiểm thử trên PC
- `check_firmware`: tham số firmware và mô phỏng khớp nhau.
- Test matrix `host_sim` 12/12: 10 kịch bản về đích, 2 kịch bản dừng an toàn bằng ToF.
- `test_a_star` đạt toàn bộ; test Desktop Hub 45/45.
- `sim.main --quick` 4/4 vị trí về đích, sau khi sửa bộ bám đường bị kẹt ở vị trí 4 `(125,35)`.
- Monte Carlo 40 lượt mỗi vị trí: 158/160 về đích, 143/160 chạy sạch.

### Tài liệu
- Slide giữa kỳ: thêm kiến trúc hệ thống, phần mềm 5 tầng, nhịp thời gian, hiện trạng; cập nhật số liệu theo firmware.

## Đang làm
- Lái tay bằng tay cầm Xbox 360 qua Desktop Hub và BLE HM-10.
- Chỉnh PI tốc độ và odometry trên sàn thật.
- Chạy tự động theo golden path.
- Né vật ngẫu nhiên ở cả 4 vị trí.
- Tìm nguyên nhân SW3 không phản hồi trên xe (xem Vấn đề mở).

## Sắp tới
- Đo odometry trên sa bàn thật (chạy thẳng 1 m, quay 360°, gyro đứng yên), rồi quyết định có mua lại ITR1502 không.
- Thêm lệnh Hub để chạy tiếp sau RECOVERY (hiện chỉ có nút SW3 làm được).
- Đo trên xe: thời gian ngắt, thời gian phanh, độ ổn định BLE.
- Đo 4 vị trí ngẫu nhiên ở Lượt 1 rồi sinh lại đường.

## Vấn đề mở
- **SW3 không đổi ARMED/MANUAL, giữ 1,5 s không chạy:** chưa xác định trên xe. 3,14 V mới chỉ xác nhận trạng thái nhả nút. Cần đo PB5 khi đang bấm (phải gần 0 V) hoặc gửi `$TEST,BTN` khi giữ nút (đúng là `BTN,0,1`).
- **ITR1502:** 2 cảm biến bị mất nên chưa lắp, `LINE_GUARD_ENABLE = 0`. Đặt lại mất khoảng 1 tuần. Mô phỏng 100 lượt mỗi mức sai số: ×1 chênh 0 điểm, ×2 chênh −0,3, ×3 chênh +8,3, ×4 chênh +6,1, nên tạm chưa mua; chỉ cân nhắc nếu đã chỉnh odometry mà sai số vẫn ở mức ×3.
- **SW4 (PA15):** chân đọc 0 V, nghi chập xuống GND, firmware đang bỏ qua nút này.
- **Khởi động Lượt 2 từ Hub:** chưa xác nhận luật có cho phép không; cần hỏi giảng viên.
- **Giữ `LINK_BENCH_MODE = 1`** chừng nào còn khởi động bằng `$RUN`: đặt về 0 thì lệnh này bị khóa.
