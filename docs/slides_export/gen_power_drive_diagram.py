# -*- coding: utf-8 -*-
"""
Sơ đồ khối kiến trúc phần cứng: Khối Nguồn Cách Ly & Hệ Thống Truyền Động (Nhóm 16).
Dạng sơ đồ khối trực quan (Block Diagram), chuẩn 16:9 (4800 x 2700 px tại 300 DPI).
Font Times New Roman, thuật ngữ kỹ thuật nhúng chuẩn hóa, không chứa văn bản dài.
"""

import matplotlib.pyplot as plt
import matplotlib.patches as patches
from matplotlib.patches import FancyBboxPatch, FancyArrowPatch, Rectangle, Circle
import numpy as np

# Thiết lập font Times New Roman
plt.rcParams['font.family'] = 'serif'
plt.rcParams['font.serif'] = ['Times New Roman', 'DejaVu Serif']

# Khởi tạo khung hình chuẩn 16:9
fig = plt.figure(figsize=(16, 9), dpi=300, facecolor='#ffffff')
ax = fig.add_axes([0.02, 0.03, 0.96, 0.93])
ax.set_xlim(0, 100)
ax.set_ylim(0, 100)
ax.axis('off')

# -------------------------------------------------------------
# 1. TIÊU ĐỀ SLIDE
# -------------------------------------------------------------
ax.text(50, 96.5, "KIẾN TRÚC PHẦN CỨNG: HỆ THỐNG NGUỒN CÁCH LY & TRUYỀN ĐỘNG",
        fontsize=16, fontweight='bold', ha='center', va='center', color='#0f172a')
ax.text(50, 93.5, "Sơ đồ phân tách miền năng lượng (Power Domain Isolation) & Triệt tiêu nhiễu điện từ (EMI)",
        fontsize=10.5, style='italic', ha='center', va='center', color='#475569')

# Đường kẻ phân cách tiêu đề
ax.plot([4, 96], [91.5, 91.5], color='#cbd5e1', lw=1.2)

# Hàm vẽ hộp khối chức năng (Block)
def draw_block(x, y, w, h, title, items, header_bg='#1e293b', border_col='#0f172a', body_bg='#ffffff', title_color='#ffffff'):
    # Hộp nền thân
    box = FancyBboxPatch((x, y), w, h, boxstyle="square,pad=0",
                         facecolor=body_bg, edgecolor=border_col, linewidth=1.4, zorder=3)
    ax.add_patch(box)
    
    # Header bar
    h_height = h * 0.28
    hdr = FancyBboxPatch((x, y + h - h_height), w, h_height, boxstyle="square,pad=0",
                         facecolor=header_bg, edgecolor=border_col, linewidth=1.4, zorder=4)
    ax.add_patch(hdr)
    
    # Tiêu đề
    ax.text(x + w/2, y + h - h_height/2, title, fontsize=9.5, fontweight='bold',
            ha='center', va='center', color=title_color, zorder=5)
    
    # Nội dung items
    y_text = y + h - h_height - 1.8
    for item in items:
        ax.text(x + 1.2, y_text, item, fontsize=8.2, va='top', ha='left', color='#1e293b', zorder=5)
        y_text -= 3.1

# -------------------------------------------------------------
# 2. KHỐI NGUỒN ĐẦU VÀO & BẢO VỆ (INPUT STAGE - X: 4 -> 24)
# -------------------------------------------------------------
# Khung bao vùng nguồn vào
zone_input = FancyBboxPatch((3.5, 12), 22, 76, boxstyle="round,pad=0.8,rounding_size=1.5",
                           facecolor='#f8fafc', edgecolor='#94a3b8', linestyle='--', linewidth=1.2, zorder=1)
ax.add_patch(zone_input)
ax.text(14.5, 85.5, "NGUỒN PIN & BẢO VỆ", fontsize=10, fontweight='bold', color='#475569', ha='center')

