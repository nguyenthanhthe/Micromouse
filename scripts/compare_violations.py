import json

with open('drc_orig.json', 'r', encoding='utf-8') as f:
    d_orig = json.load(f)

with open('drc_option_a.json', 'r', encoding='utf-8') as f:
    d_opt = json.load(f)

v_orig = [v for v in d_orig.get('violations', []) if v.get('type') in ['clearance', 'shorting_items', 'tracks_crossing']]
v_opt = [v for v in d_opt.get('violations', []) if v.get('type') in ['clearance', 'shorting_items', 'tracks_crossing']]

print(f"Original critical violations: {len(v_orig)}")
print(f"Option A critical violations: {len(v_opt)}")

# Compare descriptions or items
orig_descs = set(v.get('description') + str([i.get('uuid') for i in v.get('items', [])]) for v in v_orig)
opt_descs = set(v.get('description') + str([i.get('uuid') for i in v.get('items', [])]) for v in v_opt)

new_violations = [v for v in v_opt if (v.get('description') + str([i.get('uuid') for i in v.get('items', [])])) not in orig_descs]
print(f"NEW violations introduced: {len(new_violations)}")
for nv in new_violations:
    print(f"  [{nv.get('type')}] {nv.get('description')}")
    for item in nv.get('items', []):
        print(f"    - {item.get('description')} at {item.get('pos')}")
