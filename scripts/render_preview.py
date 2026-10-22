import matplotlib.pyplot as plt
from mpl_toolkits.mplot3d import Axes3D
from mpl_toolkits.mplot3d.art3d import Poly3DCollection
import trimesh
import numpy as np

# Load meshes
base = trimesh.load('hardware/3dmodels/N20_Integrated_Base_6mm.stl')
cap = trimesh.load('hardware/3dmodels/N20_Integrated_Cap.stl')

fig = plt.figure(figsize=(10, 8), dpi=150)
ax = fig.add_subplot(111, projection='3d')

# Downsample for faster rendering if needed
base_tri = Poly3DCollection(base.triangles, alpha=0.85, edgecolor='black', linewidth=0.2)
base_tri.set_facecolor('#2980b9') # Blue for base
ax.add_collection3d(base_tri)

cap_tri = Poly3DCollection(cap.triangles, alpha=0.85, edgecolor='black', linewidth=0.2)
cap_tri.set_facecolor('#e67e22') # Orange for cap
ax.add_collection3d(cap_tri)

ax.set_xlim(-15, 15)
ax.set_ylim(-15, 15)
ax.set_zlim(0, 22)

ax.set_xlabel('X (mm) - Width')
ax.set_ylabel('Y (mm) - Length')
ax.set_zlabel('Z (mm) - Height')
ax.set_title('Redesigned N20 Gearbox Mount (Base 6mm [Blue] + Cap [Orange])\nHole Pitch: 18.1mm | Gearbox Pocket: 12.3x10.3mm with Relief Grooves', fontsize=11, fontweight='bold')

ax.view_init(elev=28, azim=45)
plt.tight_layout()
plt.savefig('hardware/3dmodels/preview_n20_bracket.png')
print('Preview image saved to hardware/3dmodels/preview_n20_bracket.png')
