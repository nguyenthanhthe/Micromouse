"""Công cụ sửa báo cáo docx giữ nguyên mẫu: thay chữ, chèn đoạn/bảng/hình bằng cách nhân bản phần tử có sẵn.

Đánh dấu trong chuỗi: `mã` -> phông chữ mã (rStyle 51); **đậm**; //nghiêng//.
"""
import copy
import re

from docx.oxml.ns import qn
from docx.oxml import OxmlElement
from docx.table import Table
from docx.text.paragraph import Paragraph

MA_STYLE = "51"          # kiểu ký tự mã nguồn trong mẫu
TACH = re.compile(r"(`[^`]+`|\*\*[^*]+\*\*|//[^/]+//)")


class BaoCao:
    def __init__(self, doc):
        self.d = doc

    # ---------- tìm ----------
    def doan(self, dau, sau=None):
        """Đoạn đầu tiên có chữ bắt đầu bằng `dau` (sau phần tử `sau` nếu có)."""
        bat_dau = sau is None
        for el in self.d.element.body.iterchildren():
            if not bat_dau:
                bat_dau = el is sau
                continue
            if el.tag == qn("w:p"):
                p = Paragraph(el, self.d)
                ten = p.style.name if p.style is not None else ""
                if ten == "List Entry" or ten.lower().startswith("toc"):
                    continue                     # mục lục / danh mục trùng chữ với tiêu đề, chú thích
                if p.text.strip().startswith(dau):
                    return p
        raise KeyError("không thấy đoạn: " + dau)

    def bang_sau(self, p):
        """Bảng đầu tiên nằm sau đoạn p."""
        el = p._p.getnext()
        while el is not None and el.tag != qn("w:tbl"):
            el = el.getnext()
        if el is None:
            raise KeyError("không có bảng sau: " + p.text[:40])
        return Table(el, self.d)

    # ---------- chữ ----------
    @staticmethod
    def _xoa_run(p):
        for el in list(p._p):
            if el.tag in (qn("w:r"), qn("w:hyperlink"), qn("w:bookmarkStart"), qn("w:bookmarkEnd"), qn("m:oMath"), qn("m:oMathPara")):
                p._p.remove(el)

    @staticmethod
    def _them(p, chu, co_chu=None, nghieng_dau=False):
        """Thêm các run theo đánh dấu. co_chu: cỡ chữ (nửa điểm) cho ô bảng."""
        phan = [x for x in TACH.split(chu) if x]
        for i, x in enumerate(phan):
            r = p.add_run()
            if x.startswith("`") and x.endswith("`"):
                x = x[1:-1]
                rpr = r._r.get_or_add_rPr()
                st = OxmlElement("w:rStyle")
                st.set(qn("w:val"), MA_STYLE)
                rpr.insert(0, st)
            elif x.startswith("**") and x.endswith("**"):
                x = x[2:-2]
                r.bold = True
            elif x.startswith("//") and x.endswith("//"):
                x = x[2:-2]
                r.italic = True
            r.text = x
            if co_chu:
                rpr = r._r.get_or_add_rPr()
                sz = OxmlElement("w:sz")
                sz.set(qn("w:val"), str(co_chu))
                rpr.append(sz)

    def dat(self, p, chu, co_chu=None):
        """Thay toàn bộ chữ của đoạn, giữ kiểu đoạn."""
        self._xoa_run(p)
        self._them(p, chu, co_chu)
        return p

    def muc(self, p, nhan, chu):
        """Đoạn gạch đầu dòng: nhãn nghiêng + phần chữ thường (như mẫu)."""
        self._xoa_run(p)
        r = p.add_run(nhan)                      # nhãn có thể chứa "/" (ngày tháng): in nghiêng trực tiếp
        r.italic = True
        if chu:
            self._them(p, " " + chu)
        return p

    def ma(self, p, dong):
        """Khối mã: các dòng nối bằng ngắt dòng, kiểu ký tự mã."""
        self._xoa_run(p)
        for i, d in enumerate(dong):
            if i:
                br_r = OxmlElement("w:r")
                br = OxmlElement("w:br")
                br.set(qn("w:type"), "textWrapping")
                br_r.append(br)
                p._p.append(br_r)
            r = p.add_run(d)
            rpr = r._r.get_or_add_rPr()
            st = OxmlElement("w:rStyle")
            st.set(qn("w:val"), MA_STYLE)
            rpr.insert(0, st)
        return p

    # ---------- chèn / xoá ----------
    def chen_sau(self, moc, mau, chu=None, kieu="dat", nhan=None, dong=None):
        """Nhân bản đoạn `mau` (giữ kiểu, đánh số), đặt sau phần tử `moc`, rồi đặt chữ."""
        el = copy.deepcopy(mau._p)
        moc_el = moc._p if isinstance(moc, Paragraph) else (moc._tbl if isinstance(moc, Table) else moc)
        moc_el.addnext(el)
        p = Paragraph(el, self.d)
        if kieu == "muc":
            self.muc(p, nhan, chu)
        elif kieu == "ma":
            self.ma(p, dong)
        else:
            self.dat(p, chu)
        return p

    @staticmethod
    def xoa(*cac):
        for x in cac:
            el = x._p if isinstance(x, Paragraph) else x._tbl
            el.getparent().remove(el)

    def xoa_tu_den(self, dau, cuoi):
        """Xoá mọi phần tử từ đoạn `dau` tới trước đoạn `cuoi` (không xoá `cuoi`)."""
        el = dau._p
        while el is not None and el is not cuoi._p:
            nxt = el.getnext()
            el.getparent().remove(el)
            el = nxt

    # ---------- bảng ----------
    def bang(self, t, hang, co_chu=22):
        """Đặt nội dung bảng: hàng 0 là tiêu đề (đậm). Thêm/bớt hàng bằng nhân bản hàng cuối."""
        tbl = t._tbl
        trs = tbl.findall(qn("w:tr"))
        while len(trs) < len(hang):
            moi = copy.deepcopy(trs[-1])
            trs[-1].addnext(moi)
            trs = tbl.findall(qn("w:tr"))
        for tr in trs[len(hang):]:
            tbl.remove(tr)
        for ri, row in enumerate(t.rows):
            for ci, cell in enumerate(row.cells):
                if ci >= len(hang[ri]):
                    continue
                ps = cell.paragraphs
                for extra in ps[1:]:
                    extra._p.getparent().remove(extra._p)
                p = ps[0]
                self._xoa_run(p)
                chu = hang[ri][ci]
                if ri == 0:
                    chu = "**" + chu + "**" if not chu.startswith("**") else chu
                self._them(p, chu, co_chu)
        return t

    def nhan_ban_bang(self, mau, moc):
        el = copy.deepcopy(mau._tbl)
        moc_el = moc._p if isinstance(moc, Paragraph) else moc._tbl
        moc_el.addnext(el)
        return Table(el, self.d)

    # ---------- hình ----------
    def hinh(self, mau_hinh, moc, anh, rong_cm):
        """Nhân bản đoạn ảnh mẫu (kiểu Captioned Figure), thay ảnh bằng tệp mới."""
        from docx.shared import Cm
        el = copy.deepcopy(mau_hinh._p)
        moc_el = moc._p if isinstance(moc, Paragraph) else moc._tbl
        moc_el.addnext(el)
        p = Paragraph(el, self.d)
        self._xoa_run(p)
        p.add_run().add_picture(anh, width=Cm(rong_cm))
        return p

    def doi_anh(self, p_hinh, anh, rong_cm):
        from docx.shared import Cm
        self._xoa_run(p_hinh)
        p_hinh.add_run().add_picture(anh, width=Cm(rong_cm))
        return p_hinh
