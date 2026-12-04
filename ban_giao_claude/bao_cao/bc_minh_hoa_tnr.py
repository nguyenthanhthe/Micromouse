"""Ảnh minh họa phong cách hoạt hình phẳng cho báo cáo: sa bàn (Hình 2.1), hình học robot (Hình 3.3),
bản đồ đường đi (Hình 4.3), thời gian các lượt (Hình 5.1).  python bc_minh_hoa.py <firmware/xe> <desktop_hub> <thư mục ra>"""
import math
import re
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch, Polygon, Wedge, Circle, Rectangle, Patch
from matplotlib.patheffects import withStroke

XE, HUB, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
sys.path.insert(0, HUB)
from core.arena_sim import A  # noqa: E402

plt.rcParams.update({"font.family": "Times New Roman", "font.size": 9, "mathtext.fontset": "stix"})
# Bảng màu hoạt hình: nền ấm, khối xám xanh có mặt bên đậm, nhấn cam, đường xanh
SAN, BANG = "#f7f2e8", "#2b2d42"
KHOI_TREN, KHOI_BEN, KHOI_VIEN = "#9aa5b8", "#5f6b80", "#3d4659"
CAM_TREN, CAM_BEN = "#ff9f43", "#d9731a"
XANH, XANH_DAM, CAM_DUONG = "#3a86ff", "#1f5fd1", "#ff6b35"
CAM_NHAT = "#ffe1b8"
BONG = (0, 0, 0, 0.13)
CHU, CHU2 = "#1d2433", "#4a5263"

lay = A.Layout.official()
khoi = [(o.x, o.y) for o in lay.static_obstacles]
boc_tham = [tuple(c) for c in lay.random_candidates]
vach = A.part_lines()
s = open(XE + "/du_lieu_duong_di.c", encoding="utf-8").read()
OX, OY = 19.5, -7.0
body = s.split("static const diem_duong_t diem[] = {", 1)[1].split("};", 1)[0]
duong = [(int(a) / 10 + OX, int(b) / 10 + OY) for a, b in re.findall(r"\{\s*(-?\d+),\s*(-?\d+)\s*\}", body)]


def nhan(ax, x, y, chu, mau_nen="white", mau_chu=CHU, co=8.2, dam=True, vien=None, ha="center", va="center", z=20):
    """Nhãn dạng viên thuốc bo tròn có bóng đổ."""
    t = ax.text(x, y, chu, ha=ha, va=va, fontsize=co, color=mau_chu, fontweight="semibold" if dam else "normal", zorder=z,
                bbox=dict(boxstyle="round,pad=0.38,rounding_size=0.8", facecolor=mau_nen,
                          edgecolor=vien if vien else mau_nen, linewidth=1.0))
    return t


def khoi_25d(ax, x, y, so=None, tren=KHOI_TREN, ben=KHOI_BEN, vien=KHOI_VIEN, nua=5.0, sau=2.2, z=6):
    """Khối hộp 2.5D: bóng đổ, mặt bên đậm (lệch xuống phải), mặt trên bo góc, số trong vòng tròn trắng."""
    ax.add_patch(FancyBboxPatch((x - nua + 1.6, y - nua - 1.8), 2 * nua, 2 * nua, boxstyle="round,pad=0,rounding_size=1.6",
                                facecolor=BONG, edgecolor="none", zorder=z - 2))
    ax.add_patch(FancyBboxPatch((x - nua + sau * 0.45, y - nua - sau), 2 * nua, 2 * nua, boxstyle="round,pad=0,rounding_size=1.6",
                                facecolor=ben, edgecolor=vien, linewidth=1.1, zorder=z - 1))
    ax.add_patch(FancyBboxPatch((x - nua, y - nua), 2 * nua, 2 * nua, boxstyle="round,pad=0,rounding_size=1.6",
                                facecolor=tren, edgecolor=vien, linewidth=1.1, zorder=z))
    ax.add_patch(FancyBboxPatch((x - nua + 1.2, y + nua - 2.6), 2 * nua - 2.4, 1.2, boxstyle="round,pad=0,rounding_size=0.6",
                                facecolor=(1, 1, 1, 0.35), edgecolor="none", zorder=z + 0.1))   # vệt sáng
    if so is not None:
        ax.add_patch(Circle((x, y - 0.4), 2.7, facecolor="white", edgecolor=vien, linewidth=0.9, zorder=z + 0.2))
        ax.text(x, y - 0.45, str(so), ha="center", va="center", fontsize=7.2, fontweight="bold", color=CHU, zorder=z + 0.3)


