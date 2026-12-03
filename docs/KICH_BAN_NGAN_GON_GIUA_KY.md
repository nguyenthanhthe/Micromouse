# Kịch bản thuyết trình giữa kỳ — bản ngắn gọn, dễ hiểu

Nhóm 16 · theo file slide "Nhóm 16 Báo Cáo Giữa Kì" (29 trang) · tổng khoảng 13–14 phút.

**Chia người nói (đề xuất, theo bảng phân công ở slide 3):** Thế slide 1–12 (phần cứng) · Đức slide 13–17 (nguồn, chân, giao tiếp, động cơ) · Hưng slide 18–26 (PWM, phần mềm, thuật toán, kiểm thử) · Thế slide 27–29 (hiện trạng, kế hoạch). Đổi người tuỳ nhóm.

**Nguyên tắc nói:** mỗi slide trả lời 2 câu "làm gì" và "vì sao làm vậy". Không đọc bảng, chỉ nói ý chính. Số liệu chỉ nhắc con số quan trọng nhất.

---

## Mở đầu

### Slide 1 — Trang bìa · Thế · 20 giây
> Em chào thầy. Nhóm 16 xin trình bày đề tài: chế tạo xe tự hành micromouse né vật cản. Nhóm gồm em là Thanh Thế, bạn Quốc Hưng và bạn Tài Đức. Xe dùng vi điều khiển STM32, cảm biến laser đo khoảng cách, và tự tìm đường về đích.

### Slide 2 — Quy trình làm việc · Thế · 30 giây
> Nhóm làm theo 3 bước: thiết kế, lập trình, rồi kiểm thử. Phần thiết kế mạch đã xong. Phần lập trình đã viết đủ từ điều khiển động cơ tới máy trạng thái. Phần kiểm thử, nhóm cho chạy chính code của xe trên máy tính trước, để tìm lỗi khi chưa có xe. Hiện xe thật đã lắp xong và đang được lái thử bằng tay cầm.

*Vì sao chạy thử trên máy tính trước:* sửa lỗi trên máy tính nhanh và không sợ xe đâm hỏng.

### Slide 3 — Phân công · Thế · 20 giây
> Em phụ trách phần cứng: chọn linh kiện và vẽ mạch. Bạn Hưng phụ trách thuật toán: giữ tốc độ, bám đường, né vật và máy trạng thái. Bạn Đức phụ trách phần đưa từng cảm biến lên chạy được trên xe và thử trên sa bàn.

---

## Phần 1 — Thiết kế phần cứng

### Slide 4 — Chuyển phần · Thế · 5 giây
> Đầu tiên là phần thiết kế phần cứng.

### Slide 5 — Bài toán và luật thi · Thế · 40 giây
> Sa bàn hình chữ U, 180 × 120 cm, có 17 vật cản cố định và 1 vật được bốc thăm vào 1 trong 4 vị trí. Lượt 1 lái tay, không tính điểm. Lượt 2 xe tự chạy, chỉ lượt này tính điểm.
> Nhìn bảng điểm: vượt hết vật cản được 170 điểm, về đích 40 điểm, còn điểm tốc độ tối đa chỉ khoảng 40. Trong khi đó, mỗi lần chạm vật hay phải chỉnh xe là bị trừ 5 đến 10 điểm.
> Vì vậy nhóm chọn: **chạy chắc trước, nhanh sau.** Xe làm nhỏ, 9,3 × 8,2 cm, để dễ lách qua các khe giữa vật.

### Slide 6 — Đường chạy tính sẵn (golden path) · Thế · 40 giây
> Vì vị trí 17 vật đã có sẵn trong luật, nhóm tính trước đường chạy trên máy tính, rồi nạp vào xe. Đường này luôn giữ xe cách vật ít nhất 8,5 cm, và các góc được bo tròn để xe không phải giật khi rẽ.
> Xe chạy 28 cm/s, khoảng một phần ba tốc độ tối đa, để bánh không trượt khi vào cua. Mô phỏng cho thấy xe về đích trong khoảng 10 giây, ước tính khoảng 273 điểm.
> Với vật ngẫu nhiên, nhóm cũng tính sẵn một đường vòng cho mỗi vị trí có thể bốc thăm.

*Vì sao tính trước:* trên xe chip nhỏ, tính trước trên máy tính thì xe chỉ cần đi theo, ít sai và nhanh hơn.

### Slide 7 — Bố trí cảm biến · Thế · 35 giây
> Xe có 4 cảm biến laser đo khoảng cách. 2 cái nhìn thẳng phía trước để phát hiện vật ngẫu nhiên. 2 cái nhìn chéo hai bên để đo khoảng cách tới vật hai bên, giúp xe biết mình có đang đi lệch không.
> Phía dưới có chỗ cho 2 mắt dò vạch biên. Hiện 2 mắt này bị thất lạc nên chưa lắp, nhóm sẽ đo thử trên sàn thật rồi mới quyết định có cần mua lại không.

