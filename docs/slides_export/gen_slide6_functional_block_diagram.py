# -*- coding: utf-8 -*-
"""
Sơ đồ khối chức năng toàn hệ thống Robot Micromouse (Slide 6 Canva).
Tối ưu hóa toàn diện:
- KHÔNG HEADER (Chuẩn 16:9, tận dụng 100% diện tích canvas)
- ĐỦ TẤT CẢ CÁC Ô (5 ô Cảm biến & Giao diện, 2 ô MCU, 4 ô Chấp hành, 5 ô Nguồn)
- CHỮ TO RÕ, ĐẬM NÉT, TƯƠNG PHẢN CAO
- TÍNH TOÁN CHIỀU CAO HỘP TỰ ĐỘNG: Tuyệt đối không tràn viền, không chạm lề
- MŨI TÊN THẲNG ĐỨNG DRV8833 -> ĐỘNG CƠ N20, BLUETOOTH 2 CHIỀU, NGUỒN Vbat ĐỘC LẬP
"""

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch
import numpy as np

plt.rcParams['font.family'] = 'serif'
plt.rcParams['font.serif'] = ['Times New Roman', 'DejaVu Serif']

fig = plt.figure(figsize=(16, 9), dpi=300, facecolor='#ffffff')
ax = fig.add_axes([0.015, 0.015, 0.97, 0.97])
ax.set_xlim(0, 100)
ax.set_ylim(0, 100)
ax.axis('off')

# Hàm vẽ card linh kiện tự động căn chỉnh và co giãn chiều cao
def draw_card(x, y, w, h, title, items, head_bg, border_col, body_bg='#ffffff', title_color='#ffffff', font_size=8.3):
    # Khung thân card
    card = FancyBboxPatch((x, y), w, h, boxstyle="square,pad=0",
                          facecolor=body_bg, edgecolor=border_col, linewidth=1.4, zorder=3)
    ax.add_patch(card)
    
    # Tiêu đề card
    hdr_h = 3.6
    hdr = FancyBboxPatch((x, y + h - hdr_h), w, hdr_h, boxstyle="square,pad=0",
                         facecolor=head_bg, edgecolor=border_col, linewidth=1.4, zorder=4)
    ax.add_patch(hdr)
    ax.text(x + w/2, y + h - hdr_h/2, title, fontsize=8.8, fontweight='bold',
            color=title_color, ha='center', va='center', zorder=5)
    
    # Danh sách nội dung
    y_t = y + h - hdr_h - 1.5
    line_step = (h - hdr_h - 2.2) / max(len(items), 1)
    line_step = min(line_step, 2.5)
    
    for it in items:
        ax.text(x + 0.8, y_t, it, fontsize=font_size, va='top', ha='left', color='#0f172a', zorder=5)
        y_t -= line_step

# =============================================================
# 1. CỘT TRÁI: KHỐI CẢM BIẾN & TÍN HIỆU ĐẦU VÀO (5 Ô RIÊNG BIỆT)
# =============================================================
zone_in = FancyBboxPatch((2.0, 25.5), 25.5, 72.5, boxstyle="round,pad=0.5,rounding_size=1.2",
                         facecolor='#f8fafc', edgecolor='#64748b', linestyle='--', linewidth=1.4, zorder=1)
ax.add_patch(zone_in)
ax.text(14.75, 96.0, "1. KHỐI CẢM BIẾN & TÍN HIỆU VÀO", fontsize=9.8, fontweight='bold', color='#334155', ha='center')

# Ô 1.1: Encoder
draw_card(3.5, 82.5, 22.5, 12.0, "2x ENCODER ĐỘNG CƠ (TIM3 / TIM4)", [
    "• Đĩa từ Hall 7 PPR x 30 = 840 xung/vòng",
    "• Phần cứng TI12 giải mã x4 (không tốn CPU)",
    "• Độ phân giải dịch chuyển: 0.12 mm/xung"
], "#334155", "#1e293b", font_size=8.2)

# Ô 1.2: Dò line
draw_card(3.5, 68.5, 22.5, 12.0, "2x MẮT DÒ VẠCH ITR1502 (ADC1)", [
    "• Mép mũi xe, tiêu cự sàn 4.0 mm (span 6.54 cm)",
    "• Đọc thẳng ADC1 2.4 MSPS, bù sáng tự động",
    "• MOSFET Q2 (PA8) đóng/ngắt LED phát hồng ngoại"
], "#b91c1c", "#991b1b", font_size=8.2)

