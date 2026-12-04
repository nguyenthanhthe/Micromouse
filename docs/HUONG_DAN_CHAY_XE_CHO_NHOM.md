# Hướng dẫn cho thành viên nhóm: từ tải code về đến chạy xe

Tài liệu này dành cho người chưa đụng vào repo. Làm lần lượt từ trên xuống. Mọi lệnh gõ trong **PowerShell** trên Windows.

Firmware dùng ở đây là bản tiếng Việt trong `firmware/xe/`. Code trong `firmware/app`, `bsp`, `control`, `drivers`, `navigation` là của Thế: **không sửa, không xoá**.

---

## 0. Cần chuẩn bị

| Thứ | Ghi chú |
|---|---|
| Laptop Windows 10/11 có Bluetooth | Hub nói chuyện thẳng với module HM-10 trên xe |
| Git | https://git-scm.com/download/win |
| Python 3.11 trở lên | https://www.python.org/downloads/ , lúc cài **tick "Add python.exe to PATH"** |
| STM32CubeIDE (cài vào `C:\ST`, để mặc định) | Chỉ cần nếu bạn **nạp firmware**. Script nạp tự lấy cmake, ninja, trình biên dịch ARM và STM32CubeProgrammer trong đó |
| ST-Link V2 + dây | Chỉ cần nếu nạp firmware |
| Tay cầm Xbox 360 cắm USB | Để lái Lượt 1 (dạy đường). Không có thì lái bằng bàn phím trên trang Hub |
| Pin xe đã sạc đầy | Dưới 6,6 V xe từ chối chạy |

---

## 1. Tải code về

> Repo có **2 nhánh**: `main` là code chính của Thế, `firmware-xe` là firmware tiếng Việt `firmware/xe/` của Hưng (bản chạy Lượt 2 có bản đồ). Hướng dẫn này dùng nhánh **`firmware-xe`**: chỉ nhánh này có `firmware/xe/nap_xe.ps1`.

Cách 1, dùng Git (nên dùng, sau này cập nhật chỉ một lệnh):

```powershell
cd $HOME\Documents
```

```powershell
git clone -b firmware-xe https://github.com/nguyenthanhthe/Micromouse.git
```

```powershell
cd Micromouse
```

Cập nhật bản mới nhất về sau (đứng trong thư mục `Micromouse`):

```powershell
git pull --ff-only origin firmware-xe
```

Đã clone từ trước (đang ở nhánh `main`) thì chuyển sang nhánh này một lần:

```powershell
git fetch origin; git checkout firmware-xe
```

Cách 2, không cài Git: vào https://github.com/nguyenthanhthe/Micromouse/tree/firmware-xe , bấm **Code → Download ZIP**, giải nén, mở PowerShell trong thư mục vừa giải nén. Cách này muốn bản mới thì phải tải lại ZIP.

> Từ đây trở đi, "thư mục repo" là thư mục có file `CLAUDE.md`, `CHANGELOG.md`, `firmware/`, `desktop_hub/`.

---

## 2. Cài thư viện Python cho Hub (làm một lần)

```powershell
python -m pip install fastapi uvicorn websockets bleak pygame-ce numpy matplotlib
```

- `fastapi`, `uvicorn`, `websockets`: trang web Hub ở http://127.0.0.1:8080
- `bleak`: Bluetooth tới HM-10
- `pygame-ce`: đọc tay cầm Xbox
- `numpy`, `matplotlib`: cho chế độ xe ảo (`--mock`)

Kiểm tra nhanh:

```powershell
python -c "import fastapi, uvicorn, bleak, pygame; print('OK')"
```

Nếu báo `python is not recognized`: Python chưa vào PATH, cài lại và tick ô PATH.

---

## 3. Chạy thử Hub không cần xe (xe ảo)

Nên làm trước một lần để quen giao diện.

```powershell
cd desktop_hub
```

```powershell
python server.py --mock
```

Mở trình duyệt vào **http://127.0.0.1:8080**. Thấy sa bàn chữ U và xe ảo là được. Tắt Hub: bấm **Ctrl+C** trong cửa sổ PowerShell.

---

## 4. Nạp firmware lên xe (chỉ khi có code mới)

Xe đã có firmware thì **bỏ qua bước này**. Chỉ nạp khi nhóm báo có bản mới.

1. Cắm ST-Link vào laptop và vào header SWD trên xe. Bật công tắc xe (pin cắm sẵn).
2. Đứng ở thư mục repo, chạy:

```powershell
.\firmware\xe\nap_xe.ps1
```

