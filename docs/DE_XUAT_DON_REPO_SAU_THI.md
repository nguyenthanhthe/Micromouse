# Đề xuất dọn repo — làm SAU ngày thi (01/12/2026)

Lập 22/11/2026 (Hưng), khảo sát trên commit `a5bc7f6`. Chưa thay đổi gì trong repo; cần Thế đồng ý trước khi làm. Không làm trong tuần đóng băng code (từ 28/11).

## Nguyên tắc
- Không đụng cấu trúc `firmware/app`, `bsp`, `control`, `drivers`, `navigation`: đã chia đúng tầng.
- Mỗi việc là một commit riêng, sau mỗi commit chạy lại: build ARM, `check_firmware.py`, host matrix, `test_a_star`, `test_path_rec`, `test_binlink`, và nạp thử `flash.ps1`.
- Sửa mọi đường dẫn bị ảnh hưởng trong `CLAUDE.md`, `README.md`, `firmware/README.md`, `docs/`.

## Việc đề xuất

| # | Việc | Lý do | Cần kiểm tra |
|---|---|---|---|
| 1 | Gom `scripts/` (~209 script Python sửa PCB, dùng một lần) vào `hardware/scripts/`, xoá các script `test_*` thử nghiệm đã xong | Không liên quan firmware, làm rối cây thư mục | Thế xác nhận script nào còn dùng |
| 2 | Xoá `firmware/tools/flash.py`, `auto_flash.py`, `clean_flash.py`, `perfect_flash.py` | Trùng chức năng `flash.ps1`, không file nào tham chiếu | Thế xác nhận không còn dùng; giữ `flash_dfu.py` + `pydfu.py` nếu cần nạp qua USB |
| 3 | Xoá `firmware/tools/bundle_firmware.ps1` và `firmware/firmware_audit_bundle.md` | Bản gộp code để rà lỗi, sinh một lần, đã cũ | — |
| 4 | Xoá `firmware/drivers/tcrt5000.h` | Driver cảm biến vạch cũ, chỉ còn được nhắc trong `itr1502.h` | Sửa include/ghi chú trong `itr1502.h` |
| 5 | Chia `docs/` thành `docs/thiet_ke/`, `docs/van_hanh/`, `docs/bao_cao/`, `docs/tham_khao/` (datasheet, luật thi) | 105 file lẫn tài liệu cũ và mới | Link trong README, slide, báo cáo |
| 6 | Cập nhật `docs/GPIO_MAP.md` | Còn ghi HC-05 115200, PWM 4200 của F401, PA15 là nút xuất phát | So với `bsp_system.c`, `robot_config.h` |
