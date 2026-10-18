import trimesh
import numpy as np
from shapely.geometry import Polygon, Point, box
import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D
from mpl_toolkits.mplot3d.art3d import Poly3DCollection

# ==========================================
# Exact Dimensions from TheGioiIC N20 Drawings
# ==========================================
# Total bracket width: 26.6mm
# Bracket inner arch: 15.0mm (X: -7.5 to +7.5)
# Bracket ears: width 5.8mm, outer edge at +/-13.3mm
# Ear holes: pitch 18.0mm (+/- 9.0mm from center), diameter 2.5mm for M2
# Ear round radius: 4.25mm (diameter 8.5mm, from Y = -4.25 to +4.25)
# Bracket body length: 17.3mm (from front Y = +4.25 to back Y = -13.05)
# N20 Motor total length: ~30.5mm (Gearbox 9.0mm, Motor body 21.5mm)
# Spacer height under motor: 6.0mm (Z: 0 to 6.0mm)
# Spacer length under motor: 25.0mm (from Y = +4.25 to Y = -20.75 or -25.0)

ear_r = 4.25
hole_x = 9.0
w_total = 26.6
w_inner = 14.8   # slightly inside 15.0 to ensure clearance inside bracket arch
ear_w = 5.8
h_base = 6.0     # 6mm height under motor and under bracket ears
hole_d = 2.5     # M2 clearance hole
y_front = 4.25   # front of ears
y_back_bracket = -13.05 # back of bracket
y_back_motor = -25.0    # rear of motor support cradle

# 1. Base 2D profile for the 6.0mm solid foundation:
# - Central bed: X from -w_inner/2 to +w_inner/2, Y from y_back_motor to y_front
# - Left ear: circle center (-hole_x, 0), radius ear_r
# - Right ear: circle center (+hole_x, 0), radius ear_r
# - Connection between ears and body: box from X = -13.3 to +13.3, Y from -ear_r to +ear_r

central_bed_2d = box(-w_inner/2, y_back_motor, w_inner/2, y_front)
c_left = Point(-hole_x, 0).buffer(ear_r, resolution=64)
c_right = Point(hole_x, 0).buffer(ear_r, resolution=64)
ears_connect_2d = box(-w_total/2, -ear_r, w_total/2, ear_r)

base_polygon = central_bed_2d.union(c_left).union(c_right).union(ears_connect_2d)

# Extrude base to 6.0mm
base_mesh = trimesh.creation.extrude_polygon(base_polygon, height=h_base)

# 2. Add side retaining walls / cradle rails behind bracket (from Y = -13.05 to Y = -25.0)
# Height of rails: 2.0mm above bed (Z from 6.0 to 8.0mm)
# Motor width is 12.0mm, channel width is 12.4mm (X from -6.2 to +6.2 is open)
# Left rail: X from -7.4 to -6.2
# Right rail: X from +6.2 to +7.4
rail_h = 2.0
rail_len = abs(y_back_motor - y_back_bracket)
rail_y_center = (y_back_bracket + y_back_motor) / 2.0

rail_left = trimesh.creation.box(extents=[w_inner/2 - 6.2, rail_len, rail_h])
rail_left.apply_translation([-(6.2 + (w_inner/2 - 6.2)/2), rail_y_center, h_base + rail_h/2])

rail_right = trimesh.creation.box(extents=[w_inner/2 - 6.2, rail_len, rail_h])
rail_right.apply_translation([(6.2 + (w_inner/2 - 6.2)/2), rail_y_center, h_base + rail_h/2])

# Combine base and rails
combined = base_mesh.union(rail_left).union(rail_right)

# 3. Create M2 clearance through-holes
hole_left = trimesh.creation.cylinder(radius=hole_d/2, height=h_base * 4, sections=64)
hole_left.apply_translation([-hole_x, 0, h_base/2])