# Ô 1.3: Laser ToF
draw_card(3.5, 54.5, 22.5, 12.0, "MẢNG 4x LASER TOF VL53L0X (I2C1)", [
    "• Khẩu độ quét nón FoV 25° (±45°, ±10°)",
    "• Bus I2C1 Fast-mode 400 kHz (PB8/PB9)",
    "• 4 chân XSHUT (PB12..PB15) đổi địa chỉ 0x30..0x33"
], "#ea580c", "#c2410c", font_size=8.2)

# Ô 1.4: IMU
draw_card(3.5, 40.5, 22.5, 12.0, "IMU 6-DoF MPU-6050 (I2C1 / EXTI13)", [
    "• Gyro Z đo trực tiếp vận tốc góc quay ωz (0x68)",
    "• Ngắt ngoài EXTI13 (PC13) báo Data Ready 1 kHz",
    "• Triệt tiêu trôi trượt bánh xe khi ôm cua gấp"
], "#ca8a04", "#a16207", font_size=8.2)

# Ô 1.5: Nút bấm & Đo pin
draw_card(3.5, 26.8, 22.5, 11.8, "GIAO DIỆN & ĐO PIN LiPo (GPIO & ADC)", [
    "• Nút START (PA15) & MODE (PB5) pull-up 10k",
    "• Cầu phân áp 100k/33k đo điện áp Pin LiPo (PA4)",
    "• Cảnh báo điện áp thấp ngưỡng an toàn 6.6 V"
], "#475569", "#334155", font_size=8.2)

# =============================================================
# 2. CỘT GIỮA: KHỐI XỬ LÝ TRUNG TÂM (STM32F411 MCU)
# =============================================================
zone_mcu = FancyBboxPatch((33.5, 25.5), 33.0, 72.5, boxstyle="round,pad=0.5,rounding_size=1.2",
                          facecolor='#f0f9ff', edgecolor='#0284c7', linestyle='--', linewidth=1.5, zorder=1)
ax.add_patch(zone_mcu)
ax.text(50.0, 96.0, "2. KHỐI XỬ LÝ TRUNG TÂM (STM32F411CEU6)", fontsize=10.0, fontweight='bold', color='#0284c7', ha='center')

# Khối phần cứng MCU
draw_card(35.0, 61.5, 30.0, 33.0, "STM32F411CEU6 (BLACK PILL V3.1)", [
    "• Kiến trúc: 100 MHz ARM Cortex-M4F (FPU phần cứng)",
    "• Bộ nhớ: 512 KB Flash, 128 KB SRAM",
    "• TIM2 32-bit: 4 kênh PWM 20 kHz Center-aligned (PA0..PA3)",
    "• TIM3 & TIM4: Bộ đếm phần cứng Encoder Mode TI12 (x4)",
    "• ADC1 12-bit SAR: Lấy mẫu kênh đôi siêu tốc 2.4 MSPS",
    "• Bus I2C1: Fast-Mode 400 kHz (Pull-up 4.7 kΩ ngoài)",
    "• USART1: Baudrate 115200 bps kết nối Bluetooth HC-05",
    "• Mạch nạp SWD & cổng USB-C DFU tiêu chuẩn"
], "#0369a1", "#075985", font_size=8.3)

# Khối tiến trình Firmware
draw_card(35.0, 26.8, 30.0, 32.5, "KIẾN TRÚC FIRMWARE THỜI GIAN THỰC", [
    "• Vòng lặp cơ sở 1 kHz (TIM1 ISR, T_budget < 350 µs):",
    "  - Cập nhật Odometry vi sai & Ước lượng vị trí (x, y, θ)",
    "  - Tích phân con quay hồi chuyển Gyro Z (ωz)",
    "• Vòng điều khiển Vận tốc PID Bánh xe (200 Hz):",
    "  - Feed-forward: V_ff = Kv*v + Ks (Bù ma sát tĩnh & động)",
    "• Vòng bám quỹ đạo Pure Pursuit & ToF Re-align (50 Hz):",
    "  - Lookahead thích ứng: Ld = clamp(7.5 + 0.18*v, 7.5, 12 cm)",
    "  - Cân tâm hành lang vách chữ U qua cặp ToF ±45°",
    "• Tầng phòng vệ Safety Guard: Phanh khẩn cấp < 80 ms"
], "#1e293b", "#0f172a", font_size=8.1)

