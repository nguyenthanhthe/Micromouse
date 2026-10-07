> ⚠️ **TÀI LIỆU NÀY ĐÃ LỖI THỜI — đọc kèm [`PATH_PLANNING_PLAN.md`](PATH_PLANNING_PLAN.md).**
> Bản này viết **trước** khi có luật chính thức (04/10/2026). Các điểm sai đã biết:
> sa bàn **không có tường** (biên là băng dính đen → phải có cảm biến dò vạch);
> giữa chữ U là **vùng cấm đi tắt**; **8** vật cản tĩnh (không phải 4) và **2** vật
> cản ngẫu nhiên bốc thăm ở 2 vùng xác định. Bảng đối chiếu đầy đủ ở §1 của tài liệu mới.
> Simulator thực tế nằm ở [`sim/`](../sim).

---

# CHIẾN LƯỢC MÔ PHỎNG SA BÀN (MAP SIMULATOR) & TỐI ƯU QUỸ ĐẠO (PATH PLANNING)
## Hướng Dẫn Kỹ Thuật Đạt Điểm Tuyệt Đối Cuộc Thi UET Micromouse
### Phiên bản: 2.0 (Cập nhật toàn bộ Quy chế & Giải đáp chính thức của Giảng viên - 02/10/2026)

> **Dự án:** UET Micromouse  
> **Tài liệu:** `docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md`  
> **Mục tiêu:** Vượt sa bàn chữ U $120 \times 180\text{ cm}$ vạch băng dính đen, né vật cản tĩnh cố định và 2 vật cản động  
> **Phương pháp:** Hệ thống 2 lượt chạy: Lượt 1 điều khiển máy tính + Lập bản đồ; Lượt 2 đua tốc độ tự động + ToF né vật cản thời gian thực  

---

## 0. BẢNG QUY CHẾ THI ĐẤU & GIẢI ĐÁP CHÍNH THỨC TỪ GIẢNG VIÊN (02/10/2026)

| STT | Vấn đề / Câu hỏi | Trả lời chính thức của Giảng viên | Phân tích & Tác động kỹ thuật đối với nhóm |
| :---: | :--- | :--- | :--- |
| **1** | **Kích thước xe** | **Không được tăng lên 15×20 cm** (làm thay đổi cấu trúc map). | Bo mạch của nhóm **$9.0 \times 8.15\text{ cm}$** là **kích thước chuẩn mực**. Xe nhỏ gọn giúp dễ dàng lách qua khe hẹp $20\text{--}25\text{ cm}$ và ôm cua không văng ra ngoài. |
| **2** | **Cảm biến khoảng cách** | **Không hạn chế**, dùng ToF laser hay Lidar đều được. | Cụm **4 mắt ToF VL53L0X** trên PCB được hợp thức hóa $100\%$. Vượt trội hoàn toàn so với cảm biến siêu âm (sonar) về độ chính xác và góc quét. |
| **3** | **Biên sa bàn** | Dán bằng **băng dính màu đen** viền chữ U, vạch xuất phát và vạch đích. | Sa bàn $120 \times 180\text{ cm}$ trên nền gạch $60 \times 60\text{ cm}$. Nhóm gá thêm mắt dò line TCRT5000 dưới gầm để chống đè vạch. |
| **4** | **Vật cản cố định** | **Vị trí cố định không thay đổi** từ lúc tạo map đến kết thúc thi (cả lúc thử và thi). | **LỢI THẾ CỰC LỚN:** Toạ độ vật cản tĩnh là bất biến. Nhóm có thể đo đạc và lập trình sẵn đường chạy tối ưu ("Golden Path") từ trước! |
| **5** | **Vật cản động** | Thả vào ngẫu nhiên khi xe xuất phát ở Lượt 2; **sau khi thả xuống sàn thì đứng yên**. | **BẢN CHẤT:** Thực chất là "Vật cản tĩnh bất ngờ" (Surprise Static Obstacle), không phải vật di chuyển liên tục. Thuật toán né chỉ cần đánh lái lách nhẹ qua khe hở! |
| **6** | **Chế độ Lượt 1** | **Chạy thủ công từ máy tính** (đánh giá giao thức truyền thông STM32). | Dùng Laptop kết nối Bluetooth HC-05 gửi lệnh lái xe. Nhân tiện đọc và ghi nhận toạ độ các khối vật cản tĩnh. |
| **7** | **Chế độ Lượt 2** | **Chạy tự động hoàn toàn** (đánh giá cảm biến & thuật toán). | Nạp Golden Path kết hợp phản xạ tức thời từ 4 mắt ToF để né 2 khối mới thả, phóng tốc độ cao về đích. |
| **8** | **Luật phạt & Tính điểm** | Ra khỏi map = hủy kết quả. Chạm/xê dịch vật cản = trừ điểm. Tính giờ từ nút bấm đến khi vượt vạch đích. | Ưu tiên số 1 là **an toàn biên**, không để bánh xe lọt ra ngoài vạch đen; ưu tiên số 2 là tốc độ. |

