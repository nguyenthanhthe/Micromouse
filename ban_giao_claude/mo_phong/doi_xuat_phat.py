"""Dời chỗ xuất phát ra giữa làn Ô 1 (30,0; -7,0) cm, dựng lại đoạn đầu đường chính, giữ nguyên phần sau.
   python doi_xuat_phat.py <du_lieu_duong_di.c> [--ghi]
- Gốc toạ độ đường (0, 0) dời từ (19,5; -7) sang (30,0; -7): mọi toạ độ trong hệ đường (khối, chỗ bốc thăm,
  4 đường vòng) dời x đi -105 mm để giữ nguyên vị trí trên sân.
- Đường chính: chữ S từ chỗ mới (hướng +Y) tới điểm nhập trên đoạn thẳng x ~15,4 cm của đường cũ, rồi dải đàn
  hồi như 29/11 (khe thân xe mong muốn 5 cm, tấm ToF 4,75), lấy mẫu lại 2 cm. Phần từ điểm nhập giữ nguyên.
- Tốc độ tối đa: đoạn mới theo độ cong (70 cm/s2, trần 45), đoạn giữ nguyên lấy đúng bảng cũ.
- Mốc vạch chia phần: mốc trong đoạn mới lấy theo cùng toạ độ y (vạch Ô 1 nằm ngang), sau đó cộng chênh chiều dài."""
import math
import re
import sys

p_file = sys.argv[1]
s = open(p_file, encoding="utf-8").read()
OX, OY = 19.5, -7.0          # gốc cũ
NX, NY = 30.0, -7.0          # gốc mới: giữa ô gạch 60 cm, tâm trục sau vạch 7 cm
DX_MM = round((OX - NX) * 10)  # -105
NUA_XE, BANG = 4.75, 1.7


def doc(ten):
    body = s.split(ten, 1)[1].split("};", 1)[0]
    return [(int(a), int(b)) for a, b in re.findall(r"\{\s*(-?\d+),\s*(-?\d+)\s*\}", body)]


P_old = [[x / 10 + OX, y / 10 + OY] for x, y in doc("static const diem_duong_t diem[] = {")]
K = [(x / 10 + OX, y / 10 + OY) for x, y in doc("const diem_duong_t g_khoi_co_dinh[] = {")]
V_cu = [int(v) for v in re.findall(r"\d+", s.split("static const uint8_t toc_do_max[] = {", 1)[1].split("};", 1)[0])]
moc_cu = [int(v) for v in re.findall(r"\d+", s.split("static const uint16_t moc[] = {", 1)[1].split("};", 1)[0])]
n_old = len(P_old)


def hop(p, cx, cy, hw, hh):
    dx = abs(p[0] - cx) - hw
    dy = abs(p[1] - cy) - hh
    ex, ey = max(dx, 0), max(dy, 0)
    d = math.hypot(ex, ey)
    if d > 1e-9:
        return d, math.copysign(ex, p[0] - cx) / d, math.copysign(ey, p[1] - cy) / d
    if dx > dy:
        return dx, math.copysign(1, p[0] - cx), 0
    return dy, 0, math.copysign(1, p[1] - cy)


def vat_can(p):
    out = []
    for cx, cy in K:
        d, nx, ny = hop(p, cx, cy, 5, 5)
        out.append((d, NUA_XE + 5.0, nx, ny))
    d, nx, ny = hop(p, 90, 30, 30, 30)
    out.append((d, NUA_XE + BANG + 2.3, nx * 3, ny * 3))
    if p[1] > 5:
        out.append((p[0], NUA_XE + BANG + 2.3, 3, 0))
        out.append((180 - p[0], NUA_XE + BANG + 2.3, -3, 0))
    return out


def khe(Q):
    rows = []
    for c in K:
        rows.append((min(hop(q, c[0], c[1], 5, 5)[0] for q in Q) - NUA_XE, c))
    trai = min(q[0] for q in Q if q[1] > 0) - BANG - NUA_XE
    return sorted(rows)[:4], trai


# điểm nhập: điểm đầu tiên của đường cũ có y >= Y_NHAP trên đoạn thẳng x ~ 15,4
import os
Y_NHAP = float(os.environ.get('Y_NHAP', '42'))
m = next(i for i, p in enumerate(P_old) if p[1] >= Y_NHAP - 1e-6)
xm, ym = P_old[m]
s_old_m = m * 2.0
print("điểm nhập: chỉ số cũ", m, "(%.1f, %.1f)" % (xm, ym))

# đoạn mới: thẳng 6 cm rồi chữ S (smoothstep) tới điểm nhập, bước nhỏ 0,5 cm
Y0 = NY + 6.0
seg = []
y = NY
while y < ym - 1e-6:
    t = min(1.0, max(0.0, (y - Y0) / (ym - Y0)))
    seg.append([NX + (xm - NX) * t * t * (3 - 2 * t), y])
    y += 0.5
P = seg + [p[:] for p in P_old[m:]]
nseg = len(seg)