# Khối 1: Pin LiPo
draw_block(5.5, 62, 18, 19, "PIN LiPo 2S (7.4V)", [
    "• Điện áp: 7.4 V (Full 8.4 V)",
    "• Dung lượng: 1000 mAh (25C)",
    "• Dòng xả liên tục: tới 25 A",
    "• Jack cắm: JST-XH 2.54mm"
], header_bg='#b91c1c', border_col='#991b1b')

# Mũi tên từ Pin xuống P-MOSFET
ax.annotate('', xy=(14.5, 52), xytext=(14.5, 62),
            arrowprops=dict(arrowstyle='-|>', color='#b91c1c', lw=2.2, mutation_scale=14))
ax.text(15.2, 57, "Vbat_raw", fontsize=8.2, color='#b91c1c', fontweight='bold', va='center')

# Khối 2: Bảo vệ phân cực ngược P-MOSFET
draw_block(5.5, 27, 18, 25, "BẢO VỆ NGƯỢC CỰC", [
    "• Khóa P-MOSFET AO3401A",
    "• Vds = -30 V | Id = -4.0 A",
    "• Rds(on) = 44 mΩ (@ 4.5V)",
    "• Sụt áp: ΔV ≈ 44 mV @ 1A",
    "• Tổn hao cực nhỏ: ~44 mW",
    "  (Thay thế Schottky 450mW)"
], header_bg='#047857', border_col='#065f46')

# Chân đo điện áp pin ra PA4
ax.plot([23.5, 28, 28], [35, 35, 20], color='#0284c7', lw=1.5, linestyle=':')
ax.annotate('', xy=(28, 17), xytext=(28, 20),
            arrowprops=dict(arrowstyle='-|>', color='#0284c7', lw=1.5, mutation_scale=10))
ax.text(28, 15.5, "Cầu phân áp (100k/33k)\n-> ADC1_IN4 (PA4)", fontsize=7.5,
        ha='center', va='top', color='#0369a1', fontweight='bold')

# -------------------------------------------------------------
# 3. ĐIỂM RẼ NHÁNH NGUỒN CHÍNH (Vbat = 7.4V)
# -------------------------------------------------------------
# Mũi tên từ P-MOSFET ra điểm rẽ nhánh
ax.plot([14.5, 14.5, 30], [27, 24, 24], color='#b91c1c', lw=2.5)
ax.plot([30, 30], [24, 72], color='#b91c1c', lw=2.5)
ax.plot([30, 36], [72, 72], color='#b91c1c', lw=2.5)
ax.annotate('', xy=(37, 72), xytext=(34, 72),
            arrowprops=dict(arrowstyle='-|>', color='#b91c1c', lw=2.5, mutation_scale=14))
ax.text(32, 74.5, "MIỀN ĐỘNG LỰC: Vbat (7.4V - 8.4V)", fontsize=8.8, fontweight='bold', color='#b91c1c')

ax.plot([30, 36], [24, 24], color='#0284c7', lw=2.5)
ax.annotate('', xy=(37, 24), xytext=(34, 24),
            arrowprops=dict(arrowstyle='-|>', color='#0284c7', lw=2.5, mutation_scale=14))
ax.text(32, 21.5, "MIỀN SỐ LOGIC: Vbat -> Buck 5V", fontsize=8.8, fontweight='bold', color='#0284c7')

# Điểm chia nguồn (Power Split Node)
ax.plot(30, 24, marker='o', markersize=7, color='#b91c1c', zorder=10)

# -------------------------------------------------------------
# 4. NHÁNH TRÊN: MIỀN ĐỘNG LỰC CÔNG SUẤT (ACTUATION DOMAIN)
# -------------------------------------------------------------
zone_power = FancyBboxPatch((35, 48), 62, 40, boxstyle="round,pad=0.8,rounding_size=1.5",
                            facecolor='#fff1f2', edgecolor='#f43f5e', linestyle='--', linewidth=1.2, zorder=1)
