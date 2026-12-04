"""Thay 8 hình vẽ bằng bản dùng phông Times New Roman (giữ bề rộng ảnh cũ). python font_hinh.py <vào> <ra>"""
import sys
import docx
from docx.oxml.ns import qn
from docx.shared import Emu
from docx.text.paragraph import Paragraph
sys.path.insert(0, ".")
from bc_lib import BaoCao
WP = "{http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing}"
d = docx.Document(sys.argv[1]); B = BaoCao(d)
DS = [("Hình 2.1.", "minh_hoa_tnr/minh_hoa_san.png"), ("Hình 2.2.", "so_do_tnr/fig_clock_tree.png"),
      ("Hình 3.1.", "so_do_tnr/fig_hw_block_diagram.png"), ("Hình 3.3.", "minh_hoa_tnr/minh_hoa_robot.png"),
      ("Hình 4.1.", "so_do_tnr/fig_interrupt_timeline.png"), ("Hình 4.2.", "so_do_tnr/fig_fsm_states.png"),
      ("Hình 4.3.", "minh_hoa_tnr/minh_hoa_ban_do.png"), ("Hình 5.1.", "minh_hoa_tnr/minh_hoa_thoi_gian.png")]
for tien_to, anh in DS:
    cap = next(Paragraph(e, d) for e in d.element.body.iterchildren() if e.tag == qn("w:p")
               and Paragraph(e, d).style.name in ("Image Caption", "Table Caption") and Paragraph(e, d).text.strip().startswith(tien_to))
    p_anh = Paragraph(cap._p.getprevious(), d)
    rong = int(p_anh._p.find(".//" + WP + "extent").get("cx"))
    B._xoa_run(p_anh)
    p_anh.add_run().add_picture(anh, width=Emu(rong))
    print("đổi", tien_to, "%.1f cm" % (rong / 360000))
d.save(sys.argv[2])
