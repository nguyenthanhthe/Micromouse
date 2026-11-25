# Firmware xe Micromouse – bản tiếng Việt (thư mục riêng của Hưng)

Thư mục này là **bản firmware tiếng Việt tự build và tự nạp được**: 16 file, tên hàm, tên biến và chú thích bằng tiếng Việt.

- **Từ 22/11/2026 Hưng làm việc trong thư mục này.** Code của Thế trong `firmware/app`, `bsp`, `control`, `drivers`, `navigation` vẫn giữ nguyên, có CMake, `flash.ps1` và test riêng; hai bản không đụng nhau.
- Gốc là code của Thế ở commit `d67e6e8` (21/11/2026). Thế sửa code chính sau ngày đó thì phải chép tay sang đây (bảng tên ở `BANG_DOI_TEN.md`).
- **Khác code chính** (chỉ có ở đây):
  - 24/11/2026 (tối): **Lượt 2 trên sân thi**: bản đồ ghi cả vật cũ (bit `KH_MOI` cho vật mới), đúng vệt Lượt 1 ±2 cm thì bỏ qua vật cũ; khớp được làn thì ghi sẵn 17 khối công bố; biên thật bằng 4 góc thân xe; lệch tới 44 cm; chỉ có đường hẹp thì lùi theo vệt tìm đường rộng trước; bỏ men vật (`KH_THOAT_MEN_BAT 0`); trần 40 s. Mô phỏng `san_thi` trong `test_ke_hoach.c` (267 vị trí khối ngẫu nhiên): 260 về đích, 0 chạm, 0 ra làn. Chạy riêng: `KH_SAN_THI=1` (in từng vị trí), `KH_SAN_THI_XY=x,y`, `KH_SAN_THI_LECH=dx,dy`, `KH_VET=1`.
  - 24/11/2026: **hàng rào theo làn sa bàn** thay cho 16 cm quanh đường dạy (`kh_dat_rao` trong `ke_hoach.c`): đầu lượt khớp đường dạy vào làn chữ U từ gốc `g_goc_duong_tren_san` (tâm trục xe cách mép trong băng dính trái 19,5 cm, mũi sát vạch xuất phát; cho lệch tới 4 cm, xoay tới 3 độ), giới hạn trái / phải từng hàng = mép làn trừ nửa thân xe và lề 3 cm. Không khớp thì 24 cm đều hai bên. Bản đồ ±30 cm. Cú luồn thất bại thì sang thoát thay vì dừng; giữ đường "vừa đủ" khi tới gần khe (`KH_GIU_HEP_*`); vật Lượt 1 cách đường dạy >= 9 cm vẫn ghi lên bản đồ (`KH_VAT_CU_NGOAI_CM`); chạy tiếp từ PHỤC HỒI giữ bản đồ và tìm chỗ xe quanh chỗ đã dừng; men vật ở chỗ trống thì nhắm về đường dạy thay vì quay vòng. Log `# FENCE: ...`, `# PLAN resume at ...`.
  - 23/11/2026 (bản thứ sáu): **thoát khi bị bịt (Bug2)**: lùi theo đúng vệt vừa đi (tối đa 30 cm), rồi men theo mép vật bằng ToF chéo (mỗi lệnh thử trước trên bản đồ), gặp lại đường dạy ở chỗ gần đích hơn thì nhập lại; ra tới rào 16 cm hoặc quá 25 s thì quay đầu thử phía kia; cả hai không thoát thì `RECOVERY (no way out ...)`. Log `# ESCAPE: ...` mỗi lần đổi chế độ. Số ở `KH_THOAT_*`, `KH_DOAN_*` trong `cau_hinh.h`.
  - 23/11/2026 (bản thứ năm): **tìm đường mỗi lần một lớp** (lâu nhất trên chip đo được 91 ms trước đó); **khe không lọt thì cấm chỗ đó** (bit `KH_CAM`, tia ToF không xoá) rồi tìm lối khác; lùi xem bản đồ sau đuôi trước. Thứ tự khi bế tắc: nới lớp → lách khe → cấm khe không lọt → cú luồn → lùi (nếu sau đuôi trống) → 15 s không tiến thì dừng.
  - 23/11/2026 (bản thứ tư): **ToF ngửa lên ~25 độ** (cắm header nhô ra như mái hiên): `cam_bien.c` đổi số đo xiên ra khoảng cách ngang ngay khi đọc; bản đồ chỉ ghi chạm trong 30 cm ngang. Nếu chỉnh ToF nằm ngang thì đặt `TOF_HE_SO_NGANG` và `TOF_HE_SO_NGANG_XA` = 1. Nạp xong phải lái lại Lượt 1.
  - 23/11/2026 (bản thứ ba): **lách khe hẹp** thay vì dừng. ToF nhìn theo nón ~25 độ nên gần một khe hẹp bản đồ luôn tưởng khe bị chắn; khi bế tắc mà phía trước mũi còn trống (> 6 cm), xe bò 3 cm/s theo hướng đường dạy, hai ToF chéo căn giữa khe. Không chui khe hẹp hơn ~11,5 cm (dư dưới 1,5 cm mỗi bên). Thứ tự khi bế tắc: lách khe → cú luồn (một lần) → lùi rồi tìm lại → 15 s không tiến thì dừng. Bản đồ xoá ô trống trên cả nón ToF.
  - 23/11/2026 (bản sau): bản đồ **chỉ ghi vật mới** (số đo khác lúc lái Lượt 1); đồ vật Lượt 1 đã thấy thì đường dạy đi qua an toàn, chỉ dùng để xoá ô trống. Không tìm được đường thì **thử cú luồn bản 22/11** trước khi lùi và dừng.
  - 23/11/2026: **Lượt 2 = bản đồ ToF + tìm đường ngắn nhất** (`ke_hoach.c`, bật bằng `LM_KE_HOACH = 1`, đặt 0 để quay về bản 22/11). Đường dạy Lượt 1 chỉ còn là trục và là đường ưu tiên (ngắn, an toàn, trong biên); xe không chép y đúc nó nữa. (1) **Bản đồ**: mọi số đo của cả 4 ToF đánh dấu ô vật trên lưới 2 × 2 cm dọc đường dạy (toạ độ s dọc đường, d lệch ngang), xoá ô tia bay qua mà không chạm (vật bị nhấc đi, chân người); thấy bao nhiêu vật cũng được, cùng lúc, kể cả vật hiện ra bất ngờ. (2) **Tìm đường**: quy hoạch động tràn ngược từ đích (cùng họ flood fill / Dijkstra / A*) trên lưới (s, d, hướng) 150 cm phía trước, 11 hướng tới ±68°; chi phí = độ dài + lệch khỏi đường dạy + đổi hướng + đi dốc + đi sát vật; thân xe xét theo đúng hướng (3 hình tròn bọc thân, trường khoảng cách); không ra quá 16 cm khỏi đường dạy (hàng rào 18 cm thay cho vạch mà ToF không thấy). Tìm lại mỗi 150 ms và ngay khi bản đồ đổi; ưu tiên giữ đường lần trước để không lắc. (3) **Bám**: đường ra được làm mượt rồi Pure Pursuit bám (8 cm/s khi né, 5 cm/s khi chỉ qua được nhờ bỏ bề dày giả định); không có vật thì bám thẳng đường dạy. (4) **Kẹt**: không có đường thì lùi chậm tối đa 25 cm rồi tìm lại; 8 s không tiến được thì `RECOVERY (no way through)`. Log `# PLAN around obstacles ...`, `# PLAN back on the taught path ...`, `# PLAN: no way through ...`, `# PLAN stats ...` trước `# FINISH`. Mô phỏng `kiem_thu/test_ke_hoach.c` chạy code thật (bản đồ, tìm đường, làm mượt, Pure Pursuit, tia ToF đúng chỗ gắn): 1 vật, 2 vật liền / so le, 4 vật zig-zag, 24 bố trí ngẫu nhiên 3–8 vật, vật hiện ra bất ngờ, vật thả xuống lúc đang né, đặt lệch điểm đầu, đường cong. **Giới hạn**: xe chỉ biết mình đặt lệch điểm đầu nếu ToF thấy được vật mốc lúc xuất phát (`# START check`); không vật mốc thì odometry coi chỗ đặt là điểm đầu. ToF không thấy vạch biên: biên chỉ là hàng rào quanh đường dạy. Bộ cũ (`lm_ne_gan`, bộ luồn) vẫn còn, chỉ không chạy khi `LM_KE_HOACH = 1`.
  - 22/11/2026 (bản thứ tư): **nhiều vật liền nhau**. Đang luồn mà có điểm chạm tia ToF (cả trước lẫn chéo) nằm trong làn xe, cách mũi ≤ 5 cm, thì xe lùi, chọn lại bên và luồn tiếp (tối đa 2 lần, không ra quá 16 cm khỏi đường dạy). Sang phía bên kia đường dạy thì vào làn đối xứng. Đi ngang mà bị chặn (vật cũ còn ngay bên cạnh) thì xoay về, lùi thêm 12 cm rồi đi ngang lại. Chéo về mà phía đường dạy còn vật thì chạy thẳng tiếp, qua hết mới về. Mốc ngang là điểm đường dạy chứ không phải chỗ xe dừng, và không chạy qua vật quá cuối đường dạy. Log `# DETOUR new object while passing: now left/right to N cm off the path`. Mô phỏng `test_luon`: 6 kịch bản 2 vật (vật 2 sau 30/40/50 cm trên đường, chắn làn né trái/phải, lệch bên kia), đều qua không chạm (≥ 1,3 cm).
  - 22/11/2026 (bản thứ ba): **luồn qua vật, không quẹt**. Bỏ đường né dựng sẵn (xe cắt góc vì bộ bám nhìn trước 7,5 cm), thay bằng bộ luồn lái thẳng bánh xe theo ToF (`lai_mau_luon_buoc()` trong `lai_mau.c`, gọi từ `lm_dang_luon()` trong `may_trang_thai.c`). Sau khi phanh: (1) **lùi** ít nhất 3 cm, tới khi ToF trước ≥ 110 mm và ToF chéo phía vật ≥ 90 mm (tối đa 8 cm); (2) **xoay** tại chỗ 80° về bên né; (3) **đi ngang** tới khi lệch đường 11 cm, hoặc 14 cm khi cả hai ToF trước thấy vật (vật chắn giữa) (gặp vật khác ở < 6 cm thì dừng `RECOVERY (blocked while passing)`); (4) **xoay về** hướng đường; (5) **chạy qua** giữ hướng, ToF chéo phía vật < 70 mm hoặc ToF trước phía vật < 60 mm thì bẻ ra xa; xong khi hết thấy vật thêm 8 cm (ít nhất 20, nhiều nhất 45 cm); (6) **chéo về đường** (tối đa 40°, gần tới thì thẳng dần) tới khi còn lệch < 1,5 cm, rồi mới trả cho bộ bám đường (bộ bám tự về thì quá chậm: lần thử 22/11 xe về đích còn lệch 13 cm). Thêm: **ToF chéo cũng kích né** khi thấy vật mới ở ≤ 70 mm trong hành lang (+3 cm): vật lệch 7–9 cm mà hai ToF trước không thấy thì trước đây sườn xe quẹt; khi chỉ ToF chéo báo thì né về phía kia. Mô phỏng `kiem_thu/test_luon.c`: khối 10 cm lệch −9..+9 cm, thân xe luôn cách khối ≥ 2,4 cm. Số ở `LUON_*`, `NE_GAN_CHEO_*` trong `cau_hinh.h`.
  - 22/11/2026 (bản sau): **né khi tới gần, chọn hướng theo cảm biến nào thấy vật**. Không phản ứng với vật ở xa nữa (bỏ phát hiện 15–25 cm và cú dừng ở 11 cm); chỉ khi ToF trước thấy vật mới trên đường ở ≤ 50 mm (mũi xe cách ~4,4 cm, 2 mẫu liền) thì dừng (còn cách ~2–3 cm), xoay tại chỗ, đi ngang 12 cm, chạy qua vật, nhập lại đường dạy. Bảng hướng né trong `lai_mau_chon_ben_gan()` (`lai_mau.c`): chỉ trước trái → né phải; chỉ trước phải → né trái; hai trước → bên chéo không thấy vật, hoặc bên rộng hơn; hai trước + chéo trái → phải; hai trước + chéo phải → trái; cả hai chéo hoặc cả 4 → bên có tổng ToF chéo + trước xa hơn, chỉ dừng (`RECOVERY (blocked near)`) khi cả hai chéo < 45 mm (sửa 22/11 tối sau lần thử trên xe); chỉ ToF chéo → vật bên cạnh, không né. Phanh cứng ToF trước trên đường dạy 40 → 25 mm. Các số ở `NE_GAN_*`, `LM_TRUOC_DUNG_MM`; `NE_SOM_TU_XA = 1` để quay về cách cũ.
  - 22/11/2026: **Lượt 2 né vật mới ở mọi đoạn đường**, không còn phụ thuộc toạ độ sân thi: phát hiện sớm (15–25 cm, cần 5 mẫu liên tiếp) ở mọi chỗ chứ không chỉ khi x > 85 cm; hành lang coi là cản đường 3,5 → 6,0 cm (xe rộng 8,2 cm); né tối đa 2 lần mỗi lượt; một bên không né được thì thử bên kia. Hai nhánh né gắn toạ độ sân thi (Ô 4/Ô 5) tắt mặc định, bật lại bằng `NE_THEO_TOA_DO_SAN_THI = 1` trong `cau_hinh.h`. Đã `$SAVE` tham số từ trước thì gửi `$SET,CORRIDOR,6` và `$SET,DET_MAX,2` rồi `$SAVE`, vì bản lưu trong flash đè lên mặc định mới.
  - 22/11/2026: **chỉ dùng mắt dò vạch TRÁI** (SENS1). Mắt phải (SENS2) hỏng nên bị bỏ hẳn, kể cả trong ngắt canh gác ADC (`MAT_VACH_PHAI_DUNG_DUOC = 0` trong `cau_hinh.h`). Bảo vệ vạch bật (`BAT_BAO_VE_VACH = 1`) nhưng **chỉ khi mắt trái đã học được nền thật**; chưa học được thì xe chạy như trước, không phanh theo vạch. Câu `# START` báo `line thr ... (calibrated)` hoặc `(NOT CALIBRATED - line guard off)`.
