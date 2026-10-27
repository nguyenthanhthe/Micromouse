import json

path = r'C:/Users/Admin/.gemini/antigravity/brain/bc6e40a8-3c4f-42e0-8915-d09147982997/.system_generated/steps/607/output.txt'
raw = open(path, encoding='utf-8').read().strip()
data = json.loads(raw.splitlines()[0])

tx_id = data['transaction']['transaction_id']
print('Transaction ID:', tx_id)

for i, r in enumerate(data['richtexts']):
    p_idx = r.get('page_index')
    eid = r.get('element_id')
    # extract all text from regions
    texts = []
    for reg in r.get('regions', []):
        for line in reg.get('lines', []):
            for span in line.get('spans', []):
                t = span.get('text', '')
                if t:
                    texts.append(t)
    full_text = " ".join(texts)
    if p_idx in [5, 6, 7] or any(k in full_text.lower() for k in ['vì sao', 'linh kiện', 'processing', 'stm32', 'drv8833', 'l298n', 'arduino', 'tiêu chí']):
        pos = r.get('containerElement', {}).get('position', {})
        dim = r.get('containerElement', {}).get('dimension', {})
        print(f"Page {p_idx} | EID: {eid} | Pos: ({pos.get('left'):.1f}, {pos.get('top'):.1f}) | Dim: ({dim.get('width'):.1f}, {dim.get('height'):.1f})")
        print(f"   Text: {ascii(full_text[:120])}")