# =============================================================
# 3. CỘT PHẢI: KHỐI CHẤP HÀNH & GIAO TIẾP (4 Ô)
# =============================================================
zone_out = FancyBboxPatch((72.0, 25.5), 25.5, 72.5, boxstyle="round,pad=0.5,rounding_size=1.2",
                          facecolor='#fff1f2', edgecolor='#f43f5e', linestyle='--', linewidth=1.4, zorder=1)
ax.add_patch(zone_out)
ax.text(84.75, 96.0, "3. KHỐI CHẤP HÀNH & GIAO TIẾP", fontsize=9.8, fontweight='bold', color='#be123c', ha='center')

# Ô 3.1: Driver Cầu H DRV8833
draw_card(73.5, 76.5, 22.5, 18.0, "DRIVER CẦU H KÉP DRV8833", [
    "• Cấu trúc: Dual N-Channel DMOS (Rds = 360 mΩ)",
    "• Dòng định mức: 1.5 A RMS / kênh (Peak 2.0A)",
    "• Điều khiển PWM 20 kHz & nSLEEP (PA5) bảo vệ",
    "• Chế độ hãm: Slow Decay phanh tích cực tức thì",
    "• Tụ lọc Low-ESR 100µF // 100nF dập Back-EMF"
], "#be123c", "#9f1239", font_size=8.2)

# Mũi tên thẳng đứng từ Driver xuống Động cơ N20
ax.annotate('', xy=(84.75, 70.8), xytext=(84.75, 76.5),
            arrowprops=dict(arrowstyle='-|>', color='#be123c', lw=2.4, mutation_scale=13), zorder=6)
ax.text(87.5, 73.65, "OUT1..OUT4 (Dòng Động Lực)", fontsize=7.4, fontweight='bold', color='#be123c', ha='left', va='center')

# Ô 3.2: Động cơ N20
draw_card(73.5, 54.5, 22.5, 15.5, "2x ĐỘNG CƠ N20 & BÁNH XE", [
    "• Hộp số kim loại 1:30 (500 RPM @ 6V)",
    "• Bánh xe cao su đúc: Ø32 mm (r = 1.6 cm)",
    "• Tụ gốm MLCC 100 nF dập tia lửa chổi than",
    "• Tốc độ cực đại: 83.8 cm/s @ 6V (An toàn: 28 cm/s)"
], "#1e293b", "#0f172a", font_size=8.2)

# Ô 3.3: Bluetooth HC-05
draw_card(73.5, 39.5, 22.5, 12.5, "MODULE BLUETOOTH HC-05", [
    "• Giao tiếp USART1 TX/RX (PA9/PA10, 115200 bps)",
    "• Nhận lệnh lái tay quét bản đồ ở Lượt 1",
    "• Truyền dữ liệu đo xa Telemetry 50 Hz"
], "#0284c7", "#0369a1", font_size=8.2)

# Ô 3.4: Đèn báo
draw_card(73.5, 26.8, 22.5, 10.5, "ĐÈN BÁO TRẠNG THÁI", [
    "• 1x LED_STATUS tại chân PB10 (Chớp 1Hz)",
    "• 1x LED_PWR xanh lá báo nguồn 3.3V sẵn sàng"
], "#475569", "#334155", font_size=8.2)

# =============================================================
# 4. KHỐI DƯỚI: HỆ THỐNG NGUỒN CÁCH LY 2 MIỀN & STAR-GROUNDING
# =============================================================
zone_pwr = FancyBboxPatch((2.0, 2.0), 95.5, 20.5, boxstyle="round,pad=0.5,rounding_size=1.2",
                          facecolor='#f0fdf4', edgecolor='#16a34a', linestyle='--', linewidth=1.4, zorder=1)
ax.add_patch(zone_pwr)
ax.text(50.0, 20.6, "4. HỆ THỐNG NGUỒN CÁCH LY 2 MIỀN & STAR-GROUNDING TOPOLOGY (CHỐNG SỤT ÁP RESET MCU)",
        fontsize=9.8, fontweight='bold', color='#15803d', ha='center')