def xe_hoat_hinh(ax, x, y, goc_deg=90, ti_le=1.0, z=12):
    """Xe hoạt hình nhìn từ trên: thân bo tròn xanh, 2 bánh, 'mắt' ToF phía trước."""
    a = math.radians(goc_deg)
    c, s_ = math.cos(a), math.sin(a)

    def T(px, py):          # hệ xe (x tiến, y trái) -> sân
        return (x + ti_le * (c * px - s_ * py), y + ti_le * (s_ * px + c * py))

    def hop(px0, py0, px1, py1, **kw):
        pts = [T(px0, py0), T(px1, py0), T(px1, py1), T(px0, py1)]
        ax.add_patch(Polygon(pts, closed=True, **kw))

    ax.add_patch(Polygon([T(-3.6 + 0.9, -4.4 - 0.9), T(5.6 + 0.9, -4.4 - 0.9), T(5.6 + 0.9, 4.4 - 0.9), T(-3.6 + 0.9, 4.4 - 0.9)],
                         facecolor=BONG, edgecolor="none", zorder=z - 1))
    hop(-1.6, 3.4, 1.8, 5.0, facecolor="#2b2d42", edgecolor="#1a1c2b", linewidth=0.8, zorder=z)     # bánh trái
    hop(-1.6, -5.0, 1.8, -3.4, facecolor="#2b2d42", edgecolor="#1a1c2b", linewidth=0.8, zorder=z)   # bánh phải
    hop(-3.6, -3.6, 5.6, 3.6, facecolor=XANH, edgecolor=XANH_DAM, linewidth=1.2, zorder=z + 0.1)   # thân
    hop(-2.4, -2.2, 2.8, 2.2, facecolor="#6aa3ff", edgecolor="none", zorder=z + 0.2)                # mạch
    for py in (2.0, -2.0):                                                                          # mắt ToF
        cx, cy = T(5.0, py)
        ax.add_patch(Circle((cx, cy), 0.95 * ti_le, facecolor="white", edgecolor=XANH_DAM, linewidth=0.8, zorder=z + 0.3))
        px2, py2 = T(5.25, py)
        ax.add_patch(Circle((px2, py2), 0.42 * ti_le, facecolor="#1a1c2b", edgecolor="none", zorder=z + 0.4))


def san_nen(ax, tieu_de_vung=True):
    """Nền sa bàn: sàn ấm, băng dính bo tròn, ô giữa chữ U kẻ sọc, vạch xuất phát / đích."""
    ax.add_patch(FancyBboxPatch((-12, -24), 204, 154, boxstyle="round,pad=0,rounding_size=6", facecolor="#ece5d6",
                                edgecolor="none", zorder=0))
    ax.add_patch(Rectangle((0, 0), 180, 120, facecolor=SAN, edgecolor="none", zorder=0.5))
    for gx in range(10, 180, 10):
        ax.plot([gx, gx], [0, 120], color="#ebe3d2", linewidth=0.5, zorder=0.6)
    for gy in range(10, 120, 10):
        ax.plot([0, 180], [gy, gy], color="#ebe3d2", linewidth=0.5, zorder=0.6)
    ax.add_patch(Rectangle((60, 0), 60, 60, facecolor="#ffe3e3", edgecolor="none", zorder=1))
    for k in range(-60, 61, 6):                                    # sọc chéo
        x0, x1 = 60 + max(0, k), 60 + min(60, 60 + k)
        if x1 > x0:
            ax.plot([x0, x1], [max(0, -k), min(60, 60 - k)], color="#f7b9b9", linewidth=1.6, zorder=1.1, solid_capstyle="round")
    ax.plot([0, 0, 180, 180], [0, 120, 120, 0], color=BANG, linewidth=4.2, solid_joinstyle="round", solid_capstyle="round", zorder=2)
    ax.plot([60, 60, 120, 120], [0, 60, 60, 0], color=BANG, linewidth=4.2, solid_joinstyle="round", solid_capstyle="round", zorder=2)
    ax.plot([0, 60], [0, 0], color="#2bb673", linewidth=3.2, linestyle=(0, (5, 3)), zorder=2.1, solid_capstyle="round")
    for i in range(12):                                            # vạch đích ca-rô
        ax.add_patch(Rectangle((120 + i * 5, -1.4), 5, 2.8, facecolor=BANG if i % 2 == 0 else "white", edgecolor=BANG,
                               linewidth=0.6, zorder=2.2))
    nhan(ax, 90, 30, "VÙNG CẤM\nkhông được đi tắt", mau_nen="white", mau_chu="#c0392b", vien="#f1a9a0", co=8.5)
    nhan(ax, 44, -12, "Vạch xuất phát", mau_nen="#dff5ea", mau_chu="#16794a", co=8)
    nhan(ax, 150, -9.5, "Vạch đích (cả thân xe qua vạch)", mau_nen="white", mau_chu=CHU, co=8)