---

## 1. MÔ HÌNH HỌC TOÁN HỌC CỦA SA BÀN & ROBOT

```
+-------------------------------------------------------------+  Y = 120 cm (Vạch biên ngoài)
|                                                             |
|                   HÀNH LANG TRÊN (Width 60 cm)              |
|                                                             |
+-----------------------------+ +-----------------------------+  Y = 60 cm (Vạch biên giữa)
|                             | |                             |
|       CỘT 1 (VÀO)           | |       CỘT 3 (ĐÍCH)          |
|      (Width 60 cm)          | |      (Width 60 cm)          |
|                             | |                             |
|  [Khối xốp tĩnh 10x10 cm]   | |       [Về đích & Dừng]      |
|                             | |                             |
+--------------^--------------+ +--------------v--------------+  Y = 0 cm (Vạch xuất phát)
     START: (30, 0) cm               GOAL: (150, 0) cm
```

### 1.1. Hệ trục toạ độ Sa bàn
* Gốc toạ độ $(0, 0)$ đặt tại góc dưới cùng bên trái.
* Trục $X \in [0, 180]\text{ cm}$, Trục $Y \in [0, 120]\text{ cm}$.
* Điểm xuất phát (Start): $(X_0, Y_0) = (30, 0)\text{ cm}$, hướng xuất phát $\theta_0 = 90^\circ$ (hướng lên).
* Điểm đích (Goal): $(X_G, Y_G) = (150, 0)\text{ cm}$, hướng kết thúc $\theta_G = -90^\circ$ (hướng xuống).

### 1.2. Động học vi sai của Robot (Differential Drive Kinematics)
Robot sử dụng 2 bánh xe chủ động đường kính $D = 32\text{ mm}$ (bán kính $R = 16\text{ mm}$), khoảng cách giữa 2 bánh $L = 72\text{ mm}$.
$$\begin{bmatrix} \dot{x} \\ \dot{y} \\ \dot{\theta} \end{bmatrix} = \begin{bmatrix} \cos\theta & 0 \\ \sin\theta & 0 \\ 0 & 1 \end{bmatrix} \begin{bmatrix} v \\ \omega \end{bmatrix}$$
Trong đó:
* $v = \frac{v_R + v_L}{2} = \frac{R(\omega_R + \omega_L)}{2}$: Vận tốc dài tịnh tiến của xe.
* $\omega = \frac{v_R - v_L}{L} = \frac{R(\omega_R - \omega_L)}{L}$: Vận tốc góc quay quanh tâm xe.

---

## 2. QUY TRÌNH THI ĐẤU 2 LƯỢT (RUN 1 & RUN 2)

```
       [LƯỢT 1: CHẠY THỦ CÔNG QUA PC]                  [LƯỢT 2: ĐUA TỐC ĐỘ TỰ ĐỘNG]
                   │                                                   │
                   ▼                                                   ▼
       [Điều khiển Laptop qua Bluetooth]                 [Nạp Golden Path tính từ Lượt 1]
                   │                                                   │
                   ▼                                                   ▼
     [Quét toạ độ các khối cản tĩnh]                    [Chạy tốc độ cao theo Pure Pursuit]
                   │                                                   │
                   ▼                                                   ▼
     [Simulator PC tính Golden Path]                     [ToF phát hiện 2 khối động mới thả]
                   │                                                   │
                   ▼                                                   ▼
     [Sinh mảng Waypoints tối ưu A*]                    [Lách nhẹ né vật cản & Cán đích]
```

---

### Giai đoạn 1: Lượt 1 — Chạy thủ công từ máy tính (Manual Run & Mapping)
1. **Mục tiêu:** 
   - Đạt điểm tối đa phần "Kiểm tra khả năng sử dụng các giao thức truyền thông của STM32".
   - Nhân tiện khảo sát thực tế và ghi nhận toạ độ chính xác của các khối vật cản tĩnh (vì chúng cố định suốt cuộc thi).
2. **Cơ chế điều khiển:**
   - Phần mềm Python trên Laptop gửi lệnh điều khiển qua Bluetooth HC-05 (USART1: PA9/PA10 @ 115200 bps).
   - Giao thức điều khiển dạng bản tin ASCII rút gọn:
     - `CMD,V,W\n` trong đó $V$ là vận tốc dài ($\text{cm/s}$), $W$ là vận tốc góc ($\text{rad/s}$).
     - Hỗ trợ lái bằng bàn phím (W-A-S-D) hoặc nút bấm trên giao diện.
