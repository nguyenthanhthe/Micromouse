import sys
from build123d import *

# ==========================================
# Exact Dimensions from TheGioiIC N20 Drawings
# ==========================================
ear_r = 4.25        # Ear radius (diameter 8.5mm)
hole_x = 9.0        # Pitch = 18.0mm (+/- 9.0mm from center)
w_total = 26.6      # Total bracket width
w_inner = 14.8      # Central bed width (inside 15.0mm bracket arch)
ear_w = 5.8         # Width of each ear
h_base = 6.0        # 6.0mm elevation under motor and ears
hole_d = 2.5        # M2 clearance hole (diameter 2.5mm)
y_front = 4.25      # Front tip of ears
y_back_bracket = -13.05 # Rear edge of bracket
y_back_motor = -25.0    # Rear edge of motor cradle bed

rail_h = 2.0        # Height of side guide rails (Z: 6.0 to 8.0mm)
channel_w = 12.4    # Motor width 12.0mm + 0.4mm tolerance

with BuildPart() as spacer:
    # 1. Base footprint sketch on XY plane
    with BuildSketch(Plane.XY) as base_sk:
        # Central bed rectangle
        bed_len = y_front - y_back_motor
        bed_center_y = (y_front + y_back_motor) / 2.0
        with Locations((0, bed_center_y)):
            Rectangle(w_inner, bed_len)
        
        # Flange connecting the ears
        with Locations((0, 0)):
            Rectangle(w_total, ear_r * 2)
            
        # Left and Right ear circular ends
        with Locations((-hole_x, 0)):
            Circle(ear_r)
        with Locations((hole_x, 0)):
            Circle(ear_r)
            
    # Extrude base to 6.0mm
    extrude(amount=h_base)
    
    # 2. Add side retaining cradle rails behind bracket (Y from -13.05 to -25.0)
    rail_len = abs(y_back_motor - y_back_bracket)
    rail_center_y = (y_back_bracket + y_back_motor) / 2.0
    rail_w = (w_inner - channel_w) / 2.0  # (14.8 - 12.4)/2 = 1.2mm
    rail_offset_x = channel_w / 2.0 + rail_w / 2.0 # 6.2 + 0.6 = 6.8mm
    
    # Left rail
    with Locations((-rail_offset_x, rail_center_y, h_base + rail_h / 2.0)):
        Box(rail_w, rail_len, rail_h)
        
    # Right rail
    with Locations((rail_offset_x, rail_center_y, h_base + rail_h / 2.0)):
        Box(rail_w, rail_len, rail_h)
        
    # 3. Drill M2 clearance holes
    with Locations((-hole_x, 0, 0), (hole_x, 0, 0)):
        Cylinder(radius=hole_d / 2.0, height=h_base * 4, mode=Mode.SUBTRACT)

part = spacer.part

# Export STEP files (.step and .stp)
step_path = "hardware/3dmodels/N20_Spacer_6mm.step"
stp_path = "hardware/3dmodels/N20_Spacer_6mm.stp"
stl_path = "hardware/3dmodels/N20_Spacer_6mm.stl"

export_step(part, step_path)
export_step(part, stp_path)
export_stl(part, stl_path)

print("=== STEP & STL Export Successful ===")
print(f"STEP file: {step_path}")
print(f"STP file:  {stp_path}")
print(f"STL file:  {stl_path}")
print(f"Part Volume: {part.volume:.2f} mm3")
bb = part.bounding_box()
print(f"Bounding Box: X=[{bb.min.X:.2f}, {bb.max.X:.2f}], Y=[{bb.min.Y:.2f}, {bb.max.Y:.2f}], Z=[{bb.min.Z:.2f}, {bb.max.Z:.2f}]")
print(f"Dimensions: Width={bb.max.X - bb.min.X:.2f} mm, Length={bb.max.Y - bb.min.Y:.2f} mm, Height={bb.max.Z - bb.min.Z:.2f} mm")
sys.stdout.flush()
