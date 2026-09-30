# CHIẾN LƯỢC MÔ PHỎNG SA BÀN (MAP SIMULATOR) & TỐI ƯU QUỸ ĐẠO (PATH PLANNING)
## Hướng Dẫn Kỹ Thuật Đạt Điểm Tuyệt Đối Cuộc Thi UET Micromouse

> **Dự án:** UET Micromouse  
> **Tài liệu:** `docs/SIMULATOR_AND_PATH_PLANNING_STRATEGY.md`  
> **Mục tiêu:** Giải quyết bài toán sa bàn $120 \times 180\text{ cm}$ vạch băng dính + xốp ngẫu nhiên $10\text{ cm}$  
> **Phương pháp:** Kết hợp mô phỏng trước trên PC + Thuật toán bám quỹ đạo thời gian thực trên STM32  

---

## 1. MÔ HÌNH HỌC TOÁN HỌC CỦA SA BÀN & ROBOT

```
+-------------------------------------------------------------+  Y = 120 cm (Vạch ngoài)
|                                                             |
|                   HÀNH LANG TRÊN (Width 60 cm)              |
|                                                             |
+-----------------------------+ +-----------------------------+  Y = 60 cm (Vạch giữa)
|                             | |                             |
|       CỘT 1 (VÀO)           | |       CỘT 3 (ĐÍCH)          |
|      (Width 60 cm)          | |      (Width 60 cm)          |
|                             | |                             |
|  [Khối xốp 10x10x10 cm]     | |       [Về đích & Dừng]      |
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

## 2. QUY TRÌNH THỰC HIỆN "CHEAT" BẰNG HỆ THỐNG KÉP (RUN 1 & RUN 2)

```
       [RUN 1: QUÉT & LẬP BẢN ĐỒ]                      [RUN 2: TỐI ƯU & CHẠY TỐC ĐỘ CAO]
                  │                                                   │
                  ▼                                                   ▼
     [Xe chạy chậm dò đường chữ U]                      [Xe nhận bảng Waypoints tối ưu]
                  │                                                   │
                  ▼                                                   ▼
[4 ToF quét góc & cự ly khối xốp 10cm]                  [Bộ điều khiển Pure Pursuit / Stanley]
                  │                                                   │
                  ▼                                                   ▼
 [Bắn toạ độ vật cản qua Bluetooth]                     [Đua tốc độ mượt mà về đích (Goal)]
                  │                                                   │
                  ▼                                                   ▼
[Simulator trên Laptop dựng Grid Map & A*]              [Vượt chướng ngại vật chuẩn xác 100%]
```

---

### Giai đoạn 1: Lượt chạy quét bản đồ (Run 1 - Mapping)
1. **Chiến thuật di chuyển an toàn:**
   * Xe di chuyển với tốc độ vừa phải ($v \approx 15\text{--}20\text{ cm/s}$) dọc theo trục tim đường chữ U: đi lên ở $X = 30$, rẽ sang phải ở $Y = 90$, và đi xuống ở $X = 150$.
   * Thanh cảm biến TCRT5000 gầm xe luôn kích hoạt chế độ "bảo vệ biên": Nếu mũi xe lệch chạm vạch băng dính viền gạch, xe tự động giật lùi và xoay góc để không bao giờ vượt ra ngoài vạch.
2. **Thu thập toạ độ khối xốp:**
   * 4 mắt ToF đo liên tục cự ly $d_i$ kết hợp góc đặt cảm biến $\alpha_i$ và toạ độ xe $(x, y, \theta)$ tính từ Encoder:
     $$x_{obs} = x + d_i \cos(\theta + \alpha_i)$$
     $$y_{obs} = y + d_i \sin(\theta + \alpha_i)$$
   * Khi phát hiện vật cản có cự ly $\le 40\text{ cm}$, STM32 đóng gói chuỗi toạ độ ngắn gọn gửi qua Bluetooth HC-05 về Laptop:
     `$OBS,X,Y*CHECKSUM\n`

---

### Giai đoạn 2: Tính toán Quỹ đạo Tối ưu trên Laptop (Path Planning Optimizer)
Ngay khi nhận được danh sách vật cản từ Run 1, phần mềm Python Simulator trên máy tính lập tức giải bài toán tìm đường:
1. **Lưới chiếm chỗ (Occupancy Grid):** Chia sa bàn $120 \times 180\text{ cm}$ thành các ô lưới độ phân giải $5 \times 5\text{ cm}$.
2. **Mở rộng vật cản (Obstacle Inflation):** Tăng bán kính các khối xốp thêm $8\text{ cm}$ (bán kính an toàn của robot) để đảm bảo robot không thể quệt mép vào xốp.
3. **Thuật toán A* / Theta*:** Tìm đường đi ngắn nhất không va chạm từ Start $(30, 0)$ tới Goal $(150, 0)$.
4. **Làm mượt quỹ đạo (B-Spline / Bézier Smoothing):** Biến đổi đường gấp khúc của A* thành đường cong mượt mà, liên tục về độ cong ($\kappa$), giúp xe vào cua êm không bị giật.
5. **Sinh bảng Waypoints nạp vào STM32:**
   Xuất ra mảng toạ độ tinh gọn gồm 10–15 điểm kiểm soát:
   `const Waypoint_t path[] = {{30, 10}, {35, 45}, {25, 80}, {60, 95}, {120, 95}, {150, 70}, {150, 10}};`

---

### Giai đoạn 3: Lượt chạy chính thức (Run 2 - Speed Execution)
* Nạp bảng Waypoints vào STM32 (qua Bluetooth hoặc nạp nhanh qua USB).
* Vi điều khiển STM32 thực thi thuật toán bám quỹ đạo **Pure Pursuit Controller**:
  * Tìm điểm mục tiêu trên đường cong (Lookahead Point $P_{target}$) cách xe một khoảng $L_{look} \approx 15\text{ cm}$.
  * Tính toán góc bẻ lái $\omega$ tối ưu:
    $$\omega = \frac{2v \sin\alpha}{L_{look}}$$
  * Động cơ N20 tăng tốc tối đa ($v \approx 40\text{--}60\text{ cm/s}$), lướt qua các khe xốp một cách hoàn hảo và về đích với thời gian ngắn nhất!

---

## 3. KHUNG CODE PYTHON MÔ PHỎNG SA BÀN (MAP SIMULATOR PROTOTYPE)

Dưới đây là mã nguồn Python mẫu để nhóm có thể chạy thử nghiệm mô phỏng ngay trên máy tính:

```python
import numpy as np
import matplotlib.pyplot as plt