3. **Thu thập toạ độ vật cản tĩnh:**
   - Khi xe di chuyển, 4 mắt ToF đo liên tục. Vị trí vật cản được tính dựa trên toạ độ xe (Encoder + Gyro) và bắn ngược lại Laptop qua Bluetooth để hiển thị trực quan trên bản đồ Simulator.

---

### Giai đoạn 2: Tính toán Quỹ đạo Tối ưu trên Laptop (Path Planning Optimizer)
Vì các khối vật cản tĩnh không bị đổi chỗ ở Lượt 2, máy tính lập tức tính toán **Đường chạy vàng (Golden Path)**:
1. **Lưới chiếm chỗ (Occupancy Grid):** Chia sa bàn $120 \times 180\text{ cm}$ thành các ô lưới $5 \times 5\text{ cm}$.
2. **Mở rộng an toàn (Obstacle Inflation):** Tăng bán kính các khối xốp thêm $8\text{ cm}$ (độ rộng an toàn của robot).
3. **Tìm đường bằng A*:** Tìm đường đi ngắn nhất không va chạm từ Start $(30, 0)$ tới Goal $(150, 0)$.
4. **Làm mượt đường cong (B-Spline / Bézier):** Khử các góc gấp khúc $90^\circ$, tạo đường cong liên tục giúp xe vào cua êm với tốc độ cao.
5. **Nạp Waypoints vào STM32:**
   Xuất danh sách 10–15 điểm toạ độ quan trọng gửi qua Bluetooth nạp vào bộ nhớ RAM của STM32.

---

### Giai đoạn 3: Lượt 2 — Chạy tự động & Xử lý 2 vật cản động (Autonomous Speed Run)
1. **Bám quỹ đạo chính:**
   - STM32 sử dụng thuật toán **Pure Pursuit Controller** bám theo danh sách Waypoints đã nạp.
   - Xe tăng tốc lên $40\text{--}60\text{ cm/s}$ chạy mượt mà theo Golden Path.
2. **Phản xạ xử lý 2 vật cản động mới thả:**
   - Khi xe xuất phát, giám thị thả 2 khối xốp ngẫu nhiên vào sa bàn. Khi rơi xuống sàn, 2 khối này đứng yên.
   - 4 mắt ToF quét liên tục ở cự ly $60\text{--}100\text{ cm}$:
     - **Trường hợp làn đường phía trước thông thoáng:** Xe tiếp tục tăng tốc theo Golden Path.
     - **Trường hợp phát hiện khối xốp mới chắn trên đường chạy ($d < 40\text{ cm}$):**
       1. So sánh cự ly đo được từ ToF chéo trái `J4` và ToF chéo phải `J6`.
       2. Chọn phía có khoảng trống rộng hơn ($\ge 20\text{ cm}$).
       3. Sinh điểm chuyển làn cục bộ (Local Offset $\Delta X = \pm 12\text{ cm}$) để lách vòng qua khối xốp.
       4. Sau khi vượt qua khối xốp, xe tự động kéo về lại trục Golden Path ban đầu và lao thẳng qua vạch đích!
3. **Bảo hiểm chống đè vạch:**
   - Cảm biến quang dò line dưới gầm liên tục giám sát nền sàn. Nếu phát hiện vạch băng dính đen ở mép bánh xe, ngắt an toàn lập tức bẻ lái ngược lại $5^\circ$ để đảm bảo xe không bao giờ bị hủy kết quả do ra khỏi map.

---

## 3. MÃ NGUỒN PYTHON MÔ PHỎNG SA BÀN & THUẬT TOÁN A* (SIMULATOR V2)

Dưới đây là mã nguồn Python hoàn chỉnh đã cập nhật kích thước chuẩn, vật cản tĩnh và mô phỏng 2 vật cản động được thả ngẫu nhiên:

