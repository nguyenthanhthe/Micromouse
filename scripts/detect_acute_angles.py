import sys
sys.path.insert(0, 'hardware/KiCadRoutingTools/py_router')
from kicad_parser import parse_kicad_pcb
import math

pcb = parse_kicad_pcb('hardware/Mircomouse.kicad_pcb')

# Check track turns for acute angles (< 85 degrees)
acute_turns = []
segments_by_net = {}
for s in pcb.segments:
    segments_by_net.setdefault(s.net_id, []).append(s)

for net_id, segs in segments_by_net.items():
    net_name = pcb.nets[net_id].name
    for i in range(len(segs)):
        s1 = segs[i]
        v1 = (s1.end_x - s1.start_x, s1.end_y - s1.start_y)
        len1 = math.hypot(v1[0], v1[1])
        if len1 < 1e-4: continue
        for j in range(i + 1, len(segs)):
            s2 = segs[j]
            if s1.layer != s2.layer: continue
            
            # Check if they share an endpoint
            p_shared = None
            d1 = (s1.end_x - s2.start_x)**2 + (s1.end_y - s2.start_y)**2
            d2 = (s1.end_x - s2.end_x)**2 + (s1.end_y - s2.end_y)**2
            d3 = (s1.start_x - s2.start_x)**2 + (s1.start_y - s2.start_y)**2
            d4 = (s1.start_x - s2.end_x)**2 + (s1.start_y - s2.end_y)**2
            
            if d1 < 1e-6:
                vec1 = (s1.start_x - s1.end_x, s1.start_y - s1.end_y)
                vec2 = (s2.end_x - s2.start_x, s2.end_y - s2.start_y)
                pt = (s1.end_x, s1.end_y)
            elif d2 < 1e-6:
                vec1 = (s1.start_x - s1.end_x, s1.start_y - s1.end_y)
                vec2 = (s2.start_x - s2.end_x, s2.start_y - s2.end_y)
                pt = (s1.end_x, s1.end_y)
            elif d3 < 1e-6:
                vec1 = (s1.end_x - s1.start_x, s1.end_y - s1.start_y)
                vec2 = (s2.end_x - s2.start_x, s2.end_y - s2.start_y)
                pt = (s1.start_x, s1.start_y)
            elif d4 < 1e-6:
                vec1 = (s1.end_x - s1.start_x, s1.end_y - s1.start_y)
                vec2 = (s2.start_x - s2.end_x, s2.start_y - s2.end_y)
                pt = (s1.start_x, s1.start_y)
            else:
                continue
            
            # Calculate angle between outgoing vectors
            dot = vec1[0]*vec2[0] + vec1[1]*vec2[1]
            l1 = math.hypot(vec1[0], vec1[1])
            l2 = math.hypot(vec2[0], vec2[1])
            if l1*l2 < 1e-6: continue
            cos_a = max(-1.0, min(1.0, dot / (l1 * l2)))
            angle_deg = math.degrees(math.acos(cos_a))
            if angle_deg < 85.0: # acute angle!
                acute_turns.append((net_name, s1.layer, pt, angle_deg))

print(f"Total acute angles (<85 deg) found: {len(acute_turns)}")
for a in acute_turns[:10]:
    print(f"  Net: {a[0]} on {a[1]} at ({a[2][0]:.2f}, {a[2][1]:.2f}): angle={a[3]:.1f} deg")