ax.add_patch(zone_power)
ax.text(66, 85.5, "MIỀN NGUỒN ĐỘNG LỰC (DÒNG TẢI CAO — CÁCH LY NHIỄU SỐ)",
        fontsize=10, fontweight='bold', color='#be123c', ha='center')

# Khối 3: Driver Cầu H DRV8833
draw_block(37.5, 52, 24, 30, "DRIVER CẦU H DRV8833", [
    "• Cấu trúc: Dual H-Bridge MOSFET",
    "• Rds(on) = 360 mΩ (Cầu cao+thấp)",
    "• Dòng định mức: 1.5 A RMS / kênh",
    "• Tụ lọc VM: 100 µF Low-ESR // 100 nF",
    "  (Dập xung gai ngược Back-EMF)",
    "• Tần số PWM: 20 kHz (TIM2 CH1-4)",
    "• Chế độ: Slow Decay (phanh tích cực)",
    "• Bảo vệ quá dòng / quá nhiệt nội bộ"
], header_bg='#be123c', border_col='#9f1239')

# Mũi tên từ Driver sang Động cơ
ax.annotate('', xy=(67.5, 68), xytext=(61.5, 68),
            arrowprops=dict(arrowstyle='-|>', color='#be123c', lw=2.2, mutation_scale=14))
ax.text(64.5, 70, "Motor L/R\nDrive", fontsize=8.0, fontweight='bold', color='#be123c', ha='center')

# Khối 4: 2x Động cơ N20 & Bánh xe
draw_block(67.5, 52, 27, 30, "2x ĐỘNG CƠ N20 & ENCODER", [
    "• Động cơ N20 6V / 500 RPM (1:30)",
    "• Tụ gốm 100 nF dập tia lửa chổi than",
    "• Bánh xe cao su: Ø32 mm (r = 1.6 cm)",
    "• Vận tốc cực đại: 83.8 cm/s @ 6V",
    "• Vận tốc hành trình: 28 cm/s",
    "• Encoder Hall 7 xung/vòng (x4 = 840)",
    "• Độ phân giải: 0.12 mm / xung",
    "• Tín hiệu xung phản hồi về TIM3 / TIM4"
], header_bg='#1e293b', border_col='#0f172a')

# -------------------------------------------------------------
# 5. NHÁNH DƯỚI: MIỀN SỐ & CẢM BIẾN CÁCH LY (LOGIC DOMAIN)
# -------------------------------------------------------------
zone_logic = FancyBboxPatch((35, 5), 62, 40, boxstyle="round,pad=0.8,rounding_size=1.5",
                            facecolor='#f0fdf4', edgecolor='#22c55e', linestyle='--', linewidth=1.2, zorder=1)
ax.add_patch(zone_logic)
ax.text(66, 42.5, "MIỀN NGUỒN SỐ LOGIC (ĐIỆN ÁP SIÊU PHẲNG — CHỐNG BROWN-OUT)",
        fontsize=10, fontweight='bold', color='#15803d', ha='center')

# Khối 5: Buck MP1584EN
draw_block(37.5, 10, 22, 29, "BUCK DC-DC MP1584EN", [
    "• Điện áp vào: 7.4 V - 8.4 V",
    "• Điện áp ra: 5.0 V / 3 A",
    "• Tần số đóng ngắt: 1.5 MHz",
    "• Hiệu suất chuyển đổi: ~92%",
    "• Cuộn cảm lọc: 4.7 µH",
    "• Tụ lọc ngõ ra: 22 µF Tantalum",
    "  (Triệt tiêu độ gợn áp ripple)"
], header_bg='#047857', border_col='#065f46')

# Mũi tên từ Buck sang LDO 3.3V
ax.annotate('', xy=(64.5, 24), xytext=(59.5, 24),
            arrowprops=dict(arrowstyle='-|>', color='#047857', lw=2.2, mutation_scale=14))
