# Quy trình thi đấu ngày 01/12/2026 — Lái tay Lượt 1, Chụp ảnh tạo Golden Path Lượt 2

Tài liệu tóm tắt thao tác thực chiến cho **nhánh chính `main` (`firmware/`)** theo đúng thể lệ tại [`docs/LUAT_THI_NHUNG_CHINH_THUC.md`](LUAT_THI_NHUNG_CHINH_THUC.md).

---

## 1. Quy trình chính: Lượt 1 lái tay → Chụp ảnh số hóa map → Lượt 2 chạy Golden Path

Đây là phương án tối ưu để Lượt 2 chạy **mượt, nhanh, đúng cung tròn `R = 8,5 cm`**, đồng thời giữ trọn 2 lớp né vật cản ngẫu nhiên Ô 4/Ô 5 (**Bypass không phanh** cho 4 vị trí bốc thăm + **A\* 2D đa mục tiêu** cho mọi vị trí bất kỳ).

### Chuẩn bị trước khi lên sân
- Đồng bộ máy tính đúng bản mới nhất trên nhánh `main` (`git pull origin main`).
- Kiểm tra pin Li-Po 2S $\ge 8{,}0\text{ V}$ (`VBAT_PREFLIGHT_MIN_V = 6,6 V`), cố định chắc pin, 4 ToF gắn ngang `0°` (`TOF_HORIZ_SCALE = 1.0f`, góc chéo PCB `±45°`, tầm phát hiện sớm `450 mm`) và mắt vạch trái `SENS1` (`PB0`) sạch sẽ.
- **Thao tác thay thế nút `SW3/SW4` bị hỏng (dùng `PWR` + `NRST` trên Black Pill STM32, lưu qua `RTC->BKP0R`):**
  - **Bật công tắc nguồn `PWR` ON (có pin 2S):** mặc định vào **`AUTO-RUN`** → tự đứng yên calib Gyro (~2 s) → LED nháy nhanh 2 s → đếm ngược 1,5 s → **TỰ ĐỘNG CHẠY**! *(Cắm USB không pin hoặc kết nối Hub BLE sẽ tự hủy auto-start để an toàn trên bàn).*
  - **Bấm nhả nút `NRST` trên STM32 Black Pill 1 lần:** đảo sang **`BENCH/HUB`** (LED sáng đứng, xe đứng yên trong `ARMED` để kết nối Hub, lái tay Lượt 1, `$CAL`, `$SET`, `$REC,CLEAR`, `$SAVE`). Bấm `NRST` lần nữa để quay lại `AUTO-RUN`.
  - ❌ Không bấm `BOOT0` (treo DFU) và không bấm `KEY` (`PA0` trùng chân PWM `TIM2_CH1`).
- Mang theo: **thước kẻ/thước dây 30 cm**, **băng dính giấy + góc chữ L** đánh dấu vạch xuất phát, **cáp ST-Link + dây USB dự phòng**.

### Bước A — Lượt 1 (Tối đa 3 phút — Lái tay & chụp ảnh sân)
1. **Chụp 1–2 ảnh toàn cảnh sân thi** bằng điện thoại (cầm cao nhất có thể, lấy **đủ 4 góc mép trong băng dính đen** của khung `180×120 cm`, không đứng che các hộp).
2. **Hiệu chuẩn cảm biến tại sân:** giữ xe đứng yên 5 giây (`$CAL,GYRO`), trượt qua sàn trắng + băng dính đen (`$CAL,LINE`) để chốt `SENS1`.
3. **Lái tay Lượt 1** mượt qua sân bằng tay cầm (`MANUAL`, không cần bật `$REC` nếu chắc chắn dùng Golden Path; hoặc có thể bật `$REC,START` → lái mượt → `$REC,STOP` làm **đường dạy dự phòng** phòng trường hợp không kịp nạp).
4. Kết thúc Lượt 1 sớm để cộng dồn thời gian dư sang Lượt 2.

### Bước B — Giữa 2 lượt (~2–3 phút): Số hóa ảnh → Sinh `golden_path` → Nạp xe
1. **Số hóa ảnh sân thành JSON (`sim/layouts/exam_day.json`):**
   - **Cách 1 (có mạng — gửi ảnh cho AI số hóa + kiểm chứng bằng `photo_to_layout.py`):**
     ```powershell
     python scripts/photo_to_layout.py warp <anh_san.jpg> --corners x0,y0 x1,y1 x2,y2 x3,y3 --out sim/out/warped.png
     python scripts/photo_to_layout.py verify <anh_san.jpg> --corners x0,y0 x1,y1 x2,y2 x3,y3 --layout sim/layouts/exam_day.json --out sim/out/overlay.png
     ```
     Kiểm tra ảnh `overlay.png`: toàn bộ 17 khung vuông `10×10 cm` (`#1..#17`) và 4 ô bốc thăm (`?1..4`) phải ôm khít hộp thật trên ảnh (lệch `< 1 cm`).
   - **Cách 2 (100% offline — tự click trên laptop trong 60 giây):**
     ```powershell
     python scripts/photo_to_layout.py edit <anh_san.jpg> --out sim/layouts/exam_day.json
     ```
     Click 4 góc theo thứ tự `Dưới-Trái (0,0)` → `Dưới-Phải (180,0)` → `Trên-Phải (180,120)` → `Trên-Trái (0,120)` → `Enter` → chuột trái chỉnh 17 khối tĩnh, chuột phải chỉnh 4 dấu bốc thăm (`g` đổi snap `1/5 cm`) → `s`/`Enter` lưu JSON + ảnh kiểm chứng.
