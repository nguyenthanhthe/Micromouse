import json

with open('drc_opt1.json', 'r', encoding='utf-8') as f:
    data = json.load(f)

unconnected = data.get('unconnected_items', [])
print(f"Total unconnected items: {len(unconnected)}")
for u in unconnected:
    print("Unconnected:", u)