ax.text(62, 26, "+5.0V\n(3A)", fontsize=8.0, fontweight='bold', color='#047857', ha='center')

# Khối 6: LDO 3.3V Onboard Black Pill
draw_block(64.5, 10, 15, 29, "LDO 3.3V ONBOARD", [
    "• IC: RT9193 / ME6211",
    "• Ngõ vào: 5.0 V",
    "• Ngõ ra: 3.3 V / 500 mA",
    "• Sụt áp cực thấp (LDO)",
    "• Lọc nhiễu cao tần PSRR",
    "• Rail 3.3V cấp MCU & sensor"
], header_bg='#0369a1', border_col='#075985')

# Mũi tên từ LDO sang Tải tiêu thụ
ax.annotate('', xy=(84, 24), xytext=(79.5, 24),
            arrowprops=dict(arrowstyle='-|>', color='#0369a1', lw=2.2, mutation_scale=14))
ax.text(81.8, 26, "+3.3V\n(Ổn định)", fontsize=8.0, fontweight='bold', color='#0369a1', ha='center')

# Khối 7: Danh sách tải logic
draw_block(84, 8, 12, 33, "TẢI TIÊU THỤ 3.3V", [
    "• STM32F411 MCU",
    "  (100 MHz Cortex-M4F)",
    "• 4x ToF VL53L0X",
    "  (I2C1 400 kHz)",
    "• IMU MPU-6050",
    "  (Gyro / Accel)",
    "• 2x Line ITR1502",
    "  (ADC1 2.4 MSPS)",
    "• Bluetooth HC-05"
], header_bg='#1e293b', border_col='#0f172a')

# -------------------------------------------------------------
# 6. ĐƯỜNG LIÊN LẠC TÍN HIỆU GIỮA MCU VÀ CÔNG SUẤT (Control Loop)
# -------------------------------------------------------------
# Tín hiệu PWM từ MCU lên Driver
ax.annotate('', xy=(44, 52), xytext=(88, 41),
            arrowprops=dict(arrowstyle='-|>', color='#d97706', lw=1.8, linestyle='-.',
                            connectionstyle="arc3,rad=-0.25", mutation_scale=12))
ax.text(64, 46.5, "Tín hiệu PWM 20 kHz (TIM2 CH1-4) & nSLEEP (PA5)",
        fontsize=8.2, fontweight='bold', color='#b45309', ha='center',
        bbox=dict(boxstyle='round,pad=0.2', facecolor='#fef3c7', edgecolor='#f59e0b', lw=0.8))

# -------------------------------------------------------------
# 7. KHUNG NGUYÊN LÝ MASS CHUNG (STAR GROUNDING)
# -------------------------------------------------------------
gnd_box = FancyBboxPatch((3.5, 3), 93.5, 4.0, boxstyle="square,pad=0",
                         facecolor='#f8fafc', edgecolor='#64748b', linewidth=1.0, zorder=2)
ax.add_patch(gnd_box)
ax.text(50, 5.0,
        "NGUYÊN LÝ STAR-GROUNDING: Phân tách mặt mass công suất (Power GND) và mass tín hiệu (Logic GND) riêng biệt trên 2 phân vùng PCB, "
        "chỉ nối chung tại 1 điểm duy nhất ở cực âm Pin LiPo. Triệt tiêu hoàn toàn sụt áp làm reset MCU khi động cơ khởi động dòng đỉnh (I_stall 1.6 A).",
        fontsize=8.0, fontweight='bold', color='#334155', ha='center', va='center')

# Lưu ảnh chất lượng cao 300 DPI, tỷ lệ 16:9
output_path = r"d:\Project\Mircomouse\docs\slides_export\slide_dong_co_nguon.png"
plt.savefig(output_path, dpi=300, facecolor='#ffffff')
plt.close()

print(f"Xuat anh slide_dong_co_nguon.png thanh cong: {output_path}")