- **Logic còn lại giống code chính.** Kiểm chứng ngày 22/11/2026: đổi tên và dịch chú thích build ra file nạp giống hệt từng byte bản gộp trước khi đổi tên; mọi test trên máy tính cho kết quả giống hệt code chính (host_sim ở cả 5 chế độ, matrix 12/12, test_path_rec 161/161, test_link 94/94, test_binlink 28/28, A*, test_path_smooth). Gộp 61 file thành 16 làm mã máy khác bản của Thế, nên **phải chạy thử trên xe**.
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
| `ke_hoach.c` | **Lượt 2: bản đồ vật cản từ ToF + tìm đường ngắn nhất về đích** (mới, 23/11) | không có |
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

## Build, nạp, test

- **Build và nạp lên xe** (cắm ST-Link, bật xe): `.\firmware\xe\nap_xe.ps1`. Script tự tìm cmake, ninja, trình biên dịch ARM và STM32CubeProgrammer trong `C:\ST`, tự cấu hình lần đầu. Thư mục build là `firmware/xe/build/` (không đưa lên git).
  - Chỉ build: `.\firmware\xe\nap_xe.ps1 -ChiBuild`.
  - **Bản thi** (`CHE_DO_BAN_THU = 0`, khoá `$SET`, `$SAVE`, `$CAL`, `$RUN` dạng chữ): `.\firmware\xe\nap_xe.ps1 -Thi`.
  - `-Xoa` xoá cả flash trước khi nạp: **mất luôn đường lái mẫu và tham số đã `$SAVE`**.