def hoan_thien(ax, ten, w=7.0, h=5.6):
    ax.set_xlim(-14, 194)
    ax.set_ylim(-26, 132)
    ax.set_aspect("equal")
    ax.axis("off")
    plt.savefig(OUT + "/" + ten, dpi=250, facecolor="white", bbox_inches="tight", pad_inches=0.06)
    plt.close()


# ================= Hình 2.1: sa bàn chính thức =================
fig, ax = plt.subplots(figsize=(7.2, 5.9))
san_nen(ax)
for (a, b) in vach:
    ax.plot([a[0], b[0]], [a[1], b[1]], color="#9b8bd6", linewidth=0.9, linestyle=(0, (3, 2.5)), zorder=1.5, alpha=0.9)
for i, (x, y) in enumerate(khoi, 1):
    khoi_25d(ax, x, y, so=i)
for i, (x, y) in enumerate(boc_tham, 1):
    ax.add_patch(FancyBboxPatch((x - 5, y - 5), 10, 10, boxstyle="round,pad=0,rounding_size=1.6", facecolor=CAM_NHAT,
                                edgecolor=CAM_BEN, linewidth=1.4, linestyle=(0, (3, 2)), zorder=5))
    ax.text(x, y, "?%d" % i, ha="center", va="center", fontsize=7.6, fontweight="bold", color="#b35c00", zorder=6)
xe_hoat_hinh(ax, 19.5, -7, 90, ti_le=1.0)
for (x, y, t) in ((22, 57, "Ô 1 · 6 phần"), (20, 105, "Ô 2 · 3 phần"), (90, 108, "Ô 3 · 6 phần"), (165, 93, "Ô 4 · 3 phần"),
                  (158, 57, "Ô 5 · 6 phần")):
    nhan(ax, x, y, t, mau_nen="white", mau_chu=CHU2, co=7.6, dam=True, vien="#e2dccd")
nhan(ax, 158, 68, "Lượt 2: bốc thăm 1 vật cản\nngẫu nhiên tại ?1 – ?4", mau_nen=CAM_NHAT, mau_chu="#8a4500", vien=CAM_BEN, co=7.8)
leg = [Patch(facecolor=KHOI_TREN, edgecolor=KHOI_VIEN, label="17 vật cản cố định 10 × 10 × 10 cm"),
       Patch(facecolor=CAM_NHAT, edgecolor=CAM_BEN, linestyle="--", label="4 vị trí bốc thăm (Lượt 2)"),
       plt.Line2D([], [], color="#9b8bd6", linestyle=(0, (3, 2.5)), label="Vạch chia phần (Điều 5)"),
       Patch(facecolor=XANH, edgecolor=XANH_DAM, label="Robot (9,3 × 8,2 cm)")]
ax.legend(handles=leg, loc="upper center", bbox_to_anchor=(0.5, 1.07), ncol=2, frameon=False, fontsize=7.8)
hoan_thien(ax, "minh_hoa_san.png")