class ArenaSimulator:
    def __init__(self):
        self.width = 180.0   # cm
        self.height = 120.0  # cm
        self.obstacles = []  # List of (x, y, w, h)
        
    def add_obstacle(self, x, y, size=10.0):
        """Thêm khối xốp 10x10 cm"""
        self.obstacles.append((x - size/2, y - size/2, size, size))
        
    def plot_arena(self):
        fig, ax = plt.subplots(figsize=(10, 6.7))
        # 1. Vẽ ranh giới sa bàn (đường băng dính)
        ax.plot([0, 180, 180, 0, 0], [0, 0, 120, 120, 0], 'b-', linewidth=3, label='Băng dính ngoài')
        ax.plot([60, 60, 120, 120], [0, 60, 60, 0], 'r-', linewidth=3, label='Băng dính chữ U trong')
        
        # 2. Vẽ lưới gạch 60x60 cm
        for x in [60, 120]:
            ax.plot([x, x], [0, 120], 'k--', alpha=0.3)
        ax.plot([0, 180], [60, 60], 'k--', alpha=0.3)
        
        # 3. Vẽ khối xốp 10x10 cm
        for (x, y, w, h) in self.obstacles:
            rect = plt.Rectangle((x, y), w, h, facecolor='orange', edgecolor='black', alpha=0.8)
            ax.add_patch(rect)
            
        ax.plot(30, 5, 'go', markersize=10, label='START (Col 1)')
        ax.plot(150, 5, 'rx', markersize=12, markeredgewidth=3, label='GOAL (Col 3)')
        
        ax.set_xlim(-10, 190)
        ax.set_ylim(-10, 130)
        ax.set_aspect('equal')
        ax.set_title('MÔ PHỎNG SA BÀN UET MICROMOUSE (120 x 180 cm)')
        ax.legend(loc='upper right')
        plt.grid(True, linestyle=':', alpha=0.5)
        plt.show()

# Khởi tạo và chạy thử
if __name__ == "__main__":
    sim = ArenaSimulator()
    # Demo các khối xốp theo ảnh đề thi
    sim.add_obstacle(25, 45)
    sim.add_obstacle(40, 60)
    sim.add_obstacle(20, 80)
    sim.add_obstacle(55, 30)
    sim.add_obstacle(55, 75)
    sim.plot_arena()
```

---

## 4. KẾ HOẠCH HÀNH ĐỘNG CỤ THỂ CHO NHÓM

1. **Chuẩn bị ngày 02/10 (Thứ 6):** Nộp 6 câu hỏi cho thầy Quang, theo dõi kết quả giải đáp.
2. **Ngày 03/10 (Thứ 7):**
   * Mua module dò line TCRT5000 + Bluetooth HC-05 (tổng ~60k).
   * Lắp gá thanh dò line vào mũi trước của robot hiện có.
3. **Ngày 04/10 – 06/10 (Chủ nhật – Thứ 3):**
   * Hoàn thiện code thuật toán A* và tích hợp nhận dữ liệu Bluetooth trên máy tính.
   * Viết code điều khiển Pure Pursuit bám quỹ đạo trên STM32.
   * Dán băng dính trên nền gạch ký túc xá / phòng trọ / giảng đường và test xe thực tế!
