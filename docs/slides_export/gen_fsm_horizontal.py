# -*- coding: utf-8 -*-
"""
Vẽ Sơ đồ Máy trạng thái FSM Micromouse theo chiều ngang chuẩn 16:9 cho Canva.
Phân bố 4 giai đoạn từ Trái sang Phải (Horizontal Pipeline), không bị hẹp dọc.
"""

import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, FancyArrowPatch
import numpy as np

plt.rcParams['font.family'] = 'serif'
plt.rcParams['font.serif'] = ['Times New Roman', 'DejaVu Serif']

fig = plt.figure(figsize=(16, 9), dpi=300, facecolor='#ffffff')
ax = fig.add_axes([0.02, 0.04, 0.96, 0.92])
ax.set_xlim(0, 100)
ax.set_ylim(0, 100)
ax.axis('off')

# Tiêu đề
ax.text(50, 96, "MÁY TRẠNG THÁI TOÀN CỤC HỆ THỐNG (SYSTEM FINITE STATE MACHINE)",
        fontsize=15.5, fontweight='bold', ha='center', va='center', color='#0f172a')
ax.text(50, 92.5, "Chu trình điều khiển phân tầng: Khởi động -> Cân chỉnh -> Chờ lệnh -> Vận hành thi đấu -> An toàn",
        fontsize=10, style='italic', ha='center', va='center', color='#475569')
ax.plot([4, 96], [90, 90], color='#cbd5e1', lw=1.2)

def draw_stage(x, y, w, h, title, bg_col, border_col):
    box = FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.5,rounding_size=1.2",
                         facecolor=bg_col, edgecolor=border_col, linestyle='--', linewidth=1.2, zorder=1)
    ax.add_patch(box)
    ax.text(x + w/2, y + h - 2.5, title, fontsize=9.5, fontweight='bold',
            color=border_col, ha='center', va='center', zorder=2)

def draw_card(x, y, w, h, title, items, head_col, border_col, bg_col='#ffffff'):
    card = FancyBboxPatch((x, y), w, h, boxstyle="square,pad=0",
                          facecolor=bg_col, edgecolor=border_col, linewidth=1.3, zorder=3)
    ax.add_patch(card)
    hdr_h = 4.2
    hdr = FancyBboxPatch((x, y + h - hdr_h), w, hdr_h, boxstyle="square,pad=0",
                         facecolor=head_col, edgecolor=border_col, linewidth=1.3, zorder=4)
    ax.add_patch(hdr)
    ax.text(x + w/2, y + h - hdr_h/2, title, fontsize=8.8, fontweight='bold',
            color='#ffffff', ha='center', va='center', zorder=5)
    
    y_t = y + h - hdr_h - 2.0
    for it in items:
        ax.text(x + 1.0, y_t, it, fontsize=7.8, va='top', ha='left', color='#1e293b', zorder=5)
        y_t -= 3.0

# Giai đoạn 1: Khởi động (x: 4 -> 25)
draw_stage(4, 8, 21, 78, "1. KHỞI ĐỘNG & CÂN CHỈNH", "#f8fafc", "#64748b")
draw_card(5.5, 52, 18, 28, "SYSTEM_INIT", [
    "• Cấp nguồn Pin LiPo 7.4 V",
    "• Setup Clock 100 MHz (PLL)",
    "• Init GPIO, TIM2 (PWM 20k)",
    "• Init TIM3/4 (Encoder x4)",
    "• Init I2C1 (400k) & UART1"
], "#334155", "#1e293b")

draw_card(5.5, 12, 18, 30, "CALIBRATION", [
    "• Cân chỉnh Gyro Z MPU6050",
    "  (Lấy 500 mẫu tĩnh trừ trôi)",
    "• Kích XSHUT gán địa chỉ 4 ToF",
    "  (0x30, 0x31, 0x32, 0x33)",
    "• Quét lấy mẫu ADC sàn",
    "  (Ngưỡng trắng/đen: ~1800)"
], "#0284c7", "#0369a1")

# Mũi tên Init -> Calib
ax.annotate('', xy=(14.5, 42), xytext=(14.5, 52),
            arrowprops=dict(arrowstyle='-|>', color='#0369a1', lw=1.8, mutation_scale=12))
