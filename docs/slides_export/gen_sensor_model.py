# -*- coding: utf-8 -*-
"""
Sơ đồ mô hình hóa hình học và bố trí cảm biến Robot Micromouse (Nhóm 16).
Tuân thủ thông số thực tế trong firmware/app/robot_config.h và docs/GPIO_MAP.md:
- 4x ToF VL53L0X (+45°, +10°, -10°, -45°, FoV 25°)
- 2x ITR1502SR40A (x = +4.87 cm, y = ±3.27 cm, span 6.54 cm, cách sàn 4.0 mm)
- Differential drive: Track 7.2 cm, Wheel radius 1.6 cm (Ø3.2 cm), Chassis 9.3 x 8.2 cm
- Gốc O (0, 0) tại tâm trục dẫn động 2 bánh.
- Font Times New Roman, chuẩn 16:9 (4800 x 2700 px tại 300 DPI), không có cột phụ, không chồng chữ.
"""

import matplotlib.pyplot as plt
import matplotlib.patches as patches
from matplotlib.patches import Wedge, Rectangle, FancyArrowPatch, Circle, Polygon
import numpy as np

# Thiết lập font Times New Roman
plt.rcParams['font.family'] = 'serif'
plt.rcParams['font.serif'] = ['Times New Roman', 'DejaVu Serif']
plt.rcParams['mathtext.fontset'] = 'stix'

# Khởi tạo khung hình chuẩn 16:9
fig = plt.figure(figsize=(16, 9), dpi=300, facecolor='#ffffff')

# Subplot chiếm trọn canvas 16:9
ax = fig.add_axes([0.05, 0.06, 0.90, 0.86])

# Giới hạn tọa độ cm theo tỷ lệ 1:1
ax.set_xlim(-6.5, 31.5)
ax.set_ylim(-10.2, 10.2)
ax.set_aspect('equal')

# Lưới kỹ thuật
ax.grid(True, linestyle='--', color='#e2e8f0', linewidth=0.7, alpha=0.8)
ax.axhline(0, color='#94a3b8', linestyle='-', linewidth=0.8, alpha=0.6)
ax.axvline(0, color='#94a3b8', linestyle='-', linewidth=0.8, alpha=0.6)

# -------------------------------------------------------------
# 1. HỆ TỌA ĐỘ ROBOT (Robot Frame) — Bố trí thoáng tại góc trái
# -------------------------------------------------------------
# Gốc tọa độ O (0, 0) tại tâm trục bánh dẫn động
ax.plot(0, 0, marker='+', markersize=14, markeredgewidth=2.2, color='#dc2626', zorder=15)
ax.annotate('Gốc O (0, 0)\nTâm trục bánh', xy=(0, 0), xytext=(-1.5, 1.3),
            arrowprops=dict(arrowstyle='->', color='#dc2626', lw=1.2),
            fontsize=9.0, fontweight='bold', color='#991b1b', ha='right', va='center')

# Mũi tên trục tọa độ Robot Frame ở khu vực thoáng phía sau xe (-5.0, -7.0)
origin_axes_x = -5.0
origin_axes_y = -7.0

arrow_x = FancyArrowPatch((origin_axes_x, origin_axes_y), (origin_axes_x + 3.2, origin_axes_y),
                         arrowstyle='-|>', mutation_scale=15, color='#0f172a', linewidth=2.0, zorder=10)
ax.add_patch(arrow_x)
ax.text(origin_axes_x + 3.5, origin_axes_y, r'$+X_R$ (Hướng tiến)', fontsize=10.0,
        fontweight='bold', color='#0f172a', va='center')

arrow_y = FancyArrowPatch((origin_axes_x, origin_axes_y), (origin_axes_x, origin_axes_y + 3.2),
                         arrowstyle='-|>', mutation_scale=15, color='#0f172a', linewidth=2.0, zorder=10)
ax.add_patch(arrow_y)
ax.text(origin_axes_x, origin_axes_y + 3.5, r'$+Y_R$ (Hướng trái)', fontsize=10.0,
        fontweight='bold', color='#0f172a', ha='center')

