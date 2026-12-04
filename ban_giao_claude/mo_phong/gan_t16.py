"""Mô phỏng (bản sao): dời khối cố định thứ T16 (chỉ số 15) trên sân thật theo biến môi trường DOI_T16="dx,dy" cm,
firmware vẫn dùng map cũ. Dùng để tái hiện xe bị chặn ở (158-166; 20-26) sân trường 30/11."""
import sys
from pathlib import Path

p = Path(sys.argv[1]) / "kiem_thu" / "test_ngau_nhien.c"
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
cu = "    khoi[n++] = ngau;\n"
assert cu in s
moi = ("    if (getenv(\"DOI_T16\") != NULL) {\n"
       "        float ddx = 0.0f, ddy = 0.0f;\n"
       "        if (sscanf(getenv(\"DOI_T16\"), \"%f,%f\", &ddx, &ddy) >= 1) { khoi[15].x += ddx; khoi[15].y += ddy; }\n"
       "    }\n" + cu)
if "DOI_T16" not in s:
    s = s.replace(cu, moi, 1)
p.write_text(s, encoding="utf-8")
print("ok")
