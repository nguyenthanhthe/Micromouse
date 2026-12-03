"""Trích chữ báo cáo kèm dấu định dạng để biên tập lại văn phong.
Mỗi đoạn: [i KIỂU dấu] chữ ; dấu: IT=nhãn nghiêng đầu đoạn, B=nhãn đậm đầu đoạn, EQ=có công thức, IMG=ảnh, CODE=khối mã,
LIST=đoạn có đánh số / gạch đầu dòng. Bảng: [T k] rồi các hàng.  python van_dump.py <docx> <ra.txt>"""
import sys

import docx
from docx.oxml.ns import qn
from docx.table import Table
from docx.text.paragraph import Paragraph

M = "{http://schemas.openxmlformats.org/officeDocument/2006/math}"
d = docx.Document(sys.argv[1])
out = []
pi = ti = 0
for el in d.element.body.iterchildren():
    if el.tag == qn("w:p"):
        p = Paragraph(el, d)
        ten = p.style.name if p.style is not None else ""
        dau = []
        if el.findall(".//" + M + "oMath"):
            dau.append("EQ")
        if el.findall(".//{http://schemas.openxmlformats.org/drawingml/2006/main}blip"):
            dau.append("IMG")
        if ten == "Source Code":
            dau.append("CODE")
        if p._p.pPr is not None and p._p.pPr.numPr is not None:
            dau.append("LIST")
        runs = [r for r in p.runs if r.text]
        if runs and runs[0].italic and len(runs) > 1:
            dau.append("IT=" + runs[0].text.strip())
        elif runs and runs[0].bold and len(runs) > 1 and ten not in ("Table Caption",):
            dau.append("B=" + runs[0].text.strip())
        if not ten.lower().startswith("toc") and ten != "List Entry":
            out.append("[%d %s %s] %s" % (pi, ten, " ".join(dau), p.text))
        pi += 1
    elif el.tag == qn("w:tbl"):
        t = Table(el, d)
        out.append("[T%d]" % ti)
        for ri, r in enumerate(t.rows):
            out.append("  r%d | " % ri + " | ".join(c.text.replace("\n", " / ") for c in r.cells))
        ti += 1
open(sys.argv[2], "w", encoding="utf-8").write("\n".join(out))
print(len("\n".join(out)), "ký tự")
