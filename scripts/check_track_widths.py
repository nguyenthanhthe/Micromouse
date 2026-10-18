import re
from collections import defaultdict

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

# Pattern for segment:
# (segment (start X Y) (end X Y) (width W) (layer L) (net "NET_NAME") ...)
seg_pattern = re.compile(r'\(segment\s+\(start\s+([-\d.]+)\s+([-\d.]+)\)\s+\(end\s+([-\d.]+)\s+([-\d.]+)\)\s+\(width\s+([-\d.]+)\)\s+\(layer\s+"([^"]+)"\)\s+\(net\s+"([^"]+)"\)', re.DOTALL)

segments_by_net = defaultdict(list)
for m in seg_pattern.finditer(text):
    x1, y1, x2, y2, w, layer, net_name = float(m.group(1)), float(m.group(2)), float(m.group(3)), float(m.group(4)), float(m.group(5)), m.group(6), m.group(7)
    segments_by_net[net_name].append((x1, y1, x2, y2, w, layer))

print(f"Total nets with segments: {len(segments_by_net)}")
print(f"Total track segments: {sum(len(v) for v in segments_by_net.values())}")

print("\n" + "="*60)
print("ALL NETS AND THEIR TRACK WIDTHS:")
print("="*60)

for net_name in sorted(segments_by_net.keys()):
    segs = segments_by_net[net_name]
    widths = sorted(set(s[4] for s in segs))
    width_counts = {w: sum(1 for s in segs if s[4] == w) for w in widths}
    status = "OK" if len(widths) == 1 else "MIXED/INCONSISTENT!"
    print(f"{net_name:25s}: {status:18s} | Segments: {len(segs):3d} | Widths: {width_counts}")

print("\n" + "="*60)
print("DETAILED INVESTIGATION OF MIXED-WIDTH NETS:")
print("="*60)
for net_name, segs in segments_by_net.items():
    widths = sorted(set(s[4] for s in segs))
    if len(widths) > 1:
        print(f"\nNet: '{net_name}'")
        for w in widths:
            w_segs = [s for s in segs if s[4] == w]
            print(f"  Width {w:4.2f} mm: {len(w_segs):2d} segments")
            for s in w_segs[:5]:
                print(f"     ({s[0]:.2f}, {s[1]:.2f}) -> ({s[2]:.2f}, {s[3]:.2f}) on {s[5]}")

