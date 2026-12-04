"""Áp các sửa đổi văn phong (van_sua_*.json) và thay khối mã bằng mã thật của firmware/xe.
python van_ap.py <vào.docx> <ra.docx> <thư mục firmware/xe> van_sua_1.json van_sua_2.json ...

Đánh dấu trong chữ: `mã`, **đậm**, //nghiêng//, _{chỉ số dưới}, ^{chỉ số trên}.
Mục đoạn: kieu dat | muc (nhãn nghiêng) | dam (nhãn đậm) | cap (chú thích: nhãn đậm); "them": các đoạn chèn ngay sau.
Mục ô bảng: t, r, c. Chỉ số đoạn / bảng tính trên tệp vào (đếm mọi phần tử con của body)."""
import copy
import json
import re
import sys
from pathlib import Path

import docx
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.table import Table
from docx.text.paragraph import Paragraph

sys.path.insert(0, str(Path(__file__).parent))
from bc_lib import BaoCao  # noqa: E402

MA_STYLE = "51"
TACH = re.compile(r"(`[^`]+`|\*\*[^*]+\*\*|//[^/]+//|_\{[^}]+\}|\^\{[^}]+\})")

vao, ra, fw = sys.argv[1], sys.argv[2], Path(sys.argv[3])
d = docx.Document(vao)
B = BaoCao(d)

ps, ts = [], []
for el in d.element.body.iterchildren():
    if el.tag == qn("w:p"):
        ps.append(Paragraph(el, d))
    elif el.tag == qn("w:tbl"):
        ts.append(Table(el, d))


def runs_chu(p):
    return [r for r in p._p.findall(qn("w:r")) if "".join(t.text or "" for t in r.findall(qn("w:t")))]


def rpr_cua(r):
    x = r.find(qn("w:rPr")) if r is not None else None
    return copy.deepcopy(x) if x is not None else None


def dat_co(rpr, ten, bat=True):
    el = rpr.find(qn("w:" + ten))
    if bat and el is None:
        el = OxmlElement("w:" + ten)
        # thứ tự con của rPr: rStyle, rFonts, b, bCs, i, iCs, ... ; chèn sau rStyle/rFonts cho hợp lệ
        truoc = [c for c in rpr if c.tag in (qn("w:rStyle"), qn("w:rFonts"), qn("w:b"), qn("w:bCs"))]
        if truoc:
            truoc[-1].addnext(el)
        else:
            rpr.insert(0, el)
    elif not bat and el is not None:
        rpr.remove(el)
        cs = rpr.find(qn("w:" + ten + "Cs"))
        if cs is not None:
            rpr.remove(cs)


def them_run(p_el, chu, goc=None):
    """Thêm các run theo đánh dấu, mỗi run mang bản sao rPr gốc."""
    for x in [x for x in TACH.split(chu) if x]:
        r = OxmlElement("w:r")
        rpr = copy.deepcopy(goc) if goc is not None else OxmlElement("w:rPr")
        if x.startswith("`") and x.endswith("`"):
            x = x[1:-1]
            for f in rpr.findall(qn("w:rFonts")):
                rpr.remove(f)
            st = OxmlElement("w:rStyle")
            st.set(qn("w:val"), MA_STYLE)
            rpr.insert(0, st)
        elif x.startswith("**") and x.endswith("**"):
            x = x[2:-2]
            dat_co(rpr, "b")
        elif x.startswith("//") and x.endswith("//"):
            x = x[2:-2]
            dat_co(rpr, "i")
        elif x.startswith("_{") or x.startswith("^{"):
            va = OxmlElement("w:vertAlign")
            va.set(qn("w:val"), "subscript" if x[0] == "_" else "superscript")
            rpr.append(va)
            x = x[2:-1]
        if len(rpr):
            r.append(rpr)
        t = OxmlElement("w:t")
        t.set("{http://www.w3.org/XML/1998/namespace}space", "preserve")
        t.text = x
        r.append(t)
        p_el.append(r)


def sua_doan(p, e):
    kieu = e.get("kieu", "dat")
    ten = p.style.name if p.style is not None else ""
    rs = runs_chu(p)
    r0 = rs[0] if rs else None
    if ten.startswith("Heading"):
        goc = rpr_cua(r0)
    elif kieu == "cap":
        thuong = [r for r in rs if r.find(qn("w:rPr") + "/" + qn("w:b")) is None]
        goc = rpr_cua(thuong[-1]) if thuong else rpr_cua(r0)
        if goc is not None:
            dat_co(goc, "b", False)
    else:
        goc = None
    nhan_rpr = None
    if kieu in ("muc", "dam", "cap"):
        co = "i" if kieu == "muc" else "b"
        r0p = rpr_cua(r0)
        if r0p is not None and r0p.find(qn("w:" + co)) is not None and kieu != "cap":
            nhan_rpr = r0p
        else:
            nhan_rpr = copy.deepcopy(goc) if goc is not None else OxmlElement("w:rPr")
            dat_co(nhan_rpr, co)
        for f in nhan_rpr.findall(qn("w:rStyle")):
            nhan_rpr.remove(f)
    B._xoa_run(p)
    if nhan_rpr is not None:
        r = OxmlElement("w:r")
        r.append(nhan_rpr)
        t = OxmlElement("w:t")
        t.set("{http://www.w3.org/XML/1998/namespace}space", "preserve")
        t.text = e["nhan"]
        r.append(t)
        p._p.append(r)
        them_run(p._p, " " + e["chu"], goc)
    else:
        them_run(p._p, e["chu"], goc)


