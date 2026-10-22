import re

with open("hardware/3dmodels/micro-metal-gearmotor-extended-with-1086-bracket.step", "r", errors="ignore") as f:
    text = f.read()

# Build entity dict for quick lookup
lines = re.findall(r"#(\d+)\s*=\s*([^;]+);", text, re.DOTALL)
entities = {int(k): " ".join(v.split()) for k, v in lines}

# Find color IDs
white_cids = set()
yellow_cids = set()
for eid, v in entities.items():
    if "COLOUR_RGB" in v:
        m = re.findall(r"[-+]?\d*\.\d+[eE]?[-+]?\d*|[-+]?\d+", v)
        if len(m) >= 3:
            r, g, b = float(m[-3]), float(m[-2]), float(m[-1])
            if r > 0.9 and g > 0.9 and b > 0.9:
                white_cids.add(eid)
            elif r > 0.9 and g > 0.7 and b < 0.6:
                yellow_cids.add(eid)

print("White cids:", white_cids)
print("Yellow cids:", yellow_cids)

# Trace up: FILL_AREA_STYLE_COLOUR -> SURFACE_SIDE_STYLE -> PRESENTATION_STYLE_ASSIGNMENT -> STYLED_ITEM -> ITEM
# Or search which STYLED_ITEM uses these colors
# Let's find all STYLED_ITEM
styled_items = {}
for eid, v in entities.items():
    if v.startswith("STYLED_ITEM"):
        # STYLED_ITEM ( '...', ( #style ), #item )
        refs = re.findall(r"#(\d+)", v)
        if len(refs) >= 2:
            styled_items[int(refs[1])] = int(refs[0]) # item_id -> style_id

# Let's find which style_id contains white or yellow
white_styles = set()
yellow_styles = set()
for eid, v in entities.items():
    for w in white_cids:
        if f"#{w}" in v:
            white_styles.add(eid)
    for y in yellow_cids:
        if f"#{y}" in v:
            yellow_styles.add(eid)

# expand styles up to presentation_style_assignment
for _ in range(3):
    for eid, v in entities.items():
        if any(f"#{s}" in v for s in white_styles):
            white_styles.add(eid)
        if any(f"#{s}" in v for s in yellow_styles):
            yellow_styles.add(eid)

print(f"White styles: {len(white_styles)}, Yellow styles: {len(yellow_styles)}")

# Find items
white_items = set()
yellow_items = set()
for item_id, style_id in styled_items.items():
    if style_id in white_styles:
        white_items.add(item_id)
    if style_id in yellow_styles:
        yellow_items.add(item_id)

print(f"White items: {len(white_items)}, Yellow items: {len(yellow_items)}")

# Find cartesian points
pts = {}
for eid, v in entities.items():
    if v.startswith("CARTESIAN_POINT"):
        coords = re.findall(r"[-+]?\d*\.\d+[eE]?[-+]?\d*|[-+]?\d+", v)
        if len(coords) >= 3:
            pts[eid] = (float(coords[-3]), float(coords[-2]), float(coords[-1]))

# For white items and yellow items, find points referenced directly or indirectly
def get_pts_for_items(item_set):
    all_pts = []
    # trace items down to points
    # an item is usually ADVANCED_FACE -> FACE_OUTER_BOUND -> EDGE_LOOP -> ORIENTED_EDGE -> EDGE_CURVE -> VERTEX_POINT -> CARTESIAN_POINT
    # Or just search #id in point definitions or vice versa
    item_str = set(item_set)
    for _ in range(4):
        next_items = set()
        for eid in item_str:
            v = entities.get(eid, "")
            refs = [int(x) for x in re.findall(r"#(\d+)", v)]
            for r in refs:
                if r in pts:
                    all_pts.append(pts[r])
                else:
                    next_items.add(r)
        item_str = next_items
    return all_pts

w_pts = get_pts_for_items(white_items)
y_pts = get_pts_for_items(yellow_items)

if w_pts:
    print("WHITE (Bracket) X range:", min(p[0] for p in w_pts), "to", max(p[0] for p in w_pts))
    print("WHITE (Bracket) Y range:", min(p[1] for p in w_pts), "to", max(p[1] for p in w_pts))
    print("WHITE (Bracket) Z range:", min(p[2] for p in w_pts), "to", max(p[2] for p in w_pts))

if y_pts:
    print("YELLOW (Gearbox) X range:", min(p[0] for p in y_pts), "to", max(p[0] for p in y_pts))
    print("YELLOW (Gearbox) Y range:", min(p[1] for p in y_pts), "to", max(p[1] for p in y_pts))
    print("YELLOW (Gearbox) Z range:", min(p[2] for p in y_pts), "to", max(p[2] for p in y_pts))
