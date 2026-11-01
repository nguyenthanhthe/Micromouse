import re
import subprocess
import uuid
import json
import shutil
from pathlib import Path

_PCB = Path('hardware/Mircomouse.kicad_pcb').resolve()
_REPO = Path(__file__).resolve().parents[1]
if not _PCB.is_relative_to(_REPO):
    raise SystemExit(f'pcb path escapes the repository: {_PCB}')

# Make a backup first
shutil.copy2(_PCB, _PCB.with_name(_PCB.name + '.bak_before_opt1'))
print("Created backup hardware/Mircomouse.kicad_pcb.bak_before_opt1")

with open('hardware/Mircomouse.kicad_pcb', 'r', encoding='utf-8') as f:
    text = f.read()

pattern = re.compile(r'(\t\(segment\n\t\t\(start [^\n]+\n\t\t\(end [^\n]+\n\t\t\(width [^\n]+\n\t\t\(layer [^\n]+\n\t\t\(net "Net-\(J11-\+\)"\)\n\t\t\(uuid [^\n]+\n\t\)\n)')
matches = pattern.findall(text)
print(f"Removing {len(matches)} old segments")
assert len(matches) == 8, f"Expected 8 old segments, found {len(matches)}"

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

last_close = cleaned_text.rfind(')')
final_pcb = cleaned_text[:last_close] + new_elements + cleaned_text[last_close:]

with _PCB.open('w', encoding='utf-8') as f:
    f.write(final_pcb)
print("Updated hardware/Mircomouse.kicad_pcb successfully!")
