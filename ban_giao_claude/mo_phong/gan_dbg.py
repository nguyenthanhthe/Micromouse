"""In lý do bỏ đoạn đầu theo hướng xe (chỉ bản sao dbg trong scratchpad)."""
from pathlib import Path

NL = chr(92) + "n"
p = Path("dbg/tim_duong_astar.cpp")
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
cu = "    if (VN_DAN_CM > 0.0f && g_luoi.doanTrongCm(dau_x_cm, dau_y_cm, lx, ly) &&"
assert cu in s
dbg = (
    "    {\n"
    "        bool tr = g_luoi.doanTrongCm(dau_x_cm, dau_y_cm, lx, ly);\n"
    "        fprintf(stderr, \"DAN: xe (%.1f,%.1f) huong %.0f -> (%.1f,%.1f) doan trong %d" + NL + "\", (double)dau_x_cm, (double)dau_y_cm, (double)(huong_rad * 57.3f), (double)lx, (double)ly, (int)tr);\n"
    "        if (tr) {\n"
    "            bool c = luoi_tim_duong_nhieu_dich_cm(lx, ly, dich_x_cm, dich_y_cm, so_dich, &thu);\n"
    "            float g = 0.0f;\n"
    "            if (c && thu.n >= 2U) { g = std::atan2(thu.y_cm[1] - thu.y_cm[0], thu.x_cm[1] - thu.x_cm[0]) - huong_rad; g = std::atan2(std::sin(g), std::cos(g)); }\n"
    "            fprintf(stderr, \"DAN: A* tu dau dan %d n %u goc %.2f rad, diem1 (%.1f,%.1f)" + NL + "\", (int)c, (unsigned)thu.n, (double)g, (double)thu.x_cm[1], (double)thu.y_cm[1]);\n"
    "        }\n"
    "    }\n"
)
s = s.replace(cu, dbg + cu, 1)
s = s.replace("#include <cstring>", "#include <cstring>\n#include <cstdio>", 1)
p.write_text(s, encoding="utf-8")
print("ok")