# Nhãn tên hệ quy chiếu
ax.text(origin_axes_x, origin_axes_y - 1.2, "HỆ QUY CHIẾU XE\n(Robot Frame)",
        fontsize=8.5, fontweight='bold', color='#334155', ha='left', va='top')

# -------------------------------------------------------------
# 2. KHUNG VÀ CƠ KHÍ XE (Chassis & Drivetrain)
# -------------------------------------------------------------
# Thân PCB: Dài 9.3 cm (-2.5 cm đến +6.8 cm), Rộng 8.2 cm (-4.1 cm đến +4.1 cm)
chassis_pts = np.array([
    [-2.5, -4.1],
    [-2.5, 4.1],
    [4.5, 4.1],
    [6.8, 1.8],
    [6.8, -1.8],
    [4.5, -4.1]
])
chassis = Polygon(chassis_pts, closed=True, facecolor='#f8fafc', edgecolor='#334155',
                 linewidth=2.2, zorder=5, linestyle='-')
ax.add_patch(chassis)

# Bánh xe dẫn động (Wheel track = 7.2 cm -> y = +3.6 cm và y = -3.6 cm)
# Bánh đường kính 3.2 cm (bán kính 1.6 cm), bề rộng 1.0 cm
wheel_left = Rectangle((-1.6, 3.1), 3.2, 1.0, facecolor='#1e293b', edgecolor='#0f172a',
                       linewidth=1.5, zorder=8)
wheel_right = Rectangle((-1.6, -4.1), 3.2, 1.0, facecolor='#1e293b', edgecolor='#0f172a',
                        linewidth=1.5, zorder=8)
ax.add_patch(wheel_left)
ax.add_patch(wheel_right)

ax.text(-2.0, 3.6, 'Bánh Trái\n(Ø3.2 cm)', fontsize=8.5, ha='right', va='center', color='#334155', fontweight='bold')
ax.text(-2.0, -3.6, 'Bánh Phải\n(Ø3.2 cm)', fontsize=8.5, ha='right', va='center', color='#334155', fontweight='bold')

# Kích thước vệt bánh xe (Wheel track = 7.2 cm)
ax.plot([0, 0], [-3.6, 3.6], color='#dc2626', linestyle=':', linewidth=1.5, zorder=7)
ax.annotate('', xy=(0, 3.6), xytext=(0, -3.6),
            arrowprops=dict(arrowstyle='<->', color='#dc2626', lw=1.2))
ax.text(0.2, 0.9, r'$L_{track} = 7.2\text{ cm}$', fontsize=9.5, fontweight='bold', color='#dc2626')

# Bánh bi cầu đa hướng sau (Rear Caster Ball) tại x = -2.0, y = 0
caster = Circle((-2.0, 0), 0.5, facecolor='#cbd5e1', edgecolor='#475569', linewidth=1.5, zorder=8)
ax.add_patch(caster)
ax.text(-2.0, -0.9, 'Bánh bi cầu\n(Caster Ball)', fontsize=8.0, ha='center', va='top', color='#64748b')

# Khối vi điều khiển STM32F411 Black Pill
mcu_rect = Rectangle((0.5, -1.8), 3.5, 3.6, facecolor='#ffffff', edgecolor='#0284c7',
                     linewidth=1.6, linestyle='--', zorder=6)
ax.add_patch(mcu_rect)
ax.text(2.25, 0, 'STM32F411\nBlack Pill\n(100 MHz Cortex-M4)', fontsize=8.5,
        ha='center', va='center', color='#0369a1', fontweight='bold')

# Khối IMU MPU-6050
imu_rect = Rectangle((0.8, -0.7), 1.4, 1.4, facecolor='#fef08a', edgecolor='#ca8a04',
                     linewidth=1.4, zorder=7)
ax.add_patch(imu_rect)
ax.text(1.5, 0, 'MPU6050\n(0x68)', fontsize=7.5, ha='center', va='center', color='#854d0e', fontweight='bold')

