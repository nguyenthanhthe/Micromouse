"""Đồng nhất phông Times New Roman cho cả tệp docx: kiểu, đoạn, ô bảng, khối mã, dấu đầu dòng, phông chủ đề.
Công thức (OMML) vẫn dùng phông toán của Word (Cambria Math).   python font_tnr.py <vào.docx> <ra.docx>"""
import sys
import zipfile

from lxml import etree

W = "http://schemas.openxmlformats.org/wordprocessingml/2006/main"
A = "http://schemas.openxmlformats.org/drawingml/2006/main"
TNR = "Times New Roman"


def q(t):
    return "{%s}%s" % (W, t)


def doi_rfonts(goc):
    n = 0
    for rf in goc.iter(q("rFonts")):
        for k in list(rf.attrib):
            if k.endswith("Theme") or k.endswith("theme"):
                del rf.attrib[k]
        for k in ("ascii", "hAnsi", "eastAsia", "cs"):
            rf.set(q(k), TNR)
        n += 1
    return n


def sua_styles(goc):
    n = doi_rfonts(goc)
    # mặc định của tài liệu
    rpr = goc.find(".//" + q("rPrDefault") + "/" + q("rPr"))
    if rpr is not None and rpr.find(q("rFonts")) is None:
        rf = etree.SubElement(rpr, q("rFonts"))
        rpr.insert(0, rf)
        doi_rfonts(rpr)
    for st in goc.iter(q("style")):
        sid = st.get(q("styleId"))
        if sid == "51":                       # Verbatim Char: mã trong dòng lấy cỡ chữ của đoạn chứa nó
            r = st.find(q("rPr"))
            for t in ("sz", "szCs"):
                for x in r.findall(q(t)):
                    r.remove(x)
        if sid == "52":                       # Source Code: khối mã 10,5 pt
            r = st.find(q("rPr"))
            if r is None:
                r = etree.SubElement(st, q("rPr"))
            for t in ("sz", "szCs"):
                for x in r.findall(q(t)):
                    r.remove(x)
                e = etree.SubElement(r, q(t))
                e.set(q("val"), "21")
            rf = r.find(q("rFonts"))
            if rf is None:
                r.insert(0, etree.Element(q("rFonts")))
            doi_rfonts(r)
    return n


def sua_numbering(goc):
    doi = {"": "•", "": "▪", "o": "◦"}
    n = 0
    for lvl in goc.iter(q("lvl")):
        fmt = lvl.find(q("numFmt"))
        txt = lvl.find(q("lvlText"))
        if fmt is not None and fmt.get(q("val")) == "bullet" and txt is not None:
            txt.set(q("val"), doi.get(txt.get(q("val")), txt.get(q("val"))))
            n += 1
    return n + doi_rfonts(goc)


def sua_theme(goc):
    n = 0
    for tag in ("majorFont", "minorFont"):
        for f in goc.iter("{%s}%s" % (A, tag)):
            lat = f.find("{%s}latin" % A)
            if lat is not None:
                lat.set("typeface", TNR)
                n += 1
    return n


vao, ra = sys.argv[1], sys.argv[2]
zin = zipfile.ZipFile(vao)
zout = zipfile.ZipFile(ra, "w", zipfile.ZIP_DEFLATED)
for it in zin.infolist():
    data = zin.read(it.filename)
    ten = it.filename
    if ten.endswith(".xml") and (ten.startswith("word/") and not ten.startswith("word/media")):
        goc = etree.fromstring(data)
        if ten == "word/styles.xml":
            n = sua_styles(goc)
        elif ten == "word/numbering.xml":
            n = sua_numbering(goc)
        elif ten.startswith("word/theme/"):
            n = sua_theme(goc)
        else:
            n = doi_rfonts(goc)
        if n:
            print(ten, n)
            data = etree.tostring(goc, xml_declaration=True, encoding="UTF-8", standalone=True)
    zout.writestr(it, data)
zout.close()
