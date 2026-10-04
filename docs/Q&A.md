Hãy ghi thắc mắc của bạn dưới đây
Không có vật cản động ạ? Nếu có thì cụ thể là gì (vật lăn, bị kéo dây,…), tốc độ và chiều cao khoảng bao nhiêu ạ?
Trả lời: Có 2 vật cản động được thêm vào ngẫu nhiên trong bản đồ. Vật cản là 2 khối hình hộp chữ nhật có dạng giống vật cản tĩnh.

Băng dính bao quanh chữ U là màu đen ạ?
Trả lời: Bao quanh là băng dính màu đen.

Dựng tường bằng tấm fomex cho chuyên nghiệp ạ?
Trả lời: Nếu ko có đường bao bằng băng dính thì có thể dùng tấm formex

Vị trí và hướng xuất phát cố định hay có thể chọn ạ?
Trả lời: Vị trí xuất phát là cố định. Hướng xuất phát tùy chọn

Luật phạt khi chạm vật cản hoặc băng dính, và cách bấm giờ, tính điểm đích ạ?
Trả lời: 
Luật phạt trong các trường hợp sau: 
Kết quả không được công nhận nếu xe di chuyển ra khỏi vùng bản đồ.
Bị trừ điểm nếu va chạm hoặc làm thay đổi vị trí vật cản tĩnh hoặc động
Luật chấm điểm:
Thời gian được tính từ lúc ấn nút khởi động từ vạch xuất phát cho tới khi về đích.
Trường hợp không về được đích thì tính theo khoảng cách xa nhất và số vật cản tĩnh đã vượt qua.
Thời điểm về địch được tính là vượt qua vạch đích.

Đến đích là vượt qua vạch cuối ạ?
Trả lời: Thời điểm về địch được tính là vượt qua vạch đích.

Lượt đầu chạy là để xe chạy tự động hay được chạy bằng tay?
Trả lời: 
Lượt đầu chạy thủ công. Để kiểm tra khả năng điều khiển từ máy tính (khả năng sử dụng các giao thức truyền thông của STM32)
Lượt 2 chạy tự động để đánh giá khả năng sử dụng cảm biến.

Có thể chạy 5 lần được không 2 lần ít quá?
Trả lời: 
Chạy thử các em có thể chạy thoải mái.
Chạy chính thức lúc thi thì chạy 2 lần. Vì lớp đông người.

Vật cản động là nó tự di chuyển luôn à hay như nào?
Trả lời:
Vật cản bao gồm vật cản cố định và vật cản di động.
Có 2 vật cản động được thêm vào ngẫu nhiên trong bản đồ. Vật cản là 2 khối hình hộp chữ nhật có dạng giống vật cản tĩnh
Tốc độ di chuyển của vật cản động là bao nhiêu? Có quỹ đạo ổn định không hay là ngẫu nhiên?
Trả lời: Tốc độ nhanh hay chậm là tùy chọn của từng nhóm. Quỹ đạo có vật cản động nên sẽ phải lập trình để tránh 1 số trường hợp ngẫu nhiên.
Dạ vậy tóm lại là mình dùng băng dính đen hay tường bao quanh biên U vậy ạ?
Trả lời: Dùng băng dính đen (sẽ phải dùng 2 loại cảm biến là sonar và cảm biến ánh sáng)
Có thể tăng kích thước tối đa của xe lên 15x20cm không ạ?
Trả lời: Không. Vì nó có thể làm thay đổi cấu trúc của map.
 
Không bắt buộc dùng sonar đúng ko ạ, dùng TOF laser được đúng ko ạ?
Trả lời: Không hạn chế dùng các loại cảm biến khác nhau. Em dùng Lidar cũng được.

Map này là dán băng dính đen lên các ô gạch ở lớp đúng ko ạ?
Trả lời: Phạm vi của Map vị trí xuất phát và về đích được dán bằng băng dính màu đen.

Các vật cản cố định thì là các khối vuông được cố định vị trí ở 1 chỗ xuyên suốt lúc từ lúc chạy thử đến lúc thi thật hay là vị trí ngẫu nhiên ứng với mỗi lần chạy? (vì các khối vuông này thả ngẫu nhiên được)
Trả lời: Vị trí cố định không thay đổi từ lúc tạo map cho tới lúc kết thúc thi (từ lúc chạy thử cho tới thi thật).

Vật cản động là 2 khối vuông thả ngẫu nhiên vào map ở mỗi lần chạy chứ không phải là chúng chuyển động được đúng ko ạ?

Trả lời: Vật cản động được thả vào trong quá trình chạy tự động. Khi xe xuất phát thì bắt đầu được thả vào. Vật cản động sau khi được thả vào thì không di chuyển được nữa.
Có phải bắt buộc điều khiển robot lần 1 qua máy tính ko ạ(phải dùng bluetooth mới kết nối máy tính với xe), có thể dùng joystick bên ngoài điều khiển xe qua RF,.... được không ạ?
Trả lời:
Điều khiển qua máy tính hay qua thiết bị nào cũng được. Tuy nhiên bắt buộc là không dây và phải sử dụng 1 trong các kết nối SPI, I2C hoặc UART.

Ra khỏi vùng bản đồ tính khi bất kỳ phần nào của xe (kể cả bánh) đè lên băng dính hay phải vượt hẳn qua?
Trả lời: Bánh xe vượt ra khỏi vạch băng dính màu đen thì tính là ra khỏi vùng bản đồ. Cảm biến có vượt qua 1 chút cũng không sao.



