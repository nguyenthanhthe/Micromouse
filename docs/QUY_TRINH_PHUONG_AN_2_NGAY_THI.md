# Quy trình thi đấu ngày 01/12/2026 — Phương án 1 (Chính) & Phương án 2 (Dự phòng 5 phút)

Tài liệu tóm tắt thao tác thực chiến cho **nhánh chính `firmware/`** theo đúng thể lệ tại [`docs/LUAT_THI_NHUNG_CHINH_THUC.md`](LUAT_THI_NHUNG_CHINH_THUC.md).

---

## 1. Phương án 1 (Mặc định — Lái mẫu Lượt 1 + Né Ô 4/5 Lượt 2)

Ưu tiên dùng làm phương án chính vì tự khớp odometry theo sân thi thật và không cần nạp lại code giữa hai lượt.

### Chuẩn bị trước khi lên sân
- Kiểm tra pin Li-Po 2S $\ge 8{,}0\text{ V}$ (ngưỡng an toàn `VBAT_PREFLIGHT_MIN_V = 6,6 V`), dây buộc pin chắc chắn, 4 ToF và mắt vạch trái `SENS1` (`PB0`) sạch sẽ.
- Kiểm tra xe chạy với tham số mặc định `CRUISE = 10 cm/s`, `CORRIDOR = 5,5 cm` (`TAUGHT_CORRIDOR_CM = 5.5f`), `DET_MAX = 1`.

### Lượt 1 (Tối đa 3 phút — Lái tay quét map, không tính điểm)
1. **Đo & đánh dấu vị trí xuất phát:** Đặt tâm trục bánh sau tại **`x = 19,5 cm`** tính từ mép trong băng dính trái, mũi xe sau vạch xuất phát `0,7 cm`, thẳng hướng `+Y`. *(Mốc `19,5 cm` là bắt buộc để phân vùng Ô 4/5 của `taught_detour()` khớp tọa độ sân).*
2. **Quan sát 4 dấu bốc thăm ở Ô 4 & Ô 5:** Ghi nhanh vị trí 4 ô đánh dấu vật ngẫu nhiên trên sân thi thật.
3. **Hiệu chuẩn tại sân:**
   - Giữ xe đứng yên 5 giây và chạy `$CAL,GYRO`.
   - Chạy `$CAL,LINE` trên mặt sàn thật + băng dính đen của phòng thi để kích hoạt bảo vệ vạch trái `SENS1` (`PB0`).
4. **Lái mẫu lưu đường (`$REC,START` $\to$ lái $\le 15\text{ cm/s}$, không lùi $\to$ `$REC,STOP`):**
   - Lái mượt qua toàn bộ chữ U và đi hẳn qua vạch đích.
   - Chủ động chọn khe **né sẵn 3 trong 4 dấu bốc thăm** ở Ô 4 & Ô 5 (không cố né cả 4 nếu làm khe hẹp dưới 12 cm).
   - Đường sau khi lưu nằm bền trong Flash Sector 7 (`# taught path loaded` khi bật lại nguồn).
5. **Kết thúc Lượt 1 sớm** ngay khi đã có 1 đường lưu sạch để cộng dồn ~2 phút dư sang Lượt 2.

### Lượt 2 (Tự chạy tính điểm — 4 phút + thời gian dư Lượt 1)
1. Đặt xe lại đúng dấu `x = 19,5 cm` (dùng góc/vạch căn giống hệt Lượt 1), **khóa xe** và tiến hành bốc thăm vật ngẫu nhiên.
2. Khi có hiệu lệnh *"Chạy!"*, bấm giữ nút **SW3** (`0,5 s`) trên xe.
3. Cơ chế bảo vệ trên nhánh chính:
   - **Ô 1 $\to$ Ô 3 (`pose.x <= 85 cm`):** Khóa hoàn toàn `taught_early_detect()` để không dừng/né oan do nón ToF bắt vật tĩnh; giữ `tof_fix` căn lệch nhẹ và `SENS1` canh mép biên trái.
   - **Ô 4 & Ô 5 (`pose.x > 85 cm`):** Nếu bốc trúng 3/4 dấu đã né sẵn thì xe chạy thẳng một mạch về đích; nếu bốc trúng dấu thứ 4 trên đường dạy, `CORRIDOR = 5,5 cm` phát hiện vật sớm/cận và `taught_detour()` rẽ né có định hướng (Ô 4 tránh đâm tường trên/khe cấm giữa chữ U; Ô 5 lách qua khe giữa `#15`, `#16`, `#17` ra làn ngoài đâm thẳng qua đích).

---

## 2. Phương án 2 (Dự phòng 5 phút giữa 2 lượt khi sân đặt chuẩn tọa độ PDF)

Chỉ kích hoạt trong thời gian chờ giữa Lượt 1 và Lượt 2 nếu sân thi đặt 17 khối tĩnh khớp sơ đồ PDF và bạn muốn xe bám **Golden Path + 4 nhánh Bypass tính sẵn (`g_bypass_paths[0..3]`)**.

### Các bước thao tác nhanh (~5 phút)
1. **Chụp ảnh sân & đo 4 vị trí bốc thăm Ô 4/5** (và kiểm tra lại 17 khối tĩnh).
2. **Cập nhật file [`sim/layouts/official_2026-10-12.json`](../sim/layouts/official_2026-10-12.json):**
   - Sửa 4 tọa độ trong `"random_candidates"` (đơn vị `cm`, gốc `(0,0)` ở góc dưới-trái mép trong băng dính) và set `"random_candidates_measured": true`.
3. **Chạy pipeline tự động 1 lệnh:**
   - Kiểm tra trước (không nạp):
     ```powershell
     .\scripts\exam_option2.ps1 -BuildOnly
     ```
   - Chạy kiểm tra + sinh đường + cổng mô phỏng 4/4 + build & nạp thẳng qua ST-Link:
     ```powershell
     .\scripts\exam_option2.ps1 -Flash
     ```
   *(Pipeline sẽ tự động dừng trước bước build/nạp nếu `check_firmware.py`, `gen_golden_path.py` hoặc `python -m sim.main --quick` không đạt 4/4 vị trí).*
4. **Chuyển chế độ từ đường dạy sang Golden Path (nếu Sector 7 đang giữ đường dạy Lượt 1):**
   - Gửi lệnh `$REC,CLEAR` qua Desktop Hub (hoặc nạp kèm `-Flash -Erase` rồi hiệu chuẩn/lưu lại tham số nếu muốn xóa sạch Sector 6 & 7) để xe chạy `g_golden_path` + `g_bypass_paths[0..3]` thay vì đường dạy.
