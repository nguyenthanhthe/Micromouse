"""Đồng nhất cỡ chữ và trình bày (trừ trang bìa).  python dong_nhat.py <vào.docx> <ra.docx>
Quy cách: tên chương 14 đậm; mục cấp 2: 13 đậm; mục cấp 3: 13 đậm nghiêng; thân bài, danh sách, mục lục,
tài liệu tham khảo: 13; bảng, chú thích, khối mã: 12. Khối mã có nền xám nhạt và viền; số trang giữa chân trang."""
import sys

import docx
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_LINE_SPACING
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt
from docx.text.paragraph import Paragraph

d = docx.Document(sys.argv[1])
TNR = "Times New Roman"


def co_style(ten, pt, dam=None, nghieng=None):
    st = d.styles[ten]
    st.font.size = Pt(pt)
    st.font.name = TNR
    if dam is not None:
        st.font.bold = dam
    if nghieng is not None:
        st.font.italic = nghieng
    return st


# ---- kiểu ----
co_style("Heading 1", 14, dam=True)
h1 = d.styles["Heading 1"].paragraph_format
h1.space_after = Pt(12)
toc_h = co_style("TOC Heading", 14, dam=True)
toc_h.paragraph_format.line_spacing = 1.3
toc_h.paragraph_format.space_before = Pt(0)
co_style("Heading 2", 13, dam=True, nghieng=False)
co_style("Heading 3", 13, dam=True, nghieng=True)
for ten in ("Normal", "Body Text", "First Paragraph", "List Entry", "toc 1", "toc 2", "toc 3"):
    co_style(ten, 13)
for ten in ("toc 1", "toc 2", "toc 3"):
    d.styles[ten].paragraph_format.space_after = Pt(3)
for ten in ("Image Caption", "Table Caption"):
    co_style(ten, 12)

ma = co_style("Source Code", 12)
pf = ma.paragraph_format
pf.line_spacing = 1.15                 # giãn đơn làm nền dòng dưới che mất dấu gạch dưới
pf.space_before = Pt(4)
pf.space_after = Pt(10)
pf.left_indent = Cm(0.15)
pf.right_indent = Cm(0.15)
pf.first_line_indent = Cm(0)
ppr = ma.element.get_or_add_pPr()
for cu in ppr.findall(qn("w:pBdr")) + ppr.findall(qn("w:shd")):
    ppr.remove(cu)
bd = OxmlElement("w:pBdr")
for canh, day, mau in (("top", "4", "BFBFBF"), ("left", "18", "404040"), ("bottom", "4", "BFBFBF"), ("right", "4", "BFBFBF")):
    e = OxmlElement("w:" + canh)
    e.set(qn("w:val"), "single")
    e.set(qn("w:sz"), day)
    e.set(qn("w:space"), "6")
    e.set(qn("w:color"), mau)
    bd.append(e)
shd = OxmlElement("w:shd")
shd.set(qn("w:val"), "clear")
shd.set(qn("w:color"), "auto")
shd.set(qn("w:fill"), "F5F5F5")
# thứ tự con của pPr: ... keepNext, keepLines, pageBreakBefore, ..., pBdr, shd, tabs, ..., spacing, ind, ..., jc
truoc = ppr.find(qn("w:spacing"))
if truoc is not None:
    truoc.addprevious(bd)
    truoc.addprevious(shd)
else:
    ppr.append(bd)
    ppr.append(shd)

# ---- bảng (bỏ bảng bìa) ----
def dat_sz(rpr, gia):
    for t in ("sz", "szCs"):
        for x in rpr.findall(qn("w:" + t)):
            rpr.remove(x)
    for t in ("sz", "szCs"):
        e = OxmlElement("w:" + t)
        e.set(qn("w:val"), gia)
        # sz đứng sau b/i/color..., trước u/vertAlign/lang: chèn trước phần tử đầu tiên thuộc nhóm sau
        sau = [c for c in rpr if c.tag in (qn("w:highlight"), qn("w:u"), qn("w:effect"), qn("w:bdr"), qn("w:shd"),
                                             qn("w:fitText"), qn("w:vertAlign"), qn("w:rtl"), qn("w:cs"), qn("w:em"),
                                             qn("w:lang"), qn("w:eastAsianLayout"), qn("w:specVanish"), qn("w:oMath"))]
        if sau:
            sau[0].addprevious(e)
        else:
            rpr.append(e)


