from pathlib import Path

text = Path('hardware/Mircomouse.pretty/Mircomouse.kicad_sym').read_text(encoding='utf-8')

# In symbol N20_Motor_Encoder, swap pin 2 and pin 5
# Pin 2: name was "3V3", change to "GND"
# Pin 5: name was "GND", change to "3V3"

old_sym_part = """    (pin power_in line (at -16.51 5.08 0)
      (length 3.81)
      (name "3V3" (effects (font (size 1.27 1.27))))
      (number "2" (effects (font (size 1.27 1.27))))
    )
    (pin output line (at -16.51 2.54 0)
      (length 3.81)
      (name "A" (effects (font (size 1.27 1.27))))
      (number "3" (effects (font (size 1.27 1.27))))
    )
    (pin output line (at -16.51 0 0)
      (length 3.81)
      (name "B" (effects (font (size 1.27 1.27))))
      (number "4" (effects (font (size 1.27 1.27))))
    )
    (pin power_in line (at -16.51 -2.54 0)
      (length 3.81)
      (name "GND" (effects (font (size 1.27 1.27))))
      (number "5" (effects (font (size 1.27 1.27))))
    )"""

new_sym_part = """    (pin power_in line (at -16.51 5.08 0)
      (length 3.81)
      (name "GND" (effects (font (size 1.27 1.27))))
      (number "2" (effects (font (size 1.27 1.27))))
    )
    (pin output line (at -16.51 2.54 0)
      (length 3.81)
      (name "A" (effects (font (size 1.27 1.27))))
      (number "3" (effects (font (size 1.27 1.27))))
    )
    (pin output line (at -16.51 0 0)
      (length 3.81)
      (name "B" (effects (font (size 1.27 1.27))))
      (number "4" (effects (font (size 1.27 1.27))))
    )
    (pin power_in line (at -16.51 -2.54 0)
      (length 3.81)
      (name "3V3" (effects (font (size 1.27 1.27))))
      (number "5" (effects (font (size 1.27 1.27))))
    )"""

if old_sym_part in text:
    text = text.replace(old_sym_part, new_sym_part)
    with Path('hardware/Mircomouse.pretty/Mircomouse.kicad_sym').open('w', encoding='utf-8') as f:
        f.write(text)
    print("Successfully updated N20_Motor_Encoder symbol in Mircomouse.kicad_sym!")
else:
    print("Could not find exact text in Mircomouse.kicad_sym. Inspecting...")
