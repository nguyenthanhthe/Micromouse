#!/bin/sh
cd "$1" || exit 1
: > ../c16_$1.raw
for x in 125 130 135 140 145 150 155 160 165; do
  for y in 15 25 35 45 55 65 75 85 95 105 115; do
    out=$(DOI_T16=-4,0 QUET=0 ./tnn.exe $x $y 2>/dev/null | tr -d '\r')
    k=$(echo "$out" | grep -a "^XOAYVONG" | awk '{print $2}')
    kq=$(echo "$out" | tail -n 1)
    echo "$x $y $k $kq" >> ../c16_$1.raw
  done
done
awk -v ten="$1" '{n++; xv+=$3; if ($4 ~ /^V/) ve++; else if ($4 ~ /^CH/) {ch++; print "  cham", $1, $2} else {dg++; print "  dung", $1, $2}; for(i=4;i<=NF;i++) if ($i ~ /^t=/) {v=$i; sub("t=","",v); tt+=v}} END {printf "TONG %s: %d vi tri, ve dich %d, cham %d, dung %d, dung xoay %d, TB %.2f s\n", ten, n, ve, ch+0, dg+0, xv, tt/n}' ../c16_$1.raw
