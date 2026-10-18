import sys
from build123d import *

# Let's test basic build123d operations
try:
    with BuildPart() as p:
        Box(10, 10, 10)
    print("build123d BuildPart test passed")
except Exception as e:
    print(f"Error: {e}")
sys.stdout.flush()
