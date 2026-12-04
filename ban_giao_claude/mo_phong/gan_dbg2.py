"""In thêm: bước thoát vùng cấm trong A*, khe lúc lùi (chỉ bản sao dbg trong scratchpad)."""
from pathlib import Path

NL = chr(92) + "n"
p = Path("dbg/tim_duong_astar.cpp")
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
cu = "        if (bx >= 0) {\n            int n = std::abs(bx - sx)"
assert cu in s
s = s.replace(cu, "        fprintf(stderr, \"THOAT: xe o (%d,%d) bi chan, o trong gan nhat (%d,%d) = (%.0f,%.0f) cm" + NL + "\", sx, sy, bx, by, (double)(kX0Cm + kOCm * (float)bx), (double)(kY0Cm + kOCm * (float)by));\n" + cu, 1)
p.write_text(s, encoding="utf-8")

p = Path("dbg/kiem_thu/test_ngau_nhien.c")
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
cu = "                    if (d < kq.khe_min) kq.khe_min = d;\n                }\n                continue;"
assert cu in s
s = s.replace(cu, "                    if (d < kq.khe_min) { kq.khe_min = d; if (s_vet && d < 1.0f) printf(\"  t=%.2f LUI khe %.1f voi khoi %d, xe that (%.1f,%.1f,%.0f) tin (%.1f,%.1f)" + NL + "\", (double)t, (double)d, i, (double)(tt.x + SAN_X0), (double)(tt.y + SAN_Y0), (double)(tt.th * 57.3f), (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0)); }\n                }\n                continue;", 1)
p.write_text(s, encoding="utf-8")
print("ok")
