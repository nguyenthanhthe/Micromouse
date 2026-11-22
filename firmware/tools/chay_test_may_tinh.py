"""Build và chạy toàn bộ test firmware trên máy tính (không cần xe, không cần ST-Link).

    python firmware/tools/chay_test_may_tinh.py            # chạy hết
    python firmware/tools/chay_test_may_tinh.py test_link  # chỉ một bài

Trình biên dịch: biến môi trường CC/CXX nếu có, không thì gcc/g++, clang/clang++,
cuối cùng là `python -m ziglang cc` (pip install ziglang). Mọi bài test biên dịch
với -DCHAY_TREN_MAY_TINH: xe/xe.h bỏ thư viện ST, và tools/gia_lap_phan_cung.c
thay cho tầng chip (xe/phan_cung.c) bằng các hàm không làm gì.
"""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

FW = Path(__file__).resolve().parents[1]
OUT = Path(tempfile.gettempdir()) / "micromouse_test_may_tinh"

C_FLAGS = ["-std=gnu11", "-O2", "-Wall", "-Wextra", "-Werror", "-Wdouble-promotion"]
DEFS = ["-DCHAY_TREN_MAY_TINH", "-Ixe"]
# Các tầng phía trên chip mà test cần, cộng tầng chip giả.
TANG_TREN = ["xe/bam_duong.c", "xe/du_lieu_duong_di.c", "xe/dieu_khien_banh_xe.c",
             "xe/an_toan.c", "xe/dong_co.c", "xe/cam_bien.c", "tools/gia_lap_phan_cung.c"]

# tên: (ngôn ngữ, cờ, nguồn, tham số chạy)
TESTS = {
    "host_sim":         ("c", ["-O2"], ["tools/host_sim.c", "tools/test_matrix.c"] + TANG_TREN, [[], ["matrix"]]),
    "test_path_rec":    ("c", C_FLAGS, ["tools/test_path_rec.c", "xe/lai_mau.c"] + TANG_TREN, [[]]),
    "test_path_smooth": ("c", C_FLAGS, ["tools/test_path_smooth.c", "xe/lai_mau.c"] + TANG_TREN, [[]]),
    "test_link":        ("c", C_FLAGS, ["tools/test_link.c", "xe/bluetooth.c"] + TANG_TREN, [[]]),
    "test_binlink":     ("c", C_FLAGS, ["tools/test_binlink.c"], [[]]),   # tự include xe/bluetooth.c
    "test_a_star":      ("cpp", ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", "-Wdouble-promotion"],
                         ["tools/test_a_star.cpp"], [[]]),                # tự include xe/tim_duong_astar.cpp
}


def compilers():
    if os.environ.get("CC"):
        return [os.environ["CC"]], [os.environ.get("CXX", "c++")]
    for cc, cxx in (("gcc", "g++"), ("clang", "clang++")):
        if shutil.which(cc) and shutil.which(cxx):
            return [cc], [cxx]
    return [sys.executable, "-m", "ziglang", "cc"], [sys.executable, "-m", "ziglang", "c++"]


def main() -> int:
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
            subprocess.run(cc + ["-c", "-O2"] + DEFS + ["xe/du_lieu_duong_di.c", "-o", str(obj)], cwd=FW, check=True)
            cmd = cxx + flags + DEFS + srcs + [str(obj), "-o", str(out)]
        else:
            cmd = cc + flags + DEFS + srcs + ["-lm", "-o", str(out)]
        if os.name == "nt" and "-lm" in cmd:
            cmd.remove("-lm")
        print(f"== build {ten}", flush=True)
        if subprocess.run(cmd, cwd=FW).returncode != 0:
            loi.append(ten + " (build)")
            continue
        for args in runs:
            print(f"== chạy {ten} {' '.join(args)}", flush=True)
            if subprocess.run([str(out)] + args, cwd=FW).returncode != 0:
                loi.append(f"{ten} {' '.join(args)}".strip())
    print("\nKẾT QUẢ:", "TẤT CẢ ĐẠT" if not loi else "HỎNG: " + ", ".join(loi))
    return 1 if loi else 0


if __name__ == "__main__":
    sys.exit(main())
