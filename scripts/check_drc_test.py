import json
from collections import Counter

with open('drc_test.json', 'r', encoding='utf-8') as f:
    data = json.load(f)

v = data.get('violations', [])
types = Counter([x.get('type') for x in v])
print("Violations in test:")
for t, c in types.items():
    print(f"  {t}: {c}")

print("\nSample new violations:")
for x in v[:10]:
    if x.get('type') not in ['lib_footprint_issues', 'silk_overlap', 'silk_over_copper']:
        print(f"  {x.get('type')}: {x.get('description')}")
