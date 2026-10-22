import re

def analyze_assembly_by_color(filename):
    with open(filename, 'r', errors='ignore') as f:
        text = f.read()

    # Step files link geometry via STYLED_ITEM -> PRESENTATION_STYLE_ASSIGNMENT -> SURFACE_STYLE_USAGE -> SURFACE_SIDE_STYLE -> SURFACE_STYLE_FILL_AREA -> FILL_AREA_STYLE_COLOUR -> COLOUR_RGB
    # Let's map color IDs to RGB
    color_map = {}
    for m in re.finditer(r"#(\d+)\s*=\s*COLOUR_RGB\s*\(\s*'[^']*'\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*,\s*([-\d\.eE]+)\s*\)", text):
        cid = int(m.group(1))
        r, g, b = float(m.group(2)), float(m.group(3)), float(m.group(4))
        color_name = "unknown"
        if r > 0.9 and g > 0.9 and b > 0.9:
            color_name = "WHITE_BRACKET"
        elif r > 0.9 and g > 0.7 and b < 0.6:
            color_name = "YELLOW_GEARBOX"
        elif r < 0.1 and g < 0.1 and b < 0.1:
            color_name = "BLACK_ENCODER"
        else:
            color_name = f"SILVER_MOTOR ({r:.2f},{g:.2f},{b:.2f})"
        color_map[cid] = color_name
        
    print(f"Color map for {filename}:", color_map)

    # Let's find styled items
    # #ID = STYLED_ITEM ( '...', ( #STYLE ), #ITEM )
    styled = re.findall(r"#(\d+)\s*=\s*STYLED_ITEM\s*\(\s*'[^']*'\s*,\s*\(\s*#\d+\s*\)\s*,\s*#(\d+)\s*\)", text)
    print(f"Found {len(styled)} styled items")

analyze_assembly_by_color("hardware/3dmodels/micro-metal-gearmotor-extended-with-1086-bracket.step")
