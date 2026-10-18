with open('hardware/05_User_Interface.kicad_sch', 'r', encoding='utf-8') as f:
    text = f.read()

# Find symbol PinHeader_1x06 in lib_symbols to see pin names
idx = text.find('(symbol "Mircomouse:PinHeader_1x06"')
if idx != -1:
    print(text[idx:idx+1500])

# Find pins near (228.6 127)
for l in text.splitlines():
    if any(k in l for k in ['UART1', 'HC05', 'J10', '228.6']):
        print(l)
