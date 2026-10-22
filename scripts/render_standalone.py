import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
import trimesh

b = trimesh.load('hardware/3dmodels/N20_Gearbox_Bracket.stl')

fig = plt.figure(figsize=(9, 7), dpi=150)
ax = fig.add_subplot(111, projection='3d')

tri = Poly3DCollection(b.triangles, alpha=0.85, edgecolor='black', linewidth=0.2)
tri.set_facecolor('#27ae60') # Green
ax.add_collection3d(tri)

ax.set_xlim(-15, 15)
ax.set_ylim(-15, 15)
ax.set_zlim(0, 15)

ax.set_xlabel('X (mm) - Width')
ax.set_ylabel('Y (mm) - Length')
ax.set_zlabel('Z (mm) - Height')
ax.set_title('Option 2: Standalone N20 Gearbox Bracket (for use with existing Spacer 6mm)\nPocket: 12.3x10.3mm | Hole Pitch: 18.1mm | Nut Pockets M2', fontsize=10, fontweight='bold')

ax.view_init(elev=28, azim=45)
plt.tight_layout()
plt.savefig('hardware/3dmodels/preview_standalone_bracket.png')
print('Saved preview_standalone_bracket.png')