*Vì sao dùng laser chứ không dùng siêu âm:* laser đo chính xác, không phụ thuộc màu vật, và tia hẹp nên không bị dội sóng từ vật bên cạnh.

### Slide 8 — Vì sao chọn linh kiện này · Thế · 45 giây
> Mỗi linh kiện chọn vì một lý do cụ thể:
> - Vi điều khiển STM32F411 tính toán nhanh và có sẵn bộ đếm xung bánh xe, nên không phải tốn sức xử lý cho việc đếm.
> - Mạch lái động cơ DRV8833 gần như không làm mất điện áp, không nóng như loại L298 cũ.
> - Động cơ có bộ đếm vòng quay, đo được bánh đi bao xa đến từng 0,12 mm.
> - Con quay hồi chuyển đo góc quay của xe, sửa sai khi bánh bị trượt.
> - Kết nối với máy tính bằng Bluetooth tiết kiệm điện, và nếu mất tín hiệu nửa giây là xe tự dừng.

### Slide 9 — Sơ đồ khối · Thế · 30 giây
> Xe chia thành 4 khối. Khối cảm biến thu thông tin. Khối xử lý là STM32 ra quyết định. Khối chấp hành gồm mạch lái và 2 động cơ, cộng Bluetooth để nói chuyện với máy tính. Khối nguồn cấp điện cho tất cả. Thông tin đi theo một vòng: cảm nhận, xử lý, rồi hành động.

### Slide 10 — Sơ đồ nguyên lý · Thế · 30 giây
> Trên mạch có 3 điểm bảo vệ chính. Một là chống cắm ngược pin, cắm sai chiều thì mạch không bị cháy. Hai là tụ lọc sát mạch lái động cơ, để nhiễu từ động cơ không lan sang phần điều khiển. Ba là 4 cảm biến laser dùng chung 2 dây, mỗi cảm biến được gán một địa chỉ riêng khi khởi động.

### Slide 11 — Mạch PCB · Thế · 25 giây
> Toàn bộ được gộp lên một bo mạch 2 lớp, cỡ 9 × 8 cm, vẽ bằng KiCad. Các module cắm thẳng lên bo, không có dây nối lỏng lẻo, nên xe chạy rung lắc cũng không bị tuột dây.

### Slide 12 — Gá động cơ in 3D · Thế · 25 giây
> Nhóm tự thiết kế và in 3D gá giữ động cơ, có miếng lót dày 6 mm. Gá giữ chặt động cơ khi đảo chiều, và miếng lót nâng thân xe lên đúng độ cao để mắt dò vạch cách sàn khoảng 2,4 mm, là khoảng cách đọc tốt nhất.

---

## Phần 2 — Nguyên lý hệ thống

### Slide 13 — Chuyển phần · Thế → Đức · 5 giây
> Thế: Sau đây bạn Đức trình bày phần nguyên lý hệ thống.

### Slide 14 — Tách nhánh nguồn · Đức · 40 giây
> Xe dùng một viên pin 7,4 V, nhưng chia điện ra 3 nhánh riêng.
> - Nhánh động cơ lấy thẳng từ pin, vì động cơ cần dòng lớn.
> - Nhánh điều khiển đi qua mạch hạ áp xuống 5 V rồi 3,3 V, cấp cho chip và cảm biến.
> - Nhánh thứ ba chia nhỏ điện áp pin để chip đo được pin còn bao nhiêu, dưới 6,6 V là báo pin yếu.
>
> Lý do tách: khi động cơ khởi động, nó kéo dòng rất mạnh làm điện áp tụt. Nếu chip dùng chung nguồn đó thì chip dễ bị khởi động lại giữa chừng. Tách ra thì chip luôn có nguồn ổn định.

### Slide 15 — Tín hiệu vào · Đức · 35 giây
> Đây là các chân nhận tín hiệu của chip. Bộ đếm vòng quay hai bánh vào 4 chân, chip tự đếm xung mà không cần xử lý. 4 cảm biến laser và con quay dùng chung 2 chân. Bluetooth nhận lệnh qua 1 chân. Điện áp pin vào 1 chân đo analog.
> Mỗi chức năng phải nằm đúng chân mà chip hỗ trợ chức năng đó, nên nhóm chọn chân theo bảng của nhà sản xuất chip.