Script tự build rồi nạp, kiểm tra lại và khởi động xe. Lần đầu chạy lâu hơn vì phải cấu hình CMake.

Các tuỳ chọn:

| Lệnh | Làm gì |
|---|---|
| `.\firmware\xe\nap_xe.ps1 -ChiBuild` | Chỉ build, không nạp (kiểm tra code có biên dịch được không) |
| `.\firmware\xe\nap_xe.ps1 -Thi` | Build **bản thi**: khoá `$SET`, `$SAVE`, `$CAL`, `$RUN` dạng chữ, chỉ khởi động bằng nút |
| `.\firmware\xe\nap_xe.ps1 -Xoa` | Xoá sạch flash trước khi nạp. **Mất đường đã dạy và tham số đã lưu.** Đừng dùng nếu không được dặn |

Nếu PowerShell báo `running scripts is disabled on this system`, chạy một lần:

```powershell
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
```

Nếu báo không tìm thấy công cụ (cmake, arm-none-eabi, STM32_Programmer_CLI): STM32CubeIDE chưa cài vào `C:\ST`.

Nếu báo lỗi kết nối ST-Link (`DEV_CONNECT_ERR`): rút USB của ST-Link ra cắm lại, kiểm tra dây SWD, chạy lại.

**Sau khi nạp xong:**
- Rút ST-Link, **tắt rồi bật lại xe bằng pin**. Chạy bằng nguồn ST-Link đôi khi ToF đọc 65535 (không thấy gì).
- **Dạy lại đường (Lượt 1, mục 7)**: bản mới có thể không đọc được đường cũ trong flash.

---

## 5. Bật Hub với xe thật

1. Bật Bluetooth của laptop. **Không cần ghép đôi (pair)** HM-10 trong Windows, Hub tự tìm theo địa chỉ.
2. Cắm tay cầm Xbox 360 vào USB.
3. Bật xe.
4. Đứng ở thư mục repo:

```powershell
cd desktop_hub
```

```powershell
python server.py
```

5. Mở **http://127.0.0.1:8080**.

Dấu hiệu đã nối được:
- Trang Hub báo đã kết nối, có số pin, ToF, trạng thái xe (thường là `ARMED` = sẵn sàng).
- Cửa sổ PowerShell in các dòng bắt đầu bằng `#` từ xe.

Nếu chưa nối được:
- HM-10 có thể mất **20 giây hoặc hơn** mới hiện ra. Chờ.
- Quá 1 phút: tắt xe, bật lại.
- Chỉ được chạy **một** Hub. Đừng mở hai cửa sổ `server.py`.
- Sau khi `git pull` code Python mới thì **tắt Hub (Ctrl+C) và chạy lại**. Hub đang chạy không tự cập nhật.

Nhật ký Hub ghi ở `desktop_hub/logs/hub_<ngày>.log`. Khi xe lỗi, gửi file này cho Hưng.

---

## 6. Tay cầm Xbox và nút trên xe

### Tay cầm (qua Hub)

| Nút | Tác dụng |
|---|---|
| Cần trái | Lái (đang ARMED thì tự vào chế độ lái tay MANUAL) |
| **B** | Dừng khẩn cấp (E-STOP), khoá lại |
| **A** | Nhả E-STOP |
| **Y** | ARMED ⇄ MANUAL (trạng thái khác thì về ARMED) |
| **START** | Đang ARMED: chạy tự động. Đang RECOVERY: chạy tiếp |
| **X** | Hiệu chỉnh gyro (để xe đứng yên) |
| LB / RB | Giảm / tăng trần tốc độ 5 % |
| RT | Tăng tốc tạm thời (turbo) |
| **BACK** | Dạy đường: ở ARMED = bắt đầu ghi; ở MANUAL = lưu đường |

Đang bị E-STOP (đã bấm B) thì xe từ chối mọi lệnh chạy, kể cả nút SW3. Bấm **A** để nhả.

Thanh gợi ý dưới trang Hub ghi lý do khi xe không nghe tay cầm.

### Nút SW3 trên xe

| Trạng thái xe | Bấm ngắn | Giữ 0,5 s |
|---|---|---|
| ARMED (sẵn sàng) | Vào MANUAL (bản thường) / chọn vạch chia phần (bản thi) | **Chạy tự động** |
| MANUAL | Về ARMED (đang dạy thì lưu đường) | Về ARMED |
| RECOVERY | Chọn vạch chia phần (chỉ khi chạy bản đồ mặc định) | **Chạy tiếp** |
| FINISHED (đã về đích) | Về ARMED | |