# Pin LiPo
draw_card(3.5, 3.5, 16.5, 15.0, "PIN LiPo 2S (7.4V)", [
    "• 7.4 V - 8.4 V (1000 mAh, 25C)",
    "• Xả dòng tức thời 25 A",
    "• Cực âm nối Star-GND"
], "#b91c1c", "#991b1b", font_size=8.1)

# Mũi tên Pin -> P-MOSFET
ax.annotate('', xy=(23.0, 11.0), xytext=(20.0, 11.0),
            arrowprops=dict(arrowstyle='-|>', color='#b91c1c', lw=2.2, mutation_scale=12))

# P-MOSFET AO3401A
draw_card(23.0, 3.5, 17.5, 15.0, "P-MOSFET AO3401A", [
    "• Bảo vệ ngược cực pin lý tưởng",
    "• Rds(on) = 44 mΩ (Sụt áp ~44 mV)",
    "• Thay cho Schottky sụt 0.5 V"
], "#047857", "#065f46", font_size=8.1)

# Mũi tên P-MOSFET -> Buck MP1584EN
ax.annotate('', xy=(44.0, 11.0), xytext=(40.5, 11.0),
            arrowprops=dict(arrowstyle='-|>', color='#047857', lw=2.2, mutation_scale=12))
ax.text(42.25, 12.2, "Vbat", fontsize=7.6, fontweight='bold', color='#047857', ha='center')

# Buck MP1584EN
draw_card(44.0, 3.5, 18.0, 15.0, "BUCK MP1584EN (5V/3A)", [
    "• Tần số đóng ngắt 1.5 MHz",
    "• Hiệu suất chuyển đổi 92%",
    "• L=4.7µH + C=22µF Tantalum",
    "• Hạ áp 7.4V -> 5.0 V ổn định"
], "#047857", "#065f46", font_size=8.1)

# Mũi tên Buck -> LDO 3.3V
ax.annotate('', xy=(65.5, 11.0), xytext=(62.0, 11.0),
            arrowprops=dict(arrowstyle='-|>', color='#0369a1', lw=2.2, mutation_scale=12))
ax.text(63.75, 12.2, "+5V0", fontsize=7.6, fontweight='bold', color='#0369a1', ha='center')

# LDO Onboard
draw_card(65.5, 3.5, 15.5, 15.0, "LDO 3.3V ONBOARD", [
    "• RT9193 / ME6211",
    "• 5.0 V -> 3.3 V / 500mA",
    "• Cấp rail siêu phẳng",
    "  cho STM32, ToF, IMU"
], "#0369a1", "#075985", font_size=8.1)

# Star Grounding Note
draw_card(83.5, 3.5, 13.0, 15.0, "STAR-GROUNDING", [
    "• Tách Power & Logic GND",
    "• Nối 1 điểm tại cực âm pin",
    "• Triệt sụt áp reset MCU"
], "#d97706", "#b45309", body_bg='#fef3c7', title_color='#92400e', font_size=8.1)

# =============================================================
# 5. CÁC MŨI TÊN KẾT NỐI TÍN HIỆU GIỮA CÁC CỘT (ARROWS)
# =============================================================
# --- Cảm biến -> MCU ---
# 1. Encoder -> MCU
ax.annotate('', xy=(35.0, 88.5), xytext=(26.0, 88.5),
            arrowprops=dict(arrowstyle='-|>', color='#334155', lw=1.8, mutation_scale=11))
ax.text(30.5, 89.8, "Encoder A,B\n(TIM3/4 x4)", fontsize=7.2, fontweight='bold', color='#334155', ha='center')

# 2. Dò Line -> MCU
ax.annotate('', xy=(35.0, 74.5), xytext=(26.0, 74.5),
            arrowprops=dict(arrowstyle='-|>', color='#b91c1c', lw=1.8, mutation_scale=11))
ax.text(30.5, 75.8, "Quang sàn\n(ADC1 2.4M)", fontsize=7.2, fontweight='bold', color='#b91c1c', ha='center')

# 3. ToF Laser -> MCU
ax.annotate('', xy=(35.0, 60.5), xytext=(26.0, 60.5),
            arrowprops=dict(arrowstyle='-|>', color='#ea580c', lw=1.8, mutation_scale=11))
ax.text(30.5, 61.8, "I2C1 400kHz\n+ 4x XSHUT", fontsize=7.2, fontweight='bold', color='#ea580c', ha='center')

