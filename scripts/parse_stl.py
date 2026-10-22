import struct

def parse_stl(filename):
    with open(filename, 'rb') as f:
        header = f.read(80)
        num_triangles = struct.unpack('<I', f.read(4))[0]
        min_x, max_x = float('inf'), float('-inf')
        min_y, max_y = float('inf'), float('-inf')
        min_z, max_z = float('inf'), float('-inf')
        
        for _ in range(num_triangles):
            data = f.read(50)
            if len(data) < 50:
                break
            # normal (12 bytes), v1 (12), v2 (12), v3 (12), attr (2)
            v = struct.unpack('<3f3f3f3fH', data)
            for i in range(1, 4):
                x, y, z = v[i*3], v[i*3+1], v[i*3+2]
                min_x, max_x = min(min_x, x), max(max_x, x)
                min_y, max_y = min(min_y, y), max(max_y, y)
                min_z, max_z = min(min_z, z), max(max_z, z)
                
    print(f"{filename}:")
    print(f"  X: {min_x:.3f} to {max_x:.3f} (size: {max_x - min_x:.3f})")
    print(f"  Y: {min_y:.3f} to {max_y:.3f} (size: {max_y - min_y:.3f})")
    print(f"  Z: {min_z:.3f} to {max_z:.3f} (size: {max_z - min_z:.3f})")

try:
    parse_stl("hardware/3dmodels/Bracket.stl")
except Exception as e:
    print("Error parsing Bracket.stl:", e)
