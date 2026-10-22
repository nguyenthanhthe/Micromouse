for mod in ['numpy', 'trimesh', 'scipy', 'cadquery', 'build123d', 'matplotlib']:
    try:
        __import__(mod)
        print(f"{mod}: available")
    except Exception as e:
        print(f"{mod}: not available ({e})")