# Vận tốc góc Gyro omega_z
gyro_arc = FancyArrowPatch((1.5, 1.0), (0.7, 0.4), connectionstyle="arc3,rad=-0.4",
                          arrowstyle='-|>', mutation_scale=11, color='#b45309', lw=1.4, zorder=12)
ax.add_patch(gyro_arc)
ax.text(1.9, 1.1, r'$\omega_z$ (Gyro Z)', fontsize=8.5, color='#b45309', fontweight='bold')

# -------------------------------------------------------------
# 3. CẢM BIẾN DÒ BIÊN MŨI XE (2x ITR1502SR40A) — Bố trí nhãn phía trên & dưới mũi xe
# -------------------------------------------------------------
line_x = 4.87
line_y_l = 3.27
line_y_r = -3.27

for ly in [line_y_l, line_y_r]:
    sens_pt = Circle((line_x, ly), 0.32, facecolor='#ef4444', edgecolor='#991b1b', linewidth=1.5, zorder=12)
    ax.add_patch(sens_pt)
    ring = Circle((line_x, ly), 0.7, facecolor='none', edgecolor='#ef4444', linestyle='--', linewidth=1.2, alpha=0.7)
    ax.add_patch(ring)

# Kích thước khoảng mở mắt dò vạch (Span = 6.54 cm)
ax.plot([line_x, line_x], [line_y_r, line_y_l], color='#b91c1c', linestyle='-.', linewidth=1.1, zorder=11)
ax.annotate('', xy=(line_x, line_y_l), xytext=(line_x, line_y_r),
            arrowprops=dict(arrowstyle='<->', color='#b91c1c', lw=1.2))
ax.text(line_x - 0.2, 0, r'Khoảng mở: $L_{span} = 6.54\text{ cm}$' + '\n(Khoảng cách sàn: 4.0 mm)',
        fontsize=8.5, ha='right', va='center', color='#b91c1c', fontweight='bold',
        bbox=dict(boxstyle='round,pad=0.25', facecolor='#fee2e2', edgecolor='#f87171', lw=0.8))

# Chú thích mắt dò vạch: đặt phía trên và dưới mũi xe tại x = 2.5, hoàn toàn tách biệt với góc dưới bên trái!
ax.annotate('Mắt dò vạch Trái (ITR1502SR40A)\nPB0 (ADC1_IN8, 12-bit SAR)\nNhận diện vạch đen biên an toàn',
            xy=(line_x, line_y_l), xytext=(2.0, 7.8),
            arrowprops=dict(arrowstyle='->', color='#b91c1c', lw=1.3, connectionstyle='arc3,rad=-0.12'),
            fontsize=8.8, color='#991b1b', fontweight='bold',
            bbox=dict(boxstyle='round,pad=0.3', facecolor='#ffffff', edgecolor='#b91c1c', lw=1.0))

ax.annotate('Mắt dò vạch Phải (ITR1502SR40A)\nPB1 (ADC1_IN9, 12-bit SAR)\nNhận diện vạch đen biên an toàn',
            xy=(line_x, line_y_r), xytext=(2.0, -7.8),
            arrowprops=dict(arrowstyle='->', color='#b91c1c', lw=1.3, connectionstyle='arc3,rad=0.12'),
            fontsize=8.8, color='#991b1b', fontweight='bold',
            bbox=dict(boxstyle='round,pad=0.3', facecolor='#ffffff', edgecolor='#b91c1c', lw=1.0))

