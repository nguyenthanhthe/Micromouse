import os
import re

ref_dir = r"D:\Project\Micromouse\hardware\micromouse_kicad_reference"

for root, dirs, files in os.walk(ref_dir):
    for fn in files:
        if fn.endswith(('.kicad_sch', '.kicad_pcb', '.kicad_pro', '.csv', '.ipc', '.txt', '.md')):
            fp = os.path.join(root, fn)
            with open(fp, "r", encoding="utf-8", errors="ignore") as f:
                content = f.read()
            for pattern in [r"konar", r"adam", r"iwach", r"system_kontroli_lotu"]:
                matches = list(re.finditer(pattern, content, re.IGNORECASE))
                if matches:
                    print(f"File: {os.path.relpath(fp, ref_dir)} matched '{pattern}': {len(matches)} times")
                    for m in matches[:5]:
                        start = max(0, m.start() - 40)
                        end = min(len(content), m.end() + 40)
                        snippet = content[start:end].replace('\n', ' ')
                        print(f"   Line snippet: {snippet}")
