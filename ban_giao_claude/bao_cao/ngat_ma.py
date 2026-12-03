"""Ngắt các dòng mã quá dài trong khối mã (cỡ 12, Times New Roman) cho vừa khung: tách chú thích cuối dòng lên
dòng riêng, rồi ngắt tại ' | ', ' && ', ', ' hoặc trước '/*'; dòng nối thụt thêm 8 dấu cách.
python ngat_ma.py <vào.docx> <ra.docx>"""
import re
import sys

import docx
from docx.oxml.ns import qn
from PIL import ImageFont

sys.path.insert(0, __file__.rsplit("\\", 1)[0] if "\\" in __file__ else ".")
from bc_lib import BaoCao  # noqa: E402

F = ImageFont.truetype("C:/Windows/Fonts/times.ttf", 1000)
CO = 12
RONG = (16 - 0.3) * 72 / 2.54 - 14          # pt: bề rộng chữ trong khung


def rong(s):
    return F.getlength(s) * CO / 1000


def ngat(dong, noi_san=None):
    if rong(dong) <= RONG:
        return [dong]
    thut = re.match(r"\s*", dong).group(0)
    goc = noi_san if noi_san is not None else thut
    m = re.match(r"^(\s*)(.*?\S)\s+(/\*.*\*/)\s*$", dong)
    if m and not m.group(2).startswith("/*"):
        # chú thích cuối dòng -> dòng riêng phía trên
        return ngat(m.group(1) + m.group(3)) + ngat(m.group(1) + m.group(2))
    for sep in (" | ", " && ", " || ", ", ", " + ", " "):
        cuoi = None
        i = dong.find(sep, len(thut) + 1)
        while i != -1:
            dau = dong[:i + (len(sep) - 1 if sep != " " else 0)].rstrip()
            if rong(dau) <= RONG:
                cuoi = i
            i = dong.find(sep, i + 1)
        if cuoi is not None:
            if sep in (", ",):
                dau, sau = dong[:cuoi + 1], dong[cuoi + 2:]
            elif sep == " ":
                dau, sau = dong[:cuoi], dong[cuoi + 1:]
            else:
                dau, sau = dong[:cuoi], sep.strip() + " " + dong[cuoi + len(sep):]
            noi = goc + " " * 8
            if dau.lstrip().startswith("/*") or dau.lstrip().startswith("*"):
                noi = goc + " * "
            return [dau.rstrip()] + ngat(noi + sau.lstrip(), goc)
    i = dong.find("(")
    if i != -1 and rong(dong[:i + 1]) <= RONG:          # không có chỗ ngắt nào khác: ngắt sau dấu mở ngoặc
        return [dong[:i + 1]] + ngat(goc + " " * 8 + dong[i + 1:], goc)
    return [dong]


d = docx.Document(sys.argv[1])
B = BaoCao(d)
tong = 0
for p in d.paragraphs:
    if p.style.name != "Source Code":
        continue
    dong, cur = [], ""
    for el in p._p.iter():
        if el.tag == qn("w:t"):
            cur += el.text or ""
        elif el.tag == qn("w:br"):
            dong.append(cur)
            cur = ""
    dong.append(cur)
    moi = []
    for s in dong:
        n = ngat(s)
        if len(n) > 1:
            tong += 1
        moi += n
    if moi != dong:
        B.ma(p, moi)
con = 0
for p in d.paragraphs:
    if p.style.name == "Source Code":
        for el in p._p.iter(qn("w:t")):
            if rong(el.text or "") > RONG:
                con += 1
                print("vẫn dài:", el.text)
print("đã ngắt", tong, "dòng; còn dài:", con)
d.save(sys.argv[2])