Nút SW4 hỏng, firmware bỏ qua nó.

Đèn LED: sáng liền là sẵn sàng; nháy chậm là gyro đang học, **chờ đứng yên** đến khi sáng liền rồi mới chạy.

---

## 7. Lượt 1: dạy đường bằng tay cầm

Mục tiêu: lái xe một lần từ vạch xuất phát tới đích, xe nhớ đường đó.

1. Đánh dấu chỗ đặt xe bằng băng dính (một góc chữ L), để lần sau đặt lại đúng chỗ. Đặt lệch 2-3 cm là Lượt 2 dễ hỏng.
2. Đặt xe lên vạch xuất phát, để yên đến khi LED sáng liền. Có thể bấm **X** để hiệu chỉnh gyro (xe phải đứng yên).
3. Xe đang **ARMED**: bấm **BACK** để bắt đầu ghi. Xe vào MANUAL.
4. Lái **chậm, chỉ tiến**, không chạm vật, không đè vạch. Khi ghi, tốc độ bị giới hạn 15 cm/s.
5. Tới đích, dừng hẳn, bấm **BACK** lần nữa để lưu.
6. Xem dòng trên Hub/PowerShell:
   - `# REC: taught path ... points, ... cm, flash ok`: lưu được.
   - `... flash FAILED: lost at power off`: chạy lại được ngay, nhưng **tắt xe là mất**. Dạy lại.
   - `# REC refused: ...`: **không lưu được**. Trang Hub hiện băng đỏ. Đọc lý do, dạy lại.

Đường đã lưu nằm trong flash, **tắt xe vẫn còn**. Nạp firmware thường không xoá nó (chỉ `-Xoa` mới xoá), nhưng nên dạy lại sau mỗi lần nạp bản mới.

---

## 8. Lượt 2: xe tự chạy lại đường

1. Đặt xe **đúng chỗ** đã đặt khi dạy (theo góc băng dính), cùng hướng.
2. Xe ở **ARMED**, LED sáng liền.
3. Khởi động bằng một trong:
   - **Giữ SW3 0,5 s** (cách dùng khi thi);
   - **START** trên tay cầm.
4. Đứng gần, sẵn sàng bấm **B** nếu xe sắp va.

Trong Lượt 2 xe bám đường đã dạy. Gặp vật mới thì tự vẽ bản đồ bằng ToF, tìm đường vòng, lách khe vừa lọt. Bị bịt kín thì lùi theo vệt cũ và men vật để tìm lối khác. Thật sự không có đường thì dừng ở `RECOVERY`.

Các dòng hay gặp:

| Dòng | Nghĩa |
|---|---|
| `# START ...` | Bắt đầu chạy |
| `# PLAN around obstacles ...` | Đang vòng qua vật |
| `# PLAN: squeezing through a gap` | Đang lách khe hẹp, đi 3 cm/s |
| `# ESCAPE: ...` | Bị bịt, đang lùi / men vật tìm lối |
| `# FINISH ...` | Về đích |
| `# RECOVERY (<lý do>) ...` | Dừng giữa đường, có ghi lý do |
| `# RUN REFUSED: battery low ...` | Pin dưới 6,6 V, sạc pin |
| `# WARNING: battery low ...` | Pin sắp yếu |

### Chạy lại lần nữa (không cần tắt xe)

- Từ **FINISHED**: bấm **Y** (hoặc bấm ngắn SW3) để về ARMED, đặt xe về vạch xuất phát, rồi giữ SW3 hoặc bấm START.
- Muốn dạy đường mới: về ARMED rồi làm lại mục 7. Đường mới ghi đè đường cũ.

### Khi xe dừng ở RECOVERY

1. Đọc lý do trong dòng `# RECOVERY (...)`.
2. Dọn đường nếu cần (không xê dịch xe nếu muốn chạy tiếp từ chỗ đó).
3. **Giữ SW3 0,5 s** hoặc bấm **START** để chạy tiếp.

---

## 9. Bản thi

Trước ngày thi, nạp bản thi:

```powershell
.\firmware\xe\nap_xe.ps1 -Thi
```

Bản thi **khoá** các lệnh chữ `$SET`, `$SAVE`, `$CAL`, `$RUN`. Xe khởi động bằng **giữ SW3**. Nạp xong vẫn phải tắt/bật lại xe và **dạy lại đường** trên sa bàn thi.

