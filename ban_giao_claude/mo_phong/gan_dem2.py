"""Gắn bộ đếm 'đứng xoay trên đường vòng' vào bản sao test_ngau_nhien.c (chỉ trong scratchpad)."""
import sys
from pathlib import Path

p = Path(sys.argv[1]) / "kiem_thu" / "test_ngau_nhien.c"
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
if "s_xoay_vong" not in s:
    s = s.replace("static int s_vet;", "static int s_vet;\nstatic int s_xoay_vong, s_dang_xoay;", 1)
    cu = ("            vc = v_cmd = 0.0f;\n"
          "            wc = xoay_em(w_lenh, ra.sai_huong, DT);           /* như buoc_chay: tăng dần */\n"
          "        } else {\n")
    assert cu in s
    moi = ("            vc = v_cmd = 0.0f;\n"
           "            wc = xoay_em(w_lenh, ra.sai_huong, DT);           /* như buoc_chay: tăng dần */\n"
           "            if (pp.duong == &s_tl.duong && !s_dang_xoay) { s_xoay_vong++; if (s_vet) printf(\"  t=%.2f DUNG XOAY tren duong vong o (%.1f,%.1f) huong %.0f, sai %.2f rad\\n\", (double)t, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f), (double)ra.sai_huong); }\n"
           "            s_dang_xoay = 1;\n"
           "        } else {\n"
           "            s_dang_xoay = 0;\n")
    s = s.replace(cu, moi, 1)
    cu2 = "        kq_t kq = chay(c, dx, dth);\n"
    assert cu2 in s
    s = s.replace(cu2, "        s_xoay_vong = 0; s_dang_xoay = 0;\n" + cu2 + "        printf(\"XOAYVONG %d\\n\", s_xoay_vong);\n", 1)
p.write_text(s, encoding="utf-8")
print("ok", p)
