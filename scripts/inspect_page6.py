import json

path = r'C:/Users/Admin/.gemini/antigravity/brain/bc6e40a8-3c4f-42e0-8915-d09147982997/.system_generated/steps/607/output.txt'
raw = open(path, encoding='utf-8').read().strip()
data = json.loads(raw.splitlines()[0])

elements_p6 = []
for r in data['richtexts']:
    if r.get('page_index') == 6:
        eid = r.get('element_id')
        pos = r.get('containerElement', {}).get('position', {})
        dim = r.get('containerElement', {}).get('dimension', {})
        t = ""
        for reg in r.get('regions', []):
            t += reg.get('text', '')
        elements_p6.append((eid, pos.get('left'), pos.get('top'), dim.get('width'), dim.get('height'), t))

# Sort by top, then left
elements_p6.sort(key=lambda x: (round(x[2], -1), x[1]))

for eid, left, top, w, h, t in elements_p6:
    print(f"[{eid}] top={top:5.1f}, left={left:5.1f}, w={w:5.1f}, h={h:5.1f} -> {ascii(t)}")