**Đặt xe trên sa bàn thi (cả Lượt 1 và Lượt 2):** từ 30/11 xe đặt **ở giữa vạch xuất phát** (giữa ô gạch 60 cm): tâm trục bánh cách mép ngoài băng dính bên trái **30 cm**, tâm trục sau vạch xuất phát 7 cm (mũi xe sát sau vạch), thẳng theo làn. Trước 30/11 là 19,5 cm; bản firmware mới cần chạy lại Lượt 1 để lưu mẫu mới. Xe không nhìn thấy băng dính: nó tính vị trí vạch cấm từ chỗ đặt này (cho lệch tối đa khoảng 4 cm). Đầu lượt chạy, Hub in `# FENCE: arena lane ...` là xe đã nhận ra làn; nếu in `# FENCE: taught path does not fit ...` thì xe chỉ dùng hàng rào 24 cm quanh đường đã dạy, đặt xe lại cho đúng rồi dạy lại.

Quay về bản thường để thử nghiệm: chạy lại `.\firmware\xe\nap_xe.ps1` (không có `-Thi`).

---

## 10. Chạy test trên máy tính (không cần xe)

Dành cho ai sửa code trong `firmware/xe/`. Đứng ở thư mục repo:

```powershell
python firmware/xe/kiem_thu/chay_test.py
```

Cần một trình biên dịch C: gcc, clang, hoặc cài zig qua pip:

```powershell
python -m pip install ziglang
```

Tất cả phải báo đạt (PASS) trước khi nạp lên xe.

---

## 11. An toàn khi làm với xe

- **Kiểm tra cực pin trước khi cắm**: dây đỏ vào `+`, dây đen vào `−`. Đánh dấu rõ trên đầu cắm.
- Không để pin lỏng. Pin tuột khi xe chạy làm xe khởi động lại giữa đường.
- Luôn có người đứng cạnh khi xe chạy tự động, tay sẵn nút **B** (E-STOP) hoặc công tắc xe.
- Pin yếu thì sạc, đừng cố chạy: dưới 6,6 V xe đã từ chối chạy.
- Tắt xe trước khi cắm / rút ST-Link và trước khi chạm vào mạch.

---

## 12. Gặp lỗi thì làm gì

| Hiện tượng | Thử |
|---|---|
| Hub không nối được xe | Chờ 20-60 s; tắt bật xe; chỉ chạy một Hub; kiểm tra Bluetooth laptop đang bật |
| Bấm tay cầm xe không phản ứng | Xem thanh gợi ý dưới trang Hub; có đang E-STOP không (bấm A); tay cầm đã cắm trước khi chạy Hub chưa |
| Giữ SW3 không chạy | Xem dòng `# SW3 down`, `# RUN refused (...)` hoặc `# RECOVERY (...)` để biết lý do; LED phải sáng liền |
| `# RUN REFUSED: battery low` | Sạc pin |
| ToF đọc 65535 sau khi nạp | Rút ST-Link, tắt bật xe bằng pin |
| `# REC refused` | Dạy lại, lái chậm hơn, chỉ tiến |
| Lượt 2 lệch / dừng sớm | Đặt xe đúng góc băng dính như lúc dạy; dạy lại |
| Script nạp không chạy | `Set-ExecutionPolicy -Scope CurrentUser RemoteSigned`; kiểm tra STM32CubeIDE ở `C:\ST` |

Khi cần nhờ người khác xem lỗi, gửi kèm:
1. File `desktop_hub/logs/hub_<ngày>.log` của hôm đó;
2. Mô tả: đặt xe ở đâu, bấm gì, xe làm gì, dừng ở đâu;
3. Ảnh hoặc video sa bàn nếu có.

---

## 13. Quy ước khi sửa code

- Chỉ sửa trong `firmware/xe/` (Hưng) hoặc phần mình được giao. Không đụng code của Thế.
- `firmware/xe/` sửa trên nhánh `firmware-xe`; code chính của Thế, Hub dùng chung, sim và tài liệu chung trên `main`. Không tạo nhánh khác.
- Trước khi sửa: `git pull --ff-only origin firmware-xe` (hoặc `origin main` nếu làm trên `main`).
- Sau khi sửa: chạy test (mục 10), ghi vào `CHANGELOG.md` (tiếng Việt) đã đổi gì và kiểm tra gì, rồi commit và push lên đúng nhánh đang làm.
- Đọc thêm `firmware/xe/DOC_TRUOC.md` (bản đồ các file firmware) và `docs/KE_HOACH_CAC_GIAI_DOAN.md` (kế hoạch tới ngày thi).
