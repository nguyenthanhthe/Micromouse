import sys
import os
os.environ['MPLCONFIGDIR'] = 'd:/Temp'
from build123d import *
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
import trimesh
from shapely.geometry import Point, box, Polygon as SPoly
from shapely.ops import unary_union

# ==========================================
# Ultra-Slim Contoured N20 Spacer (Anti-Collision)
# ==========================================
hole_x = 9.0        # Tâm 2 lỗ vít M2 cách nhau đúng 18.0mm (+/- 9.0mm)
hole_d = 2.5        # Đường kính lỗ vít M2
h_base = 6.0        # Chiều cao nâng chuẩn 6.0mm
w_motor = 11.6      # Bề rộng thân đỡ (nhỏ hơn thân motor 12mm một chút, ôm gọn dưới đáy)
y_front = 3.2       # Thu gọn mép trước
y_back = -20.0      # Mép sau đỡ hết thân motor, chừa toàn bộ mạch encoder

# Tạo profile 2D với tai vát góc chống va chạm
ear_r = 3.3         # Bán kính tai ôm quanh lỗ vít (đủ thịt chịu lực siết ốc M2)
c_l = Point(-hole_x, 0).buffer(ear_r, resolution=64)
c_r = Point(hole_x, 0).buffer(ear_r, resolution=64)

bridge = box(-hole_x, -ear_r, hole_x, ear_r)
bed = box(-w_motor/2, y_back, w_motor/2, y_front)

raw_profile = unary_union([c_l, c_r, bridge, bed])

# Vát 4 góc ngoài của tai để loại bỏ hoàn toàn góc nhọn hướng về phía STM32
cut_size = 2.4
cuts = [
    SPoly([(hole_x + ear_r - cut_size, ear_r + 0.1), (hole_x + ear_r + 0.5, ear_r + 0.1), 
           (hole_x + ear_r + 0.5, ear_r - cut_size), (hole_x + ear_r - cut_size, ear_r + 0.1)]),
    SPoly([(hole_x + ear_r - cut_size, -ear_r - 0.1), (hole_x + ear_r + 0.5, -ear_r - 0.1), 
           (hole_x + ear_r + 0.5, -ear_r + cut_size), (hole_x + ear_r - cut_size, -ear_r - 0.1)]),
    SPoly([(-hole_x - ear_r + cut_size, ear_r + 0.1), (-hole_x - ear_r - 0.5, ear_r + 0.1), 
           (-hole_x - ear_r - 0.5, ear_r - cut_size), (-hole_x - ear_r + cut_size, ear_r + 0.1)]),
    SPoly([(-hole_x - ear_r + cut_size, -ear_r - 0.1), (-hole_x - ear_r - 0.5, -ear_r - 0.1), 
           (-hole_x - ear_r - 0.5, -ear_r + cut_size), (-hole_x - ear_r + cut_size, -ear_r - 0.1)])
]

trimmed_profile = raw_profile
for c in cuts:
    trimmed_profile = trimmed_profile.difference(c)

# Bo tròn các góc chuyển tiếp (fillet 1.2mm)
smooth_profile = trimmed_profile.buffer(1.0, resolution=32).buffer(-1.0, resolution=32)

ext_coords = [(float(pt[0]), float(pt[1])) for pt in smooth_profile.exterior.coords][:-1]

with BuildPart() as p:
    with BuildSketch(Plane.XY):
        Polygon(ext_coords)
    extrude(amount=h_base)
    
    # Khoan 2 lỗ vít M2
    with Locations((-hole_x, 0, 0), (hole_x, 0, 0)):
        Cylinder(radius=hole_d / 2.0, height=h_base * 4, mode=Mode.SUBTRACT)

part = p.part

step_path = "hardware/3dmodels/N20_Spacer_6mm.step"
stp_path = "hardware/3dmodels/N20_Spacer_6mm.stp"
stl_path = "hardware/3dmodels/N20_Spacer_6mm.stl"

export_step(part, step_path)
export_step(part, stp_path)
export_stl(part, stl_path)

print("=== EXPORT SUCCESSFUL ===")
print(f"STEP: {step_path}")
print(f"STP:  {stp_path}")
print(f"STL:  {stl_path}")
bb = part.bounding_box()
print(f"Bounding Box: X=[{bb.min.X:.2f}, {bb.max.X:.2f}], Y=[{bb.min.Y:.2f}, {bb.max.Y:.2f}], Z=[{bb.min.Z:.2f}, {bb.max.Z:.2f}]")
print(f"Dimensions: Width={bb.max.X - bb.min.X:.2f} mm, Length={bb.max.Y - bb.min.Y:.2f} mm, Height={bb.max.Z - bb.min.Z:.2f} mm")

# Render 3D preview
mesh = trimesh.load(stl_path)
fig = plt.figure(figsize=(10, 8), dpi=150)
ax = fig.add_subplot(111, projection='3d')

v = mesh.vertices
f = mesh.faces
poly3d = [[v[idx] for idx in face] for face in f]
collection = Poly3DCollection(poly3d, alpha=0.92, edgecolor='#1b3a4b', linewidths=0.2)
collection.set_facecolor('#00b4d8')
ax.add_collection3d(collection)

ax.set_xlim([bb.min.X - 2, bb.max.X + 2])
ax.set_ylim([bb.min.Y - 2, bb.max.Y + 2])
ax.set_zlim([0, 8])

ax.set_xlabel('X (mm) [Transverse]', fontsize=10, labelpad=10)
ax.set_ylabel('Y (mm) [Trục Động cơ]', fontsize=10, labelpad=10)
ax.set_zlabel('Z (mm) [Chiều cao nâng 6mm]', fontsize=10, labelpad=10)
ax.set_title('Bệ Lót N20 Ultra-Slim (Vát Góc Tai Bắt Vít, Chống Va Chạm STM32 100%)', fontsize=12, fontweight='bold', pad=15)
ax.view_init(elev=35, azim=-55)

plt.tight_layout()
preview_file = 'C:/Users/Admin/.gemini/antigravity/brain/be1425a9-4f4c-49cf-bc66-48de37791bb6/n20_spacer_ultraslim_preview.png'
plt.savefig(preview_file)
print(f"Saved preview: {preview_file}")
sys.stdout.flush()