def sua_o(e):
    cell = ts[e["t"]].rows[e["r"]].cells[e["c"]]
    if not cell.text.strip().startswith(e["dau"]):
        raise SystemExit("ô T%d r%d c%d không khớp: %r" % (e["t"], e["r"], e["c"], cell.text[:60]))
    cps = cell.paragraphs
    p = cps[0]
    rs = runs_chu(p)
    goc = rpr_cua(rs[0]) if rs else None
    if goc is not None:
        for f in goc.findall(qn("w:rStyle")):
            goc.remove(f)
        for va in goc.findall(qn("w:vertAlign")):
            goc.remove(va)
    for extra in cps[1:]:
        extra._p.getparent().remove(extra._p)
    B._xoa_run(p)
    them_run(p._p, e["chu"], goc)


# ---------------- khối mã ----------------
def doc_tep(ten):
    return (fw / ten).read_text(encoding="utf-8").split("\n")


def ham(ten_tep, ten_ham):
    dong = doc_tep(ten_tep)
    mau = re.compile(r"^[A-Za-z_].*\b" + re.escape(ten_ham) + r"\s*\(")
    for i, s in enumerate(dong):
        if mau.match(s) and not s.rstrip().endswith(";"):
            for j in range(i, len(dong)):
                if dong[j] == "}":
                    return i + 1, j + 1, dong[i:j + 1]
    raise SystemExit("không thấy hàm %s trong %s" % (ten_ham, ten_tep))


def doan_ma(ten_tep, tu, den):
    dong = doc_tep(ten_tep)
    a = next(i for i, s in enumerate(dong) if tu in s)
    b = next(i for i in range(a, len(dong)) if den in dong[i])
    return a + 1, b + 1, dong[a:b + 1]


def khoi(*phan):
    """phan: (tep, 'ham', ten) | (tep, 'doan', tu, den, tieu_de_trong_ham) ; trả về các dòng mã có dòng đầu ghi nguồn."""
    nguon, than = [], []
    for k in phan:
        if k[1] == "ham":
            a, b, ds = ham(k[0], k[2])
            if than:
                than.append("")
            than += ds
        else:
            a, b, ds = doan_ma(k[0], k[2], k[3])
            if than:
                than.append("")
            than.append("/* ... trong %s: ... */" % k[4])
            than += ds
            if len(k) > 5:
                than.append(k[5])
        if nguon and nguon[-1][0] == k[0]:
            nguon[-1][1].append("%d-%d" % (a, b))
        else:
            nguon.append((k[0], ["%d-%d" % (a, b)]))
    dau = ", ".join("%s:%s" % (t, ", ".join(ds)) for t, ds in nguon)
    return ["/* firmware/xe/" + dau + " */"] + [s.rstrip() for s in than]


MA = {
    202: khoi(("phan_cung.c", "ham", "clock_khoi_dong")),
    265: khoi(("phan_cung.c", "doan", "TIM2->PSC = 0;", "TIM2->CR1 = TIM_CR1_ARPE", "void chip_pwm_khoi_dong(void)", "}"),
              ("dong_co.c", "ham", "dong_co_dat")),
    267: khoi(("phan_cung.c", "ham", "chip_encoder_trai_tang"), ("phan_cung.c", "ham", "chip_encoder_phai_tang")),
    269: khoi(("phan_cung.c", "ham", "watchdog_keo_dai")),
    278: khoi(("phan_cung.c", "ham", "ADC_IRQHandler"),
              ("dieu_khien_banh_xe.c", "doan", "Ngắt ADC dò vạch có thể phanh", "chip_ngat_khoi_phuc(pm);",
               "static void ngat_dieu_khien_1khz(void)", "}"),
              ("dieu_khien_banh_xe.c", "ham", "chip_ngat_1khz_goi_lai")),
    284: khoi(("phan_cung.c", "ham", "go_ket_bus")),
    285: khoi(("phan_cung.c", "ham", "USART1_IRQHandler")),
}
# ---------------- chạy ----------------
loi = 0
for tep in sys.argv[4:]:
    for e in json.loads(Path(tep).read_text(encoding="utf-8")):
        if "t" in e:
            sua_o(e)
            continue
        p = ps[e["i"]]
        if not p.text.strip().startswith(e["dau"]):
            print("KHÔNG KHỚP đoạn", e["i"], repr(p.text[:60]), "<>", e["dau"])
            loi += 1
            continue
        sua_doan(p, e)
        moc = p
        for x in e.get("them", []):
            el = copy.deepcopy(p._p)
            moc._p.addnext(el)
            moc = Paragraph(el, d)
            sua_doan(moc, x)
if loi:
    raise SystemExit("%d đoạn không khớp" % loi)

for i, ds in MA.items():
    p = ps[i]
    assert p.style.name == "Source Code" and p.text.startswith("/* firmware/"), (i, p.text[:40])
    B.ma(p, ds)
    print("mã", i, ds[0], len(ds), "dòng")

# danh mục hình / bảng dựng lại từ chú thích
def lam_lai(tieu_de, tien_to):
    h = B.doan(tieu_de)
    cu = []
    el = h._p.getnext()
    while el is not None and el.tag == qn("w:p") and Paragraph(el, d).style.name == "List Entry":
        cu.append(Paragraph(el, d))
        el = el.getnext()
    mau = cu[0]
    cap = [Paragraph(e, d).text.strip() for e in d.element.body.iterchildren()
           if e.tag == qn("w:p") and Paragraph(e, d).style.name in ("Image Caption", "Table Caption")
           and Paragraph(e, d).text.strip().startswith(tien_to)]
    moc = h
    for c in cap:
        moc = B.chen_sau(moc, mau, c.replace("`", ""))
    B.xoa(*cu)
    return len(cap)


print("danh mục hình", lam_lai("DANH MỤC HÌNH VẼ", "Hình "), "bảng", lam_lai("DANH MỤC BẢNG BIỂU", "Bảng "))
d.save(ra)
print("đã lưu", ra)