### Slide 16 — Chọn cách giao tiếp · Đức · 40 giây
> Cảm biến dùng chuẩn I2C, tức là 5 cảm biến chỉ cần chung 2 dây, mỗi cái có địa chỉ riêng. Nếu dùng chuẩn SPI thì cần tới 8 chân, rất tốn, mà các module mua sẵn cũng chỉ hỗ trợ I2C.
> Bluetooth nối với chip qua cổng UART chỉ 2 dây. Module Bluetooth nhận sóng, rồi chuyển thành dữ liệu đưa vào chip qua 2 dây này. Tốc độ 9600 là mặc định của module, đủ dùng vì lệnh và dữ liệu gửi đi chỉ chiếm chưa tới một phần ba đường truyền.

### Slide 17 — Lái động cơ và quay xe · Đức · 40 giây
> Chip dùng 4 chân để điều khiển 2 động cơ, mỗi động cơ 2 chân, và 1 chân để bật tắt mạch lái.
> Xe có 2 bánh, rẽ bằng cách cho 2 bánh quay khác tốc độ, giống xe tăng. Hai bánh cùng tốc độ thì đi thẳng. Bánh ngoài nhanh hơn bánh trong thì xe ôm cua. Một bánh tiến một bánh lùi thì xe quay tại chỗ. Muốn dừng gấp thì chập 2 đầu động cơ lại để hãm, xe dừng nhanh hơn nhiều so với tự trôi.

---

## Phần 3 — Phần mềm

### Slide 18 — Điều chỉnh tốc độ bằng xung · Đức → Hưng · 45 giây
> Đức: Phần tiếp theo bạn Hưng trình bày.
>
> Hưng: Chip không đổi điện áp cho động cơ được, nên nó bật tắt điện rất nhanh, 20.000 lần mỗi giây. Bật càng lâu trong mỗi lần thì động cơ nhận điện càng nhiều và quay càng nhanh.
> - Chọn 20.000 lần mỗi giây vì ở tần số này tai người không nghe thấy, động cơ chạy êm, không kêu rít.
> - Khi pin yếu dần, nếu giữ nguyên cách bật tắt thì xe sẽ chậm lại. Nên chip đo pin liên tục, pin yếu thì tự cho bật lâu hơn, để động cơ vẫn nhận đủ điện và xe giữ đúng tốc độ.

### Slide 19 — Chuyển phần · Hưng · 5 giây
> Sau đây là phần lập trình.

### Slide 20 — Kiến trúc hệ thống · Hưng · 40 giây
> Người lái dùng tay cầm Xbox, nối vào máy tính. Phần mềm trên máy tính gửi lệnh qua Bluetooth tới xe, và nhận lại dữ liệu từ xe để hiển thị.
> Nhưng mọi việc cần phản ứng ngay đều do chip trên xe tự làm: đo vị trí 1000 lần mỗi giây, giữ tốc độ bánh, bám đường, né vật. Máy tính chỉ ra lệnh và theo dõi.
> Lý do: Bluetooth có độ trễ và có thể mất tín hiệu, nên không thể để máy tính lái từng chút. Có 3 lớp an toàn: bấm nút B là dừng khẩn, mất tín hiệu nửa giây là xe tự phanh, chip bị treo thì tự khởi động lại.

### Slide 21 — Phần mềm chia 5 tầng · Hưng · 35 giây
> Phần mềm chia 5 tầng, tầng trên dùng tầng dưới.
> - Tầng 1 nói chuyện trực tiếp với phần cứng.
> - Tầng 2 làm việc gấp: đo vị trí, giữ tốc độ, phanh an toàn.
> - Tầng 3 lo đi theo đường.
> - Tầng 4 tìm đường mới khi bị chặn.
> - Tầng 5 là máy trạng thái điều khiển cả lượt thi.
>
> Chia tầng để mỗi phần làm một việc, sửa phần này không ảnh hưởng phần khác.

### Slide 22 — Máy trạng thái · Hưng · 45 giây
> Xe luôn ở một trong 7 trạng thái, mỗi trạng thái làm một việc rõ ràng.
> - Mới bật thì ở trạng thái **chờ**, tự đo sai lệch của con quay.
> - Nhận lệnh chạy thì **đợi 1,5 giây** cho xe đứng yên.
> - Rồi **tự chạy**: bám đường và né vật.
> - Qua đích thì **dừng hẳn**.
> - Nếu bị nhấc lên, bị kẹt hoặc bấm dừng khẩn thì vào trạng thái **dừng an toàn**, chờ đặt lại xe rồi chạy tiếp.
> - Lượt 1 thì ở trạng thái **lái tay** bằng tay cầm.
>
> Dùng máy trạng thái thì xe không bao giờ rơi vào tình huống không biết phải làm gì.