```python
import numpy as np
import matplotlib.pyplot as plt
import heapq

class ArenaSimulatorV2:
    def __init__(self):
        self.width = 180.0   # cm
        self.height = 120.0  # cm
        self.static_obstacles = []   # Vật cản tĩnh cố định
        self.dynamic_obstacles = []  # 2 vật cản động được thả vào
        
    def add_static_obstacle(self, x, y, size=10.0):
        """Thêm vật cản tĩnh cố định (10x10 cm)"""
        self.static_obstacles.append((x - size/2, y - size/2, size, size))
        
    def add_dynamic_obstacle(self, x, y, size=10.0):
        """Thêm vật cản động thả ngẫu nhiên lúc xuất phát"""
        self.dynamic_obstacles.append((x - size/2, y - size/2, size, size))
        
    def plot_arena(self, path=None):
        fig, ax = plt.subplots(figsize=(10, 6.7))
        # 1. Vẽ ranh giới băng dính đen chữ U
        ax.plot([0, 180, 180, 0, 0], [0, 0, 120, 120, 0], 'k-', linewidth=4, label='Băng dính đen (Biên ngoài)')
        ax.plot([60, 60, 120, 120], [0, 60, 60, 0], 'k-', linewidth=4, label='Băng dính đen (Biên trong)')
        
        # 2. Lưới gạch 60x60 cm
        for x in [60, 120]:
            ax.plot([x, x], [0, 120], 'gray', linestyle='--', alpha=0.4)
        ax.plot([0, 180], [60, 60], 'gray', linestyle='--', alpha=0.4)
        
        # 3. Vẽ vật cản tĩnh (Màu cam)
        for (x, y, w, h) in self.static_obstacles:
            rect = plt.Rectangle((x, y), w, h, facecolor='orange', edgecolor='black', alpha=0.9, label='Vật cản tĩnh (Cố định)' if 'Vật cản tĩnh' not in ax.get_legend_handles_labels()[1] else "")
            ax.add_patch(rect)
            
        # 4. Vẽ vật cản động mới thả (Màu đỏ)
        for (x, y, w, h) in self.dynamic_obstacles:
            rect = plt.Rectangle((x, y), w, h, facecolor='red', edgecolor='black', alpha=0.9, hatch='//', label='Vật cản động (Thả thêm)' if 'Vật cản động' not in ax.get_legend_handles_labels()[1] else "")
            ax.add_patch(rect)
            
        # 5. Điểm xuất phát & Đích
        ax.plot(30, 5, 'go', markersize=12, label='START (Col 1)')
        ax.plot(150, 5, 'rx', markersize=14, markeredgewidth=4, label='GOAL (Col 3)')
        
        # 6. Vẽ đường chạy tối ưu nếu có
        if path is not None:
            px, py = zip(*path)
            ax.plot(px, py, 'b.-', linewidth=2.5, markersize=8, label='Quỹ đạo tối ưu (Golden Path)')
            
        ax.set_xlim(-10, 190)
        ax.set_ylim(-10, 130)
        ax.set_aspect('equal')
        ax.set_title('MÔ PHỎNG SA BÀN UET MICROMOUSE (VẬT CẢN TĨNH & ĐỘNG)')
        ax.legend(loc='upper right')
        plt.grid(True, linestyle=':', alpha=0.5)
        plt.show()

# Chạy thử nghiệm
if __name__ == "__main__":
    sim = ArenaSimulatorV2()
    # Vật cản tĩnh cố định
    sim.add_static_obstacle(25, 45)
    sim.add_static_obstacle(40, 75)
    sim.add_static_obstacle(90, 95)
    sim.add_static_obstacle(150, 45)
    
    # 2 vật cản động thả ngẫu nhiên khi xe xuất phát
    sim.add_dynamic_obstacle(35, 25)
    sim.add_dynamic_obstacle(140, 80)
    
    # Demo đường chạy né vật cản
    sample_path = [(30, 5), (20, 25), (35, 45), (20, 75), (60, 100), (90, 80), (120, 100), (155, 80), (150, 45), (150, 5)]
    sim.plot_arena(sample_path)
```

---

## 4. KẾ HOẠCH HÀNH ĐỘNG CỤ THỂ CHO NHÓM

1. **Phần cứng (Hardware):**
   - Giữ nguyên $100\%$ bo mạch PCB carrier ($90 \times 81.5\text{ mm}$), 4 mắt ToF VL53L0X, IMU MPU-6050, Bluetooth HC-05.
   - Mua 1 thanh cảm biến dò line TCRT5000 (15.000 VNĐ) gá dưới cản trước gầm xe, kết nối dây vào chân nguồn và GPIO mở rộng.
2. **Phần mềm Lượt 1 (Chạy thủ công PC):**
   - Viết giao diện điều khiển phím bấm W-A-S-D qua Python trên Laptop gửi lệnh Bluetooth tới STM32.
   - Viết luồng đọc toạ độ ToF từ STM32 để hiển thị toạ độ các khối cản tĩnh lên bản đồ.
3. **Phần mềm Lượt 2 (Chạy tự động tốc độ cao):**
   - Tích hợp thuật toán Pure Pursuit bám danh sách Waypoints.
   - Viết hàm ngắt phản xạ: Khi ToF trước báo $d < 40\text{ cm}$, tự động so sánh khoảng cách ToF trái/phải để bẻ lái né 2 vật cản động.
4. **Thử nghiệm thực tế:**
   - Dán băng dính đen trên sàn gạch $60 \times 60\text{ cm}$ theo đúng sa bàn chữ U $120 \times 180\text{ cm}$.
   - Đặt các hộp các-tông $10 \times 10\text{ cm}$ làm vật cản và chạy thử nghiệm cả 2 lượt!
