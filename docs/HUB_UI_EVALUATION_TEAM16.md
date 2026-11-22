# Đánh giá UI/UX & Kiến trúc Thiết kế Micromouse Hub — Phiên bản Độc quyền Team 16 · UET

**Ngày đánh giá:** 23/11/2026  
**Đối tượng:** `desktop_hub/web/index.html` (bản cũ) & `desktop_hub/server.py`  
**Chuẩn tham chiếu:** [Impeccable](https://github.com/pbakaus/impeccable) (*Operate Mode*, *Craft Floor*, 62-rule detector) & [UI/UX Pro Max](https://github.com/nextlevelbuilder/ui-ux-pro-max-skill) (*Autonomous Drone Fleet Manager / Operations Dashboard*, *GIS / Web Map*, *Vietnamese Typography*).

---

## 1. Kết quả kiểm tra tự động (Baseline `npx impeccable detect`)

Khi quét trực tiếp `desktop_hub/web/index.html` bằng bộ phát hiện lỗi thiết kế `impeccable detect`, bản cũ ghi nhận **4 lỗi vi phạm chuẩn**:

1. **`[low-contrast]` (3.0:1 < chuẩn WCAG AA 4.5:1):** chữ phụ `#5e6774` trên nền tối `#181d25` quá mờ, đặc biệt khó đọc trong phòng thi nhiều ánh đèn hoặc màn hình laptop độ sáng vừa phải.
2. **3× `[cramped-padding]` trên `.pill`:** thanh chip trạng thái (`#link-pill`, `#fsm-chip`, `#sw3-chip`, `#line-pill`, `#cap-pill`, `#pad-pill`) có chiều cao cố định `28px` không đủ khoảng đệm trên/dưới cho chữ `13px`, khiến chữ dính sát viền.

---

## 2. Đánh giá Heuristic (Nielsen) & Tải nhận thức (Cognitive Load)

Theo rubric trong `impeccable/reference/critique-rubric.md`:

| Tiêu chí | Bản cũ | Vấn đề gốc rễ | Giải pháp Team 16 · UET |
|---|---|---|---|
| **Visibility of System Status** | 2/4 | Trạng thái phần cứng (SENS2 hỏng, pin 2S, cảnh báo giữ gìn phần cứng tới ngày thi) bị trộn lẫn vào dòng chữ nhỏ trong thẻ hoặc mất khi chuyển tab. | Thanh **Cảnh báo đỏ cố định toàn cục** (`CẢNH BÁO PHẦN CỨNG: Không làm hỏng phần cứng cho tới hôm thi`) nằm ở vùng lưới riêng dưới Top Bar, hiện diện ở 100% mọi trang. |
| **Match Between System & Real World** | 1/4 | **Bản đồ bị hardcode (`A.Layout.official()`)**: `server.py` luôn trả 17 khối tĩnh cố định ngày 12/10/2026. Hôm thi 01/12/2026 nếu sa bàn thực tế đặt lệch hoặc có vị trí vật cản ngẫu nhiên khác, Hub không thể cập nhật từ ảnh chụp thực tế. | **Studio Bản đồ Ảnh Thực Tế (`#map`)**: Chụp/tải ảnh sa bàn thật → tự sửa hướng EXIF → căn chỉnh **4 góc phối cảnh** có kính lúp 2.5× → biến đổi phối cảnh phẳng hóa về chuẩn `180 × 120 cm` (`1800 × 1200 px`) → OpenCV tự nhận diện khối `10×10 cm` → chỉnh tay kéo/thêm/xóa + kiểm tra khe hở quỹ đạo (`clearance`). |
| **Aesthetic & Minimalist Design** | 2/4 | Dùng emoji (`🎮`, `⌨️`, `☀`, `☾`) lẫn với chữ, thiếu hệ thống icon SVG đồng nhất; dùng font hệ thống (`Segoe UI`/`Consolas`), phân cấp tiêu đề phẳng (không có `<h1>`), bảng avatar 3D mờ nhạt, chưa mang bản sắc riêng của **Team 16 · UET**. | Hệ thống icon SVG thuần nét `1.75px`, huy hiệu chính thức **Logo UET (ĐHQGHN)**, bộ font tự lưu cục bộ (**Be Vietnam Pro** + **JetBrains Mono**) tối ưu dấu tiếng Việt và bảng số `tabular-nums`, chạy **100% offline** trong phòng thi. |
| **Flexibility & Efficiency** | 2/4 | Không zoom/pan được bản đồ, không xem được tọa độ con trỏ theo cm/Ô/Phần, nhật ký không lọc được theo ACK/Cảnh báo/Lỗi, bảng Tham số thiếu ô tìm kiếm nhanh. | Bản đồ HiDPI hỗ trợ Pan/Zoom, thanh tọa độ live (`X, Y cm · Ô · Phần`), bộ lọc log & tìm kiếm tham số tức thời, chọn nhanh vị trí bốc thăm Lượt 2 ngay trên trang Chạy xe. |

---

## 3. Quyết định Kiến trúc Giao diện (Impeccable *Operate Mode* + UI/UX Pro Max)

- **Chế độ bề mặt (*Operate Mode*):** Ưu tiên độ rõ ràng, quét thông tin tức thời, tính ổn định và điều khiển chuẩn (không trang trí thừa, không dùng neon glow hay gradient tím AI-slop).
- **Bảng màu Độc quyền Team 16 · UET:**
  - Nền tối mặc định (*UET Carbon Navy*): `#0B111B` / `#121A27` với điểm nhấn xanh UET `#4C9AFF` (nền chủ đạo `#00477F`) và chữ phụ đạt tối thiểu `5.1:1` – `7.6:1` tương phản.
  - Nền sáng (*Exam-Hall Blueprint*): `#EEF2F7` / `#FFFFFF` với xanh dương UET `#002855` / `#00477F` phù hợp điều kiện ánh sáng phòng thi sáng gắt.
  - Cảnh báo phần cứng bất biến: nền đỏ thẫm `#991B1B` / `#B91C1C`, chữ trắng `#FFFFFF` (tương phản `> 7.5:1`), viền `#EF4444`.
- **Kiến trúc bản đồ động không phụ thuộc hardcode:**
  - `desktop_hub/core/map_vision.py`: Giải mã + chuẩn hóa EXIF ảnh chụp điện thoại, phát hiện 4 góc sa bàn tự động, hiệu chỉnh phối cảnh (`warpPerspective` về `1800×1200 px`), cân bằng sáng CLAHE, và phân đoạn màu LAB + hình thái học phát hiện khối `10×10 cm` trong hành lang chữ U.
  - `desktop_hub/core/map_manager.py`: Quản lý nhiều hồ sơ bản đồ dưới `desktop_hub/logs/maps/`, giữ nguyên bản đồ chuẩn `"official"` làm điểm tựa mặc định, đồng thời cho phép chuyển bản đồ kích hoạt tức thời sang cả **Web Dashboard** và **ArenaSim (`--mock`)**, xuất JSON cùng định dạng `sim/layouts/`, và tính khoảng hở an toàn (`clearance`) đối với quỹ đạo `taught` / `golden`.
