import json

with open('drc_opt1.json', 'r', encoding='utf-8') as f:
    d = json.load(f)

for v in d.get('violations', []):
    if v.get('type') in ['tracks_crossing', 'shorting_items', 'clearance']:
        print(f"[{v.get('type')}] {v.get('description')}")
        for i in v.get('items', []):
            print(f"    Item: {i.get('description')} at ({i.get('pos', {}).get('x')}, {i.get('pos', {}).get('y')})")
