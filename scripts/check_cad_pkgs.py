import sys

packages = ['cadquery', 'build123d', 'OCC', 'casadi', 'gmsh', 'trimesh', 'FreeCAD']
for mod in packages:
    try:
        __import__(mod)
        print(f"{mod}: AVAILABLE")
    except Exception as e:
        print(f"{mod}: NOT available ({e})")
sys.stdout.flush()