2. **Chạy pipeline tự động 1 lệnh (kiểm tra JSON → kiểm tra đồng bộ → sinh `golden_path` + 4 bypass → mô phỏng 4/4 → build & nạp ST-Link):**
   ```powershell
   .\scripts\exam_option2.ps1 -Layout sim/layouts/exam_day.json -Flash
   ```
   *(Thử trước không nạp bằng cờ `-BuildOnly`. Pipeline tự dừng nếu JSON lỗi hình học hoặc mô phỏng không qua 4/4).*
3. **BẮT BUỘC kiểm tra 2 mục in ra ở cuối lệnh `exam_option2.ps1`:**
   - **Xóa đường dạy cũ trong Flash Sector 7:** Gửi lệnh `$REC,CLEAR` trên Desktop Hub (hoặc nạp kèm `-Erase` rồi `$CAL,GYRO`/`$CAL,LINE` lại). Xác nhận log xe báo **`# path: golden`** (KHÔNG phải `# path: TAUGHT`).
   - **Đọc chính xác mốc đặt xe `x = ... cm`:** Đo thước đặt tâm trục bánh sau đúng mốc `x_start` vừa in ra (ví dụ `19,5 cm`), mũi xe thẳng `+Y`, căn bằng góc L.
4. **Chọn hồ sơ tốc độ trên trang Tham số của Desktop Hub** (3 preset tích hợp sẵn):
   - **`Safe 15 (An toàn)`**: chạy thử lượt đầu chắc ăn (`CRUISE=15`, `YAW_K=0.35`, `EARLY_MAX=350`).
   - **`Fast 28 (Nhanh êm)`**: cân bằng tốc độ và độ ổn định (`CRUISE=28`, `OMEGA_MAX=5.5`, `YAW_K=0.40`).
   - **`Race 40 (Tốc độ)`**: bung tốc độ `40 cm/s` trên Ô 1–3, tự hạ êm xuống `28 cm/s` khi quét vùng Ô 4/Ô 5 chưa xác nhận vật cản (`O4_SCAN_MAX_CMS`), `YAW_K=0.45`, tầm phát hiện sớm `380–400 mm`.

### Bước C — Lượt 2 (Tự chạy tính điểm)
1. Đặt xe đúng dấu `x_start`, khóa xe để bốc thăm 1 vật cản ngẫu nhiên ở Ô 4 hoặc Ô 5.
2. Khi có hiệu lệnh, bấm giữ nút **SW3** (`0,5 s`) (hoặc lệnh RUN từ Hub nếu BTC cho phép).
3. Cơ chế né tự động 2 tầng trên nhánh `main`:
   - **Tầng 1 (Bypass không phanh):** ToF trước (bẻ ngửa, tầm `150–380 mm`, xác nhận 5 mẫu đứng yên) nhận diện đúng 1 trong 4 vị trí bốc thăm → chuyển mượt sang `g_bypass_paths[k]` mà **không dừng bánh**.
   - **Tầng 2 (A\* 2D đa mục tiêu):** Nếu vật đặt ngoài 4 vị trí dự kiến hoặc bịt kín hành lang trong, xe chiếu tâm khối `+5 cm` (có bù `TOF_HORIZ_SCALE = 0.966f`), chạy A\* 2D với phạt khoảng hở Chamfer ra bất kỳ khe trống nào trên vạch đích Ô 5 (`x ∈ [126.5, 173.5] cm`), bảo vệ vạch `SENS1` luôn bật trong suốt pha né.

---

## 2. Phương án dự phòng (Không kịp nạp code — chạy lại Đường dạy Lượt 1)

Nếu giữa 2 lượt không kịp chụp/nạp Golden Path và Lượt 1 đã ghi đường (`$REC,START` → `$REC,STOP` vào Sector 7):
- Giữ nguyên Sector 7 (KHÔNG gửi `$REC,CLEAR`), đặt xe lại đúng vị trí đặt xe Lượt 1 (`x = 19,5 cm`), bấm giữ **SW3** (`0,5 s`).
- Đường dạy Lượt 2 trên `main` hiện cũng dùng chung **bộ lập kế hoạch A\* 2D đa mục tiêu** khi phát hiện vật cản cánh phải (`x_arena >= 115 cm`, 5 mẫu đứng yên), tự khóa Ô 1–3 để không né ảo và giữ bảo vệ vạch `SENS1` trong suốt pha né.
