"""Build và chạy toàn bộ test của firmware/xe trên máy tính (không cần xe, không cần ST-Link).

    python firmware/xe/kiem_thu/chay_test.py                # chạy hết
    python firmware/xe/kiem_thu/chay_test.py test_mat_vach  # chỉ một bài

Trình biên dịch: biến môi trường CC/CXX nếu có, không thì gcc/g++, clang/clang++,
cuối cùng là `python -m ziglang cc` (pip install ziglang). Mọi bài test biên dịch
với -DCHAY_TREN_MAY_TINH: xe.h bỏ thư viện ST, và kiem_thu/gia_lap_phan_cung.c thay
cho tầng chip (phan_cung.c) bằng các hàm giả.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

XE = Path(__file__).resolve().parents[1]
OUT = Path(tempfile.gettempdir()) / "micromouse_xe_kiem_thu"

C_FLAGS = ["-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror", "-Wdouble-promotion"]
DEFS = ["-DCHAY_TREN_MAY_TINH", "-I."]
# Các tầng phía trên chip mà test cần, cộng tầng chip giả.
TANG_TREN = ["bam_duong.c", "du_lieu_duong_di.c", "dieu_khien_banh_xe.c", "an_toan.c",
             "dong_co.c", "cam_bien.c", "ke_hoach.c", "kiem_thu/gia_lap_phan_cung.c"]

# tên: (ngôn ngữ, cờ, nguồn, các lần chạy)
TESTS = {
    "host_sim":         ("c", ["-O2"], ["kiem_thu/host_sim.c", "kiem_thu/test_matrix.c"] + TANG_TREN, [[], ["matrix"]]),
    "test_mat_vach":    ("c", C_FLAGS, ["kiem_thu/test_mat_vach.c"] + TANG_TREN, [[]]),
    "test_an_toan":     ("c", C_FLAGS, ["kiem_thu/test_an_toan.c"] + TANG_TREN, [[]]),
    "test_path_rec":    ("c", C_FLAGS, ["kiem_thu/test_path_rec.c", "lai_mau.c"] + TANG_TREN, [[]]),
    "test_ne_vat":      ("c", C_FLAGS, ["kiem_thu/test_ne_vat.c", "lai_mau.c"] + TANG_TREN, [[]]),
    "test_ke_hoach":    ("c", C_FLAGS, ["kiem_thu/test_ke_hoach.c", "lai_mau.c"] + TANG_TREN, [[]]),
    "test_luon":        ("c", C_FLAGS, ["kiem_thu/test_luon.c", "lai_mau.c"] + TANG_TREN, [[]]),
    "test_path_smooth": ("c", C_FLAGS, ["kiem_thu/test_path_smooth.c", "lai_mau.c"] + TANG_TREN, [[]]),
    "test_link":        ("c", C_FLAGS, ["kiem_thu/test_link.c", "bluetooth.c"] + TANG_TREN, [[]]),
    "test_binlink":     ("c", C_FLAGS, ["kiem_thu/test_binlink.c"], [[]]),      # tự include ../bluetooth.c
    "test_ngau_nhien":  ("c+astar", ["-O2"], ["kiem_thu/test_ngau_nhien.c", "lai_mau.c"] + TANG_TREN, [[]]),
    "test_a_star":      ("cpp", ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-Wdouble-promotion"],
                         ["kiem_thu/test_a_star.cpp"], [[]]),                   # tự include ../tim_duong_astar.cpp
}


def compilers():
    if os.environ.get("CC"):
        return [os.environ["CC"]], [os.environ.get("CXX", "c++")]
    for cc, cxx in (("gcc", "g++"), ("clang", "clang++")):
        if shutil.which(cc) and shutil.which(cxx):
            return [cc], [cxx]
    return [sys.executable, "-m", "ziglang", "cc"], [sys.executable, "-m", "ziglang", "c++"]


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")   # console Windows cp1252 không in được tiếng Việt
    chon = sys.argv[1:] or list(TESTS)
    cc, cxx = compilers()
    OUT.mkdir(exist_ok=True)
    exe = ".exe" if os.name == "nt" else ""
    loi = []
    for ten in chon:
        lang, flags, srcs, runs = TESTS[ten]
        out = OUT / (ten + exe)
        if lang == "cpp":
            # du_lieu_duong_di.c là C: biên dịch riêng rồi link vào bài C++.
            obj = OUT / "du_lieu_duong_di.o"
            subprocess.run(cc + ["-c", "-O2"] + DEFS + ["du_lieu_duong_di.c", "-o", str(obj)], cwd=XE, check=True)
            cmd = cxx + flags + DEFS + srcs + [str(obj), "-o", str(out)]
        elif lang == "c+astar":
            # Bài C cần A* (C++): biên dịch tim_duong_astar.cpp riêng rồi link vào (bằng c++).
            obj = OUT / "tim_duong_astar.o"
            subprocess.run(cxx + ["-c", "-O2", "-std=c++17"] + DEFS + ["tim_duong_astar.cpp", "-o", str(obj)], cwd=XE, check=True)
            objs = []
            for i, src in enumerate(srcs):
                o_c = OUT / f"{ten}_{i}.o"
                subprocess.run(cc + ["-c"] + flags + DEFS + [src, "-o", str(o_c)], cwd=XE, check=True)
                objs.append(str(o_c))
            cmd = cxx + objs + [str(obj)] + (["-lm"] if os.name != "nt" else []) + ["-o", str(out)]
        else:
            cmd = cc + flags + DEFS + srcs + (["-lm"] if os.name != "nt" else []) + ["-o", str(out)]
        print(f"== build {ten}", flush=True)
        if subprocess.run(cmd, cwd=XE).returncode != 0:
            loi.append(ten + " (build)")
            continue
        for args in runs:
            print(f"== chạy {ten} {' '.join(args)}", flush=True)
            if subprocess.run([str(out)] + args, cwd=XE).returncode != 0:
                loi.append(f"{ten} {' '.join(args)}".strip())
    print("\nKẾT QUẢ:", "TẤT CẢ ĐẠT" if not loi else "HỎNG: " + ", ".join(loi))
    return 1 if loi else 0


if __name__ == "__main__":
    sys.exit(main())
