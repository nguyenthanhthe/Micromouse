# Firmware xe Micromouse – bản tiếng Việt để đọc (thư mục riêng)

Thư mục này là **bản sao dễ đọc** của firmware: 16 file, tên hàm, tên biến và chú thích bằng tiếng Việt.

- **Code chính để build và nạp lên xe vẫn là code của Thế** trong `firmware/app`, `bsp`, `control`, `drivers`, `navigation` (61 file tiếng Anh). CMake, `flash.ps1` và mọi bài test vẫn dùng code đó; **thư mục `xe/` không được build, không ảnh hưởng gì tới xe**.
- Chụp từ commit `d67e6e8` (21/11/2026). Code chính sửa sau ngày đó thì bản này **không tự cập nhật**.
- **Logic giống code chính** ở commit đó. Kiểm chứng (22/11/2026, khi thử dùng bản này làm code chính):
  - Đổi tên và dịch chú thích: build ra file nạp **giống hệt từng byte** với bản gộp trước khi đổi tên.
  - Gộp 61 file thành 16: build ARM sạch; mọi test trên máy tính cho **kết quả giống hệt** code chính (host_sim ở cả 5 chế độ, matrix 12/12, test_path_rec 161/161, test_link 94/94, test_binlink 28/28, A*, test_path_smooth).
- Tên không dấu (có dấu dễ lỗi trình biên dịch và git trên Windows). Đơn vị giữ ở cuối tên: `_cm`, `_mm`, `_ms`, `_us`, `_rad`, `_cms`.
- Tiền tố: `s_` = biến riêng của một file (static), `g_` = biến dùng chung, `k_` / `k` = bảng hằng.
- **Giữ nguyên tiếng Anh** (có lý do):
  - tên thanh ghi theo datasheet VL53L0X / MPU-6050 (`SYSRANGE_START`, `REG_PWR_MGMT_1`, ...), để tra datasheet được;
  - tên của thư viện ST/HAL/CMSIS và thư viện C;
  - biến toán 1–2 chữ (`x`, `y`, `v`, `w`, `dt`, ...);
  - **mọi chuỗi in ra Bluetooth** (`# RUN request from SW3`, `$T,...`, `$SET`, ...): Desktop Hub đọc đúng các chữ này;
  - tên tham số đổi được qua `$SET` (`CRUISE`, `FENCE`, ...): Hub và lệnh dùng các tên này.
- Bảng đổi tên cũ → mới (để đối chiếu báo cáo, slide, CHANGELOG cũ): [`BANG_DOI_TEN.md`](BANG_DOI_TEN.md).

## Danh sách file

| File | Là gì | Tương ứng file gốc trong code chính |
|---|---|---|
| `main.c` | Điểm bắt đầu: dựng phần cứng → khởi động → lặp mãi | `app/main.c` |
| `xe.h` | **Khai báo chung** cho cả xe: mọi `.c` chỉ cần `#include "xe.h"` | 24 file `.h` |
| `cau_hinh.h` | **Hằng số cấu hình**: bánh xe, chân, ngưỡng, tốc độ, hệ số PI. Muốn chỉnh xe thì sửa ở đây | `app/robot_config.h` |
| `phan_cung.c` | Chip: clock 100 MHz, chân, ngắt 1 kHz, watchdog, PWM, encoder, ADC, I2C, UART, flash | `bsp/*.c` (7 file) |
| `dong_co.c` | Lái 2 động cơ: tiến, lùi, phanh, thả trôi | `drivers/drv8833.c` |
| `cam_bien.c` | 4 ToF, IMU, 2 mắt dò vạch, đọc luân phiên ở vòng lặp chính, đo pin | `vl53l0x.c`, `mpu6050.c`, `itr1502.c`, `sensor_hub.c` |
| `bluetooth.c` | Module HM-10, lệnh chữ `$...`, giao thức nhị phân với Desktop Hub | `hm10.c`, `fmt.c`, `link.c`, `binlink.c` |
| `dieu_khien_banh_xe.c` | Ngắt 1 kHz, vị trí xe (odometry), PI tốc độ bánh, bảng 29 tham số | `control_task.c`, `motor_pid.c`, `odometry.c`, `params.c` |
| `bam_duong.c` | **Thuật toán chính Pure Pursuit**, hồ sơ tốc độ, tra cứu đường, tia ToF | `pure_pursuit.c`, `vel_profile.c`, `golden_path.c`, `tof_ray.c` |
| `an_toan.c` | Phanh khi chạm vạch / gặp vật, lùi, thử lại | `safety_guard.c` |
| `lai_mau.c` | Lái mẫu Lượt 1 rồi chạy lại Lượt 2, sửa lệch bằng ToF, đi vòng | `path_rec.c`, `path_smooth.c` |
| `tim_duong_astar.cpp` | Tìm đường A* trên chip khi bị chặn (C++17) | `a_star_grid.hpp/.cpp`, `nav_bridge.cpp` |
| `nut_bam_led.c` | Nút SW3 (bấm ngắn, giữ 0,5 s) và kiểu nháy LED | `ui.c` |
| `may_trang_thai.c` | **Máy trạng thái 7 trạng thái**, `buoc_chay()` chạy tự động, lái tay, lệnh Bluetooth | `app_fsm.c` |
| `du_lieu_duong_di.c` | Bảng đường đi tính sẵn, chép từ `golden_path_data.c` (do `gen_golden_path.py` sinh cho code chính) | `golden_path_data.c` |
| `stm32f4xx_hal_conf.h` | Cấu hình thư viện ST – **phải giữ nguyên tên** vì thư viện ST tự tìm đúng tên này | `bsp/stm32f4xx_hal_conf.h` |

Bỏ hẳn: `drivers/tcrt5000.h` (tên cũ không dùng nữa; các bí danh `tcrt_*` vẫn nằm trong `xe.h`).

## Thứ tự nên đọc

1. `main.c` – vài dòng, thấy ngay chương trình chạy thế nào.
2. `cau_hinh.h` – các con số của xe.
3. `may_trang_thai.c` → tìm `khoi_dong_ung_dung`, `vong_lap_chinh`, rồi `buoc_chay` – "bộ não".
4. `bam_duong.c` → `bam_duong_cap_nhat` – thuật toán chính.
5. `dieu_khien_banh_xe.c` → `ngat_dieu_khien_1khz` – ngắt 1 kHz: encoder → vị trí → PI → PWM.
6. `lai_mau.c` – cách chạy lại đường đã lái.
7. `an_toan.c`, `cam_bien.c`, `dong_co.c`, `phan_cung.c` – khi cần đi sâu phần cứng.

Mẹo VS Code: **Ctrl+P** gõ tên file; **Ctrl+Shift+O** xem danh sách hàm trong file; **Ctrl+Click** tên hàm để nhảy tới nơi viết nó.

## Build thử bản này (không bắt buộc)

Bản này không có CMake riêng. Nếu muốn tự build để học: biên dịch 15 file `.c`/`.cpp` ở đây với thư viện ST trong `firmware/vendor` (cùng cờ trong `firmware/CMakeLists.txt`, thay các thư mục include bằng `firmware/xe`). Với test chạy trên máy tính, định nghĩa `CHAY_TREN_MAY_TINH` để `xe.h` bỏ thư viện ST. Cờ bản thi trong bản này tên là `CHE_DO_BAN_THU` (code chính: `LINK_BENCH_MODE`).
