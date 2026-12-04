# Firmware xe Micromouse — nhóm 16

Firmware thi đấu nằm trong [`xe/`](xe/): C11 (riêng bộ tìm đường A* là C++17), chạy trực tiếp trên STM32F411CEU6, không RTOS, không cấp phát động. Tên hàm, tên biến và chú thích bằng tiếng Việt.

| Thư mục / file | Là gì |
|---|---|
| [`xe/`](xe/) | Mã nguồn firmware, script build + nạp `nap_xe.ps1`, kiểm thử trên máy tính `kiem_thu/`. Đọc trước: [`xe/DOC_TRUOC.md`](xe/DOC_TRUOC.md) |
| [`tools/gen_golden_path.py`](tools/gen_golden_path.py) | Sinh bảng đường chính (`xe/du_lieu_duong_di.c`) bằng bộ tìm đường của trình mô phỏng `sim/` |
| [`vendor/`](vendor/) | Thư viện ST HAL/CMSIS cho STM32F4 |
| [`cmake/`](cmake/) | Toolchain `arm-none-eabi` và bước kiểm tra không dùng heap |
| [`STM32F411CEUx_FLASH.ld`](STM32F411CEUx_FLASH.ld) | File linker: chương trình dùng 256 KB đầu, Sector 6 lưu tham số, Sector 7 lưu mẫu Lượt 1 |

Sơ đồ chân: [`../docs/GPIO_MAP.md`](../docs/GPIO_MAP.md). Lệnh Bluetooth: [`../docs/TELEMETRY_PROTOCOL.md`](../docs/TELEMETRY_PROTOCOL.md).

## Build, nạp, kiểm thử

Chạy từ thư mục gốc repo, trong PowerShell:

```powershell
.\firmware\xe\nap_xe.ps1 -ChiBuild      # chỉ build
.\firmware\xe\nap_xe.ps1                # build + nạp qua ST-Link
.\firmware\xe\nap_xe.ps1 -Thi           # bản thi: khoá $SET, $SAVE, $CAL, $RUN dạng chữ
python firmware/xe/kiem_thu/chay_test.py
```

Hướng dẫn từng bước cho thành viên nhóm: [`../docs/HUONG_DAN_CHAY_XE_CHO_NHOM.md`](../docs/HUONG_DAN_CHAY_XE_CHO_NHOM.md).
