"""Thay 4 sơ đồ khối bằng bản dùng tên của firmware/xe (giữ bề rộng ảnh cũ)."""
import sys
import docx
from docx.oxml.ns import qn
from docx.shared import Emu
from docx.text.paragraph import Paragraph
sys.path.insert(0, ".")
from bc_lib import BaoCao
WP = "{http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing}"
d = docx.Document(sys.argv[1]); B = BaoCao(d)
for tien_to, anh in [("Hình 2.2.", "so_do_xe/fig_clock_tree.png"), ("Hình 3.1.", "so_do_xe/fig_hw_block_diagram.png"),
                     ("Hình 4.1.", "so_do_xe/fig_interrupt_timeline.png"), ("Hình 4.2.", "so_do_xe/fig_fsm_states.png")]:
    cap = next(Paragraph(e, d) for e in d.element.body.iterchildren() if e.tag == qn("w:p")
               and Paragraph(e, d).style.name in ("Image Caption", "Table Caption") and Paragraph(e, d).text.strip().startswith(tien_to))
    p_anh = Paragraph(cap._p.getprevious(), d)
    ext = p_anh._p.find(".//" + WP + "extent")
    rong = int(ext.get("cx"))
    B._xoa_run(p_anh)
    p_anh.add_run().add_picture(anh, width=Emu(rong))
    print("đổi", tien_to, "%.1f cm" % (rong / 360000))
# Bảng 5.4: nới cột "Mã" cho "P0-1" khỏi gãy dòng (tổng bề rộng giữ nguyên)
t = d.tables[19]
rong = [780, 2231, 1632, 2050, 2594]
for gc, w in zip(t._tbl.tblGrid.findall(qn("w:gridCol")), rong):
    gc.set(qn("w:w"), str(w))
for tr in t._tbl.findall(qn("w:tr")):
    for tc, w in zip(tr.findall(qn("w:tc")), rong):
        tcw = tc.get_or_add_tcPr().get_or_add_tcW()
        tcw.set(qn("w:w"), str(w)); tcw.set(qn("w:type"), "dxa")
d.save(sys.argv[2])
