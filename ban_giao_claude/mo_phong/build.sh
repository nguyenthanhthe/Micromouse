#!/bin/sh
# build test_ngau_nhien trong thư mục $1 -> $1/tnn.exe
cd "$1" || exit 1
DEFS="-DCHAY_TREN_MAY_TINH -I."
python -m ziglang c++ -c -O2 -std=c++17 $DEFS tim_duong_astar.cpp -o astar.o || exit 1
objs=""
i=0
for src in kiem_thu/test_ngau_nhien.c lai_mau.c bam_duong.c du_lieu_duong_di.c dieu_khien_banh_xe.c an_toan.c dong_co.c cam_bien.c ke_hoach.c kiem_thu/gia_lap_phan_cung.c; do
  python -m ziglang cc -c -O2 $DEFS $src -o o_$i.o || exit 1; objs="$objs o_$i.o"; i=$((i+1))
done
python -m ziglang c++ $objs astar.o -o tnn.exe