# dải đàn hồi chỉ trên đoạn mới (giữ 8 điểm đầu: xe xuất phát thẳng; giữ từ điểm nhập)
for it in range(4000):
    Q = [p[:] for p in P]
    for i in range(8, nseg):
        fx = fy = 0.0
        for d, can, nx, ny in vat_can(P[i]):
            if d < can:
                fx += (can - d) * nx
                fy += (can - d) * ny
        lx = P[i - 1][0] + P[i + 1][0] - 2 * P[i][0]
        ly = P[i - 1][1] + P[i + 1][1] - 2 * P[i][1]
        Q[i][0] += 0.1 * fx + 0.12 * lx
        Q[i][1] += 0.1 * fy + 0.12 * ly
    P = Q


def lay_mau(P, buoc=2.0):
    out = [P[0][:]]
    con = 0.0
    for i in range(1, len(P)):
        a, b = P[i - 1], P[i]
        L = math.dist(a, b)
        t = buoc - con
        while t <= L + 1e-9:
            out.append([a[0] + (b[0] - a[0]) * t / L, a[1] + (b[1] - a[1]) * t / L])
            t += buoc
        con = L - (t - buoc)
    if math.dist(out[-1], P[-1]) > 0.3:
        out.append(P[-1][:])
    return out


# lấy mẫu lại cả đường đúng 2 cm (đuôi cũ nằm trên cùng đường gấp khúc, chỉ dời điểm dọc đường <= 1 cm)
s_new_m = sum(math.dist(P[i - 1], P[i]) for i in range(1, nseg + 1))
R = lay_mau(P)
k_nhap = int(math.ceil(s_new_m / 2.0 - 1e-6))   # điểm đầu tiên từ điểm nhập trở đi
L_cu = sum(math.dist(P_old[i - 1], P_old[i]) for i in range(1, n_old))
L_moi = sum(math.dist(R[i - 1], R[i]) for i in range(1, len(R)))
buoc_lech = [round(math.dist(R[i - 1], R[i]), 2) for i in range(1, k_nhap + 2)]
print("số điểm", n_old, "->", len(R), "| dài %.1f -> %.1f cm | điểm nhập mới chỉ số %d (s %.1f, cũ %.1f)" % (L_cu, L_moi, k_nhap, s_new_m, s_old_m))
print("bước quanh điểm nhập:", buoc_lech[-4:])
truoc, trai0 = khe(P_old[:m + 1])
sau, trai1 = khe(R[:k_nhap + 1])
print("đoạn đầu CŨ: khe thân xe", ", ".join("%s:%.1f" % (c, d) for d, c in truoc), "| mép trong băng dính trái %.1f" % trai0)
print("đoạn đầu MỚI: khe thân xe", ", ".join("%s:%.1f" % (c, d) for d, c in sau), "| mép trong băng dính trái %.1f" % trai1)


def kappa(Q, i):
    if i < 2 or i > len(Q) - 3:
        return 0.0
    a, b, c = Q[i - 2], Q[i], Q[i + 2]
    ab, bc, ac = math.dist(a, b), math.dist(b, c), math.dist(a, c)
    area = abs((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])) / 2
    return 4 * area / (ab * bc * ac) if ab * bc * ac > 0 else 0.0


vk = [min(45, int(math.sqrt(70.0 / k)) if k > 1e-6 else 45) for k in (kappa(R, i) for i in range(len(R)))]
vk = [min(vk[max(0, i - 2):i + 3]) for i in range(len(vk))]
V = [vk[i] if i < k_nhap else V_cu[min(len(V_cu) - 1, m + int(round((2.0 * i - s_new_m) / 2.0)))] for i in range(len(R))]
for i in range(max(0, k_nhap - 3), min(len(V), k_nhap + 3)):     # quanh điểm nhập: lấy nhỏ hơn
    V[i] = min(V[i], vk[i])
rmin = min(((1 / kappa(R, i), i) for i in range(k_nhap + 3) if kappa(R, i) > 1e-6), default=(999, -1))
print("đoạn mới: bán kính cong nhỏ nhất %.1f cm tại %d, tốc độ tối đa nhỏ nhất %d cm/s" % (rmin[0], rmin[1], min(V[:k_nhap + 3])))
print("đoạn mới (sân):", " ".join("(%.1f,%.1f)" % (p[0], p[1]) for p in R[:k_nhap + 1]))


# mốc
def diem_tai(Q, s_cm):
    acc = 0.0
    for i in range(1, len(Q)):
        L = math.dist(Q[i - 1], Q[i])
        if acc + L >= s_cm:
            t = (s_cm - acc) / L if L > 0 else 0
            return [Q[i - 1][0] + (Q[i][0] - Q[i - 1][0]) * t, Q[i - 1][1] + (Q[i][1] - Q[i - 1][1]) * t]
        acc += L
    return Q[-1][:]


def s_tai_y(Q, yy, het):
    acc = 0.0
    for i in range(1, het + 1):
        L = math.dist(Q[i - 1], Q[i])
        if (Q[i - 1][1] - yy) * (Q[i][1] - yy) <= 0 and Q[i][1] != Q[i - 1][1]:
            return acc + L * (yy - Q[i - 1][1]) / (Q[i][1] - Q[i - 1][1])
        acc += L
    return None


