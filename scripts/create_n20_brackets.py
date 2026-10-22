import sys
from build123d import *

# ==========================================
# CONSTANTS & PARAMETERS (in mm)
# ==========================================
# N20 Gearbox nominal dimensions: 12.0 mm wide x 10.0 mm high x 9.0 mm long
# FDM 3D printing tolerances: +0.3mm clearance on inner cavity
BOX_W = 12.3          # cavity width
BOX_H = 10.3          # cavity height
BOX_L = 9.3           # cavity length

SHAFT_D = 3.0         # shaft diameter
COLLAR_D = 6.0        # front collar clearance diameter
COLLAR_L = 1.0        # collar clearance depth

SCREW_PITCH = 18.1    # distance between M2 mounting holes
HOLE_D = 2.4          # M2 screw through-hole diameter (clearance)
NUT_AF = 4.4          # M2 hex nut width across flats
NUT_DEPTH = 2.0       # M2 hex nut pocket depth

BASE_ELEVATION = 6.0  # height from PCB to bottom of motor gearbox

FRONT_WALL_THICK = 1.5
SIDE_WALL_THICK = 2.5
TOP_WALL_THICK = 2.0
TOTAL_W = 25.0        # outer width across mounting ears
EAR_W = (TOTAL_W - BOX_W) / 2 # ~ 6.35 mm each side

# ==========================================
# 1. INTEGRATED BASE (ĐẾ NÂNG 6MM DƯỚI)
# ==========================================
# Sits on PCB (Z=0 to Z=6.0 mm).
# Contains a cradle for bottom half of gearbox (depth = 3.0 mm into top of base, or base top is at 6.0mm and motor sits on it).
# Let's verify motor center:
# Motor bottom must be at Z = 6.0 mm above PCB!
# So the surface on which the motor rests is at Z = 6.0 mm!
# The ears on left and right extend from Z=0 to Z=6.0 mm.
# The base has a front lip (front flange) stopping forward slip, and side alignment ridges.

def create_integrated_base():
    with BuildPart() as base:
        # Main solid block: Width = TOTAL_W (25mm), Length = BOX_L + FRONT_WALL_THICK (10.8mm), Height = BASE_ELEVATION (6mm)
        # We center at X=0, Y from 0 to (BOX_L + FRONT_WALL_THICK), Z from 0 to BASE_ELEVATION
        with BuildSketch(Plane.XY) as sk:
            Rectangle(TOTAL_W, BOX_L + FRONT_WALL_THICK)
        extrude(amount=BASE_ELEVATION)
        
        # Now add side guide ridges and front wall above Z = BASE_ELEVATION:
        # Height of side guides: 3.0 mm above Z = 6.0 (total Z = 9.0)
        with BuildSketch(Plane.XY.offset(BASE_ELEVATION)) as sk2:
            # Front wall
            with Locations((0, (BOX_L + FRONT_WALL_THICK)/2 - FRONT_WALL_THICK/2)):
                Rectangle(TOTAL_W, FRONT_WALL_THICK)
            # Left ear ridge
            with Locations((-TOTAL_W/2 + EAR_W/2, 0)):
                Rectangle(EAR_W, BOX_L + FRONT_WALL_THICK)
            # Right ear ridge
            with Locations((TOTAL_W/2 - EAR_W/2, 0)):
                Rectangle(EAR_W, BOX_L + FRONT_WALL_THICK)
        extrude(amount=3.0)
        
        # Front shaft & collar U-slot in the front wall:
        # Motor centerline is at X=0, Z = BASE_ELEVATION + BOX_H/2 = 6.0 + 5.15 = 11.15 mm
        # In base, front wall goes up to Z = 9.0 mm.
        # We cut a U-slot from top down to clear collar (collar bottom is at 11.15 - 3.0 = 8.15 mm)
        with BuildSketch(Plane.XZ.offset((BOX_L + FRONT_WALL_THICK)/2)) as sk_cut:
            with Locations((0, BASE_ELEVATION + 5.15)):
                Circle(COLLAR_D / 2)
                # cut upward slot
                with Locations((0, 3)):
                    Rectangle(COLLAR_D, 6)
        extrude(amount=-FRONT_WALL_THICK * 2, mode=Mode.SUBTRACT)
        
        # Two M2 screw clearance holes through the ears:
        # Located at X = -SCREW_PITCH/2 and +SCREW_PITCH/2, Y = 0 (middle of the bracket)
        with BuildSketch(Plane.XY) as sk_holes:
            with Locations((-SCREW_PITCH/2, 0), (SCREW_PITCH/2, 0)):
                Circle(HOLE_D / 2)
        extrude(amount=BASE_ELEVATION + 5.0, mode=Mode.SUBTRACT)
        
        # Side rivet / gear relief grooves on the inner walls:
        with BuildSketch(Plane.YZ.offset(-BOX_W/2)) as sk_groove_l:
            with Locations((0, BASE_ELEVATION + 2.5)):
                Rectangle(BOX_L - 1.0, 4.0)
        extrude(amount=0.8, mode=Mode.SUBTRACT)
        
        with BuildSketch(Plane.YZ.offset(BOX_W/2)) as sk_groove_r:
            with Locations((0, BASE_ELEVATION + 2.5)):
                Rectangle(BOX_L - 1.0, 4.0)
        extrude(amount=-0.8, mode=Mode.SUBTRACT)
        
    return base.part

# ==========================================
# 2. INTEGRATED CAP (NẮP KẸP TRÊN)
# ==========================================
# Clamps over the top of the gearbox.
# Fits between Z = 9.0 and Z = 6.0 + BOX_H + TOP_WALL_THICK = 6.0 + 10.3 + 2.0 = 18.3 mm.
# The ears on left and right sit at Z = 9.0 and extend up to Z = 13.0 mm (thickness 4.0 mm).
# Top bridges over the motor at Z = 16.3 to 18.3 mm.
# Has hex nut pockets on top of the ears for M2 nuts!

