from build123d import *

# Standalone bracket that sits on top of existing 6mm spacer:
# Total width: 25.0 mm
# Hole pitch: 18.1 mm
# Gearbox cavity: 12.3 mm wide x 10.3 mm high x 9.3 mm long
# Ear thickness: 3.2 mm (sitting at bottom)
# Top bridge thickness: 2.0 mm
# Front retention lip: 1.5 mm thick
# Side gear relief grooves: 0.8 mm deep
# Hex nut pockets on top of ears

BOX_W = 12.3
BOX_H = 10.3
BOX_L = 9.3
FRONT_WALL = 1.5
TOTAL_W = 25.0
SCREW_PITCH = 18.1
HOLE_D = 2.4
NUT_AF = 4.4
NUT_DEPTH = 1.8
EAR_THICK = 3.2
TOP_THICK = 2.0

def create_standalone_bracket():
    with BuildPart() as b:
        # Inverted U-bracket
        # Base of ears is at Z = 0
        # Cavity height is BOX_H = 10.3 mm
        # Total height: BOX_H + TOP_THICK = 12.3 mm
        # Extrusion length: BOX_L + FRONT_WALL = 10.8 mm
        
        with BuildSketch(Plane.XZ) as sk:
            with BuildLine():
                # Outer contour:
                Line((-TOTAL_W/2, 0), (-TOTAL_W/2, EAR_THICK))
                Line((-TOTAL_W/2, EAR_THICK), (-BOX_W/2 - 1.5, EAR_THICK))
                Line((-BOX_W/2 - 1.5, EAR_THICK), (-BOX_W/2 - 1.5, BOX_H + TOP_THICK))
                Line((-BOX_W/2 - 1.5, BOX_H + TOP_THICK), (BOX_W/2 + 1.5, BOX_H + TOP_THICK))
                Line((BOX_W/2 + 1.5, BOX_H + TOP_THICK), (BOX_W/2 + 1.5, EAR_THICK))
                Line((BOX_W/2 + 1.5, EAR_THICK), (TOTAL_W/2, EAR_THICK))
                Line((TOTAL_W/2, EAR_THICK), (TOTAL_W/2, 0))
                # Inner cavity:
                Line((TOTAL_W/2, 0), (BOX_W/2, 0))
                Line((BOX_W/2, 0), (BOX_W/2, BOX_H))
                Line((BOX_W/2, BOX_H), (-BOX_W/2, BOX_H))
                Line((-BOX_W/2, BOX_H), (-BOX_W/2, 0))
                Line((-BOX_W/2, 0), (-TOTAL_W/2, 0))
            make_face()
            
        extrude(amount=(BOX_L + FRONT_WALL)/2, both=True)
        
        # Front retention lip & shaft hole:
        # Front face is at Y = (BOX_L + FRONT_WALL)/2
        with BuildSketch(Plane.XY.offset(BOX_H)) as sk_lip:
            with Locations((0, (BOX_L + FRONT_WALL)/2 - FRONT_WALL/2)):
                Rectangle(BOX_W + 3.0, FRONT_WALL)
        extrude(amount=-2.5) # downward lip
        
        # Two M2 clearance holes:
        with BuildSketch(Plane.XY) as sk_h:
            with Locations((-SCREW_PITCH/2, 0), (SCREW_PITCH/2, 0)):
                Circle(HOLE_D / 2)
        extrude(amount=15.0, mode=Mode.SUBTRACT)
        
        # Hex nut pockets on ears:
        with BuildSketch(Plane.XY.offset(EAR_THICK)) as sk_n:
            with Locations((-SCREW_PITCH/2, 0), (SCREW_PITCH/2, 0)):
                RegularPolygon(radius=NUT_AF / (3**0.5), side_count=6, major_radius=False)
        extrude(amount=-NUT_DEPTH, mode=Mode.SUBTRACT)
        
        # Side grooves to clear gear rivets:
        with BuildSketch(Plane.YZ.offset(-BOX_W/2)) as sk_gl:
            with Locations((0, BOX_H/2)):
                Rectangle(BOX_L - 1.0, 4.5)
        extrude(amount=0.8, mode=Mode.SUBTRACT)
        
        with BuildSketch(Plane.YZ.offset(BOX_W/2)) as sk_gr:
            with Locations((0, BOX_H/2)):
                Rectangle(BOX_L - 1.0, 4.5)
        extrude(amount=-0.8, mode=Mode.SUBTRACT)

    return b.part

bracket = create_standalone_bracket()
export_stl(bracket, "hardware/3dmodels/N20_Gearbox_Bracket.stl")
export_step(bracket, "hardware/3dmodels/N20_Gearbox_Bracket.step")
print("Exported standalone bracket: N20_Gearbox_Bracket.stl and .step")
