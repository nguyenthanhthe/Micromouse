import zipfile
import os

gerber_dir = 'gerbers'
zip_filename = 'hardware/Mircomouse_Gerber_JLCPCB.zip'

# Standard manufacturing layers for JLCPCB / PCBWay
prod_extensions = ['.gtl', '.gbl', '.gts', '.gbs', '.gto', '.gbo', '.gm1', '.gtp', '.gbp', '.drl']

with zipfile.ZipFile(zip_filename, 'w', zipfile.ZIP_DEFLATED) as zipf:
    for f in os.listdir(gerber_dir):
        ext = os.path.splitext(f)[1].lower()
        if ext in prod_extensions or f.endswith('.drl'):
            file_path = os.path.join(gerber_dir, f)
            zipf.write(file_path, arcname=f)
            print(f"Added to ZIP: {f} ({os.path.getsize(file_path)} bytes)")

print(f"\nSuccessfully created production package: {zip_filename}")
print(f"Total package size: {os.path.getsize(zip_filename)} bytes")
