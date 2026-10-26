# Kế hoạch Rà soát & Tối ưu hóa An toàn Firmware Micromouse (STM32F411, ARM Cortex-M4F)

## 1. Mục tiêu & Phạm vi (Scope)
- **Mục tiêu**: Rà soát tĩnh, phát hiện các điểm nghẽn thời gian thực, bẫy lặp vô tận, lỗi thăng cấp kiểu số thực kép (`double promotion`), và xung đột truy cập biến chia sẻ trong firmware bare-metal C của xe Micromouse.
- **Phần cứng mục tiêu**: WeAct Black Pill V3.1 (STM32F411CEU6, 100 MHz, ARM Cortex-M4F, Single-Precision Hardware FPU FPv4-SP-D16, 256 KB Flash, 64 KB SRAM).
- **Phạm vi file rà soát**:
  1. `firmware/control/pure_pursuit.c`
  2. `firmware/control/motor_pid.c`
  3. `firmware/control/vel_profile.c`
  4. `firmware/drivers/vl53l0x.c`
  5. `firmware/drivers/mpu6050.c`
  6. `firmware/app/control_task.c`
  7. `firmware/app/link.c`

---

## 2. Tiêu chuẩn Rà soát Kỹ thuật (Audit Criteria)

### A. Hardware FPU Discipline (Cortex-M4F)
- Xác nhận 100% hằng số thực mang hậu tố `f` (ví dụ `0.5f`, `1.0f`).
- Kiểm tra toàn bộ các hàm toán học: bắt buộc gọi bản đơn chính xác (`sqrtf`, `fabsf`, `sinf`, `cosf`, `atan2f`, `lroundf`).
- Đảm bảo cờ biên dịch `-Wdouble-promotion` không sinh ra bất kỳ cảnh báo thăng cấp kiểu ngầm định nào.

### B. Deterministic Timing Budget & ISR Safety
- Ngân sách thời gian cho ngắt điều khiển 1 kHz (`control_tick`, TIM10): $T_{\text{exec}} \le 350\,\mu\text{s}$ (định mức an toàn tại 100 MHz là $\sim 29,400$ chu kỳ clock).
- Tuyệt đối không cho phép gọi hàm chờ bus I2C, UART chậm, delay phần cứng hoặc thuật toán lặp nặng trong ngắt.

### C. Bounded Loops & Hardware Timeout
- Toàn bộ các vòng lặp `while` chờ cờ thanh ghi I2C/SPI/UART/ADC phải có biến đếm timeout cứng (`bsp_millis() - t0 > TIMEOUT_MS`).
- Các vòng lặp tính toán theo bước dịch chuyển không gian (spatial step) phải chặn điều kiện `step <= 0.0f` để triệt tiêu nguy cơ treo vô tận (Infinite Loop trap).

### D. Concurrency & Volatile State
- Toàn bộ biến trạng thái chia sẻ giữa ISR ngắt và luồng chính (`app_fsm`) phải được khai báo `volatile`.
- Các cấu trúc dữ liệu hoặc biến nhiều từ (multi-word) phải được bảo vệ bằng critical section nguyên tử (`bsp_irq_save()` / `bsp_irq_restore()`).

### E. Numeric Robustness & Zero Dynamic Allocation
- Không dùng `malloc/free` hoặc `sprintf("%f")`.
- Kiểm tra điều kiện mẫu số các phép chia (`/ den`) và căn bậc hai (`sqrtf`) để ngăn chặn phát sinh `NaN` hoặc `Inf`.

---

## 3. Lịch trình Rà soát & Ma trận Trách nhiệm

| Giai đoạn | Nội dung thực hiện | File liên quan | Tiêu chí nghiệm thu |
| :--- | :--- | :--- | :--- |
| **P1: Control Math** | Rà soát thuật toán điều hướng & điều tốc | `pure_pursuit.c`, `motor_pid.c`, `vel_profile.c` | Bounded horizon loop, chống chia 0, anti-windup đúng trật tự |
| **P2: Sensor Drivers** | Rà soát driver thanh ghi I2C & IMU | `vl53l0x.c`, `mpu6050.c` | Bounded polling timeout, volatile IMU raw reading, không treo bus |
| **P3: App Execution** | Rà soát ngắt 1 kHz & giao tiếp telemetry | `control_task.c`, `link.c` | Ngân sách ngắt < 350 µs, format float chống tràn long, atomic lock |
| **P4: Verification** | Biên dịch kiểm chứng và chạy mô phỏng | `host_sim.c`, `test_link.c` | Host simulation PASS, Link parser PASS, 0 warning double promotion |
