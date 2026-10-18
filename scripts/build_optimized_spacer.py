import sys
from build123d import *
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
import trimesh

# ==========================================
# Optimized Contoured N20 Spacer (Bo cong như gá N20)
# ==========================================
ear_r = 4.25       # Bán kính tai bắt vít (đường kính 8.5mm)
hole_x = 9.0       # Tâm 2 lỗ vít cách nhau 18.0mm (+/- 9.0mm)
hole_d = 2.5       # Lỗ xỏ bu-lông M2 (đường kính 2.5mm)
w_motor = 11.8     # Bề rộng thân đỡ: 11.8mm (ôm khít đáy động cơ 12mm, không chìa ra ngoài)
h_base = 6.0       # Chiều cao nâng chuẩn: 6.0mm

y_front = 4.25     # Mép trước tai
y_back = -21.0     # Mép sau đỡ trọn vẹn thân motor N20, để hở giắc cắm encoder
rear_corner_r = 2.5 # Bo tròn 2 góc sau
neck_fillet_r = 2.0 # Bo tròn thắt eo chuyển tiếp giữa tai và thân

with BuildPart() as p:
    # 1. Tạo sketch 2D biên dạng bo cong mượt mà
    with BuildSketch(Plane.XY) as sk:
        # Thân chính (bed) đỡ động cơ
        bed_len = y_front - y_back
        bed_center_y = (y_front + y_back) / 2.0
        with Locations((0, bed_center_y)):
            Rectangle(w_motor, bed_len)
            
        # Cầu nối 2 tai
        with Locations((0, 0)):
            Rectangle(hole_x * 2, ear_r * 2)
            
        # 2 Tai tròn xỏ vít
        with Locations((-hole_x, 0)):
            Circle(ear_r)
        with Locations((hole_x, 0)):
            Circle(ear_r)
            
    # Đùn khối cao 6.0mm
    extrude(amount=h_base)
    
    # 2. Bo tròn các cạnh đứng (Vertical Edges):
    # - 2 góc sau cùng (Y = y_back): bo tròn R = 2.5mm
    # - Các góc chuyển tiếp thắt eo (neck): bo tròn R = 2.0mm
    # Lấy các cạnh song song trục Z
    z_edges = p.edges().filter_by(Axis.Z)
    
    # Cạnh sau cùng (gần y_back)
    rear_edges = [e for e in z_edges if abs(e.center().Y - y_back) < 0.5 and abs(e.center().X) > w_motor/2 - 0.5]
    if rear_edges:
        fillet(rear_edges, radius=rear_corner_r)
        
    # Cạnh thắt eo (neck transitions)
    # Cập nhật lại z_edges sau khi fillet
    z_edges_now = p.edges().filter_by(Axis.Z)
    neck_edges = [e for e in z_edges_now if -ear_r - 0.2 < e.center().Y < -ear_r + 0.5 and 5.0 < abs(e.center().X) < 7.5]
    if neck_edges:
        fillet(neck_edges, radius=neck_fillet_r)
        
    # 3. Đục 2 lỗ vít M2
    with Locations((-hole_x, 0, 0), (hole_x, 0, 0)):
        Cylinder(radius=hole_d / 2.0, height=h_base * 4, mode=Mode.SUBTRACT)
        
    # 4. Bo vát nhẹ mép trên (Top edges) để nhìn mượt mà như chi tiết đúc/CNC của gá N20
    top_edges = p.edges().filter_by(Axis.Z, reverse=True) # các cạnh nằm ngang
    # Lọc các cạnh ở mặt trên Z = h_base
    top_outer_edges = [e for e in top_edges if abs(e.center().Z - h_base) < 0.1 and not any(abs(e.center().X - hx) < 2.0 and abs(e.center().Y) < 2.0 for hx in [-hole_x, hole_x])]
    try:
        fillet(top_outer_edges, radius=0.6)
    except Exception as e:
        print(f"Top edge fillet skipped: {e}")

part = p.part

# Xuất file STEP, STP, STL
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

# Load mesh in trimesh and render 3D preview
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

ax.set_xlabel('X (mm) [Chiều ngang bo mạch]', fontsize=10, labelpad=10)
ax.set_ylabel('Y (mm) [Trục Động cơ]', fontsize=10, labelpad=10)
ax.set_zlabel('Z (mm) [Độ dày nâng 6mm]', fontsize=10, labelpad=10)
ax.set_title('Bệ Lót Động Cơ N20 Tối Ưu (Bo Cong Ôm Sát Như Gá N20, Tránh Chạm STM32)', fontsize=12, fontweight='bold', pad=15)

ax.view_init(elev=35, azim=-55)

# Text annotations
ax.text(-hole_x, 0, 7.0, "Tai tròn R=4.25mm\n(Lỗ M2, tâm 18mm)", color='#03045e', fontsize=8, fontweight='bold', ha='center')
ax.text(hole_x, 0, 7.0, "Tai tròn R=4.25mm\n(Lỗ M2, tâm 18mm)", color='#03045e', fontsize=8, fontweight='bold', ha='center')
ax.text(0, -5.0, 7.0, "Thắt eo bo cong R=2mm\n(Tránh cấn chân STM32)", color='#d00000', fontsize=8, fontweight='bold', ha='center')
ax.text(0, -18.0, 7.0, "Đỡ thân motor phẳng\n(Rộng 11.8mm, góc bo R=2.5mm)", color='#7209b7', fontsize=8, fontweight='bold', ha='center')

plt.tight_layout()
preview_file = 'C:/Users/Admin/.gemini/antigravity/brain/be1425a9-4f4c-49cf-bc66-48de37791bb6/n20_spacer_optimized_preview.png'
plt.savefig(preview_file)
print(f"Saved preview: {preview_file}")
sys.stdout.flush()
