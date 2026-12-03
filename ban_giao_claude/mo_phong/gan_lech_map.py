"""Cách sửa thử (bản sao): khối ngẫu nhiên đã chốt mà vật chặn nằm gần một khối cố định của map -> đó là khối cố định
đặt lệch / xe lệch vị trí: giữ khối đã chốt, thêm vật này vào danh sách cần tránh (cu_x/cu_y), trả 2.
python gan_lech_map.py <thư mục> [ngưỡng cm]"""
import sys
from pathlib import Path

d = Path(sys.argv[1])
nguong = sys.argv[2] if len(sys.argv) > 2 else "18.0"
p = d / "bam_duong.c"
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
cu = ("    if (vn->co && (cx - vn->x) * (cx - vn->x) + (cy - vn->y) * (cy - vn->y) <= VN_CHAN_LAI_XA_CM * VN_CHAN_LAI_XA_CM) {\n"
      "        return false;                                  /* vẫn là khối đang chốt */\n"
      "    }\n")
assert cu in s
moi = cu + (
    "    if (vn->co) {\n"
    "        float gan = 1e9f;\n"
    "        for (uint8_t i = 0; i < g_so_khoi_co_dinh; i++) {\n"
    "            float ex = cx - 0.1f * (float)g_khoi_co_dinh[i].x_mm, ey = cy - 0.1f * (float)g_khoi_co_dinh[i].y_mm;\n"
    "            gan = fminf(gan, ex * ex + ey * ey);\n"
    "        }\n"
    "        if (gan <= VN_LECH_MAP_CM * VN_LECH_MAP_CM) {\n"
    "            for (uint8_t i = 0; i < vn->so_cu; i++) {\n"
    "                float ex = cx - vn->cu_x[i], ey = cy - vn->cu_y[i];\n"
    "                if (ex * ex + ey * ey <= VN_CHAN_LAI_XA_CM * VN_CHAN_LAI_XA_CM) {\n"
    "                    return 0U;                         /* đã tránh vật này rồi */\n"
    "                }\n"
    "            }\n"
    "            if (vn->so_cu >= VN_CU_TOI_DA) {           /* đầy: bỏ vật cũ nhất */\n"
    "                for (uint8_t i = 1; i < VN_CU_TOI_DA; i++) {\n"
    "                    vn->cu_x[i - 1] = vn->cu_x[i];\n"
    "                    vn->cu_y[i - 1] = vn->cu_y[i];\n"
    "                }\n"
    "                vn->so_cu = VN_CU_TOI_DA - 1;\n"
    "            }\n"
    "            vn->cu_x[vn->so_cu] = cx;\n"
    "            vn->cu_y[vn->so_cu] = cy;\n"
    "            vn->so_cu++;\n"
    "            *x_cm = cx;\n"
    "            *y_cm = cy;\n"
    "            return 2U;\n"
    "        }\n"
    "    }\n")
s = s.replace(cu, moi, 1)
s = s.replace("bool vn_chot_tai_vat_chan(vat_ngau_t *vn,", "uint8_t vn_chot_tai_vat_chan(vat_ngau_t *vn,", 1)
p.write_text(s, encoding="utf-8")

p = d / "xe.h"
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
assert "bool vn_chot_tai_vat_chan(" in s
s = s.replace("bool vn_chot_tai_vat_chan(", "uint8_t vn_chot_tai_vat_chan(", 1)
p.write_text(s, encoding="utf-8")

p = d / "cau_hinh.h"
s = p.read_bytes().decode("utf-8").replace(chr(13), "")
if "VN_LECH_MAP_CM" not in s:
    s = s.replace("#define VN_CU_TOI_DA", "#define VN_LECH_MAP_CM        %sf\n#define VN_CU_TOI_DA" % nguong, 1)
p.write_text(s, encoding="utf-8")
print("ok", d, nguong)