# ================= Hình 4.3: bản đồ + đường đi =================
vong = [(117, 72), (128, 70), (130, 68), (134, 62), (134, 60), (158, 60), (160, 58), (162, 12), (165, 10), (165, -16)]
vat = (130.0, 45.0)
fig, ax = plt.subplots(figsize=(7.2, 5.6))
san_nen(ax)
ax.add_patch(Rectangle((0, 0), 105, 120, facecolor=(0.23, 0.53, 1.0, 0.07), edgecolor="none", zorder=0.7))
ax.add_patch(Rectangle((117, 0), 63, 120, facecolor=(1.0, 0.62, 0.26, 0.10), edgecolor="none", zorder=0.7))
for (x, y) in khoi:
    khoi_25d(ax, x, y)
khoi_25d(ax, vat[0], vat[1], tren=CAM_TREN, ben=CAM_BEN, vien="#a85410", z=14)   # trên đường: thấy rõ vật chắn
ax.text(vat[0], vat[1] - 0.3, "!", ha="center", va="center", fontsize=11, fontweight="bold", color="white", zorder=15)
xs, ys = [p[0] for p in duong], [p[1] for p in duong]
ax.plot(xs, ys, color="white", linewidth=6.5, solid_capstyle="round", solid_joinstyle="round", zorder=8)      # viền "con đường"
ax.plot(xs, ys, color=XANH, linewidth=3.2, solid_capstyle="round", solid_joinstyle="round", zorder=9)
vx, vy = [p[0] for p in vong], [p[1] for p in vong]
ax.plot(vx, vy, color="white", linewidth=5.5, solid_capstyle="round", solid_joinstyle="round", zorder=9.5)
ax.plot(vx, vy, color=CAM_DUONG, linewidth=2.6, linestyle=(0, (3.5, 1.8)), dash_capstyle="round", zorder=10)
for i in (2, 5, 7):                                        # mũi tên hướng đi trên đường vòng
    ax.annotate("", xy=vong[i + 1], xytext=vong[i], arrowprops=dict(arrowstyle="-|>", color=CAM_DUONG, lw=1.6,
                                                                     mutation_scale=13), zorder=11)
xe_hoat_hinh(ax, 19.5, -7, 90, ti_le=1.0)
nhan(ax, 52, 104, "Vùng chỉ có khối cố định", mau_nen="white", mau_chu=XANH_DAM, vien="#cfe0ff", co=8)
nhan(ax, 148.5, 111, "Cột phải: vật cản ngẫu nhiên", mau_nen="white", mau_chu="#b35c00", vien="#ffd3a6", co=8)
nhan(ax, 37, 78, "Đường chính", mau_nen=XANH, mau_chu="white", co=8)
nhan(ax, 157, 74, "Đường vòng A*\n34–36 ms trên chip", mau_nen=CAM_DUONG, mau_chu="white", co=8)
nhan(ax, 109, 47, "Vật cản\nngẫu nhiên", mau_nen="white", mau_chu="#b35c00", vien="#ffd3a6", co=7.6)
hoan_thien(ax, "minh_hoa_ban_do.png")

# ================= Hình 3.3: hình học robot =================
fig, ax = plt.subplots(figsize=(7.4, 4.9))
ax.add_patch(FancyBboxPatch((-9.5, -14.5), 37.5, 29, boxstyle="round,pad=0,rounding_size=1.2", facecolor="#f4f7fb",
                            edgecolor="none", zorder=0))
GX = [5.40, 5.67, 5.67, 5.40]
GY = [3.41, 1.35, -1.28, -3.45]
GA = [45.0, 10.0, -10.0, -45.0]
TEN = ["J3 chéo trái · 0x30 · +45°", "J4 trước trái · 0x31 · +10°", "J5 trước phải · 0x32 · −10°", "J6 chéo phải · 0x33 · −45°"]
MAU_NON = ["#ff9f43", "#3a86ff", "#3a86ff", "#ff9f43"]
for k in range(4):                                         # nón ToF ±12,5°, tầm vẽ 13 cm
    ax.add_patch(Wedge((GX[k], GY[k]), 13.5, GA[k] - 12.5, GA[k] + 12.5, facecolor=MAU_NON[k], alpha=0.16, edgecolor=MAU_NON[k],
                       linewidth=1.0, zorder=1))
    ax.plot([GX[k], GX[k] + 13.5 * math.cos(math.radians(GA[k]))], [GY[k], GY[k] + 13.5 * math.sin(math.radians(GA[k]))],
            color=MAU_NON[k], linewidth=1.2, linestyle=(0, (2, 2)), zorder=1.2)