# 4. IMU -> MCU
ax.annotate('', xy=(35.0, 46.5), xytext=(26.0, 46.5),
            arrowprops=dict(arrowstyle='-|>', color='#ca8a04', lw=1.8, mutation_scale=11))
ax.text(30.5, 47.8, "IMU (0x68)\nEXTI13 / 1kHz", fontsize=7.2, fontweight='bold', color='#ca8a04', ha='center')

# 5. Nút bấm & Đo pin -> MCU
ax.annotate('', xy=(35.0, 32.7), xytext=(26.0, 32.7),
            arrowprops=dict(arrowstyle='-|>', color='#475569', lw=1.8, mutation_scale=11))
ax.text(30.5, 34.0, "START/MODE\nVBAT (PA4)", fontsize=7.2, fontweight='bold', color='#475569', ha='center')

# --- MCU -> Output ---
# 1. MCU -> Driver Cầu H
ax.annotate('', xy=(73.5, 85.5), xytext=(65.0, 85.5),
            arrowprops=dict(arrowstyle='-|>', color='#be123c', lw=2.0, mutation_scale=12))
ax.text(69.25, 87.0, "4x PWM 20kHz\n+ nSLEEP (PA5)", fontsize=7.2, fontweight='bold', color='#be123c', ha='center')

# 2. MCU <-> Bluetooth HC-05 (GIAO TIẾP 2 CHIỀU)
ax.annotate('', xy=(73.5, 45.7), xytext=(65.0, 45.7),
            arrowprops=dict(arrowstyle='<|-|>', color='#0284c7', lw=1.8, mutation_scale=11))
ax.text(69.25, 47.2, "USART1 TX/RX\n(115.2 kbps)", fontsize=7.2, fontweight='bold', color='#0284c7', ha='center')

# 3. MCU -> LED STATUS
ax.annotate('', xy=(73.5, 32.0), xytext=(65.0, 32.0),
            arrowprops=dict(arrowstyle='-|>', color='#475569', lw=1.8, mutation_scale=11))
ax.text(69.25, 33.3, "GPIO PB10", fontsize=7.2, fontweight='bold', color='#475569', ha='center')

# =============================================================
# 6. PHÂN PHỐI NGUỒN LIÊN TẦNG (TUYẾN ĐỘC LẬP - TUYỆT ĐỐI KHÔNG CHỒNG CHỮ)
# =============================================================
# Tuyến nguồn động lực Vbat (7.4V) từ P-MOSFET lên Driver DRV8833
ax.plot([31.75, 31.75], [18.5, 23.5], color='#b91c1c', lw=2.2, zorder=6)
ax.plot([31.75, 98.2], [23.5, 23.5], color='#b91c1c', lw=2.2, zorder=6)
ax.plot([98.2, 98.2], [23.5, 85.5], color='#b91c1c', lw=2.2, zorder=6)
ax.annotate('', xy=(96.0, 85.5), xytext=(98.2, 85.5),
            arrowprops=dict(arrowstyle='-|>', color='#b91c1c', lw=2.2, mutation_scale=12), zorder=6)
ax.text(98.0, 54.0, "Vbat (7.4V) -> VM DRV8833 (Tụ Low-ESR 100µF // 100nF)", 
        fontsize=7.4, fontweight='bold', color='#b91c1c', rotation=270, va='center', ha='left')

# Tuyến nguồn điều khiển LDO +3.3V lên MCU & Cảm biến
ax.plot([73.25, 73.25], [18.5, 23.5], color='#0369a1', lw=2.0, zorder=6)
ax.plot([73.25, 50.0], [23.5, 23.5], color='#0369a1', lw=2.0, zorder=6)
ax.annotate('', xy=(50.0, 25.5), xytext=(50.0, 23.5),
            arrowprops=dict(arrowstyle='-|>', color='#0369a1', lw=2.0, mutation_scale=11), zorder=6)
ax.text(50.0, 24.0, "+3.3V VDD Ổn áp (RT9193) -> Cấp nguồn MCU, ToF & IMU",
        fontsize=7.3, fontweight='bold', color='#0369a1', ha='center', va='bottom')

# Lưu ảnh 300 DPI chuẩn 16:9
out_img = r"d:\Project\Mircomouse\docs\slides_export\slide_6_so_do_khoi_chuc_nang.png"
plt.savefig(out_img, dpi=300, facecolor='#ffffff')
plt.close()

print(f"Xuat anh Slide 6 thanh cong: {out_img}")