ax.text(14.5, 47, "Phần cứng OK", fontsize=7.5, color='#0369a1', fontweight='bold', ha='center',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#0369a1', lw=0.6))

# Giai đoạn 2: Chờ lệnh Standby (x: 27 -> 44)
draw_stage(27, 8, 17, 78, "2. CHẾ ĐỘ CHỜ (STANDBY)", "#f0f9ff", "#0284c7")
draw_card(28.5, 26, 14, 40, "STANDBY LOOP", [
    "• LED_STATUS chớp 1 Hz",
    "• Đọc nút BTN_START (PA15)",
    "• Đọc nút BTN_MODE (PB5)",
    "• Đo pin ADC1_IN4 (PA4)",
    "  (Báo động nếu < 6.6V)",
    "",
    "• Chờ người điều khiển",
    "  bấm nút chọn Mode",
    "• Start Delay: 300 ms"
], "#0284c7", "#0369a1")

# Mũi tên Calib -> Standby
ax.annotate('', xy=(28.5, 46), xytext=(23.5, 27),
            arrowprops=dict(arrowstyle='-|>', color='#0284c7', lw=1.8,
                            connectionstyle="arc3,rad=-0.15", mutation_scale=12))
ax.text(26, 38, "Sẵn sàng", fontsize=7.5, color='#0284c7', fontweight='bold', ha='center',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#0284c7', lw=0.6))

# Giai đoạn 3: Vận hành thi đấu (x: 46 -> 73)
draw_stage(46, 8, 27, 78, "3. VẬN HÀNH THI ĐẤU", "#f0fdf4", "#16a34a")
draw_card(48, 48, 23, 32, "RUN 1: QUÉT BẢN ĐỒ (3 PHÚT)", [
    "• Điều khiển thủ công qua Bluetooth HM-10",
    "• Vận tốc quét an toàn: v = 20 cm/s",
    "• Thu thập cự ly ToF ghi nhận vật cản",
    "• Dựng bản đồ lưới sa bàn (Grid Map)",
    "• Tính toán đường đi tối ưu (Golden Path)"
], "#d97706", "#b45309")

draw_card(48, 12, 23, 32, "RUN 2: TỰ HÀNH TỐC ĐỘ (4 PHÚT)", [
    "• Nạp quỹ đạo ngắn nhất qua 17 vật cản tĩnh",
    "• Vận tốc hành trình: v = 28 cm/s (Max 84 cm/s)",
    "• Thuật toán bám quỹ đạo Pure Pursuit (Ld: 7.5..12cm)",
    "• Cân tâm thành vách ToF ±45° (Re-alignment)",
    "• Quét vật cản ngẫu nhiên ToF ±10° -> Chuyển hướng"
], "#16a34a", "#15803d")

# Mũi tên Standby -> Run 1 & Run 2
ax.annotate('', xy=(48, 64), xytext=(42.5, 52),
            arrowprops=dict(arrowstyle='-|>', color='#d97706', lw=1.8,
                            connectionstyle="arc3,rad=0.1", mutation_scale=12))
ax.text(45, 60, "Mode 1", fontsize=7.5, color='#d97706', fontweight='bold', ha='center',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#d97706', lw=0.6))

ax.annotate('', xy=(48, 28), xytext=(42.5, 40),
            arrowprops=dict(arrowstyle='-|>', color='#16a34a', lw=1.8,
                            connectionstyle="arc3,rad=-0.1", mutation_scale=12))
ax.text(45, 33, "Mode 2", fontsize=7.5, color='#16a34a', fontweight='bold', ha='center',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#16a34a', lw=0.6))

# Giai đoạn 4: An toàn & Đích (x: 75 -> 96)
draw_stage(75, 8, 21, 78, "4. KẾT THÚC / PHÒNG VỆ", "#fef2f2", "#dc2626")
draw_card(76.5, 50, 18, 30, "GOAL_REACHED (VỀ ĐÍCH)", [
    "• Cảm biến ToF/Line nhận diện ô đích",
    "• Hãm dừng xe tại tâm ô đích",
    "• Gửi Telemetry báo hoàn thành run",
    "• Bật còi / LED hoàn thành",
    "• Ghi nhận thời gian (t) tính điểm tốc độ"
], "#15803d", "#166534")

draw_card(76.5, 12, 18, 32, "SAFETY_HALT (BẢO VỆ)", [
    "• Kích hoạt khi:",
    "  - Chớm vạch đen biên (ITR1502)",
    "  - Vật cản cự ly gần (ToF < Halt_Dist)",
    "  - Xe bị nhấc bổng (Tilt > 35°)",
    "• Phanh gấp 80 ms (Slow Decay)",
    "• Lùi xe có kiểm soát 2 cm",
    "• Khóa động cơ, chờ can thiệp"
], "#b91c1c", "#991b1b")

# Mũi tên Run 2 -> Goal
ax.annotate('', xy=(76.5, 65), xytext=(71, 28),
            arrowprops=dict(arrowstyle='-|>', color='#15803d', lw=2.0,
                            connectionstyle="arc3,rad=-0.25", mutation_scale=12))
ax.text(73.5, 52, "Tới đích", fontsize=7.5, color='#15803d', fontweight='bold', ha='center',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#15803d', lw=0.6))

# Mũi tên Run 2 / Run 1 -> Safety
ax.annotate('', xy=(76.5, 28), xytext=(71, 22),
            arrowprops=dict(arrowstyle='-|>', color='#b91c1c', lw=2.0, mutation_scale=12))
ax.text(73.8, 26, "Sự cố", fontsize=7.5, color='#b91c1c', fontweight='bold', ha='center',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#b91c1c', lw=0.6))

# Mũi tên Safety -> Standby hồi phục
ax.annotate('', xy=(35.5, 26), xytext=(85.5, 12),
            arrowprops=dict(arrowstyle='-|>', color='#64748b', lw=1.5, linestyle=':',
                            connectionstyle="arc3,rad=-0.18", mutation_scale=10))
ax.text(60, 5.0, "Đặt lại vị trí xuất phát / Xóa cờ lỗi", fontsize=7.5, color='#64748b', fontweight='bold', ha='center',
        bbox=dict(boxstyle='round,pad=0.15', facecolor='#ffffff', edgecolor='#64748b', lw=0.6))

out_p = r"d:\Project\Mircomouse\docs\slides_export\slide_fsm_horizontal.png"
plt.savefig(out_p, dpi=300, facecolor='#ffffff')
plt.close()
print("Saved:", out_p)
