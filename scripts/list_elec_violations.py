with open('Mircomouse-drc.rpt', 'r', encoding='utf-8') as f:
    text = f.read()

import re

blocks = text.split('\n[')
elec = []
for b in blocks:
    tag = '[' + b.split(']')[0] + ']' if not b.startswith('[') else b.split(']')[0] + ']'
    if any(k in tag for k in ['clearance', 'shorting_items', 'tracks_crossing', 'starved_thermal', 'hole_clearance']):
        lines = b.strip().split('\n')
        elec.append("\n".join(lines[:4]))

print(f"Total pure electrical issues: {len(elec)}")
for i, e in enumerate(elec):
    print(f"\n({i+1}) {e}")