n_run = 0
for t in d.tables[1:]:
    for r in t._tbl.iter(qn("w:r")):
        dat_sz(r.get_or_add_rPr(), "24")
        n_run += 1
    for p in t._tbl.iter(qn("w:p")):
        ppr_ = p.get_or_add_pPr()
        mark = ppr_.find(qn("w:rPr"))
        if mark is None:
            mark = OxmlElement("w:rPr")
            ppr_.append(mark)
        dat_sz(mark, "24")
print("chữ trong bảng -> 12 pt:", n_run, "run")
# không cho một hàng bị cắt ngang qua hai trang
for t in d.tables[1:]:
    for tr in t._tbl.findall(qn("w:tr")):
        trpr = tr.get_or_add_trPr()
        if trpr.find(qn("w:cantSplit")) is None:
            trpr.insert(0, OxmlElement("w:cantSplit"))

# ---- đoạn trong thân bài (sau trang bìa) ----
body = list(d.element.body.iterchildren())
het_bia = next(i for i, el in enumerate(body) if el.tag == qn("w:p") and el.find(".//" + qn("w:sectPr")) is not None)
ps = [Paragraph(el, d) for el in body[het_bia + 1:] if el.tag == qn("w:p")]
n_ds = n_sz = 0
for p in ps:
    for r in p._p.iter(qn("w:r")):          # bỏ cỡ chữ gán thẳng: lấy theo kiểu đoạn
        rpr = r.find(qn("w:rPr"))
        if rpr is not None:
            for t in ("sz", "szCs"):
                for x in rpr.findall(qn("w:" + t)):
                    rpr.remove(x)
                    n_sz += 1
    if p._p.pPr is not None and p._p.pPr.numPr is not None:
        p.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
        n_ds += 1
print("danh sách căn đều:", n_ds, "| bỏ cỡ chữ gán thẳng:", n_sz)

# tài liệu tham khảo: thụt treo 1 cm
i0 = next(i for i, p in enumerate(ps) if p.text.strip() == "TÀI LIỆU THAM KHẢO")
n_tl = 0
for p in ps[i0 + 1:]:
    if p.text.strip().startswith("["):
        f = p.paragraph_format
        f.left_indent = Cm(1.0)
        f.first_line_indent = Cm(-1.0)
        f.alignment = WD_ALIGN_PARAGRAPH.LEFT      # có đường link dài: căn đều làm giãn chữ
        n_tl += 1
print("tài liệu tham khảo:", n_tl)

# ---- số trang giữa chân trang, phần thân (trang bìa không đánh số) ----
s1 = d.sections[1]
ft = s1.footer
ft.is_linked_to_previous = False
p = ft.paragraphs[0] if ft.paragraphs else ft.add_paragraph()
for r in list(p.runs):
    r._r.getparent().remove(r._r)
p.alignment = WD_ALIGN_PARAGRAPH.CENTER
p.paragraph_format.first_line_indent = Cm(0)


def run_truong(p, loai, chu=None):
    r = p.add_run(chu)
    r.font.size = Pt(12)
    r.font.name = TNR
    if loai:
        fc = OxmlElement("w:fldChar")
        fc.set(qn("w:fldCharType"), loai)
        r._r.append(fc)
    return r


run_truong(p, "begin")
r = run_truong(p, None)
it = OxmlElement("w:instrText")
it.set("{http://www.w3.org/XML/1998/namespace}space", "preserve")
it.text = " PAGE "
r._r.append(it)
run_truong(p, "separate")
run_truong(p, None, "1")
run_truong(p, "end")
f0 = d.sections[0].footer
f0.is_linked_to_previous = False
d.save(sys.argv[2])
print("đã lưu", sys.argv[2])