ax.add_patch(FancyBboxPatch((-3.65 + 0.35, -4.1 - 0.35), 9.3, 8.2, boxstyle="round,pad=0,rounding_size=0.9", facecolor=BONG,
                            edgecolor="none", zorder=2))
ax.add_patch(FancyBboxPatch((-3.65, -4.1), 9.3, 8.2, boxstyle="round,pad=0,rounding_size=0.9", facecolor="#2fbf71",
                            edgecolor="#1e8a50", linewidth=1.6, zorder=3))
for (y0, y1) in ((3.0, 4.75), (-4.75, -3.0)):              # bánh N20 Ø 3,42 cm
    ax.add_patch(FancyBboxPatch((-1.71, y0), 3.42, y1 - y0, boxstyle="round,pad=0,rounding_size=0.35", facecolor="#2b2d42",
                                edgecolor="#14151f", linewidth=1.0, zorder=4))
ax.add_patch(FancyBboxPatch((-1.2, -2.6), 4.3, 2.0, boxstyle="round,pad=0,rounding_size=0.25", facecolor="#26324a",
                            edgecolor="#0f1626", zorder=5))
ax.text(0.95, -1.6, "STM32F411\n(Black Pill)", ha="center", va="center", fontsize=6.6, color="white", fontweight="bold", zorder=6)
ax.add_patch(FancyBboxPatch((1.4, 0.4), 1.6, 1.3, boxstyle="round,pad=0,rounding_size=0.2", facecolor="#5b6bff",
                            edgecolor="#2b38c9", zorder=5))
ax.text(2.2, 1.05, "MPU", ha="center", va="center", fontsize=6.2, color="white", fontweight="bold", zorder=6)
ax.add_patch(FancyBboxPatch((-3.2, 0.3), 1.5, 1.8, boxstyle="round,pad=0,rounding_size=0.2", facecolor="#465063",
                            edgecolor="#2b3240", zorder=5))
ax.text(-2.45, 1.2, "DRV\n8833", ha="center", va="center", fontsize=5.6, color="white", fontweight="bold", zorder=6)
ax.add_patch(Circle((4.5, 0.0), 0.45, facecolor="#e8edf3", edgecolor="#6b7686", linewidth=0.9, zorder=6))   # bi đỡ
for k in range(4):
    a = math.radians(GA[k])
    pts = [(GX[k] + dx * math.cos(a) - dy * math.sin(a), GY[k] + dx * math.sin(a) + dy * math.cos(a))
           for dx, dy in ((-0.45, -0.55), (0.45, -0.55), (0.45, 0.55), (-0.45, 0.55))]
    ax.add_patch(Polygon(pts, closed=True, facecolor=MAU_NON[k], edgecolor="#1d2433", linewidth=0.8, zorder=7))
for py in (3.27, -3.27):                                    # mắt dò vạch (mặt đáy, không dùng)
    ax.add_patch(Circle((4.87, py), 0.24, facecolor="white", edgecolor="#c0392b", linewidth=0.8, zorder=6.5))
ax.add_patch(Circle((0, 0), 0.32, facecolor="#e63946", edgecolor="white", linewidth=0.8, zorder=8))
ax.annotate("", xy=(2.4, 0), xytext=(0, 0), arrowprops=dict(arrowstyle="-|>", color="#1d2433", lw=1.3), zorder=8)
ax.annotate("", xy=(0, 2.3), xytext=(0, 0), arrowprops=dict(arrowstyle="-|>", color="#1d2433", lw=1.3), zorder=8)
ax.text(2.55, 0.0, "x", fontsize=7.4, color="white", zorder=8, fontweight="bold", va="center")
ax.text(0.0, 2.45, "y", fontsize=7.4, color="white", zorder=8, fontweight="bold", ha="center")
VT_NHAN = [(16.5, 9.6), (22.0, 3.8), (22.0, -3.8), (16.5, -9.6)]
for k in range(4):
    x, y = VT_NHAN[k]
    ax.plot([GX[k] + 7.8 * math.cos(math.radians(GA[k])), x - 4.2 if k in (1, 2) else x - 3.5],
            [GY[k] + 7.8 * math.sin(math.radians(GA[k])), y], color="#8a93a3", linewidth=0.7, zorder=8)
    toa = ("(%+.2f; %+.2f) cm" % (GX[k], GY[k])).replace(".", ",").replace("-", "−")
    nhan(ax, x, y, TEN[k] + "\n" + toa, mau_nen="white", mau_chu=CHU, vien=MAU_NON[k], co=7.0)