### Slide 23 — Xe né vật cản như thế nào · Hưng · 60 giây
> Nhóm nhận ra bài này không phải tìm đường trong mê cung chưa biết, vì vị trí 17 vật đã có trong luật. Nên chia làm 2 phần.
>
> **Trước khi chạy, trên máy tính:** chia sa bàn thành lưới ô nhỏ, lan khoảng cách từ đích ra mọi ô, rồi đi theo hướng khoảng cách giảm dần là tới đích. Cách này gọi là floodfill. Sau đó làm mượt các góc và nạp đường vào xe. Nhóm cũng tính sẵn đường vòng cho cả 4 vị trí vật ngẫu nhiên.
>
> **Khi chạy, trên xe:** xe tính vị trí của mình từ số vòng bánh và con quay. Nó luôn nhắm một điểm phía trước trên đường, cách khoảng 10 cm, rồi lái về phía điểm đó, giống người lái xe nhìn xa phía trước chứ không nhìn ngay mũi xe. Khi 2 cảm biến trước thấy vật lạ cách 15–25 cm và đúng vị trí bốc thăm, xe chuyển ngay sang đường vòng đã tính sẵn mà không cần dừng.
>
> Nếu vẫn bị chặn ngoài dự tính, chip tự tìm đường mới bằng thuật toán A*. A* giống floodfill nhưng chỉ lan về phía đích, nên nhanh hơn, hợp với chip nhỏ trên xe.

### Slide 24 — Ngắt và hỏi vòng · Hưng · 40 giây
> Chip có 2 cách làm việc. **Ngắt** là việc gấp: có chuyện là chip bỏ dở việc đang làm để xử lý ngay. **Hỏi vòng** là việc thường: chip lần lượt kiểm tra từng cái trong vòng lặp.
> - Việc nào cần đúng giờ hoặc không được bỏ lỡ thì dùng ngắt: đo vị trí 1000 lần mỗi giây, nhận từng ký tự Bluetooth.
> - Đọc cảm biến laser thì để hỏi vòng. Vì đọc cảm biến mất thời gian chờ, nếu để trong ngắt mà dây tín hiệu bị treo thì chip kẹt luôn, mất cả khả năng phanh. Đo pin cũng hỏi vòng, vì pin thay đổi chậm.

---

## Phần 4 — Mô phỏng và kiểm thử

### Slide 25 — Chuyển phần · Hưng · 5 giây
> Tiếp theo là kết quả kiểm thử.

### Slide 26 — Kết quả kiểm thử · Hưng · 45 giây
> Nhóm chạy chính code của xe trên máy tính, trên sa bàn đủ 17 vật. Nhóm cố tình thêm lỗi: bánh trượt, động cơ lệch nhau, con quay bị trôi, cảm biến mất tín hiệu, đặt xe lệch vạch. Cả 12 tình huống đều đạt.
> Với 4 vị trí vật ngẫu nhiên, mô phỏng cho xe về đích cả 4. Thêm sai số dẫn đường và chạy 160 lần, xe về đích 158 lần.
> Trên xe thật, nhóm đang lái thử và chỉnh tốc độ. Số đo thật sẽ cập nhật ở báo cáo cuối kỳ.

*Vì sao thêm lỗi vào mô phỏng:* xe thật không bao giờ hoàn hảo, nên phải chắc code vẫn chạy được khi có sai lệch.

---

## Kết thúc

### Slide 27 — Hiện trạng · Hưng → Thế · 30 giây
> Hưng: Cuối cùng bạn Thế trình bày hiện trạng và kế hoạch.
>
> Thế: Đã xong bo mạch, nguồn, động cơ, cảm biến đọc ổn định, kết nối Bluetooth được. Đang làm lái tay, chỉnh tốc độ và cho xe tự chạy theo đường. Nguyên tắc của nhóm là chỉ chốt khi có số đo trên xe thật.

### Slide 28 — Kế hoạch đến ngày thi · Thế · 25 giây
> Bước tiếp theo là đo xem xe tính vị trí có chính xác không trên sàn thật: chạy thẳng 1 m và quay 1 vòng. Từ đó quyết định có cần lắp lại mắt dò vạch không. Ngày thi, lượt 1 nhóm lái tay và đo 4 vị trí bốc thăm, rồi tính lại đường vòng trước lượt 2.

### Slide 29 — Cảm ơn · Thế · 10 giây
> Phần trình bày của nhóm 16 đến đây là hết. Nhóm em cảm ơn thầy đã lắng nghe, và mong nhận được góp ý của thầy.

---

## Mẹo khi nói
- Nói chậm, mỗi slide nhấn **một ý chính**, không đọc chữ trên slide.
- Thầy hỏi sâu thì trả lời bằng ví dụ thực tế trước, sau đó mới tới con số.
- Không biết chắc thì nói thật: "phần này nhóm chưa đo trên xe thật, sẽ cập nhật."