hole_right = trimesh.creation.cylinder(radius=hole_d/2, height=h_base * 4, sections=64)
hole_right.apply_translation([hole_x, 0, h_base/2])

# Subtract holes
final_mesh = combined.difference(hole_left).difference(hole_right)

# Fix normals and check watertightness
final_mesh.fix_normals()

# Export STL
stl_path = 'hardware/3dmodels/N20_Spacer_6mm.stl'
final_mesh.export(stl_path)

print(f"=== N20 Spacer 6mm Generation Successful ===")
print(f"File exported: {stl_path}")
print(f"Watertight: {final_mesh.is_watertight}")
print(f"Volume: {final_mesh.volume:.2f} mm3")
bounds = final_mesh.bounds
print(f"Bounding Box: X=[{bounds[0][0]:.2f}, {bounds[1][0]:.2f}], Y=[{bounds[0][1]:.2f}, {bounds[1][1]:.2f}], Z=[{bounds[0][2]:.2f}, {bounds[1][2]:.2f}]")
print(f"Dimensions: Width={bounds[1][0]-bounds[0][0]:.2f} mm, Length={bounds[1][1]-bounds[0][1]:.2f} mm, Height={bounds[1][2]-bounds[0][2]:.2f} mm")

# ==========================================
# 4. Render High-Res Isometric 3D Visualization
# ==========================================
fig = plt.figure(figsize=(10, 8), dpi=150)
ax = fig.add_subplot(111, projection='3d')

# Get vertices and faces
v = final_mesh.vertices
f = final_mesh.faces
poly3d = [[v[idx] for idx in face] for face in f]

# Render solid with nice cyan / teal color and shaded edges
collection = Poly3DCollection(poly3d, alpha=0.92, edgecolor='#1b3a4b', linewidths=0.3)
collection.set_facecolor('#00b4d8')
ax.add_collection3d(collection)

# Set axis limits
ax.set_xlim([bounds[0][0]-2, bounds[1][0]+2])
ax.set_ylim([bounds[0][1]-2, bounds[1][1]+2])
ax.set_zlim([0, 10])

ax.set_xlabel('X (mm) [Transverse / Tai bắt vít]', fontsize=10, labelpad=10)
ax.set_ylabel('Y (mm) [Trục Động cơ]', fontsize=10, labelpad=10)
ax.set_zlabel('Z (mm) [Chiều cao nâng]', fontsize=10, labelpad=10)

ax.set_title('Miếng Lót Nâng Động Cơ N20 (Cao 6mm, Đỡ Thân & Có 2 Tai Bắt Vít)\nChuẩn Gá N20 TheGioiIC & Micromouse PCB', fontsize=12, fontweight='bold', pad=15)

# View angle: isometric
ax.view_init(elev=32, azim=-55)

# Add annotations explaining parts
ax.text(-hole_x, 0, 7.0, "Tai Bắt Vít M2\n(Trái, Rộng 5.8mm)", color='#03045e', fontsize=8, fontweight='bold', ha='center')
ax.text(hole_x, 0, 7.0, "Tai Bắt Vít M2\n(Phải, Tâm cách 18mm)", color='#03045e', fontsize=8, fontweight='bold', ha='center')
ax.text(0, -6.0, 7.0, "Bệ Đỡ Hộp Số (Cao 6.0mm)\nKẹp dưới Gá N20", color='#d00000', fontsize=8, fontweight='bold', ha='center')
ax.text(0, -19.0, 9.0, "Máng Đỡ Thân Động Cơ\n(Rộng 12.4mm, Gờ cao 2mm)", color='#7209b7', fontsize=8, fontweight='bold', ha='center')

plt.tight_layout()
preview_img = 'C:/Users/Admin/.gemini/antigravity/brain/be1425a9-4f4c-49cf-bc66-48de37791bb6/n20_spacer_preview.png'
plt.savefig(preview_img)
print(f"Rendered preview saved to: {preview_img}")
