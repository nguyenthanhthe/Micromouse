# BÀN GIAO CHO CLAUDE KHÁC (viết 30/11/2026 tối, trước ngày thi 01/12/2026)

File này để một Claude Code ở tài khoản khác tiếp tục hỗ trợ **Hưng** (nhóm 16, UET). Hưng hết token ở tài khoản cũ.
Đọc hết file này trước khi làm gì. Sau đó đọc `CLAUDE.md` (hướng dẫn dự án, có vài chỗ cũ, xem mục 1) và
`firmware/xe/DOC_TRUOC.md`.

---

## 0. Tóm tắt 30 giây

- **Thư mục làm việc (máy Windows của Hưng):** `C:\Users\HUNG PHAM\Downloads\Micromouse-main (1)\Micromouse-main`
- **Nhánh git:** `firmware-xe` (remote `origin` = https://github.com/nguyenthanhthe/Micromouse). Commit cuối đã push: `941a15b`.
- **Hưng chỉ làm trong `firmware/xe/`** (firmware tiếng Việt của Hưng). Không sửa code của Thế (`firmware/app`, `bsp`,
  `control`, `drivers`, `navigation`).
- **Có 12 tệp đã sửa CHƯA commit** (mục 3). Nếu bạn chạy ở cloud (clone từ GitHub) thì **không thấy** các sửa này;
  phải ở đúng thư mục trên máy Hưng, hoặc nhờ Hưng cho commit + push trước.
- **Thi ngày 01/12/2026.** Việc gấp nhất: (1) nạp bản firmware mới nhất và chạy thử Lượt 2; (2) đo khe giữa khối T17 và
  T16 trên sân thi rồi sửa bản đồ nếu lệch (mục 5).
- **Quy tắc vàng:** muốn sửa gì thì **đề xuất trước, chờ Hưng đồng ý** (một yêu cầu rõ ràng của Hưng được tính là đồng ý);
  không đoán nguyên nhân, phải chứng minh bằng log hoặc mô phỏng.

---

## 1. Người dùng và quy tắc bắt buộc

Hưng nói tiếng Việt; trả lời bằng tiếng Việt, dễ hiểu, ngắn gọn, không "giọng AI".

Quy tắc (từ bộ nhớ dài hạn và các lần Hưng dặn):
1. **Hỏi trước khi sửa.** Báo phát hiện + đề xuất, chờ "ok". Không tự ý sửa, không đoán mò lỗi; cái gì chưa rõ thì nói
   "chưa rõ". (Hưng dặn 23/11: "từ giờ trở đi bạn muốn sửa cái gì thì hỏi mình trước ko được tự ý sửa hoặc đoán mò lỗi".)
2. **Không bao giờ ghi vụ tai nạn phần cứng** (cắm ngược pin, Q1 AO3401A cháy, công tắc nguồn hỏng, mua linh kiện sửa)
   vào repo, CHANGELOG, tài liệu, báo cáo hay commit. Lỗi khi chạy xe thì vẫn ghi bình thường.
3. **Git:** làm trên nhánh `firmware-xe` (KHÔNG phải `main`, dù `CLAUDE.md` ghi "main is the only branch": quy tắc đó đã
   cũ với Hưng). Không force push. Chỉ commit khi Hưng bảo. Trước commit: `git pull --ff-only origin firmware-xe`,
   chạy test, ghi `CHANGELOG.md` bằng tiếng Việt. Cuối commit message thêm dòng:
   `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`
4. **Không commit các tệp Hưng chưa đưa vào git:** `docs/DE_XUAT_DON_REPO_SAU_THI.md`, `docs/HUONG_DAN_TU_CODE_FIRMWARE.md`,
   `docs/KICH_BAN_NGAN_GON_GIUA_KY.md`, `docs/QUIZ_VAN_DAP_CODE_XE.md`, toàn bộ `report/`, và thư mục bàn giao
   `ban_giao_claude/` cùng file này (trừ khi Hưng bảo).
5. Giữ kín email của Hưng. Báo cáo không nhắc nhóm khác (Tuấn, Khôi). Không chép code của nhóm khác.
6. Báo cáo môn: tiếng Việt tự nhiên, không cụm sượng/"giọng AI"; toàn bộ phông Times New Roman; chỉ 3 cỡ chữ
   (14 tên chương, 13 thân bài, 12 bảng/chú thích/khối mã); tên hàm, tên trạng thái, mã trích lấy từ `firmware/xe`.

Bộ nhớ dài hạn gốc nằm ở `C:\Users\HUNG PHAM\.claude\projects\C--Users-HUNG-PHAM-Downloads-Micromouse-main--1--Micromouse-main\memory\`
(3 tệp: `hoi-truoc-khi-sua.md`, `khong-ghi-su-co-phan-cung.md`, `bao-cao-van-phong.md`). Tài khoản khác có thể không
đọc được thư mục đó; nội dung chính đã chép ở trên.

---

## 2. Thư mục, tệp quan trọng, lệnh

Gốc repo: `C:\Users\HUNG PHAM\Downloads\Micromouse-main (1)\Micromouse-main` (Windows, có cả PowerShell và Git Bash).

| Thứ | Đường dẫn / lệnh |
|---|---|
| Firmware của Hưng | `firmware/xe/` (C11 + C++17, tiếng Việt). Đọc `firmware/xe/DOC_TRUOC.md`, `firmware/xe/BANG_DOI_TEN.md` (tên gốc -> tên tiếng Việt) |
| Hằng số chỉnh | `firmware/xe/cau_hinh.h` (mỗi hằng có chú thích lý do + ngày) |
| Máy trạng thái | `firmware/xe/may_trang_thai.c` (tìm đường quanh vật: `tim_duong_quanh_vat`, xử lý khi bị chặn: `thu_tim_duong_lai`, xử lý từng số đo ToF: phần `if (s_trang_thai == TT_CHAY)`) |
| Bám đường, khối ngẫu nhiên | `firmware/xe/bam_duong.c` (`vn_*`, `tof_sua_theo_khoi`, `vn_chot_tai_vat_chan`, `vn_som_vat_tren_duong`) |
| A* | `firmware/xe/tim_duong_astar.cpp` (lưới 100x70 ô 2 cm, Dial; thoát vùng cấm; `dayGiuaLan`) |
| Đường chính, khối, chỗ bốc thăm | `firmware/xe/du_lieu_duong_di.c` (hệ toạ độ đường, mm, xem mục 7) |
| Nạp firmware (ST-Link) | `.\firmware\xe\nap_xe.ps1` ; bản thi: `.\firmware\xe\nap_xe.ps1 -Thi` ; chỉ build: `-ChiBuild` ; **KHÔNG dùng `-Xoa`** (xoá mẫu Lượt 1 và tham số đã `$SAVE`) |
| Test máy tính | `python firmware/xe/kiem_thu/chay_test.py` (~10 phút). Không có gcc trong PATH: script tự dùng `python -m ziglang cc/c++` |
| Mô phỏng vật ngẫu nhiên | build bởi chay_test vào `%TEMP%\micromouse_xe_kiem_thu\test_ngau_nhien.exe` |
| Hub (trạm điều khiển) | `cd desktop_hub; python server.py` -> http://127.0.0.1:8080/ (BLE trực tiếp HM-10 `00:35:FF:19:73:FE`, tay cầm Xbox 360) |
| Test Hub | `QT_QPA_PLATFORM=offscreen python -m pytest desktop_hub/tests -q` (101 bài) |
| Nhật ký Hub | `desktop_hub/logs/hub_YYYYMMDD.log` (dòng `xe: # ...` là chip in ra) |
| Báo cáo | `report/` (v3.pdf), bản cuối + công cụ: `ban_giao_claude/bao_cao/` |
| Công cụ thử nghiệm (mô phỏng có đếm, dời T16...) | `ban_giao_claude/mo_phong/` (mục 8) |

Lưu ý môi trường: Git Bash có `noclobber` (dùng `>|` để ghi đè); không có `gcc`, `bc`; Python in tiếng Việt cần
`PYTHONIOENCODING=utf-8`; nhiều tệp C dùng CRLF; viết script dài thì dùng công cụ Write, đừng dùng heredoc (dễ hỏng `\n`).
Python thay đổi trong Hub cần khởi động lại `server.py`; sửa `index.html` thì chỉ cần F5.

---

## 3. Trạng thái hiện tại (30/11 khoảng 18:45)

**Đã push:** `941a15b` (30/11 12:13) "feat(xe,hub): chạy theo bản đồ sân thi, A* đổi đường khi đang chạy, quẹo êm và rộng".

**Chưa commit (12 tệp):** `CHANGELOG.md`, `desktop_hub/tests/test_map_api.py`, `desktop_hub/web/index.html`,
`docs/HUONG_DAN_CHAY_XE_CHO_NHOM.md`, `firmware/xe/{bam_duong.c, cau_hinh.h, du_lieu_duong_di.c, may_trang_thai.c,
tim_duong_astar.cpp, xe.h, kiem_thu/test_ke_hoach.c, kiem_thu/test_ngau_nhien.c}`.
CHANGELOG đã có 3 mục mới (đầu phần `### Firmware`) mô tả đúng các sửa dưới đây và số liệu test.

**Đang nạp trên xe:** bản build lúc **18:06:31 ngày 30/11** (log in `# Mircomouse firmware (Nov 30 2026 18:06:31)`), gồm:
xuất phát giữa làn, `VN_DOI_CM` 5, tắt đoạn đầu 8 cm, `VN_XOAY_RAD` 0,70, sửa lật đường (`# FIXED cube off its map spot`).
Mẫu Lượt 1 (mã `MTL3`) đã lưu lúc 17:46 trên xe (87 ô).

**Đã build nhưng CHƯA nạp** (bản trong cây làm việc, build ~18:40): thêm *ưu tiên tránh lối ra đáy làn phải*,
*thấy vật lạ sớm trên đường vòng*, *vật ngoài vạch đích không phải vật lạ*. ARM: ROM 104,6 KB / 256 KB, RAM 92,8 KB,
không heap; bản thi cũng sạch.

**Kết quả test cuối (cây làm việc):** `chay_test.py`: mọi bài đạt (host_sim + matrix 24/24, test_mat_vach 12, test_an_toan 8,
test_path_rec 161, test_ne_vat 99, test_ke_hoach 282, test_luon 215, test_path_smooth, test_link 99, test_binlink 28,
test_a_star); `test_ngau_nhien` báo "HỎNG" vì 2 cấu hình: **cấu hình 14** (đặt lệch xa +15 cm -25° có bật lượt quét:
5 lượt chạm, lượt quét đang tắt trên xe) và **cấu hình 8** (cố tình chốt khối sai 25 cm: 1 lượt chạm ở khối (135, 80)).
14 cấu hình còn lại 0 chạm, Lượt 2 trung bình ~11,8-12,3 s. Test Hub 101/101.

---

## 4. Dòng thời gian phiên này và lý do từng quyết định

(Trước phiên này: phiên cũ đã làm chạy theo bản đồ, A*, mẫu Lượt 1, xoay êm, dời góc ra giữa làn, báo cáo v2... xem CHANGELOG.)

1. **Báo cáo v3** (sáng-chiều 30/11): viết lại văn phong toàn bộ báo cáo; thay 7 khối mã và mọi tên hàm cũ của Thế
   (`bsp_*`, `control_tick`, `ST_ARMED`...) bằng tên thật trong `firmware/xe` (tra `BANG_DOI_TEN.md`); vẽ lại 4 sơ đồ
   (Typst) và 4 ảnh minh hoạ (matplotlib) tiếng Việt; toàn bộ Times New Roman (trừ công thức: Cambria Math, Word bắt
   buộc); đồng nhất cỡ chữ 14/13/12; số trang; khối mã đóng khung; ngắt dòng mã dài; bảng không gãy trang.
   Bản cuối: `ban_giao_claude/bao_cao/Bao_Cao_v3_ban_cuoi.docx` / `.pdf` (64 trang). (`report/..._v3.docx` Hưng đã
   chuyển đi chỗ khác, có thể lên Google Drive.)
2. **Commit + push `941a15b`** theo yêu cầu Hưng (để Thế đọc được).
3. **Rà soát bản sửa của một phiên Claude khác** (Hưng dán báo cáo của phiên đó):
   - Đoạn đầu 8 cm theo hướng xe (`luoi_tim_duong_theo_huong_cm`): KHÔNG có tác dụng: lúc đổi đường xe gần như luôn
     đứng trong vùng nới 13 cm nên đoạn đầu không bao giờ trống (448 lần gọi, 0 lần dùng; quét 99 vị trí: số lần đứng
     xoay 101 = 101). Con số "17 -> 0" của phiên kia không tái hiện được. Nếu dùng được thì `tim_duong` còn mở trống 3x3
     ô quanh điểm đầu (bớt lề). => tắt (`VN_DAN_CM` 0), giữ code.
   - Nhớ khối cũ (`vat_ngau_t.cu_x/cu_y/so_cu`, `VN_CU_TOI_DA` 3): đúng, giữ.
   - Ca chạm (145, 75) có từ trước: ước lượng khối nhảy 4 cm qua lại => đường lật bắc/nam => xe đứng xoay sát T14 =>
     chạm khi lùi. `VN_DOI_CM` 3 -> 5: hết chạm, 3 133 lượt 0 chạm.
4. **Xuất phát giữa làn** (Hưng muốn đặt xe giữa vạch cho dễ, chính xác): gốc hệ đường (0,0) dời từ (19,5; -7) sang
   **(30,0; -7,0) cm** sân. Dựng lại đoạn đầu đường chính bằng `ban_giao_claude/mo_phong/doi_xuat_phat.py` (chữ S qua
   khe chéo giữa khối 1 và khối 3, dải đàn hồi, nhập đường cũ ở (15,9; 42)); khe thân xe 4,3 cm (bằng cũ); 138 điểm,
   272,9 cm. Mọi toạ độ hệ đường khác dời x -105 mm. Mã mẫu Lượt 1 `MTL2` -> `MTL3` (phải chạy lại Lượt 1). Hub,
   mô phỏng (`SAN_X0` 30), dòng `# PLACE`, hướng dẫn nhóm, test Hub cập nhật theo.
5. **Né mượt hơn:** `VN_XOAY_RAD` 0,55 -> 0,70 (99 vị trí: đứng xoay 104 -> 26, 0 chạm; 0,85 thêm 1 chạm nên bỏ).
6. **Lượt 2 ở sân trường 17:47 lật đường 4 lần (39,6 s):** xe đi vòng sang làn phải, bị chặn ở (158-166; 20-26) gần
   T16/T17, tưởng đó là khối ngẫu nhiên, quên khối thật => lật qua lại. Sửa: khi đã chốt khối ngẫu nhiên mà vật chặn
   có tâm cách một khối cố định của map < `VN_LECH_MAP_CM` 18 cm => coi là khối cố định đặt lệch, giữ khối đã chốt,
   thêm vật đó vào danh sách tránh (`vn_chot_tai_vat_chan` trả `VN_CHAN_KHOI_LECH`, log `# FIXED cube off its map spot`).
   Đã nạp (bản 18:06) và trên xe 18:17 chạy đúng ý (giữ khối ở (128, 66)).
7. **Lượt 2 18:17 vẫn vào đáy làn phải rồi lùi 4 lần, cuối cùng RECOVERY trước vạch đích** (vật ở (132, -17) ngoài
   vạch). Phát hiện: chỗ chặn (158-168; 20-26) lặp lại ở cả 3 lượt sân trường và 1 lượt ở nhà 29/11 03:29 => **lối ra
   đáy làn phải giữa T17 (145,15) và T16 (175,25) ở sân thật hẹp hơn map** (khối đặt lệch hoặc xe lệch vị trí sau đoạn
   vòng dài). Mô phỏng (dời T16 thật -4/-8 cm) tái hiện. Sửa (chưa nạp):
   - Mỗi mức lề A* (13 rồi 9 cm) thử trước với ô (150..170; -2..18) cm bị chặn, không ra đường mới mở ở cùng mức lề
     (`VN_LOI_PHAI_*` trong `cau_hinh.h`, vòng `buoc_lan` trong `tim_duong_quanh_vat` và `tim_quanh` của mô phỏng).
     Lần đầu chặn ở cả 2 mức (không thử mở cùng mức) thì các ca bắt buộc qua lối đó rơi xuống lề 7 cm và chạm T15 =>
     đã đổi sang thứ tự theo từng mức lề.
   - `vn_som_vat_tren_duong`: trên đường vòng, vật lạ cách 100-300 mm sát đường phía trước, 3 mẫu liên tiếp => thêm
     vào danh sách tránh và đổi đường khi đang chạy (`# OBSTACLE ahead`). Ít khi kích hoạt (số đo khối lệch vài cm
     thường vẫn được coi là khối map), không làm tệ cấu hình nào.
   - `tia_tof_ngoai_vach`: điểm chạm y sân < 0 (ngoài vạch đích) không phải vật lạ, không được chốt làm khối.
   - Kết quả: khối (126, 66) đi thẳng đường cắt trái `160,68 160,32 132,30 130,14`, 15,9 s, kể cả T16 lệch -4/-8 cm.
     Quét 99 vị trí: T16 đúng map 99/99, 0 chạm, đứng xoay 24; T16 lệch -4 cm: về đích 77 -> 88, chạm 22 -> 9.

---

## 5. Việc cần làm tiếp (theo thứ tự)

1. **Nạp bản mới nhất lên xe** (`.\firmware\xe\nap_xe.ps1`, cắm ST-Link) rồi chạy Lượt 2 với khối ở (126, 66) như Hưng
   hay đặt, và thử 4 chỗ bốc thăm chính thức (toạ độ sân): **(140, 115), (155, 105), (125, 20), (135, 15)**.
   Mẫu Lượt 1 (MTL3) vẫn còn trên xe, không cần chạy lại Lượt 1 (trừ khi đổi đường chính hay đổi mã mẫu).
   Đọc log: `REPLAN ... planned in N ms` (A* giờ có thể chạy gấp đôi: lúc tìm, xe vẫn chạy theo lệnh cũ), có/không
   `# OBSTACLE ahead`, `# FIXED cube off its map spot`, `RANDOM cube re-aimed`, `# FINISH t=...`.
2. **Đo sân thi** (Hưng chưa đo): khe ngang mặt phải T17 -> mặt trái T16 (map 20 cm); mặt dưới T16 -> vạch đích (map
   20 cm); mặt trái T16 -> mép ngoài băng dính phải (map 10 cm). Nếu lệch: sửa `g_khoi_co_dinh[15]` (T16) và/hoặc
   `[16]` (T17) trong `du_lieu_duong_di.c` (hệ đường = sân - (30; -7), đơn vị mm), rồi chạy mô phỏng với 4 chỗ bốc
   thăm (mục 8). Rủi ro hiện tại: nếu T16 thật lệch vào trong ~4 cm, khối bốc thăm ở (125, 20) làm xe chạm, (135, 15)
   có thể dừng (mô phỏng). Sửa map theo T16 -4 thì (125, 20) về đích; T16 -8 thì khe chỉ còn ~12 cm, xe 9,5 cm không lọt an toàn.
3. **Dặn Hưng để trống ~30 cm sau vạch đích** (xe phải chạy quá vạch ~11 cm mới tính về đích; có vật/người ở đó thì xe
   có thể phanh cứng trước khi tính về đích).
4. **Khi Hưng bảo commit:** chạy `chay_test.py` (biết trước `test_ngau_nhien` báo HỎNG ở cấu hình 14 và 8, xem mục 3),
   test Hub, build ARM; `git pull --ff-only origin firmware-xe`; `git add` đúng 12 tệp ở mục 3 (không add `docs/` chưa
   track, `report/`, `ban_giao_claude/`, file này); commit tiếng Việt + dòng Co-Authored-By; `git push origin firmware-xe`.
5. Ngày thi: nạp bản thi `.\firmware\xe\nap_xe.ps1 -Thi` (khoá `$SET`, `$SAVE`, `$CAL`, `$RUN` dạng chữ; mọi tham số
   phải `$SAVE` trước). Xuất phát bằng **giữ SW3 0,5 s** (nút trên xe). Lượt 1 sân trống: xe tự lưu mẫu (`# REF: run-1
   reference saved`). Lượt 2: đặt lại xe, giữ SW3.
6. Việc còn mở (chưa làm, cân nhắc sau thi): mẫu chạm "đứng xoay sát T14 rồi vừa quẹo vừa chạy quẹt T14" (ca (135,80)
   cấu hình 8, ca (145,75) trước đây): ý tưởng kiểm tra bán kính quét góc tấm ToF (~8,2 cm) trước khi đứng xoay, sát
   quá thì lùi trước. Lượt quét xuất phát (`$SCAN,1`) còn sai góc ~2°, đang tắt. Gỡ code đoạn đầu 8 cm.

---

## 6. Cách vận hành xe (để hướng dẫn Hưng)

- **Đặt xe (giữa làn):** tâm trục bánh cách **mép ngoài** băng dính trái **30 cm** (giữa viên gạch 60 cm), tâm trục sau
  vạch xuất phát 7 cm (mũi xe sát sau vạch), thẳng theo làn. ToF phải nhìn ngang (chiều 30/11 có lượt ToF bị cúp
  xuống, đọc 65535 => xe không thấy vật). Để xe đứng yên vài giây sau khi bật (con quay học độ lệch).
- **Tay cầm (Hub):** START = chạy (ARMED) / chạy tiếp (RECOVERY); Y = về ARMED (từ FINISHED) / ARMED <-> MANUAL;
  B = dừng khẩn (chốt), A = nhả; X = hiệu chuẩn gyro; LB/RB = giới hạn tốc độ lái tay.
- **SW3 trên xe:** giữ 0,5 s = chạy; nhấn ngắn = lái tay (bản bàn thử) / chọn vạch chia phần (RECOVERY);
  bấm khi đang chạy = dừng khẩn. SW4 chập GND, bỏ qua.
- Lượt 1 về đích sạch thì Hub hiện `# REF: run-1 reference saved (... flash ok)`. `$REF,0` xoá mẫu.
- Sau khi nạp, HM-10 có thể mất 20 s+ mới hiện lại trên Hub; có lần phải tắt bật xe.

---

## 7. Toạ độ và hằng số quan trọng

- Toạ độ sân: gốc = mép ngoài băng dính góc dưới trái; sân 180 x 120 cm (tính cả băng dính 1,7 cm); vạch xuất phát/đích
  ở y = 0; ô giữa chữ U (vùng cấm) x 60..120, y 0..60. Xe chạy chữ U theo chiều kim đồng hồ: lên nhánh trái, qua trên,
  xuống nhánh phải (cột phải x 120..180), về đích ở đáy cột phải.
- Hệ đường của firmware = sân - (30; -7) (cm), lưu mm trong `du_lieu_duong_di.c`; hướng xuất phát +Y.
- 17 khối cố định (sân, cm, tâm): 1 (5,15), 2 (55,25), 3 (30,35), 4 (55,45), 5 (5,55), 6 (5,75), 7 (35,90), 8 (45,115),
  9 (65,75), 10 (75,65), 11 (85,100), 12 (95,65), 13 (115,115), **T14 = chỉ số 13 (125,85)**, **T15 = 14 (145,45)**,
  **T16 = 15 (175,25)**, **T17 = 16 (145,15)**. Khối cạnh 10 cm.
- Đường chính đi đáy làn trái về đích ở x ~128,5 (giữa ô giữa chữ U và T17).
- Hằng số đổi trong phiên (cau_hinh.h): `VN_DOI_CM` 5, `VN_DAN_CM` 0, `VN_XOAY_RAD` 0,70, `VN_CU_TOI_DA` 3,
  `VN_LECH_MAP_CM` 18, `VN_LOI_PHAI_X/Y/NUA_CM` 160/8/10, `VN_SOM_MIN/MAX_MM` 100/300, `VN_SOM_TRUOC_CM` 45,
  `VN_SOM_LE_CM` 7, `VN_SOM_XAC_NHAN` 3, `XE_NUA_RONG_TOF_CM` 4,75, `XE_MUI_TOF_CM` 6,7. Tốc độ: 30 cm/s vùng khối cố
  định (x < 105), 20 cm/s cột phải và đường vòng, 12 cm/s khi nhập đường. A*: lề 13 -> 9 -> 7 cm, làm tròn 12/10/8 cm.
- Lượt quét xuất phát (`XQ_*`) mặc định TẮT (`XQ_MAC_DINH` 0).

---

## 8. Công cụ thử nghiệm (`ban_giao_claude/mo_phong/`)

Dùng để chứng minh trước khi đề xuất sửa (Hưng muốn bằng chứng). Luôn làm trên **bản sao** firmware, không sửa repo:

```bash
# trong Git Bash, đứng ở ban_giao_claude/mo_phong (hoặc chép các file này ra một thư mục làm việc)
mkdir -p thu && (cd "<repo>/firmware/xe" && tar --exclude=build -cf - .) | (cd thu && tar -xf -)
python gan_dem2.py thu        # đếm số lần "đứng xoay trên đường vòng", in XOAYVONG n
python gan_t16.py thu         # biến môi trường DOI_T16="dx,dy": dời T16 THẬT trên sân mô phỏng (map giữ nguyên)
./build.sh thu                # build test_ngau_nhien -> thu/tnn.exe (dùng python -m ziglang)
cd thu && QUET=0 ./tnn.exe 126 66                 # một vị trí khối, in diễn biến (QUET=0 cho giống xe!)
DOI_T16=-4,0 QUET=0 ./tnn.exe 125 20              # thử T16 lệch
QUET=0 ./tnn.exe 145 75 -2 -1.5 0 0               # đặt lệch -2 cm -1,5 độ, khối cố định lệch 0, mẫu 0
SAI_CM=25 QUET=0 ./tnn.exe 135 80 0 0 0 0         # chốt đầu sai 25 cm
CAU_HINH=7,13 ./tnn.exe                           # chạy riêng vài cấu hình của bộ 15 cấu hình (0-based)
cd .. && ./q99c.sh thu        # quét 99 vị trí khối (x 125..165 bước 5, y 15..115 bước 10): về đích/chạm/đứng xoay/TB
./q99d.sh thu                 # như trên nhưng T16 lệch -4 cm
```
Chú ý: ở chế độ một vị trí, mô phỏng mặc định BẬT lượt quét (khác xe): luôn đặt `QUET=0`. `gan_dbg*.py`, `gan_lech_map.py`
là bản thử đã dùng (in lý do bỏ đoạn đầu, khe lúc lùi; bản thử sửa lật đường). `doi_xuat_phat.py` sinh lại đoạn đầu
đường chính khi đổi chỗ xuất phát (`Y_NHAP=42 python doi_xuat_phat.py <du_lieu_duong_di.c> [--ghi]`, đọc gốc cũ trong
script trước khi chạy lại vì gốc hiện đã là (30; -7)).

---

## 9. Báo cáo (`ban_giao_claude/bao_cao/`)

- Bản cuối: `Bao_Cao_v3_ban_cuoi.docx` / `.pdf` (64 trang). Bìa giữ theo mẫu; Times New Roman; cỡ 14/13/12; công thức
  Cambria Math; số trang giữa chân trang; mã trích từ `firmware/xe` (đánh dấu nguồn `/* firmware/xe/tệp:dòng */`).
- Công cụ (python-docx + Word COM): `bc_lib.py` (lớp BaoCao), `van_ap.py` (áp sửa văn phong từ JSON + thay khối mã bằng
  mã thật), `van_hinh.py`/`font_hinh.py` (thay hình), `font_tnr.py` (đổi phông), `dong_nhat.py` (cỡ chữ, số trang,
  khung mã, bảng không gãy), `ngat_ma.py` (ngắt dòng mã dài), `word_pdf.ps1 -Docx <in> -Pdf <out> -UpdateToc 1`
  (cập nhật mục lục, xuất PDF; lỗi "Quit" cuối cùng là vô hại), `pdf_anh.py`/`pdf_tim.py` (xem trang, tìm chữ).
  Sơ đồ: `so_do_tnr/*.typ` (Typst: `typst compile --ppi 300 fig_xxx.typ fig_xxx.png`), ảnh minh hoạ: `bc_minh_hoa_tnr.py`.
- Nếu sửa báo cáo: làm trực tiếp trên `Bao_Cao_v3_ban_cuoi.docx` (bản sao), giữ quy tắc mục 1.6, rồi `word_pdf.ps1`.
  Số liệu trong báo cáo là của 29/11 (Lượt 2 15,1-15,9 s...); chưa cập nhật các thay đổi chiều/tối 30/11.

---

## 10. Bài học / bẫy đã gặp

- Mô phỏng một vị trí bật lượt quét mặc định -> số liệu khác xe. Luôn `QUET=0`.
- Đừng tin báo cáo của phiên khác khi chưa tái hiện (vụ "đứng xoay 17 -> 0").
- Đổi một thứ trong A* có thể đẩy các ca khác xuống lề hẹp hơn và gây chạm ở chỗ khác: luôn chạy đủ bộ 3 133 lượt
  và quét 99 vị trí, tách từng thay đổi để tìm thủ phạm.
- Mẫu chạm hay gặp: ước lượng khối nhảy vài cm -> A* lật đường -> đứng xoay sát T14 -> quẹt. Và "lối ra đáy làn phải"
  hẹp hơn map ở sân thật.
- Thêm/bớt tham số `$SET` làm thay đổi số tham số -> tham số đã lưu trên flash bị bỏ về mặc định: đừng thêm tham số
  trước giờ thi.
- Đổi đường chính hoặc khối liên quan mẫu Lượt 1 thì đổi `MTL_MA_LUU` (xe.h) để mẫu cũ không bị dùng sai.
- Hub đọc gốc toạ độ từ `firmware/xe/du_lieu_duong_di.c` (`map_payload` trong `server.py`); `index.html` có hằng số
  gốc riêng (đã sửa thành 30,0).
- Word COM, Typst, matplotlib đều có sẵn trên máy; không có LibreOffice/pandoc.

---

## 11. Nếu cần tra lại chi tiết cuộc trò chuyện cũ (chỉ khi chạy trên đúng máy này)

- Toàn bộ hội thoại phiên này (JSONL, rất dài):
  `C:\Users\HUNG PHAM\.claude\projects\C--Users-HUNG-PHAM-Downloads-Micromouse-main--1--Micromouse-main\ebefd13a-7d8f-4b79-ac77-ec069445375e.jsonl`
  (tìm bằng grep theo từ khoá, đừng đọc cả tệp).
- Scratchpad cũ (có thể đã bị Windows dọn): `C:\Users\HUNGPH~1\AppData\Local\Temp\claude\65828744e73b3b37\a2d04eae-3135-4919-a3e9-69cf58dbd0da\scratchpad`
  (thư mục `rs/` là các bản sao firmware dùng để thử) và
  `C:\Users\HUNGPH~1\AppData\Local\Temp\claude\65828744e73b3b37\ebefd13a-7d8f-4b79-ac77-ec069445375e\scratchpad`.
  Những gì quan trọng đã chép sang `ban_giao_claude/`.
- Nếu bạn chạy ở **cloud** (clone GitHub): không có các tệp trên, không có 12 tệp sửa chưa commit, không có ST-Link,
  không mở được Hub/BLE. Khi đó việc đầu tiên là nhắc Hưng: cho phép commit + push 12 tệp ở mục 3 (từ máy Windows),
  hoặc mở Claude Code ngay trên máy Windows trong thư mục ở mục 0.
