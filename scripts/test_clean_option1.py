import re
import subprocess
import uuid
import json
from pathlib import Path

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

pattern = re.compile(r'(\t\(segment\n\t\t\(start [^\n]+\n\t\t\(end [^\n]+\n\t\t\(width [^\n]+\n\t\t\(layer [^\n]+\n\t\t\(net "Net-\(J11-\+\)"\)\n\t\t\(uuid [^\n]+\n\t\)\n)')
matches = pattern.findall(text)
print(f"Removing {len(matches)} old segments")

cleaned_text = pattern.sub('', text)

u1, u2, u3, u4, u5, u6, u7, uv1 = [str(uuid.uuid4()) for _ in range(8)]

new_elements = f"""\t(segment
\t\t(start 104.8675 111.1125)
\t\t(end 107.0 113.245)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u1}")
\t)
\t(segment
\t\t(start 107.0 113.245)
\t\t(end 107.0 124.78)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u2}")
\t)
\t(segment
\t\t(start 107.0 124.78)
\t\t(end 105.58 126.2)
\t\t(width 1.0)
\t\t(layer "B.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u3}")
\t)
\t(via
\t\t(at 105.58 126.2)
\t\t(size 0.8)
\t\t(drill 0.4)
\t\t(layers "F.Cu" "B.Cu")
\t\t(remove_unused_layers no)
\t\t(net "Net-(J11-+)")
\t\t(uuid "{uv1}")
\t)
\t(segment
\t\t(start 105.58 126.2)
\t\t(end 105.5775 127.95)
\t\t(width 0.8)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u4}")
\t)
\t(segment
\t\t(start 105.58 126.2)
\t\t(end 109.5 126.2)
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u5}")
\t)
\t(segment
\t\t(start 109.5 126.2)
\t\t(end 109.5 129.745)
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u6}")
\t)
\t(segment
\t\t(start 109.5 129.745)
\t\t(end 107.99 129.745)
\t\t(width 0.3)
\t\t(layer "F.Cu")
\t\t(net "Net-(J11-+)")
\t\t(uuid "{u7}")
\t)
"""

# Insert before final closing bracket
last_close = cleaned_text.rfind(')')
test_pcb = cleaned_text[:last_close] + new_elements + cleaned_text[last_close:]

test_file = 'hardware/Mircomouse_test_clean_opt1.kicad_pcb'
with Path(test_file).open('w', encoding='utf-8') as f:
    f.write(test_pcb)

report_file = 'drc_clean_opt1.json'
cmd = [
    "C:\\Program Files\\KiCad\\10.0\\bin\\kicad-cli.exe", "pcb", "drc",
    "--refill-zones", "--save-board",
    "--output", report_file,
    "--format", "json",
    test_file
]
res = subprocess.run(cmd, capture_output=True, text=True)

with open(report_file, 'r', encoding='utf-8') as f:
    d = json.load(f)

unconnected = d.get('unconnected_items', [])
violations = [v for v in d.get('violations', []) if v.get('type') in ['clearance', 'shorting_items', 'tracks_crossing']]
print(f"Unconnected items: {len(unconnected)}")
for u in unconnected:
    print(f"   Unconnected: {u.get('description')} items={[i.get('description') for i in u.get('items', [])]}")
print(f"Critical violations: {len(violations)}")
for v in violations:
    print(f"   Violation: [{v.get('type')}] {v.get('description')}")