# -------------------------------------------------------------
# 4. MẢNG 4 CẢM BIẾN TOF VL53L0X & NÓN QUÉT QUANG HỌC (FoV 25°)
# -------------------------------------------------------------
tofs = [
    {
        'id': 1, 'name': 'ToF 1: VL53L0X Diag-L (+45°)',
        'addr': '0x30 (XSHUT_1)',
        'x': 4.95, 'y': 3.86, 'angle_deg': 45.0,
        'color': '#ea580c', 'beam_len': 14.0,
        'role': 'Đo khoảng cách vách bên (Pose Re-alignment)',
        'text_pos': (13.0, 8.8)
    },
    {
        'id': 2, 'name': 'ToF 2: VL53L0X Front-L (+10°)',
        'addr': '0x31 (XSHUT_2)',
        'x': 5.56, 'y': 1.98, 'angle_deg': 10.0,
        'color': '#0284c7', 'beam_len': 16.5,
        'role': 'Quét chướng ngại vật phía trước (Trái)',
        'text_pos': (23.5, 4.2)
    },
    {
        'id': 3, 'name': 'ToF 3: VL53L0X Front-R (-10°)',
        'addr': '0x32 (XSHUT_3)',
        'x': 5.78, 'y': -0.65, 'angle_deg': -10.0,
        'color': '#0284c7', 'beam_len': 16.5,
        'role': 'Quét chướng ngại vật phía trước (Phải)',
        'text_pos': (23.5, -4.2)
    },
    {
        'id': 4, 'name': 'ToF 4: VL53L0X Diag-R (-45°)',
        'addr': '0x33 (XSHUT_4)',
        'x': 5.84, 'y': -3.00, 'angle_deg': -45.0,
        'color': '#ea580c', 'beam_len': 14.0,
        'role': 'Đo khoảng cách vách bên (Pose Re-alignment)',
        'text_pos': (13.0, -8.8)
    }
]

fov_deg = 25.0
half_fov = fov_deg / 2.0

for t in tofs:
    tx, ty = t['x'], t['y']
    ang = t['angle_deg']
    r_beam = t['beam_len']
    c = t['color']
    
    # Vẽ nón quét quang học (FoV 25°)
    theta1 = ang - half_fov
    theta2 = ang + half_fov
    cone = Wedge((tx, ty), r_beam, theta1, theta2,
                 facecolor=c, alpha=0.18, edgecolor=c, linestyle='--', linewidth=1.2, zorder=3)
    ax.add_patch(cone)
    
    # Tia laser trung tâm
    ang_rad = np.radians(ang)
    beam_end_x = tx + r_beam * np.cos(ang_rad)
    beam_end_y = ty + r_beam * np.sin(ang_rad)
    ax.plot([tx, beam_end_x], [ty, beam_end_y], color=c, linestyle='-', linewidth=1.8, zorder=4)
    
    # Module ToF trên thân xe
    module_box = Rectangle((tx - 0.35, ty - 0.35), 0.7, 0.7,
                           facecolor='#ffffff', edgecolor=c, linewidth=2.0, zorder=14)
    ax.add_patch(module_box)
    ax.plot(tx, ty, marker='o', markersize=4, color=c, zorder=15)
    
    # Chú thích kỹ thuật chuẩn hóa
    ann_text = f"{t['name']}\n• Góc lắp: {ang:+.0f}° | FoV: 25°\n• I2C: {t['addr']}\n• {t['role']}"
    
    ax.annotate(ann_text,
                xy=(tx + 0.4 * np.cos(ang_rad), ty + 0.4 * np.sin(ang_rad)),
                xytext=t['text_pos'],
                arrowprops=dict(arrowstyle='->', color=c, lw=1.3, connectionstyle='arc3,rad=0.08'),
                fontsize=8.8, fontweight='bold', color=c,
                bbox=dict(boxstyle='round,pad=0.35', facecolor='#ffffff', edgecolor=c, lw=1.2, alpha=0.95))

# Tiêu đề biểu đồ chuẩn kỹ thuật
ax.set_title("MÔ HÌNH HÌNH HỌC VÀ BỐ TRÍ CẢM BIẾN ROBOT MICROMOUSE\n(Hệ quy chiếu Robot Frame — Kích thước thân PCB: 9.3 cm x 8.2 cm — Tỷ lệ thực tế cm)",
             fontsize=13.0, fontweight='bold', pad=14, color='#0f172a')

# Lưu ảnh chất lượng cao 300 DPI, giữ đúng khung hình 16:9
output_path = r"d:\Project\Mircomouse\docs\slides_export\mo_hinh_cam_bien_xe.png"
plt.savefig(output_path, dpi=300, facecolor='#ffffff')
plt.close()

print(f"Xuat anh mo_hinh_cam_bien_xe.png thanh cong: {output_path}")