nhan(ax, -5.0, 8.6, "Gốc O: tâm trục bánh\nx hướng mũi xe, y sang trái\nvết bánh 7,2 cm · bánh Ø 3,42 cm",
     mau_nen="white", mau_chu=CHU, vien="#d6dce5", co=6.8)
nhan(ax, -4.0, -8.8, "Khung 9,3 × 8,2 cm (PCB 90,0 × 81,5 mm)\nmắt dò vạch ITR1502 (+4,87; ±3,27): chưa dùng",
     mau_nen="white", mau_chu=CHU, vien="#d6dce5", co=6.8)
ax.set_xlim(-10, 28)
ax.set_ylim(-15, 15)
ax.set_aspect("equal")
ax.axis("off")
plt.savefig(OUT + "/minh_hoa_robot.png", dpi=250, facecolor="white", bbox_inches="tight", pad_inches=0.05)
plt.close()

# ================= Hình 5.1: thời gian các lượt =================
luot = [("03:47  Lượt 1 (chưa có quét)", 10.3, 1), ("12:18  Lượt 1 (bật quét xuất phát)", 16.2, 1),
        ("12:26  Lượt 2 (bật quét, dừng bánh để tìm đường)", 22.8, 2), ("12:28  Lượt 1 (bật quét xuất phát)", 16.4, 1),
        ("12:30  Lượt 2 (bật quét, dừng bánh để tìm đường)", 23.7, 2), ("12:51  Lượt 2 (tắt quét, đổi đường khi đang chạy)", 15.1, 2),
        ("13:03  Lượt 2 (thêm xoay êm, gộp góc A*)", 15.9, 2)]
fig, ax = plt.subplots(figsize=(7.0, 3.5))
y = list(range(len(luot)))[::-1]
for yi, (ten, t, l) in zip(y, luot):
    mau, dam = (XANH, XANH_DAM) if l == 1 else (CAM_DUONG, "#c94a1a")
    ax.add_patch(FancyBboxPatch((0.25, yi - 0.30 - 0.06), t, 0.6, boxstyle="round,pad=0,rounding_size=0.22",
                                mutation_aspect=0.12, facecolor=BONG, edgecolor="none", zorder=1))
    ax.add_patch(FancyBboxPatch((0, yi - 0.30), t, 0.6, boxstyle="round,pad=0,rounding_size=0.22", mutation_aspect=0.12,
                                facecolor=mau, edgecolor=dam, linewidth=1.0, zorder=2))
    ax.text(t + 0.45, yi, f"{t:.1f} s".replace(".", ","), va="center", ha="left", fontsize=8.6, color=CHU, fontweight="bold")
ax.set_yticks(y)
ax.set_yticklabels([x[0] for x in luot], fontsize=8.4, color=CHU)
ax.set_xlabel("Thời gian từ lúc xuất phát tới khi về đích (s)", color=CHU2)
ax.set_xlim(0, 27)
ax.set_ylim(-0.7, len(luot) - 0.3)
ax.grid(axis="x", color="#e9ecf1", linewidth=0.8)
ax.set_axisbelow(True)
for sp in ("top", "right", "left"):
    ax.spines[sp].set_visible(False)
ax.spines["bottom"].set_color("#c9ced8")
ax.tick_params(axis="y", length=0)
ax.tick_params(axis="x", colors=CHU2)
ax.legend(handles=[Patch(facecolor=XANH, edgecolor=XANH_DAM, label="Lượt 1 (sân chưa có vật cản ngẫu nhiên)"),
                   Patch(facecolor=CAM_DUONG, edgecolor="#c94a1a", label="Lượt 2 (có vật cản ngẫu nhiên)")],
          loc="lower center", bbox_to_anchor=(0.35, 1.0), ncol=2, fontsize=8.2, frameon=False)
fig.tight_layout()
plt.savefig(OUT + "/minh_hoa_thoi_gian.png", dpi=250, facecolor="white")
plt.close()
print("ok")
