# Đánh giá UI/UX & Kiến trúc Thiết kế Micromouse Hub — Team 16 · UET

**Ngày cập nhật:** 23/11/2026  
**Đối tượng:** `desktop_hub/web/`, `desktop_hub/server.py`, `desktop_hub/ui/main_window.py`  
**Chuẩn tham chiếu:** [Impeccable](https://github.com/pbakaus/impeccable) (*Operate Mode*, *Craft Floor*, bộ quét 62 quy tắc) & [UI/UX Pro Max](https://github.com/nextlevelbuilder/ui-ux-pro-max-skill).

---

## 1. Kết luận kiến trúc bản đồ (Phương án 1)

- Không đưa OpenCV hay trình cân chỉnh phối cảnh ảnh nặng nề vào giao diện vận hành Hub (`desktop_hub`).
- Giữ một nguồn chân lý duy nhất là file bố trí chuẩn [`sim/layouts/official_2026-10-12.json`](file:///d:/Project/Mircomouse/sim/layouts/official_2026-10-12.json) cho cả trình mô phỏng (`ArenaSim`) lẫn Web Hub (`/api/map`).
- Hôm thi `01/12/2026`, ảnh chụp sân thật sẽ được cập nhật thẳng vào file bố trí chuẩn để giữ toàn bộ luồng vận hành gọn nhẹ với đúng **4 tab cốt lõi**: `Chạy xe`, `Cảm biến`, `Nhật ký`, `Tham số`.

---

## 2. Chống "AI Slop" & Bản sắc Kỹ thuật UET (*Pit-Wall & Drafting Instrument*)

| Vấn đề thiết kế phổ thông | Giải pháp kiến trúc Team 16 · UET |
|---|---|
| Dải chip trạng thái dạng bong bóng bo tròn (`pill soup`) trôi nổi lặp đi lặp lại trên Header | Thay bằng **dải đo lường Pit-Wall liên tục (`.tele-strip`)** chia vạch mảnh `1px` như bảng khí tài phần cứng (`LIÊN KẾT · TRẠNG THÁI · SW3 · VẠCH S1 · PIN 2S · TRẦN LÁI · TAY CẦM`). |
| Giao diện nền xanh dương SaaS đại trà, dán nhãn chữ tiếp thị kiểu *"Độc quyền"* | Khẳng định bản sắc bằng **cấu trúc cột trái UET Navy cố định (`#002855` / `#0B1F3A`)** mang huy hiệu chính thức **Logo UET (`logo_uet.svg`)**, mã stencil `TEAM 16 · F411 · ELT3240`, phím chọn vuông sắc `3px`, và nền **Carbon Graphite (Tối)** / **Bản vẽ Kỹ thuật lạnh (Sáng)**. |
| Thiếu cảnh báo bảo vệ phần cứng ở màn hình chính và giao diện điều khiển tay | Đặt **dải cảnh báo đỏ bất biến (`#hw-guard-banner`)** trên 100% các tab (cả Web Hub lẫn PyQt6 `MainWindow`): **`CẢNH BÁO PHẦN CỨNG: Không làm hỏng phần cứng cho tới hôm thi`**, kèm nhắc `SENS2 NGẮT · CHỈ DÙNG SENS1 (PB0)` và `PIN 2S ≥ 6,6 V`. |
| Thiếu công cụ xem nhanh bố trí Lượt 2 và thông số tia ToF trên sân | Trang **Chạy xe** hỗ trợ chọn nhanh khối bốc thăm Lượt 2 (`Chưa đặt`, `?1 Ô4`..`?4 Ô5`) ngay phía trên bản đồ để tính và tô cảnh báo **khe hở an toàn (`clearance`)** tức thời hoàn toàn phía client, đồng thời hiển thị **số cm trực tiếp ngay đầu mỗi tia ToF** trên canvas HiDPI có dấu căn bản vẽ (`+`) và thước khắc vạch `10 cm`. |

---

## 3. Tiêu chuẩn chất lượng & Khả năng sử dụng offline

- **100% Offline:** Tự lưu trữ 16 tệp `.woff2` (**Be Vietnam Pro** tối ưu dấu tiếng Việt + **JetBrains Mono** `tabular-nums`) trong `desktop_hub/web/assets/fonts/` cùng `logo_uet.svg`.
- **Tương phản WCAG AA/AAA (`>= 4.5:1`):** Mọi trạng thái tĩnh, `::placeholder`, và `:hover` ở cả hai chủ đề Tối/Sáng đều đạt chuẩn tương phản, không dùng chữ dưới `12px`, không dùng emoji thay vector SVG.
- **Vận hành an toàn:** Bảo toàn đầy đủ nút `Xoá lịch sử, về xuất phát` (khớp `yawOffset`), cảnh báo đỏ `#rec-alert` khi `REC refused`, E-STOP ưu tiên cao ở góc trên phải, và hộp thoại `<dialog>` chuẩn HTML5 không chặn luồng phím.
