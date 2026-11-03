# LUẬT THI XE DÒ MÊ CUNG — NHẬP MÔN HỆ THỐNG NHÚNG
> **Nguồn trích xuất chính thức:** [`docs/Luat thi Nhung.pdf`](file:///d:/Project/Mircomouse/docs/Luat%20thi%20Nhung.pdf)  
> **Phiên bản cập nhật:** 12/10/2026  
> **Thư mục ảnh trích xuất:** [`docs/extracted_images/`](file:///d:/Project/Mircomouse/docs/extracted_images/)

---

## TỔNG QUAN HỘI THI
* **Nhiệm vụ:** Xe đi hết đường chữ U, né vật cản, không ra khỏi băng dính đen và để cả thân xe qua vạch đích.
* **Quy mô:** 17 nhóm tham gia.
* **Số lượt thi:** 2 lượt mỗi nhóm (Lượt 1 quét map, Lượt 2 tự động tính điểm).
* **Kích thước sân:** $180\text{ cm} \times 120\text{ cm}$ (Gồm 6 ô gạch $60\text{ cm} \times 60\text{ cm}$ có sẵn trên sàn lớn).
* **Thời lượng:** Cả buổi thi khoảng 2 tiếng (tối đa 2 tiếng 16 phút).

![Sơ đồ sân đấu chính thức](extracted_images/01_tong_quan_va_map.png)

### Các Điểm Mới Cập Nhật (12/10/2026)
1. **Map chính thức:** Gồm **17 vật cản tĩnh** ($10 \times 10 \times 10\text{ cm}$), vị trí cố định như sơ đồ trên suốt buổi thi.
2. **Chỉ còn 1 vật cản ngẫu nhiên:** Bốc thăm 1 trong 4 vị trí đánh dấu sẵn ở ô góc phải và ô đích (ở Lượt 2).
3. **Tính vượt theo vạch chia phần:** Ô thẳng chia 6 phần, ô góc chia 3 phần. Cả xe qua vạch cuối của một phần là được cộng điểm mọi vật cản trong phần đó.
4. **Quy tắc chỉnh xe mới:** Đặt lại xe ngay sau vạch chia phần mà cả xe vừa qua (đuôi xe sát vạch, đầu xe theo chiều đường đua).
5. **Ví dụ tính điểm:** Đã cập nhật lại thang điểm theo map mới với 17 vật cản tĩnh và 1 vật cản ngẫu nhiên (tối đa 185 điểm vật cản).

---

## NGUYÊN TẮC CỐT LÕI & THỨ TỰ ƯU TIÊN

$$\text{Về đích & né vật cản} \gg \text{Không phạm lỗi} \gg \text{Nhanh}$$

![Thang điểm tổng quan và 6 điều cần nhớ](extracted_images/02_thang_diem_va_dieu_can_nho.png)

### 6 Điều Cần Nhớ
1. **Lượt 1 (Lái tay quét map):** Tối đa 3 phút, không tính điểm. Xong sớm thì thời gian dư được cộng dồn vào Lượt 2.
2. **Lượt 2 (Xe tự chạy):** Tối đa 4 phút (+ thời gian dư Lượt 1). **Chỉ có Lượt 2 được tính điểm**. Có thêm **1 vật cản ngẫu nhiên** ở lượt này.
3. **Chạm, đè hoặc lấn một phần bánh qua vạch đen:** Hợp lệ. Cứ có **cả 1 bánh xe ra hẳn ngoài vạch đen** bị phạt **$-5$ điểm**.
4. **Xô lệch vật cản:** Phạt **$-5$ điểm** và **mất luôn điểm** của vật cản đó.
5. **Kẹt hoặc ra khỏi map:** Chỉnh xe bị phạt **$-10$ điểm/lần**. Nhấc xe và đặt lại ngay sau vạch chia phần vừa qua.
6. **Vượt vật cản:** Cả xe qua **vạch chia phần** là được cộng điểm mọi vật cản trong phần vừa qua.

---

## ĐIỀU 1: VẬT CẢN & BỐC THĂM
* **Quy cách vật cản:** Khối xốp kích thước $10\text{ cm} \times 10\text{ cm} \times 10\text{ cm}$.
* **Vật cản tĩnh (17 khối):** Đặt đúng vị trí như sơ đồ chính thức, cố định suốt buổi thi, có ở cả 2 lượt.
* **Vật cản ngẫu nhiên (1 khối):** Chỉ có ở Lượt 2. Đặt vào **1 trong 4 vị trí** đánh dấu sẵn ở ô góc phải và ô đích. Mỗi nhóm bốc thăm riêng sau khi đã khóa xe.
* **Quy trình bốc thăm:**
  1. Nhóm đặt xe sau vạch xuất phát và **khóa xe**.
  2. Đại diện nhóm bốc 1 thăm trong hộp 4 thăm, mỗi thăm ứng với 1 vị trí.
  3. Thầy đặt khối vào đúng vị trí vừa bốc. Thăm được bỏ lại vào hộp cho nhóm sau.
  *Vị trí nào cũng chừa đường cho xe đi qua. Vật ngẫu nhiên được tính điểm như vật tĩnh, theo vạch chia phần ở Điều 4.*

---

## ĐIỀU 2: THỂ THỨC BUỔI THI (Tối đa 2h16p)

### Giai đoạn 1: Quét Map (0:00:00 – 0:51:00)
* 17 nhóm $\times$ 3 phút/nhóm.
* Sân thi đấu **chỉ có vật cản tĩnh**. Lái tay, chạy mấy lần cũng được, va chạm không bị phạt.
* **Cộng dồn thời gian:** Xong sớm bao nhiêu thì thời gian còn lại được cộng vào Lượt 2 của nhóm. *(Ví dụ: quét hết 2 phút thì Lượt 2 được chạy tối đa $4 + 1 = 5$ phút).*

### Giai đoạn 2: Thi Chính Thức (0:51:00 – 2:16:00)
* 17 nhóm $\times$ 5 phút/nhóm theo thứ tự ban đầu.
* Khi chưa tới lượt thi, nhóm được sửa code, sửa xe thoải mái.

### Tiến trình 5 Phút của một Lượt Thi
1. **30 giây đầu (Khóa xe, bốc thăm):** Đặt xe sau vạch xuất phát rồi **khóa xe** (từ đây tuyệt đối không chạm xe, không nạp code). Bốc thăm, thầy đặt vật ngẫu nhiên.
2. **4 phút + thời gian dư Lượt 1 (Chạy tự động):** Hiệu lệnh *"Chạy!"*, nhóm bấm nút trên xe. Bấm giờ tới khi **cả xe** qua vạch đích.
3. **30 giây cuối (Chốt điểm, dọn sân):** Ghi điểm, gỡ vật ngẫu nhiên, đặt lại vật tĩnh bị xô. Nhóm sau vào chuẩn bị.

---

## ĐIỀU 3: CÔNG THỨC TÍNH ĐIỂM (Chỉ tính ở Lượt 2)

### Điểm Cộng
* **Vượt 1 vật cản tĩnh:** $+10$ điểm / khối.
* **Vượt 1 vật cản ngẫu nhiên:** $+15$ điểm / khối.
* **Về đích thành công:** $+40$ điểm (khi toàn bộ thân xe vượt qua vạch đích).
* **Tốc độ:** $(240 - t) \div 6$ điểm (với $t$ là thời gian chạy tính bằng giây; chỉ tính khi xe về đích thành công):
  * $t \le 60\text{ s} \implies +30$ điểm
  * $t = 90\text{ s} \implies +25$ điểm
  * $t = 120\text{ s} \implies +20$ điểm
  * $t \ge 240\text{ s} \implies 0$ điểm
* **Chạy sạch:** $+10$ điểm (Khi về đích thành công, không phạm lỗi vạch, không xô cản, không chỉnh xe).

### Điểm Trừ
* **1 bánh xe ra hẳn ngoài vạch đen:** $-5$ điểm / lần.
* **Xô lệch hoặc làm đổ vật cản:** $-5$ điểm / khối (đồng thời **mất luôn điểm** của khối đó).
* **Chỉnh xe (chạm tay vào xe):** $-10$ điểm / lần.
* *Lưu ý:* Tổng điểm sàn tối thiểu là 0 điểm.

---

## ĐIỀU 4: THẾ NÀO LÀ VƯỢT VẬT CẢN HỢP LỆ?

![Điều 4: Quy định vạch chia phần](extracted_images/06_dieu4_the_nao_la_vuot_vat_can.png)

Mỗi ô gạch được chia thành các phần bằng **vạch chia phần (vạch vượt)**. Mỗi vật cản nằm gọn trong một phần:
* **Ô thẳng (ô 1, 3, 5):** Chia làm 6 phần bằng các vạch kẻ vuông góc với chiều chạy.
* **Ô góc (ô 2, 4):** Chia làm 3 phần bằng các vạch kẻ chia từ góc trong chữ U ra vạch biên.
* **Điều kiện tính vượt:** Cả xe vừa qua vạch cuối của một phần thì được cộng điểm mọi vật cản trong phần đó. Nếu đầu xe qua mà đuôi chưa qua thì chưa tính.
* **Va chạm:** Chạm nhẹ mà vật không lệch dấu thì vẫn tính. Lệch dấu hoặc đổ thì mất điểm vật đó và bị $-5$ điểm.
* **Lưu ý đường đi:** Đi tắt qua giữa chữ U hoặc ra hẳn ngoài map để vòng qua vật cản thì không được tính điểm. Mỗi vật cản chỉ được cộng điểm 1 lần và chỉ bị phạt xô dịch 1 lần.
* *Quy cách vạch:* Kẻ mờ trên sàn (trên hình vẽ là nét đứt tím) bằng bút chì hoặc băng dính giấy màu sáng, không dùng màu đen.

---

## ĐIỀU 5: QUY TẮC CHỈNH XE (Phạt -10 điểm / lần)

![Điều 5: Quy tắc chỉnh xe](extracted_images/07_dieu5_chinh_xe.png)

* **Trường hợp áp dụng:** Dùng khi xe kẹt, đi lạc hoặc ra khỏi map.
* **Thủ tục:** **Không cần hô hay xin phép**, nhóm cứ nhấc xe lên, trọng tài tự ghi 1 lần chỉnh xe ($-10$ điểm). Ngoài lúc bấm khởi động, mọi lần chạm tay vào xe đều tính là chỉnh xe.
* **Quy trình 3 bước:**
  1. **Nhấc xe lên.**
  2. **Đặt lại xe ngay sau vạch chia phần (vạch tím)** mà cả xe vừa qua: đuôi xe sát vạch, đầu xe theo chiều đường đua.
  3. **Bấm nút trên xe cho chạy tiếp:** Được reset MCU, không được nạp code.
* **Các lưu ý quan trọng:**
  * Đồng hồ vẫn chạy liên tục. Điểm các ô đã qua được giữ nguyên.
  * Chưa qua vạch chia phần nào thì đặt lại sau vạch xuất phát.
  * Vị trí ngang trong làn tự chọn, miễn xe không chạm vật cản.
  * Bắt buộc khi cả xe ra khỏi map, kể cả đã đi tắt qua chữ U.

---

## ĐIỀU 6: VÍ DỤ TÍNH ĐIỂM CHI TIẾT (MAP MỚI)

![Điều 6, 7, 8: Ví dụ, xếp hạng và luật chung](extracted_images/08_dieu6_7_8_vi_du_xep_hang_luat_chung.png)

*Sân thi đấu chuẩn gồm: 17 vật cản tĩnh + 1 vật cản ngẫu nhiên. Điểm vượt tối đa là 185 điểm ($17 \times 10 + 1 \times 15$).*

### Nhóm A — Chiến thuật "Chậm mà chắc"
* Về đích sau $78\text{ giây}$, không phạm lỗi:
* Điểm vật cản: $17 \times 10 + 1 \times 15 = 185$ điểm.
* Điểm về đích: $+40$ điểm.
* Điểm tốc độ: $(240 - 78) / 6 = +27$ điểm.
* Điểm chạy sạch: $+10$ điểm.
* **Tổng điểm: 262 điểm** $\implies$ **Xếp loại A+**.

### Nhóm B — Chiến thuật "Nhanh mà ẩu"
* Về đích sau $48\text{ giây}$, 2 lần ra vạch, xô 1 vật cản:
* Điểm vật cản: $16 \times 10 + 1 \times 15 = 175$ điểm (mất điểm vật cản bị xô).
* Điểm về đích: $+40$ điểm.
* Điểm tốc độ: $(240 - 48) / 6 = +32$ điểm.
* Điểm trừ: 2 lần chạm vạch ($-10$) + 1 lần xô vật cản ($-5$) = $-15$ điểm.
* **Tổng điểm: 232 điểm**.

### Nhóm C — Chưa tới đích
* Vượt 13 vật cản ở ô 1, 2, 3; kẹt ở ô góc phải; chỉnh xe 1 lần rồi hết giờ:
* Điểm vật cản: $13 \times 10 = 130$ điểm.
* Điểm trừ: Chỉnh xe ($-10$ điểm). Không về đích $\implies$ không có điểm đích và tốc độ.
* **Tổng điểm: 120 điểm**.

---

## ĐIỀU 7: XẾP HẠNG & QUY ĐỔI ĐIỂM CHỮ

Xếp hạng dựa trên **tổng điểm đạt được ở Lượt 2**.  
*Tiêu chí phân định khi bằng điểm:* Nhóm ít lỗi hơn $\to$ Về đích nhanh hơn $\to$ Đồng hạng.

| Điểm Chữ | Thứ Hạng | Số Lượng Phân Bổ |
| :---: | :---: | :---: |
| **A+** | Hạng 1 – 3 | 3 nhóm |
| **A** | Hạng 4 – 6 | 3 nhóm |
| **B+** | Hạng 7 – 12 | 6 nhóm |
| **B** | Hạng 13 – 17 | 5 nhóm |

---

## ĐIỀU 8: CÁC QUY ĐỊNH KỸ THUẬT CHUNG
1. **Kích thước xe:** Khung tối đa $15\text{ cm} \times 10\text{ cm}$, đo bằng khung dưỡng khi xe lên sân ở Giai đoạn 1.
2. **Điều khiển không dây:** Cho phép sử dụng SPI, I2C hoặc UART (Bluetooth) cho quét map hoặc truyền telemetry.
3. **Thứ tự thi:** Bốc thăm công khai trước buổi thi, dùng chung cho cả 2 giai đoạn.
4. **Khiếu nại:** Lượt 2 được ban tổ chức ghi hình video. Quyết định của thầy là quyết định cuối cùng.