- Nạp bản này xong thì **dạy lại đường (Lượt 1)** cho chắc: bảng đường lái mẫu cũ trong flash có thể không còn hợp lệ.
- **Test trên máy tính** (không cần xe): `python firmware/xe/kiem_thu/chay_test.py`. Gồm host_sim + matrix 12 tình huống, `test_mat_vach` (mắt trái), `test_ne_vat` (hành lang, bảng hướng né), `test_luon` (mô phỏng luồn qua khối), `test_ke_hoach` (mô phỏng cả Lượt 2 bằng bản đồ + tìm đường), `test_path_rec`, `test_path_smooth`, `test_link`, `test_binlink`, `test_a_star`. Test biên dịch với `-DCHAY_TREN_MAY_TINH`, và `kiem_thu/gia_lap_phan_cung.c` thay cho `phan_cung.c`.
- Desktop Hub dùng được nguyên như cũ: chuỗi gửi qua Bluetooth và tên tham số `$SET` không đổi.
- `du_lieu_duong_di.c` chép từ `golden_path_data.c` của code chính. Đổi bản đồ thì chạy `python firmware/tools/gen_golden_path.py` rồi chép bảng mới sang, đổi tên theo `BANG_DOI_TEN.md`.

## Kiểm tra mắt vạch trên xe (làm trước khi chạy thật)

1. Xe ở SẴN SÀNG, gửi `$TEST,LINE`: số đầu là mắt trái. Trên nền trắng phải cao (khoảng 2000–3500); đặt băng dính đen dưới góc mũi **TRÁI** thì số này phải tụt rất thấp (dưới 1/3 số nền). Số thứ hai (mắt phải) bỏ qua.
2. Nếu đặt băng dính dưới góc mũi **PHẢI** mới làm số đầu tụt thì dây đang ngược bên: báo lại để đổi trong code.
3. Chạy `$RUN` một đoạn ngắn: dòng `# START` phải ghi `calibrated`. Cho mắt trái chạm băng dính: xe phải phanh, lùi, xoay sang phải rồi chạy tiếp.
