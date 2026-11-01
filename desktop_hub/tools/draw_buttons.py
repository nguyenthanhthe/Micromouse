import matplotlib.pyplot as plt
import matplotlib.patches as patches

# Coordinates from KiCad
# SW4: center (158.1, 61.56)
#   Pad 1 (BTN_START): (162.0, 61.56), size 1.5x1.5
#   Pad 2 (GND): (154.2, 61.56), size 1.5x1.5
# SW3: center (158.1, 68.17)
#   Pad 1 (BTN_MODE): (162.0, 68.17), size 1.5x1.5
#   Pad 2 (GND): (154.2, 68.17), size 1.5x1.5
# Text:
#   "MODE (PB5)" at (158.105, 64.842)
#   "START (PA15)" at (157.988, 70.993)

fig, ax = plt.subplots(figsize=(8, 8))

# Draw SW4
rect4 = patches.Rectangle((158.1 - 3, 61.56 - 1.5), 6, 3, linewidth=2, edgecolor='cyan', facecolor='none')
ax.add_patch(rect4)
ax.add_patch(patches.Rectangle((162.0 - 0.75, 61.56 - 0.75), 1.5, 1.5, facecolor='red', alpha=0.7))
ax.add_patch(patches.Rectangle((154.2 - 0.75, 61.56 - 0.75), 1.5, 1.5, facecolor='gray', alpha=0.7))
ax.text(158.1, 61.56, "NÚT TRÊN (SW4)\nNet: BTN_START (PA15)", color='cyan', ha='center', va='center', fontsize=9, fontweight='bold')
ax.text(162.0, 60.2, "Pad 1: PA15", color='red', ha='center', fontsize=8)
ax.text(154.2, 60.2, "Pad 2: GND", color='black', ha='center', fontsize=8)

# Draw SW3
rect3 = patches.Rectangle((158.1 - 3, 68.17 - 1.5), 6, 3, linewidth=2, edgecolor='magenta', facecolor='none')
ax.add_patch(rect3)
ax.add_patch(patches.Rectangle((162.0 - 0.75, 68.17 - 0.75), 1.5, 1.5, facecolor='green', alpha=0.7))
ax.add_patch(patches.Rectangle((154.2 - 0.75, 68.17 - 0.75), 1.5, 1.5, facecolor='gray', alpha=0.7))
ax.text(158.1, 68.17, "NÚT DƯỚI (SW3)\nNet: BTN_MODE (PB5)", color='magenta', ha='center', va='center', fontsize=9, fontweight='bold')
ax.text(162.0, 66.8, "Pad 1: PB5", color='green', ha='center', fontsize=8)
ax.text(154.2, 66.8, "Pad 2: GND", color='black', ha='center', fontsize=8)

# Draw Silkscreen text
ax.text(158.105, 64.842, "Silkscreen: 'MODE (PB5)'", color='orange', ha='center', va='center', fontsize=11, fontweight='bold', bbox=dict(facecolor='yellow', alpha=0.3))
ax.text(157.988, 70.993, "Silkscreen: 'START (PA15)'", color='orange', ha='center', va='center', fontsize=11, fontweight='bold', bbox=dict(facecolor='yellow', alpha=0.3))

ax.set_xlim(150, 166)
ax.set_ylim(73, 58)  # Inverted Y for PCB view
ax.set_title("VỊ TRÍ THỰC TẾ TRÊN PCB: SW4 (PA15) và SW3 (PB5)\n(Chú ý vị trí chữ in Silkscreen nằm ở dưới mỗi nút!)", fontsize=12, pad=15)
ax.set_xlabel("X (mm)")
ax.set_ylabel("Y (mm)")
ax.grid(True, linestyle='--', alpha=0.5)

plt.tight_layout()
plt.savefig("C:/Users/Admin/.gemini/antigravity/brain/4a0c6f10-88cb-44bb-9c77-d99a6b6df642/buttons_layout_diagram.png", dpi=150)
print("Saved buttons_layout_diagram.png")
