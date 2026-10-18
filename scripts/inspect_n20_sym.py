with open('hardware/Mircomouse.pretty/Mircomouse.kicad_sym', 'r', encoding='utf-8') as f:
    text = f.read()

idx = text.find('"N20_Motor_Encoder"')
print(text[idx:idx+2500])
