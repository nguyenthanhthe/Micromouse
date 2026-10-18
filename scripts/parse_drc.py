import json
from collections import Counter

with open('drc_report.json', 'r', encoding='utf-8') as f:
    data = json.load(f)

violations = data.get('violations', [])
print(f"Total violations: {len(violations)}")

types = Counter([v.get('type') for v in violations])
for t, c in types.items():
    print(f"  {t}: {c}")

print("\nSample violations:")
for v in violations[:10]:
    print(f"  Type: {v.get('type')}, Severity: {v.get('severity')}")
    print(f"    Description: {v.get('description')}")
    items = [i.get('description') for i in v.get('items', [])]
    print(f"    Items: {items}")