moc_moi = []
for mm in moc_cu:
    sc = mm / 10.0
    if mm == 0:
        moc_moi.append(0)
        continue
    sn = None
    if sc < s_old_m - 0.01:
        yy = diem_tai(P_old, sc)[1]
        sn = s_tai_y(R, yy, k_nhap)
    if sn is None:
        sn = sc - s_old_m + s_new_m
    moc_moi.append(min(int(round(sn * 10 / 20)) * 20, int((len(R) - 1) * 20)))
print("mốc cũ", moc_cu)
print("mốc mới", moc_moi)

if "--ghi" in sys.argv:
    def fmt_diem(pts, per=6):
        return "\n".join("    " + " ".join("{%d,%d}," % p for p in pts[i:i + per]) for i in range(0, len(pts), per))
    pts = [(round((x - NX) * 10), round((y - NY) * 10)) for x, y in R]
    s2 = re.sub(r"static const diem_duong_t diem\[\] = \{.*?\};", lambda _: "static const diem_duong_t diem[] = {\n" + fmt_diem(pts) + "\n};", s, count=1, flags=re.S)
    v_txt = "static const uint8_t toc_do_max[] = {\n" + "\n".join("    " + ",".join(str(v) for v in V[i:i + 20]) + "," for i in range(0, len(V), 20)) + "\n};"
    s2 = re.sub(r"static const uint8_t toc_do_max\[\] = \{.*?\};", lambda _: v_txt, s2, count=1, flags=re.S)
    ml = "static const uint16_t moc[] = {\n    " + ", ".join(str(v) for v in moc_moi[:12]) + ",\n    " + ", ".join(str(v) for v in moc_moi[12:]) + ",\n};"
    s2 = re.sub(r"static const uint16_t moc\[\] = \{.*?\};", lambda _: ml, s2, count=1, flags=re.S)
    s2 = s2.replace("const duong_t g_duong_chinh = { diem, toc_do_max, moc, %dU, 20U };" % n_old,
                    "const duong_t g_duong_chinh = { diem, toc_do_max, moc, %dU, 20U };" % len(R))
    s2 = s2.replace("const diem_duong_t g_goc_duong_tren_san = { 195, -70 };", "const diem_duong_t g_goc_duong_tren_san = { 300, -70 };")

    # dời x mọi toạ độ hệ đường khác (khối, chỗ bốc thăm, 4 đường vòng) để giữ nguyên chỗ trên sân
    def doi_khoi(txt):
        return re.sub(r"\{\s*(-?\d+),\s*(-?\d+)\s*\}", lambda mm_: "{ %d, %d }" % (int(mm_.group(1)) + DX_MM, int(mm_.group(2))), txt)

    def doi_mang(s_in, dau):
        a = s_in.index(dau)
        b = s_in.index("};", a)
        return s_in[:a] + dau + doi_khoi(s_in[a + len(dau):b]) + s_in[b:]

    s2 = doi_mang(s2, "const diem_duong_t g_khoi_co_dinh[] = {")
    s2 = doi_mang(s2, "const diem_duong_t g_vi_tri_boc_tham[] = {")
    for ten in re.findall(r"static const diem_duong_t (dv\d+_diem)\[\] = \{", s2):
        a = s2.index("static const diem_duong_t %s[] = {" % ten)
        b = s2.index("};", a)
        body = s2[a:b]
        body2 = re.sub(r"\{(-?\d+),(-?\d+)\}", lambda mm_: "{%d,%d}" % (int(mm_.group(1)) + DX_MM, int(mm_.group(2))), body)
        s2 = s2[:a] + body2 + s2[b:]
    s2 = s2.replace(" * Hệ toạ độ xuất phát: (0, 0) = điểm (19.5; -7.0) cm của sân, trục +Y hướng lên",
                    " * Hệ toạ độ xuất phát: (0, 0) = điểm (30.0; -7.0) cm của sân, trục +Y hướng lên")
    s2 = s2.replace(" * Bố trí: official-2026-10-12",
                    " * 30/11: chỗ xuất phát dời ra giữa làn Ô 1 (30,0; -7,0) cm (Hưng: đặt xe giữa vạch dễ và chính xác hơn);\n"
                    " *        đoạn đầu đường chính dựng lại (chữ S + dải đàn hồi, tấm ToF 4,75) tới điểm nhập (%.1f; %.1f) cm,\n"
                    " *        phần sau giữ nguyên; khối, chỗ bốc thăm, 4 đường vòng dời toạ độ hệ đường x %d mm (chỗ trên sân\n"
                    " *        không đổi). Mốc Ô 1 theo cùng toạ độ y.\n"
                    " * Bố trí: official-2026-10-12" % (xm, ym, DX_MM))
    open(p_file, "w", encoding="utf-8", newline="\n").write(s2)
    print("đã ghi", p_file)