def create_integrated_cap():
    with BuildPart() as cap:
        # We model the cap oriented for 3D printing (flat top down or flat bottom down)
        # Let's model in global coordinates matching the base:
        # Left ear: X from -TOTAL_W/2 to -BOX_W/2, Y from -(BOX_L + FRONT_WALL_THICK)/2 to +(BOX_L + FRONT_WALL_THICK)/2
        # Right ear: X from +BOX_W/2 to +TOTAL_W/2
        # Top bridge: X from -TOTAL_W/2 to +TOTAL_W/2, Z from (BASE_ELEVATION + BOX_H) to (BASE_ELEVATION + BOX_H + TOP_WALL_THICK)
        
        # Base ear level: Z = 9.0 mm to Z = 13.5 mm (thickness 4.5 mm)
        # Top bridge: Z = 13.5 to 18.3 mm
        # Front face lip: covers front top to prevent forward movement
        
        # Let's create the solid inverted U-shape:
        with BuildSketch(Plane.XZ) as sk_u:
            # Outer profile:
            # from X = -TOTAL_W/2 to +TOTAL_W/2
            # Z from 9.0 to 18.3
            with BuildLine():
                l1 = Line((-TOTAL_W/2, 9.0), (-TOTAL_W/2, 13.5))
                l2 = Line((-TOTAL_W/2, 13.5), (-BOX_W/2 - 1.5, 13.5))
                l3 = Line((-BOX_W/2 - 1.5, 13.5), (-BOX_W/2 - 1.5, 18.3))
                l4 = Line((-BOX_W/2 - 1.5, 18.3), (BOX_W/2 + 1.5, 18.3))
                l5 = Line((BOX_W/2 + 1.5, 18.3), (BOX_W/2 + 1.5, 13.5))
                l6 = Line((BOX_W/2 + 1.5, 13.5), (TOTAL_W/2, 13.5))
                l7 = Line((TOTAL_W/2, 13.5), (TOTAL_W/2, 9.0))
                l8 = Line((TOTAL_W/2, 9.0), (BOX_W/2, 9.0))
                l9 = Line((BOX_W/2, 9.0), (BOX_W/2, BASE_ELEVATION + BOX_H))
                l10 = Line((BOX_W/2, BASE_ELEVATION + BOX_H), (-BOX_W/2, BASE_ELEVATION + BOX_H))
                l11 = Line((-BOX_W/2, BASE_ELEVATION + BOX_H), (-BOX_W/2, 9.0))
                l12 = Line((-BOX_W/2, 9.0), (-TOTAL_W/2, 9.0))
            make_face()
            
        extrude(amount=(BOX_L + FRONT_WALL_THICK)/2, both=True)
        
        # Front retention lip at front:
        with BuildSketch(Plane.XY.offset(BASE_ELEVATION + BOX_H)) as sk_lip:
            with Locations((0, (BOX_L + FRONT_WALL_THICK)/2 - FRONT_WALL_THICK/2)):
                Rectangle(BOX_W + 3.0, FRONT_WALL_THICK)
        extrude(amount=-2.5) # lip extends down 2.5mm from top
        
        # Two M2 clearance holes:
        with BuildSketch(Plane.XY.offset(8.0)) as sk_h:
            with Locations((-SCREW_PITCH/2, 0), (SCREW_PITCH/2, 0)):
                Circle(HOLE_D / 2)
        extrude(amount=10.0, mode=Mode.SUBTRACT)
        
        # M2 Hex nut pockets on top of ears:
        # Center at X = -SCREW_PITCH/2, +SCREW_PITCH/2, Y = 0, at Z = 13.5 mm down 2.2 mm
        with BuildSketch(Plane.XY.offset(13.5)) as sk_nut:
            with Locations((-SCREW_PITCH/2, 0), (SCREW_PITCH/2, 0)):
                RegularPolygon(radius=NUT_AF / (3**0.5), side_count=6, major_radius=False)
        extrude(amount=-NUT_DEPTH, mode=Mode.SUBTRACT)
        
        # Side relief grooves inside cap:
        with BuildSketch(Plane.YZ.offset(-BOX_W/2)) as sk_g_l:
            with Locations((0, BASE_ELEVATION + 8.0)):
                Rectangle(BOX_L - 1.0, 4.0)
        extrude(amount=0.8, mode=Mode.SUBTRACT)
        
        with BuildSketch(Plane.YZ.offset(BOX_W/2)) as sk_g_r:
            with Locations((0, BASE_ELEVATION + 8.0)):
                Rectangle(BOX_L - 1.0, 4.0)
        extrude(amount=-0.8, mode=Mode.SUBTRACT)
        
    return cap.part

print("Generating 3D models with build123d...")
base_part = create_integrated_base()
cap_part = create_integrated_cap()

# Export STL and STEP
export_stl(base_part, "hardware/3dmodels/N20_Integrated_Base_6mm.stl")
export_step(base_part, "hardware/3dmodels/N20_Integrated_Base_6mm.step")

export_stl(cap_part, "hardware/3dmodels/N20_Integrated_Cap.stl")
export_step(cap_part, "hardware/3dmodels/N20_Integrated_Cap.step")

print("Files successfully generated in hardware/3dmodels/:")
print(" - N20_Integrated_Base_6mm.stl")
print(" - N20_Integrated_Base_6mm.step")
print(" - N20_Integrated_Cap.stl")
print(" - N20_Integrated_Cap.step")
