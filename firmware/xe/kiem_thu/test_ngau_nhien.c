/* Mô phỏng chạy theo map với MỘT khối ngẫu nhiên đặt ở bất kỳ đâu trong cột phải (ô 4 và
 * ô 5, sân x 120..180, y 0..120), 28/11/2026.
 *
 * Dùng code thật của xe: đường chính + 4 đường vòng (du_lieu_duong_di.c), bộ bám đường,
 * mô hình nón ToF, tự chỉnh vị trí theo khối cố định (bam_duong.c), A* (tim_duong_astar.cpp).
 * Luồng xử lý chép theo may_trang_thai.c (giữ cho khớp khi sửa bên đó):
 *   - vong_phat_hien: thấy khối ở một trong 4 vị trí bốc thăm thì rẽ đường vòng tính sẵn;
 *   - khi_co_mau_tof: số đo lạ (< TOF_VAT_LA_DUNG_MM, không khối cố định nào giải thích) thì
 *     đánh dấu vào lưới A* và báo lớp an toàn;
 *   - lớp an toàn: bị chặn liên tục thì đứng, lùi, thử lại; bỏ cuộc thì A* tìm đường mới
 *     (tối đa DD_SO_LAN_TIM_LAI lần), hết thì dừng (phục hồi).
 *
 * Mỗi vị trí khối ngẫu nhiên (lưới 5 cm, bỏ chỗ đè khối cố định hoặc không còn lối) ra một
 * dòng: VỀ ĐÍCH / DỪNG / CHẠM. Chạm vật là hỏng; dừng thì chỉ báo (để biết còn bao nhiêu chỗ
 * xe chưa tự đi qua được).
 *
 *   python firmware/xe/kiem_thu/chay_test.py test_ngau_nhien
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xe.h"

#define DT            0.01f
#define TOF_PERIOD    3
#define TOF_RANGE_CM  80.0f       /* 28/11: ToF nhìn ngang, khối thấy tới ~80 cm (trước: 30 khi ngửa 25 độ) */
#define MAX_STEPS     9000        /* 90 s */
#define WHEEL_TAU_S   0.05f
#define NUA_RONG_TOF  4.75f       /* nửa bề rộng xe tính cả tấm ToF chìa ra (30/11 Hưng đo: chìa 6 mm ngoài header) */
#define MUI_CM        6.7f
#define DUOI_CM       3.0f
#define SAN_X0        30.0f       /* gốc đường (0, 0) trên sân (30/11: giữa làn, trước 19,5; phải khớp g_goc_duong_tren_san) */
#define SAN_Y0        (-7.0f)
#define CHO_AN_TOAN_S ((float)(AT_TOF_CHAN_MS * (VN_AT_SO_LAN_THU + 1U) + AT_LUI_MS * VN_AT_SO_LAN_THU) * 0.001f)   /* như an_toan.c, chạy theo map */

typedef struct { float x, y; } khoi_t;

static const float k_mx[SO_TOF] = TOF_GAN_X_CM, k_my[SO_TOF] = TOF_GAN_Y_CM, k_ma[SO_TOF] = TOF_GOC_GAN_RAD;
static const uint16_t k_dung_mm[SO_TOF] = TOF_DUNG_MM;

static float tia_khoi(float px, float py, float dx, float dy, khoi_t c)
{
    float tmin = 0.0f, tmax = 1e9f;
    const float p[2] = { px, py }, d[2] = { dx, dy }, lo[2] = { c.x - 5.0f, c.y - 5.0f }, hi[2] = { c.x + 5.0f, c.y + 5.0f };
    for (int k = 0; k < 2; k++) {
        if (fabsf(d[k]) < 1e-6f) {
            if (p[k] < lo[k] || p[k] > hi[k]) return -1.0f;
        } else {
            float t1 = (lo[k] - p[k]) / d[k], t2 = (hi[k] - p[k]) / d[k];
            if (t1 > t2) { float t = t1; t1 = t2; t2 = t; }
            if (t1 > tmin) tmin = t1;
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return -1.0f;
        }
    }
    return tmin;
}

/* Khoảng hở nhỏ nhất giữa thân xe (hình chữ nhật cả tấm ToF) và một khối. */
static float khe_than(const vi_tri_t *v, khoi_t c)
{
    float ca = cosf(v->th), sa = sinf(v->th), best = 1e9f;
    for (float u = -DUOI_CM; u <= MUI_CM + 0.01f; u += 0.5f) {
        for (int b = -1; b <= 1; b += 2) {
            float w = (float)b * NUA_RONG_TOF;
            float x = v->x + u * ca - w * sa, y = v->y + u * sa + w * ca;
            float dx = fmaxf(fabsf(x - c.x) - 5.0f, 0.0f), dy = fmaxf(fabsf(y - c.y) - 5.0f, 0.0f);
            float d = (fabsf(x - c.x) <= 5.0f && fabsf(y - c.y) <= 5.0f) ? -1.0f : hypotf(dx, dy);
            best = fminf(best, d);
        }
    }
    for (float w = -NUA_RONG_TOF; w <= NUA_RONG_TOF + 0.01f; w += 0.5f) {
        for (int b = 0; b < 2; b++) {
            float u = b ? MUI_CM : -DUOI_CM;
            float x = v->x + u * ca - w * sa, y = v->y + u * sa + w * ca;
            float dx = fmaxf(fabsf(x - c.x) - 5.0f, 0.0f), dy = fmaxf(fabsf(y - c.y) - 5.0f, 0.0f);
            float d = (fabsf(x - c.x) <= 5.0f && fabsf(y - c.y) <= 5.0f) ? -1.0f : hypotf(dx, dy);
            best = fminf(best, d);
        }
    }
    return best;
}

typedef struct {
    bool ve_dich, dung, cham;
    float t, khe_min, ra_ngoai;
    int so_tim_lai, re_vong;
    int ao;                    /* lần chốt khối ngẫu nhiên cách khối thật > 10 cm (khối ảo) */
    bool quet_ok;              /* lượt quét xuất phát tìm được chỗ đặt xe */
    float quet_sai_cm, quet_sai_do;   /* ... sai bao nhiêu so với chỗ đặt thật */
} kq_t;

/* 29/11: sân ở nhà đặt khối lệch vài cm so với map (xe thật nhận nhầm khối cố định thành khối ngẫu
 * nhiên). s_lech_khoi_cm > 0: mỗi khối cố định dời một lượng cố định trong +-s_lech_khoi_cm theo mẫu s_mau. */
static float s_lech_khoi_cm;
static int s_sua_goc = 1;      /* 1: sửa cả góc theo khối cố định (như xe); SUA_GOC=0 để so */
static int s_quet = 1;         /* 1: quét tại chỗ lúc xuất phát (XQ_BAT) như xe; biến môi trường QUET=0 để so */
static float s_dat_y;          /* đặt lệch dọc (cm, + trước), biến môi trường DAT_Y */
static int s_hoc_dau = 1;      /* 1: học lệch ngang ở đoạn đầu (SK_DAU_CM) như xe; biến môi trường HOC_DAU=0 để so */
static float s_cruise = TOC_DO_CHAY_CMS;          /* khớp mặc định trong cau_hinh.h */
static int s_mau;
/* Mẫu ToF Lượt 1 (như s_mau / s_mau_moi trong may_trang_thai.c): lượt sân trống đầu tiên ghi, các lượt sau
 * so với nó. s_khong_mau: bỏ mẫu (chỉ so với map, như khi xe mất nguồn giữa hai lượt). */
static mau_tof_t s_mau_l1, s_mau_ghi;
static bool s_khong_mau;
/* > 0: lần chốt khối đầu tiên bị dời chừng này cm (theo x sân) khỏi chỗ ước lượng, như xe thật 29/11 đoán
 * khối ở (135, 33) trong khi vật thật chặn ở làn phải. Xe phải tự chốt lại khi bị chặn. */
static float s_sai_cm;
/* Khối đặt sẵn trên bản đồ Hub ($CUBE): xe biết trước chỗ thật của khối (như lenh_khoi_hub + buoc_chay). */
static bool s_dat_san;

static float ngau_01(int i, int k)
{
    float r = sinf((float)(i * 31 + k * 17 + s_mau * 101 + 7) * 12.9898f) * 43758.5453f;
    return r - floorf(r);
}

static lam_muot_t s_tl;
static int s_vet;
static vat_ngau_t s_vn;
#define DD_SO_LAN_TIM_LAI 20U                         /* như may_trang_thai.c */
static cong_t s_cong;
/* 01/12: ToF đọc nhầm (xe thật 01:23: "OBSTACLE ahead" ở chỗ trống (147, 101), (157, 83), (166, 88), đa số ToF trước phải):
 * NHIEU="k,mm,chu_ky": cảm biến k cứ mỗi chu_ky mẫu thì 4 mẫu liền báo mm (nếu số đo thật xa hơn), chỉ ở Lượt 2. */
static int s_nhieu_k = -1, s_nhieu_mm = 150, s_nhieu_ck = 25;                                  /* như firmware (01/12): cổng T17-T16 */

/* như dung_luoi_buoc trong may_trang_thai.c (08:45) */
static void dung_luoi_sim(int buoc_lan, int bo_cu, bool dong_khe)
{
    const int lan = buoc_lan < 4 ? buoc_lan / 2 : buoc_lan - 2;   /* như firmware 10:50 */
    const bool chan_loi_phai = buoc_lan < 4 && (buoc_lan % 2) == 0;
    float noi = lan == 0 ? VN_NOI_XA_CM : (lan == 1 ? VN_NOI_RONG_CM : (lan == 2 ? VN_NOI_CM : VN_NOI_SAT_CM)), noi_khoi = noi;
    luoi_bo_goc(lan >= 2);                                   /* như firmware 10:55 */
    luoi_dat_lai();
    for (int i = 0; i < g_so_khoi_co_dinh; i++) {
        luoi_chan_khoi_noi_cm(0.1f * g_khoi_co_dinh[i].x_mm + SAN_X0, 0.1f * g_khoi_co_dinh[i].y_mm + SAN_Y0, noi);
    }
    for (int i = -1; i < (int)s_vn.so_cu; i++) {            /* như firmware 08:55: khối thuộc ô luật thì lập đường theo tâm ô */
        if ((i < 0 && !s_vn.co) || (i >= 0 && bo_cu != 0)) continue;
        float ux = i < 0 ? s_vn.x : s_vn.cu_x[i], uy = i < 0 ? s_vn.y : s_vn.cu_y[i], kx = ux, ky = uy;
        if (LUAT_4_O) (void)luat_o_kh(&s_vn, ux, uy, SAN_X0, SAN_Y0, &kx, &ky);   /* như firmware 09:45: khối thuộc ô thì chỉ tâm ô */
        luoi_chan_khoi_noi_cm(kx + SAN_X0, ky + SAN_Y0, noi_khoi);
    }
    if (LUAT_4_O && (s_vn.luat_mask & 0x08U) != 0U && (s_vn.luat_mask & 0x03U) == 0U) {   /* như firmware (03/12): ô 4 có khối thì chặn ô 1, ô 2 */
        float tx, ty; luat_o_tam(1, &tx, &ty); luoi_chan_khoi_noi_cm(tx, ty, noi_khoi); luat_o_tam(2, &tx, &ty); luoi_chan_khoi_noi_cm(tx, ty, noi_khoi);
    }
    for (int o = 1; LUAT_4_O && o <= 4; o++) {
        if ((s_vn.luat_mask & (1U << (o - 1))) != 0U) { float tx, ty; luat_o_tam(o, &tx, &ty); luoi_chan_khoi_noi_cm(tx, ty, noi_khoi); }
    }
    if (dong_khe) luoi_chan_khoi_noi_cm(LUAT_O3_X_CM, LUAT_O3_Y_CM, noi_khoi);
    if (chan_loi_phai) luoi_chan_khoi_noi_cm(VN_LOI_PHAI_X_CM, VN_LOI_PHAI_Y_CM, VN_LOI_PHAI_NUA_CM - DD_NUA_KHOI_CM);
    luoi_bo_goc(false);
}

/* như tim_duong_quanh_vat trong may_trang_thai.c */
static int s_lan_thu;                                  /* như s_lan_thu (firmware) */
static bool s_duong_hep, s_cam_hep;                    /* như firmware 11:05 */
static bool tim_quanh(const vi_tri_t *vt, bam_duong_t *pp)
{
    float ex, ey, dich_x[5], dich_y[5];
    uint8_t so = 0U;
    ds_diem_den_t wp;
    diem_duong_t dong[DD_SO_DIEM_TOI_DA];

    duong_diem_tai(&g_duong_chinh, duong_chieu_dai_cm(&g_duong_chinh), &ex, &ey);
    static const float k_x[5] = { 0.0f, 135.0f, 145.0f, 155.0f, 165.0f };
    for (uint8_t k = 0; k < 5U; k++) {
        float gx = k == 0U ? ex + SAN_X0 : k_x[k];
        if (s_vn.co && s_vn.y + SAN_Y0 < 25.0f && fabsf(gx - (s_vn.x + SAN_X0)) < DD_NUA_KHOI_CM + VN_NOI_CM + 1.0f) continue;
        bool sau_cu = false;                                      /* như tim_duong_quanh_vat (30/11) */
        for (uint8_t i = 0; i < s_vn.so_cu; i++) sau_cu = sau_cu || (s_vn.cu_y[i] + SAN_Y0 < 25.0f && fabsf(gx - (s_vn.cu_x[i] + SAN_X0)) < DD_NUA_KHOI_CM + VN_NOI_CM + 1.0f);
        if (sau_cu) continue;
        dich_x[so] = gx;
        dich_y[so] = ey + SAN_Y0;
        so++;
    }
    if (LUAT_4_O) luat_dat_o(&s_vn, SAN_X0, SAN_Y0);                     /* như tim_duong_quanh_vat (08:20) */
    const bool dong_khe = LUAT_4_O && luat_dong_khe(&s_vn, SAN_X0, SAN_Y0, &g_duong_chinh);
    cong_lan_vt_tam(LUAT_4_O && (s_vn.luat_mask & 0x02U) != 0U);   /* như firmware 11:10 */
    if (s_vet && dong_khe) printf("  LUẬT: chưa có khối ở ô 4, đóng khe T17-T16 (ô 3)\n");
    bool co = false;
    int lan_dung = 0;
    static ds_diem_den_t wp_thu;                              /* như tim_duong_quanh_vat (01/12 07:50, 08:45) */
    bool co_xa = false, da_lan1 = false;
    float l_tot = 0.0f;
    int lan_chon = 0, buoc_chon = 0;
    for (int bo_cu = 0; bo_cu < (s_vn.so_cu > 0U ? 2 : 1) && !co; bo_cu++) {   /* như tim_duong_quanh_vat (30/11) */
    for (int buoc_lan = 0; buoc_lan < 6 && !co; buoc_lan++) {   /* như tim_duong_quanh_vat: khối chừa rộng, rồi lề rộng, rồi lề hẹp, lề sát */
        const int lan = buoc_lan < 4 ? buoc_lan / 2 : buoc_lan - 2;   /* (30/11: mỗi mức lề thử chặn lối ra phải trước) */
        if (co_xa && lan == 1 && da_lan1) continue;
        lan_dung = lan;
        dung_luoi_sim(buoc_lan, bo_cu, dong_khe);
        bool ra = luoi_tim_duong_theo_huong_cm(vt->x + SAN_X0, vt->y + SAN_Y0, vt->th, dich_x, dich_y, so, co_xa ? &wp_thu : &wp);
        if (!co_xa && ra && lan <= 2 && VN_LE_THUONG_HON_CM > 0.0f) {   /* như firmware 07:50 / 08:45 / 10:55 */
            co_xa = true; l_tot = cong_do_dai_cm(&wp); lan_chon = lan; buoc_chon = buoc_lan; buoc_lan = lan == 0 ? 1 : (lan == 1 ? 3 : 4); continue;
        }
        if (!co_xa) { co = ra; s_duong_hep = ra && lan >= 2; continue; }
        if (ra) {
            float l_thu = cong_do_dai_cm(&wp_thu), nguong = lan == 1 ? VN_LE_THUONG_HON_CM : (lan == 2 ? VN_LE_HEP_HON_CM : VN_LE_SAT_HON_CM);
            if (nguong > 0.0f && l_thu + nguong <= l_tot && !(s_cam_hep && lan >= 2)) {
                if (s_vet) printf("  KHE %s ngắn hơn: %.0f cm, trước %.0f cm\n", lan == 1 ? "GẦN" : "HẸP", (double)l_thu, (double)l_tot);
                wp = wp_thu; l_tot = l_thu; lan_chon = lan; buoc_chon = buoc_lan;
            }
            da_lan1 = da_lan1 || lan == 1;
        }
        if (buoc_lan >= 5) {
            co = true;
            lan_dung = lan_chon > 2 ? 2 : lan_chon;
            s_duong_hep = lan_chon >= 2;
            if (buoc_chon != 5) dung_luoi_sim(buoc_chon, bo_cu, dong_khe);
        }
    }
    }
    if (s_cong.pha >= CONG_XOAY && s_cong.pha <= CONG_QUA) s_cong.pha = CONG_XONG;   /* như firmware: bị chặn giữa cổng thì thôi cổng */
    if (co && CONG_BAT) {                                   /* như tim_duong_quanh_vat (01/12): đường qua khe T17-T16 thì tới điểm đứng */
        bool qua_khe = (s_cong.pha <= CONG_TOI || s_cong.pha == CONG_LAN) && cong_duong_qua_khe(&wp);
        if ((s_cong.pha == CONG_TOI || s_cong.pha == CONG_LAN) && !qua_khe) s_cong.pha = CONG_KHONG;
        static ds_diem_den_t wp_lan;                        /* như tim_duong_quanh_vat (01/12 07:40): làn ngắn hơn thì đi làn */
        bool co_lan = false;
        if (CONG_LIEN && CONG_LAN_SO_SANH && !dong_khe && !qua_khe && s_cong.pha <= CONG_TOI && s_lan_thu < (int)CONG_LAN_THU_TOI_DA &&
            cong_lan_tao(vt->x + SAN_X0, vt->y + SAN_Y0, vt->th, &wp_lan)) {
            float l_ast = cong_do_dai_cm(&wp), l_lan = cong_do_dai_cm(&wp_lan);
            if (l_lan < l_ast) {
                co_lan = qua_khe = true;
                if (s_vet) printf("  LÀN ngắn hơn: %.0f cm, A* %.0f cm\n", (double)l_lan, (double)l_ast);
            }
        }
        if (qua_khe && CONG_LIEN) {                         /* như tim_duong_quanh_vat (01/12 06:50): làn thẳng, không dừng */
            static ds_diem_den_t wp2;
            bool trong = vt->x + SAN_X0 > CONG_LAN_X0_CM && vt->y + SAN_Y0 < CONG_LAN_TREN_Y_CM + 3.0f;
            if (trong) {
                wp2.n = cong_lan_thang(vt->x + SAN_X0, vt->y + SAN_Y0, wp2.x_cm, wp2.y_cm);   /* như firmware 07:50 */
            } else if (co_lan) {
                wp2 = wp_lan;
            }
            if (trong || co_lan || cong_lan_tao(vt->x + SAN_X0, vt->y + SAN_Y0, vt->th, &wp2)) {
                wp = wp2;
                s_cong.pha = CONG_LAN;
                lan_dung = 2;
                if (s_vet) printf("  LÀN: qua khe T17-T16 thẳng ở x %.0f từ y %.0f, không dừng\n", (double)CONG_X_CM, (double)CONG_LAN_TREN_Y_CM);
            } else if (s_vet) printf("  LÀN: không tới được đầu làn, đi đường cũ\n");
        } else if (qua_khe) {
            float cx = CONG_X_CM, cy = CONG_Y_CM;
            static ds_diem_den_t wp2;
            if (luoi_tim_duong_theo_huong_cm(vt->x + SAN_X0, vt->y + SAN_Y0, vt->th, &cx, &cy, 1U, &wp2)) {
                wp = wp2;
                s_cong.pha = CONG_TOI;
                lan_dung = 2;
                if (s_vet) printf("  CỔNG: đường qua khe T17-T16, tới điểm đứng (%.0f,%.1f)\n", (double)cx, (double)cy);
            } else if (s_vet) printf("  CỔNG: không tới được điểm đứng, đi đường cũ\n");
        }
    }
    if (!co) {
        if (s_vet) printf("  A* KHÔNG ra đường từ (%.1f,%.1f)\n", (double)(vt->x + SAN_X0), (double)(vt->y + SAN_Y0));
        return false;
    }
    if (s_vet) {
        printf("  A*:");
        for (uint8_t i = 0; i < wp.n; i++) printf(" (%.0f,%.0f)", (double)wp.x_cm[i], (double)wp.y_cm[i]);
        printf("\n");
    }
    for (uint8_t i = 0; i < wp.n; i++) {
        dong[i].x_mm = (int16_t)lroundf((wp.x_cm[i] - SAN_X0) * 10.0f);
        dong[i].y_mm = (int16_t)lroundf((wp.y_cm[i] - SAN_Y0) * 10.0f);
    }
    wp.n = dd_gop_goc(dong, wp.n);                     /* như tim_duong_quanh_vat */
    if (!lam_muot_dung(&s_tl, dong, wp.n, 20U, lan_dung == 0 ? VN_TRON_XA_CM : (lan_dung == 1 ? VN_TRON_CM : 8.0f), NULL, 0)) return false;
    pp->duong = &s_tl.duong;
    pp->s = 0.0f;
    return true;
}

/* Đặt lệch: xe tưởng đứng ở (0, 0, 90 độ) nhưng thật ra lệch dat_x cm sang phải, nghiêng dat_th:
 * trong hệ của xe, cả thế giới dời / xoay ngược lại (như test_matrix.c). tt = vị trí thật (cảm
 * biến, va chạm), vt = vị trí xe tưởng (điều khiển, tìm đường); xe tự chỉnh vt theo khối cố định. */
static kq_t chay(khoi_t ngau, float dat_x, float dat_th_deg)
{
    khoi_t khoi[24];
    int n = 0;
    for (int i = 0; i < g_so_khoi_co_dinh; i++) {
        khoi[n++] = (khoi_t){ 0.1f * g_khoi_co_dinh[i].x_mm + s_lech_khoi_cm * (2.0f * ngau_01(i, 0) - 1.0f),
                              0.1f * g_khoi_co_dinh[i].y_mm + s_lech_khoi_cm * (2.0f * ngau_01(i, 1) - 1.0f) };
    }
    khoi[n++] = ngau;
    if (getenv("KHOI2") != NULL && ngau.x > -400.0f) {   /* luật thi 01/12: khối ngẫu nhiên thứ hai, KHOI2=x,y (toạ độ sân, cm) */
        float x2, y2;
        if (sscanf(getenv("KHOI2"), "%f,%f", &x2, &y2) == 2) khoi[n++] = (khoi_t){ x2 - SAN_X0, y2 - SAN_Y0 };
    }
    const float dat_a = dat_th_deg * 0.0174533f;
    for (int i = 0; i < n; i++) {
        float x = khoi[i].x - dat_x, y = khoi[i].y - s_dat_y, c = cosf(-dat_a), s = sinf(-dat_a);
        khoi[i] = (khoi_t){ c * x - s * y, s * x + c * y };
    }

    /* như bat_dau_chay: lưới A* có viền sân, giữa chữ U, 17 khối cố định */
    luoi_dat_lai();
    for (int i = 0; i < g_so_khoi_co_dinh; i++) {
        luoi_chan_khoi_noi_cm(0.1f * g_khoi_co_dinh[i].x_mm + SAN_X0, 0.1f * g_khoi_co_dinh[i].y_mm + SAN_Y0, VN_NOI_CM);
    }
    vn_dat_lai(&s_vn);
    bool can_tim = false;
    bool ghi_mau = !s_khong_mau && !s_mau_l1.co && !s_dat_san, da_dich_sai = false;   /* như bat_dau_chay */
    duong_chon_bang_luot1(ghi_mau || LUOT2_NHANH);                                  /* như bat_dau_chay (01/12 thi) */
    duong_dat_v_banh_toi_da((ghi_mau || LUOT2_NHANH) ? LUOT1_V_BANH_CMS : 0.0f);
    bool kn_cho = false, lui_ve_duong = false, da_vong = false;
    if (s_dat_san) { vn_chot_tai(&s_vn, ngau.x, ngau.y); kn_cho = true; }
    if (ghi_mau) mau_tof_xoa(&s_mau_ghi);

    bam_duong_t pp = { &g_duong_chinh, 0.0f };
    bam_duong_ra_t ra = { 0 };
    vi_tri_t vt = { 0.0f, 0.0f, XP_HUONG_RAD };
    vi_tri_t tt = vt;
    {
        /* như map_lech_xuat_phat: đo ToF lúc đứng ở vạch (từ vị trí thật), dò chỗ đặt xe, sửa vị trí
         * xuất phát mà xe tưởng. */
        uint16_t tb[SO_TOF];
        for (int k = 0; k < SO_TOF; k++) {
            float c = cosf(tt.th), s = sinf(tt.th);
            float px = tt.x + c * k_mx[k] - s * k_my[k], py = tt.y + s * k_mx[k] + c * k_my[k];
            float gan = TOF_RANGE_CM;
            for (int f = -4; f <= 4; f++) {
                float a = tt.th + k_ma[k] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
                for (int i = 0; i < n; i++) {
                    float r = tia_khoi(px, py, cosf(a), sinf(a), khoi[i]);
                    if (r >= 0.0f && r < gan) gan = r;
                }
            }
            tb[k] = gan < TOF_RANGE_CM ? (uint16_t)(gan * 10.0f) : 0xFFFFU;
        }
        float dn, dd, dth, loi;
        uint8_t la;
        bool co = xp_uoc_luong_map(tb, &dn, &dd, &dth, &loi, &la);
        if (co && loi <= XP_MAP_LOI_TOI_DA_CM && fabsf(dn) <= XP_MAP_SUA_TOI_DA_CM && fabsf(dd) <= XP_MAP_SUA_TOI_DA_CM &&
            fabsf(dth) <= XP_MAP_XOAY_TOI_DA_RAD) {
            float c = cosf(vt.th), s = sinf(vt.th);         /* 29/11: chỉ sửa dọc, như map_lech_xuat_phat */
            vt.x += dd * c;
            vt.y += dd * s;
        }
        if (s_vet) {
            printf("  XUẤT PHÁT: DL %u FL %u FR %u DR %u -> ngang %.1f doc %.1f goc %.1f do, khop %.1f cm%s\n", tb[0], tb[1], tb[2], tb[3],
                   (double)dn, (double)dd, (double)(dth * 57.3f), (double)loi, co ? "" : " (khong du)");
        }
    }
    float v_cmd = 0.0f, v = 0.0f, w = 0.0f, t = 0.0f, wl = 0.0f, wr = 0.0f;
    float w_lenh = 0.0f;                               /* như s_w_xoay */
    bool dang_xoay = false;                            /* như s_dang_xoay */
    uint8_t vong_chuoi[SO_TOF] = { 0 };
    int vong_k = -1;
    unsigned chuoi = 0;
    float bi_chan_tu = -1.0f;
    float lui_den = -1.0f;                             /* như s_vn_lui_den_ms */
    int so_lui_khoi = 0;                               /* như s_so_lan_lui_khoi */
    float day_tong = 0.0f;                             /* như s_day_tong_cm */
    s_lan_thu = 0;                                     /* như s_lan_thu */
    s_duong_hep = false; s_cam_hep = false; cong_lan_cam_vt(false);
    bool lan_di_thang = false;                         /* như s_lan_di_thang */
    float lan_giu_tong = 0.0f;                         /* như s_lan_giu_tong */
    float cham_den = -1.0f;                            /* như s_khoi_cham_den_s */
    uint16_t cuoi_mm[SO_TOF] = { 0xFFFFU, 0xFFFFU, 0xFFFFU, 0xFFFFU };   /* như cb_tof_khoang_cach() */
    kq_t kq = { .khe_min = 1e9f };
    memset(&s_cong, 0, sizeof s_cong);
    if (XQ_BAT && s_quet) {
        /* như quet_buoc: xoay tại chỗ trái tới +XQ_GOC_RAD rồi phải tới -XQ_GOC_RAD, ghi số đo ToF kèm góc gyro,
         * rồi tìm chỗ đặt xe (xp_quet_uoc_luong) và đặt lại vị trí xe tưởng. Thật: xe ở (dat_x, dat_y) của map,
         * nghiêng dat_th (thế giới trong mô phỏng đã dời ngược lại). */
        static mau_quet_t mq[XQ_SO_MAU_TOI_DA];
        uint16_t nq = 0U;
        float phi = 0.0f;
        int pha = 0;
        for (int b = 1; pha < 2 && b < 1000; b++) {
            float wq = pha == 0 ? XQ_OMEGA_RADS : -XQ_OMEGA_RADS;
            phi += wq * DT;
            tt.th += wq * DT;
            t += DT;
            if (pha == 0 && phi >= XQ_GOC_RAD) pha = 1;
            else if (pha == 1 && phi <= -XQ_GOC_RAD) pha = 2;
            for (int k = 0; k < SO_TOF; k++) {
                if ((b + k) % TOF_PERIOD) continue;
                float c = cosf(tt.th), s = sinf(tt.th);
                float px = tt.x + c * k_mx[k] - s * k_my[k], py = tt.y + s * k_mx[k] + c * k_my[k];
                float gan = TOF_RANGE_CM;
                for (int f = -4; f <= 4; f++) {
                    float a = tt.th + k_ma[k] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
                    for (int i = 0; i < n; i++) {
                        float r = tia_khoi(px, py, cosf(a), sinf(a), khoi[i]);
                        if (r >= 0.0f && r < gan) gan = r;
                    }
                }
                if (nq < XQ_SO_MAU_TOI_DA) {
                    mq[nq].goc_mrad = (int16_t)lroundf(phi * 1000.0f);
                    mq[nq].cam_bien = (uint8_t)k;
                    mq[nq].mm = gan < TOF_RANGE_CM ? (uint16_t)(gan * 10.0f) : 0xFFFFU;
                    nq++;
                }
            }
        }
        t += 0.001f * (float)XQ_DUNG_MS;
        vi_tri_t xp;
        float loi;
        uint16_t khop;
        extern unsigned long g_xq_so_non, g_xq_so_tho;
        g_xq_so_non = g_xq_so_tho = 0UL;
        bool ok = xp_quet_uoc_luong(mq, nq, &xp, &loi, &khop);
        if (s_vet) printf("  QUÉT tính: %lu lần mô hình nón, %lu điểm thô\n", g_xq_so_non, g_xq_so_tho);
        if (ok) {
            vt.x = xp.x;
            vt.y = xp.y;
            vt.th = xp.th + phi;
        }
        kq.quet_sai_cm = hypotf(xp.x - dat_x, xp.y - s_dat_y);
        kq.quet_sai_do = (xp.th - XP_HUONG_RAD - dat_a) * 57.3f;
        kq.quet_ok = ok;
        if (s_vet) printf("  QUÉT: %u số đo, %s: (%.1f, %.1f) cm %.1f độ (thật %.1f, %.1f, %.1f độ), khớp %.2f cm, %u khớp\n",
                          (unsigned)nq, ok ? "dùng" : "KHÔNG dùng", (double)xp.x, (double)xp.y, (double)((xp.th - XP_HUONG_RAD) * 57.3f),
                          (double)dat_x, (double)s_dat_y, (double)dat_th_deg, (double)loi, (unsigned)khop);
    }

    for (int buoc = 0; buoc < MAX_STEPS; buoc++, t += DT) {
        if (ra.xong) { kq.ve_dich = true; break; }
        /* như buoc_chay: đuôi xe qua vạch đích (y sân < 0) trong cột phải là về đích */
        if (VN_BAT && vt.x + SAN_X0 > 115.0f && vt.y + SAN_Y0 - XE_DUOI_CM * sinf(vt.th) < -VN_VE_DICH_CM && sinf(vt.th) < -0.5f) {
            kq.ve_dich = true;
            break;
        }

        for (int k = 0; k < SO_TOF; k++) {
            if ((buoc + k) % TOF_PERIOD) continue;
            float c = cosf(tt.th), s = sinf(tt.th);
            float px = tt.x + c * k_mx[k] - s * k_my[k], py = tt.y + s * k_mx[k] + c * k_my[k];
            float gan = TOF_RANGE_CM;
            for (int f = -4; f <= 4; f++) {
                float a = tt.th + k_ma[k] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
                for (int i = 0; i < n; i++) {
                    float r = tia_khoi(px, py, cosf(a), sinf(a), khoi[i]);
                    if (r >= 0.0f && r < gan) gan = r;
                }
            }
            uint16_t mm = gan < TOF_RANGE_CM ? (uint16_t)(gan * 10.0f) : 0xFFFFU;
            if (k == s_nhieu_k && !ghi_mau && (buoc / TOF_PERIOD) % s_nhieu_ck < 4 && mm > (uint16_t)s_nhieu_mm) mm = (uint16_t)s_nhieu_mm;
            cuoi_mm[k] = mm;
            /* như khi_co_mau_tof: ghi mẫu Lượt 1, và so số đo với mẫu */
            bool tren_chinh = pp.duong == &g_duong_chinh;
            if (ghi_mau && tren_chinh) mau_tof_ghi(&s_mau_ghi, pp.s, (uint8_t)k, mm);
            const mau_tof_t *mau = (!s_khong_mau && tren_chinh) ? &s_mau_l1 : NULL;
            uint16_t r_mau = (mau != NULL && mau->co) ? mau_tof_lay(mau, pp.s, (uint8_t)k) : 0U;
            bool giong_mau = r_mau != 0U && mm + (uint16_t)(VN_MAU_GIONG_CM * 10.0f) >= r_mau;
            /* khi_co_mau_tof: khối ngẫu nhiên (mọi số đo, kể cả "không thấy gì") */
            if (LUOT2_NHANH && LUAT_4_O && VN_BAT && !ghi_mau && luat_o4_nap(&s_vn, &vt, (uint8_t)k, mm, SAN_X0, SAN_Y0)) {   /* như firmware (03/12): dò ô 4 */
                can_tim = true;
                if (s_vet) printf("  t=%.2f Ô 4 CÓ KHỐI (cb %d mm %u), xe (%.1f,%.1f,%.0f°)\n", (double)t, k, mm, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f));
            }
            if (VN_BAT && !ghi_mau && vn_nap(&s_vn, &vt, (uint8_t)k, mm, SAN_X0, SAN_Y0, pp.duong, pp.s, mau)) {   /* lượt 1: chỉ 17 khối */
                can_tim = true;
                if (s_sai_cm > 0.0f && !da_dich_sai) {      /* ước lượng đầu sai xa (xe thật 29/11) */
                    da_dich_sai = true;
                    s_vn.x -= s_sai_cm;
                    s_vn.x0 -= s_sai_cm;
                }
                if (hypotf(s_vn.x - ngau.x, s_vn.y - ngau.y) > 10.0f) kq.ao++;
                if (s_vet) printf("  t=%.2f CHỐT khối (%.1f,%.1f) sân, cb %d mm %u, xe (%.1f,%.1f,%.0f°)\n", (double)t, (double)(s_vn.x + SAN_X0), (double)(s_vn.y + SAN_Y0), k, mm, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f));
            }
            if (mm == 0xFFFFU) {
                if (k == SO_TOF - 1 && bi_chan_tu < 0.0f) chuoi = 0;
                continue;
            }
            const bool cong_tu = s_cong.pha >= CONG_XOAY && s_cong.pha <= CONG_QUA;   /* như firmware (01/12) */
            const bool gan_cong = s_cong.pha == CONG_TOI && hypotf(vt.x + SAN_X0 - CONG_X_CM, vt.y + SAN_Y0 - CONG_Y_CM) < 12.0f;
            if (SK_HE_SO > 0.0f && !cong_tu && !vn_giai_thich(&s_vn, &vt, (uint8_t)k, mm)) {
                float hx, hy;
                bool gan_bt = false;
                tia_tof_cham(&vt, (uint8_t)k, mm, &hx, &hy);
                for (int j = 0; j < g_so_duong_vong; j++) {
                    float dx = 0.1f * g_vi_tri_boc_tham[j].x_mm - hx, dy = 0.1f * g_vi_tri_boc_tham[j].y_mm - hy;
                    gan_bt = gan_bt || dx * dx + dy * dy <= 100.0f;
                }
                float dn, dd;
                /* như khi_co_mau_tof: đoạn đầu và vùng chỉ có khối cố định: cổng rộng, bước lớn (đứng vì bị chặn: lớn hơn) */
                bool rong_goc = s_hoc_dau && pp.duong == &g_duong_chinh && (pp.s < SK_DAU_CM || vt.x + SAN_X0 < VN_X_NHANH_CM);
                bool rong = rong_goc || (VN_BAT && hx + SAN_X0 > VN_VUNG_X1_CM + SK_LAN_PHAI_LE_CM);   /* như khi_co_mau_tof: làn phải */
                float buoc = !rong ? SK_BUOC_TOI_DA_CM : (bi_chan_tu >= 0.0f ? SK_GIU_BUOC_TOI_DA_CM : SK_DAU_BUOC_TOI_DA_CM);
                if (rong && !rong_goc) buoc = SK_LAN_PHAI_BUOC_CM;   /* như khi_co_mau_tof: làn phải */
                float dg = 0.0f;
                if (!gan_bt && tof_sua_theo_khoi(&vt, (uint8_t)k, mm, rong ? SK_DAU_LECH_TOI_DA_CM : SK_LECH_TOI_DA_CM, buoc, &dn, &dd,
                                                 (rong_goc && s_sua_goc) ? &dg : NULL)) {
                    float cb = cosf(vt.th), sb = sinf(vt.th);
                    vt.x += -dn * sb + dd * cb;
                    vt.y += dn * cb + dd * sb;
                    vt.th += dg;
                }
            }
            /* vong_phat_hien */
            if (!VN_BAT && vong_k < 0 && pp.duong == &g_duong_chinh && (k == 1 || k == 2)) {
                if (mm >= 150U && mm <= 250U && !tia_tof_cham_khoi_co_dinh(&vt, (uint8_t)k, mm)) {
                    if (++vong_chuoi[k] >= 3U) {
                        vong_chuoi[k] = 0;
                        float hx, hy;
                        tia_tof_cham(&vt, (uint8_t)k, mm, &hx, &hy);
                        for (int j = 0; j < g_so_duong_vong; j++) {
                            float dx = 0.1f * g_vi_tri_boc_tham[j].x_mm - hx, dy = 0.1f * g_vi_tri_boc_tham[j].y_mm - hy;
                            if (dx * dx + dy * dy > 100.0f) continue;
                            float kc, sv = duong_chieu_xe(&g_duong_vong[j], vt.x, vt.y, 0.0f, duong_chieu_dai_cm(&g_duong_vong[j]), &kc);
                            if (kc > 8.0f) break;
                            pp.duong = &g_duong_vong[j];
                            pp.s = sv;
                            vong_k = j;
                            kq.re_vong = j + 1;
                            break;
                        }
                    }
                } else {
                    vong_chuoi[k] = 0;
                }
            }
            bool giai_thich_vong = false;
            if (vong_k >= 0) {
                float hx, hy;
                tia_tof_cham(&vt, (uint8_t)k, mm, &hx, &hy);
                float dx = 0.1f * g_vi_tri_boc_tham[vong_k].x_mm - hx, dy = 0.1f * g_vi_tri_boc_tham[vong_k].y_mm - hy;
                giai_thich_vong = dx * dx + dy * dy <= 100.0f;
            }
            bool chi_khoi = s_hoc_dau && pp.duong == &g_duong_chinh && vt.x + SAN_X0 < VN_X_NHANH_CM;   /* vung_khoi_co_dinh */
            float hx_vl, hy_vl;
            tia_tof_cham(&vt, (uint8_t)k, mm, &hx_vl, &hy_vl);
            bool ngoai_vach = tia_tof_ngoai_vach(&vt, (uint8_t)k, mm, SAN_Y0);   /* như firmware (30/11): ngoài sân */
            bool vat_la = mm < TOF_VAT_LA_DUNG_MM && !tia_tof_cham_khoi_co_dinh(&vt, (uint8_t)k, mm) && !giai_thich_vong &&
                          !vn_giai_thich(&s_vn, &vt, (uint8_t)k, mm) && !giong_mau && !ghi_mau && !chi_khoi && !ngoai_vach && !cong_tu && !gan_cong &&
                          !(VN_BAT && !vn_trong_vung(hx_vl + SAN_X0, hy_vl + SAN_Y0));   /* như firmware (01/12) */   /* lượt 1: chỉ phanh cứng */
            if (VN_BAT && !ghi_mau && !cong_tu && pp.duong == &s_tl.duong) {   /* như firmware (30/11): vật lạ thấy sớm trên đường vòng */
                float sx, sy;
                if (vn_som_vat_tren_duong(&s_vn, &vt, (uint8_t)k, mm, pp.duong, pp.s, SAN_Y0, &sx, &sy)) {
                    can_tim = true;
                    if (s_vet) printf("  t=%.2f VẬT THẤY SỚM trên đường vòng ở (%.1f,%.1f) sân, cb %d mm %u: tìm đường khi đang chạy\n", (double)t, (double)(sx + SAN_X0), (double)(sy + SAN_Y0), k, mm);
                }
            }
            if (vat_la) {
                float hx, hy;
                tia_tof_cham(&vt, (uint8_t)k, mm, &hx, &hy);
                luoi_danh_dau_tof_cm(hx + SAN_X0, hy + SAN_Y0);
            }
            if ((vat_la || mm < k_dung_mm[k]) && lui_den < 0.0f) {   /* như buoc_chay: đang lùi ra thì tắt phanh ToF (an_toan_bat(false, false)) */
                if (++chuoi >= TOF_DUNG_SO_MAU && bi_chan_tu < 0.0f) {
                    bi_chan_tu = t;
                    if (s_vet) printf("  t=%.2f AN TOÀN chặn: cb %d mm %u vat_la %d, xe (%.1f,%.1f,%.0f°)\n", (double)t, k, mm, vat_la, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f));
                }
            } else if (k == SO_TOF - 1 && bi_chan_tu < 0.0f) {
                chuoi = 0;
            }
        }

        /* lớp an toàn: đứng chờ, thử lại, bỏ cuộc thì A* (thu_tim_duong_lai) */
        if (bi_chan_tu >= 0.0f) {
            v_cmd = 0.0f;
            v += (0.0f - v) * (DT / WHEEL_TAU_S);
            w += (0.0f - w) * (DT / WHEEL_TAU_S);
            vt.x += v * cosf(vt.th) * DT;
            vt.y += v * sinf(vt.th) * DT;
            vt.th += w * DT;
            tt.x += v * cosf(tt.th) * DT;
            tt.y += v * sinf(tt.th) * DT;
            tt.th += w * DT;
            if (t - bi_chan_tu < CHO_AN_TOAN_S) continue;
            if (ghi_mau || (s_hoc_dau && pp.duong == &g_duong_chinh && vt.x + SAN_X0 < VN_X_NHANH_CM)) {
                /* như thu_tim_duong_lai lượt 1 / vùng chỉ có khối cố định: lùi, dời đường về phía thoáng, bám lại đường chính */
                if (so_lui_khoi >= (int)VN_SO_LAN_LUI_KHOI) { kq.dung = true; break; }
                so_lui_khoi++;
                kq.so_tim_lai++;
                uint16_t trai = cuoi_mm[0] < cuoi_mm[1] ? cuoi_mm[0] : cuoi_mm[1], phai = cuoi_mm[3] < cuoi_mm[2] ? cuoi_mm[3] : cuoi_mm[2];
                float day = trai < phai ? VN_DAY_CM : -VN_DAY_CM;
                if (fabsf(day_tong + day) <= VN_DAY_TOI_DA_CM) {
                    vt.x += -day * sinf(vt.th);              /* odo_dich_ngang: + = trái xe */
                    vt.y += day * cosf(vt.th);
                    day_tong += day;
                }
                if (pp.duong == &g_duong_chinh) cham_den = pp.s + KHOI_CHAM_QUA_CM;   /* như thu_tim_duong_lai: thử lại chậm */
                if (s_vet) printf("  t=%.2f CHẶN ở vùng khối cố định: lùi, dời %+.0f mm (DL %u FL %u FR %u DR %u)\n", (double)t, (double)(day * 10.0f), cuoi_mm[0], cuoi_mm[1], cuoi_mm[2], cuoi_mm[3]);
                if (vn_lui_duoc(&vt)) { lui_den = t + 0.001f * (float)VN_LUI_MS; lui_ve_duong = true; }
                bi_chan_tu = -1.0f;
                chuoi = 0;
                continue;
            }
            if (s_duong_hep && !s_cam_hep) { s_cam_hep = true; if (s_vet) printf("  t=%.2f ĐƯỜNG HẸP bị chặn: từ giờ đi đường rộng\n", (double)t); }   /* như firmware 11:05 */
            if (CONG_VT_BAT && CONG_LIEN && s_cong.pha == CONG_LAN && vt.y + SAN_Y0 >= CONG_LAN_TREN_Y_CM + 3.0f) { cong_lan_cam_vt(true); if (s_vet) printf("  t=%.2f CHẶN trước làn: vào làn bằng góc ngoài\n", (double)t); }
            if (CONG_LIEN && s_cong.pha == CONG_LAN && s_lan_thu < (int)CONG_LAN_THU_TOI_DA && kq.so_tim_lai < (int)DD_SO_LAN_TIM_LAI &&
                vt.x + SAN_X0 > CONG_LAN_X0_CM && vt.y + SAN_Y0 < CONG_LAN_TREN_Y_CM + 3.0f) {
                float d = cong_lan_sua_x(&vt, cuoi_mm, SAN_X0, SAN_Y0);   /* như thu_tim_duong_lai (01/12 07:10) */
                if (d != 0.0f || s_lan_thu > 0) {   /* như firmware 08:55 */
                    s_lan_thu++;
                    kq.so_tim_lai++;
                    vt.x += d;
                    lui_den = t + 0.001f * (float)VN_LUI_MS;
                    lan_di_thang = true;
                    if (s_vet) printf("  t=%.2f LÀN: bị chặn, sửa x %+.1f cm, lùi rồi đi thẳng xuống (thật %.1f)\n", (double)t, (double)d, (double)(tt.x + SAN_X0));
                    bi_chan_tu = -1.0f;
                    chuoi = 0;
                    continue;
                }
            }
            {                                           /* như thu_tim_duong_lai */
                float cx, cy;
                uint16_t mau_mm[SO_TOF] = { 0U, 0U, 0U, 0U };
                bool co_mau = !s_khong_mau && s_mau_l1.co && pp.duong == &g_duong_chinh;
                for (int k = 0; co_mau && k < SO_TOF; k++) mau_mm[k] = mau_tof_lay(&s_mau_l1, pp.s, (uint8_t)k);
                if (LUAT_4_O) luat_danh_dau_cham(&s_vn, &vt, cuoi_mm, SAN_X0, SAN_Y0);   /* như firmware 08:45 */
                uint8_t chan = vn_chot_tai_vat_chan(&s_vn, &vt, cuoi_mm, co_mau ? mau_mm : NULL, &cx, &cy);   /* như firmware */
                if (chan == VN_CHAN_CHOT_LAI) {
                    if (s_vet) printf("  t=%.2f CHỐT LẠI khối ở vật đang chặn (%.1f,%.1f) sân\n", (double)t, (double)(cx + SAN_X0), (double)(cy + SAN_Y0));
                } else if (chan == VN_CHAN_KHOI_LECH) {
                    if (s_vet) printf("  t=%.2f KHỐI CỐ ĐỊNH LỆCH ở (%.1f,%.1f) sân: tránh thêm, giữ khối đã chốt\n", (double)t, (double)(cx + SAN_X0), (double)(cy + SAN_Y0));
                } else {
                    vn_chot_lai(&s_vn);
                }
            }
            if (kq.so_tim_lai < (int)DD_SO_LAN_TIM_LAI && (vn_qua_gan(&s_vn, &vt, VN_NOI_CM) || vn_tof_sat(cuoi_mm)) && vn_lui_duoc(&vt)) {
                kq.so_tim_lai++;                        /* sát khối: lùi ra trước rồi mới tìm */
                lui_den = t + 0.001f * (float)VN_LUI_MS;
                bi_chan_tu = -1.0f;
                chuoi = 0;
                continue;
            }
            if (kq.so_tim_lai >= (int)DD_SO_LAN_TIM_LAI || !tim_quanh(&vt, &pp)) {   /* DD_SO_LAN_TIM_LAI */
                kq.dung = true;
                break;
            }
            da_vong = true;
            kq.so_tim_lai++;
            v_cmd = 0.0f;
            bi_chan_tu = -1.0f;
            chuoi = 0;
            continue;
        }

        if (s_vet && buoc % 100 == 0 && t > 9.5f && t < 20.0f) {
            printf("  t=%.2f xe (%.1f,%.1f,%.0f) v %.1f w %.2f s %.1f/%.1f sai_huong %.2f\n", (double)t, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f), (double)v, (double)w, (double)ra.s, (double)duong_chieu_dai_cm(pp.duong), (double)ra.sai_huong);
        }
        if (lui_den >= 0.0f) {                          /* như buoc_chay: đang lùi ra khỏi khối */
            if (t < lui_den && vn_lui_duoc(&vt) && (lui_ve_duong || vn_qua_gan(&s_vn, &vt, VN_NOI_CM + 1.0f) || vn_tof_sat(cuoi_mm))) {
                w_lenh = 0.0f;
                dang_xoay = false;
                float vl_t = -VN_LUI_CMS, vr_t = -VN_LUI_CMS;
                wl += (vl_t - wl) * (DT / WHEEL_TAU_S);
                wr += (vr_t - wr) * (DT / WHEEL_TAU_S);
                v = (wl + wr) * 0.5f;
                w = (wr - wl) / VET_BANH_CM;
                vt.x += v * cosf(vt.th) * DT;
                vt.y += v * sinf(vt.th) * DT;
                vt.th += w * DT;
                tt.x += v * cosf(tt.th) * DT;
                tt.y += v * sinf(tt.th) * DT;
                tt.th += w * DT;
                for (int i = 0; i < n; i++) {
                    float d = khe_than(&tt, khoi[i]);
                    if (d < kq.khe_min) kq.khe_min = d;
                }
                continue;
            }
            lui_den = -1.0f;
            v_cmd = 0.0f;
            if (lui_ve_duong) {
                lui_ve_duong = false;                   /* lượt 1: bám lại đường chính */
            } else if (lan_di_thang) {                  /* như buoc_chay (01/12 07:10): đi thẳng xuống làn với x đã sửa */
                diem_duong_t d2[3];
                float xs[3], ys[3];
                lan_di_thang = false;
                uint8_t n2 = cong_lan_thang(vt.x + SAN_X0, vt.y + SAN_Y0, xs, ys);   /* như firmware 07:50 */
                for (uint8_t i = 0; i < n2; i++) {
                    d2[i].x_mm = (int16_t)lroundf((xs[i] - SAN_X0) * 10.0f);
                    d2[i].y_mm = (int16_t)lroundf((ys[i] - SAN_Y0) * 10.0f);
                }
                if (lam_muot_dung(&s_tl, d2, n2, 20U, 8.0f, NULL, 0)) { pp.duong = &s_tl.duong; pp.s = 0.0f; }
            } else if (!tim_quanh(&vt, &pp)) {
                kq.dung = true;
                break;
            } else {
                da_vong = true;
            }
        }
        if (kn_cho && vt.x + SAN_X0 > VN_X_NHANH_CM) {  /* như buoc_chay: khối đặt trên Hub, vào gần cột phải */
            float kc = 1e9f;
            kn_cho = false;
            (void)duong_chieu_xe(pp.duong, s_vn.x, s_vn.y, pp.s, duong_chieu_dai_cm(pp.duong), &kc);
            if (kc <= DD_NUA_KHOI_CM + VN_NOI_RONG_CM) can_tim = true;
        }
        if (s_cong.pha >= CONG_XOAY && s_cong.pha <= CONG_QUA) can_tim = false;   /* như firmware: cổng tự lái */
        if (can_tim) {                                  /* như buoc_chay: tìm đường ngay khi đang chạy */
            can_tim = false;
            if (LUAT_4_O) luat_dat_o(&s_vn, SAN_X0, SAN_Y0);              /* như buoc_chay 08:20 */
            float kx_k = s_vn.x, ky_k = s_vn.y;
            const int o_k = (LUAT_4_O && s_vn.co) ? luat_o_kh(&s_vn, s_vn.x, s_vn.y, SAN_X0, SAN_Y0, &kx_k, &ky_k) : 0;
            float khe_cu = (VN_GIU_DUONG_LE_CM > 0.0f && s_vn.co && pp.duong == &g_duong_chinh)
                               ? vn_khe_duong(pp.duong, pp.s, kx_k, ky_k) : -1.0f;   /* như buoc_chay 07:50 / 08:55 */
            if (o_k != 4 && khe_cu >= VN_GIU_DUONG_LE_CM && (khe_cu <= VN_GIU_DUONG_XA_CM || o_k != 0)) {
                if (s_vet) printf("  t=%.2f KHỐI còn chừa lối: đường cũ cách %.1f cm, đi tiếp\n", (double)t, (double)khe_cu);
            } else if (kq.so_tim_lai < (int)DD_SO_LAN_TIM_LAI && (vn_qua_gan(&s_vn, &vt, VN_NOI_CM) || vn_tof_sat(cuoi_mm)) && vn_lui_duoc(&vt)) {
                kq.so_tim_lai++;                        /* như buoc_chay: thấy khi đã sát, lùi trước */
                lui_den = t + 0.001f * (float)VN_LUI_MS;
                v_cmd = 0.0f;
            } else if (kq.so_tim_lai < (int)DD_SO_LAN_TIM_LAI && tim_quanh(&vt, &pp)) { kq.so_tim_lai++; da_vong = true; if (!VN_TIM_KHI_CHAY) v_cmd = 0.0f; /* như firmware */ if (s_vet) printf("  t=%.2f A* lúc chạy: %.0f cm, xe (%.1f,%.1f,%.0f°)\n", (double)t, (double)duong_chieu_dai_cm(pp.duong), (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f)); }
        }
        bool cong_lai = false, vao_qua = false;          /* như buoc_chay (01/12): cổng T17-T16 tự lái */
        bool trong_lan = false;                          /* như buoc_chay (01/12 06:50): trong làn qua khe */
        bool lan_thay = false;                           /* ... và có ToF thấy mặt khối gần (07:10) */
        float cv = 0.0f, cw = 0.0f;
        if (s_cong.pha >= CONG_XOAY && s_cong.pha < CONG_QUA) {
            uint8_t pha_truoc = s_cong.pha;
            cong_lai = cong_buoc(&s_cong, &vt, cuoi_mm[0] == 0xFFFFU ? 0U : cuoi_mm[0], SAN_X0, SAN_Y0, w_lenh, DT, &cv, &cw, &vao_qua);
            if (s_vet && pha_truoc == CONG_DO && s_cong.pha != CONG_DO)
                printf("  t=%.2f CỔNG đo: T16 trái x %.1f, tâm khe x %.1f, xe x %.1f (thật %.1f), sửa x %+.1f\n", (double)t, (double)s_cong.x16, (double)s_cong.xc, (double)(vt.x + SAN_X0), (double)(tt.x + SAN_X0), (double)s_cong.sua_x);
            if (pha_truoc == CONG_DO && s_cong.pha != CONG_DO) vt.x += s_cong.sua_x;   /* như buoc_chay: CONG_SUA_VI_TRI */
            if (vao_qua) {
                diem_duong_t d2[2];
                d2[0].x_mm = (int16_t)lroundf(vt.x * 10.0f);
                d2[0].y_mm = (int16_t)lroundf(vt.y * 10.0f);
                d2[1].x_mm = (int16_t)lroundf((s_cong.xc - SAN_X0) * 10.0f);
                d2[1].y_mm = (int16_t)lroundf((CONG_RA_Y_CM - SAN_Y0) * 10.0f);
                if (lam_muot_dung(&s_tl, d2, 2U, 20U, 8.0f, NULL, 0)) { pp.duong = &s_tl.duong; pp.s = 0.0f; }
                else s_cong.pha = CONG_XONG;
                v_cmd = 0.0f;
                if (s_vet) printf("  t=%.2f CỔNG qua khe ở x %.1f, xe (%.1f,%.1f,%.0f°)\n", (double)t, (double)s_cong.xc, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f));
            }
        }
        if (!cong_lai) {
            float nhin = NHIN_TRUOC_TOI_THIEU_CM + NHIN_TRUOC_KV_S * fabsf(v_cmd);
            nhin = fminf(fmaxf(nhin, NHIN_TRUOC_TOI_THIEU_CM), NHIN_TRUOC_TOI_DA_CM);
            bam_duong_cap_nhat(&pp, &vt, nhin, v_cmd, &ra);
            float v_tran = (VN_BAT && pp.duong == &s_tl.duong) ? (LUOT2_NHANH ? LUOT2_V_VONG_CMS : fminf(s_cruise, VN_V_CMS)) : s_cruise;
            if (pp.duong == &g_duong_chinh) {
                v_tran = vn_toc_do_vung(s_cruise, true, ghi_mau ? 0.0f : vt.x + SAN_X0);   /* như buoc_chay: tốc độ theo vùng */
                if (ghi_mau) v_tran = LUOT1_V_CMS;   /* như buoc_chay (01/12 thi): Lượt 1 nhanh */
                if (LUOT2_NHANH && !ghi_mau) {      /* như buoc_chay (03/12): Lượt 2 nhanh, chậm khi vào cột phải tới khi qua ô 4 */
                    v_tran = LUOT1_V_CMS;
                    if (s_vn.o4 == 0 && vt.x + SAN_X0 >= VN_X_NHANH_CM && vt.y + SAN_Y0 > LUOT2_DO_Y_CM && v_tran > LUOT2_V_DO_CMS) v_tran = LUOT2_V_DO_CMS;
                }
                if (ra.s < SK_DAU_CM && (ra.lech_ngang > XQ_NHAP_LECH_CM || fabsf(ra.sai_huong) > XQ_NHAP_GOC_RAD) && v_tran > XQ_NHAP_V_CMS) v_tran = XQ_NHAP_V_CMS;   /* nhập đường chậm */
                if (ra.s < XP_CHAM_S_CM && v_tran > XP_CHAM_V_CMS) v_tran = XP_CHAM_V_CMS;          /* như buoc_chay: qua chữ S chậm */
                if (ra.s < cham_den && v_tran > KHOI_CHAM_V_CMS) v_tran = KHOI_CHAM_V_CMS;          /* như buoc_chay: sau khi bị chặn */
            }
            if (VN_PHONG_BAT && VN_BAT && pp.duong == &s_tl.duong && s_vn.co && s_cong.pha != CONG_TOI && s_cong.pha != CONG_QUA &&
                sinf(vt.th) < VN_PHONG_SIN && vt.y < s_vn.y - VN_PHONG_QUA_CM) {
                v_tran = fmaxf(v_tran, LUOT2_NHANH ? LUOT2_V_PHONG_CMS : fminf(s_cruise * VN_HE_SO_NHANH, VN_PHONG_V_CMS));   /* như buoc_chay: phóng sau khối */
            }
            if (CONG_LIEN && s_cong.pha == CONG_LAN && hypotf(vt.x + SAN_X0 - CONG_LAN_VAO_X_CM, vt.y + SAN_Y0 - CONG_LAN_TREN_Y_CM) < CONG_GOC_GAN_CM &&
                v_tran > (LUOT2_NHANH ? LUOT2_V_LAN_CMS : CONG_GOC_V_CMS)) v_tran = LUOT2_NHANH ? LUOT2_V_LAN_CMS : CONG_GOC_V_CMS;   /* như buoc_chay 10:30 */
            trong_lan = CONG_LIEN && s_cong.pha == CONG_LAN && cong_trong_lan(&vt, SAN_X0, SAN_Y0);   /* như buoc_chay */
            const float v_khe = LUOT2_NHANH ? LUOT2_V_KHE_CMS : CONG_KHE_V_CMS, v_lan = LUOT2_NHANH ? LUOT2_V_LAN_CMS : CONG_LAN_V_CMS;
            if (trong_lan && vt.y + SAN_Y0 > CONG_KHE_Y0_CM && vt.y + SAN_Y0 < CONG_KHE_Y1_CM && v_tran > v_khe) v_tran = v_khe;   /* như buoc_chay 10:50 */
            if (trong_lan && v_tran > v_lan) v_tran = v_lan;
            if (trong_lan) {                            /* như buoc_chay (01/12 07:10): keepLane */
                bool gan_trai = cuoi_mm[0] >= TOF_RAC_MM && cuoi_mm[0] < CONG_LAN_GIU_MM;
                bool gan_phai = cuoi_mm[3] >= TOF_RAC_MM && cuoi_mm[3] < CONG_LAN_GIU_MM;
                if (gan_trai != gan_phai) {
                    float d = gan_trai ? CONG_LAN_GIU_BUOC_CM : -CONG_LAN_GIU_BUOC_CM;
                    if (fabsf(lan_giu_tong + d) <= CONG_LAN_GIU_TOI_DA_CM) { lan_giu_tong += d; vt.x += d; }
                }
                float lech_l;
                lan_thay = vt.y + SAN_Y0 < CONG_LAN_TOF_Y_CM && cong_qua_lech(cuoi_mm, &lech_l);   /* như buoc_chay 07:55 */
            }
            const bool l1 = (ghi_mau && pp.duong == &g_duong_chinh) || (LUOT2_NHANH && !ghi_mau);   /* như buoc_chay (01/12 thi; 03/12 cả Lượt 2) */
            float v_muc = ho_so_toc_do_gioi_han(pp.duong, ra.s, v_tran, l1 ? LUOT1_GIAM_CMS2 : GIA_TOC_GIAM_CMS2, l1 ? LUOT1_NGANG_CMS2 : GIA_TOC_NGANG_TOI_DA_CMS2);
            v_cmd = ho_so_toc_do_tang_dan(v_cmd, v_muc, l1 ? LUOT1_TANG_CMS2 : GIA_TOC_TANG_CMS2, l1 ? LUOT1_GIAM_CMS2 : GIA_TOC_GIAM_CMS2, DT);
            if (s_cong.pha == CONG_QUA) v_cmd = fminf(v_cmd, CONG_V_CMS);
            const bool toi_gan_cong = s_cong.pha == CONG_TOI && ra.quang_con_lai < CONG_TOI_CON_CM &&
                                      hypotf(vt.x + SAN_X0 - CONG_X_CM, vt.y + SAN_Y0 - CONG_Y_CM) < CONG_TOI_GAN_CM;   /* như buoc_chay */
            if (s_cong.pha == CONG_TOI && (ra.xong || toi_gan_cong)) {          /* tới điểm đứng: không phải về đích */
                ra.xong = false;
                cong_bat_dau_xoay(&s_cong);
                v_cmd = 0.0f;
                if (s_vet) printf("  t=%.2f CỔNG tới điểm đứng, xe (%.1f,%.1f,%.0f°)\n", (double)t, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f));
            }
        }
        float vc = v_cmd, wc;
        float ng_xoay = (VN_BAT && pp.duong == &s_tl.duong) ? VN_XOAY_RAD : XOAY_SAI_HUONG_RAD;   /* trễ xoay như buoc_chay (Thế 30/11) */
        if (!dang_xoay && fabsf(ra.sai_huong) > ng_xoay) dang_xoay = true;
        else if (dang_xoay && fabsf(ra.sai_huong) < 0.25f) dang_xoay = false;
        if (cong_lai || s_cong.pha == CONG_XOAY) {
            vc = cv;
            wc = cw;
            v_cmd = 0.0f;
        } else if (CONG_LUON_BAT && (s_cong.pha == CONG_QUA || lan_thay)) {
            wc = cong_qua_w(&vt, cuoi_mm);                  /* như buoc_chay (01/12 06:20): căn giữa khe bằng ToF chéo */
        } else if (dang_xoay) {
            vc = v_cmd = 0.0f;
            wc = xoay_em(w_lenh, ra.sai_huong, DT);           /* như buoc_chay: tăng dần */
        } else {
            wc = vc * ra.do_cong;
            const float w_max = ((ghi_mau && pp.duong == &g_duong_chinh) || (LUOT2_NHANH && !ghi_mau)) ? LUOT1_OMEGA_RADS : OMEGA_TOI_DA_RADS;   /* như buoc_chay (01/12 thi) */
            if (fabsf(wc) > w_max) { wc = wc > 0.0f ? w_max : -w_max; vc = v_cmd = wc / ra.do_cong; }
        }
        w_lenh = wc;
        float vl_t = vc - wc * (VET_BANH_CM * 0.5f), vr_t = vc + wc * (VET_BANH_CM * 0.5f);
        wl += (vl_t - wl) * (DT / WHEEL_TAU_S);
        wr += (vr_t - wr) * (DT / WHEEL_TAU_S);
        v = (wl + wr) * 0.5f;
        w = (wr - wl) / VET_BANH_CM;
        vt.x += v * cosf(vt.th) * DT;
        vt.y += v * sinf(vt.th) * DT;
        vt.th += w * DT;
        tt.x += v * cosf(tt.th) * DT;
        tt.y += v * sinf(tt.th) * DT;
        tt.th += w * DT;

        for (int i = 0; i < n; i++) {
            float d = khe_than(&tt, khoi[i]);
            if (d < kq.khe_min) {
                kq.khe_min = d;
                if (s_vet && d < 1.0f) printf("  t=%.2f khe %.1f với khối %d, xe (%.1f,%.1f,%.0f°) v %.1f w %.2f\n", (double)t, (double)d, i, (double)(vt.x + SAN_X0), (double)(vt.y + SAN_Y0), (double)(vt.th * 57.3f), (double)v, (double)w);
            }
        }
        /* ra ngoài sân: tâm xe quá mép cột phải (x 120..180 trên sân) khi đã vào cột */
        float mxa = cosf(dat_a) * tt.x - sinf(dat_a) * tt.y + dat_x, mya = sinf(dat_a) * tt.x + cosf(dat_a) * tt.y;
        float sx = mxa + SAN_X0, sy = mya + SAN_Y0;
        if (sy > 0.0f && sy < 60.0f && sx > 110.0f) {
            kq.ra_ngoai = fmaxf(kq.ra_ngoai, fmaxf(120.0f - sx, sx - 180.0f));
        }
    }
    kq.t = t;
    kq.cham = kq.khe_min <= 0.0f;
    if (ghi_mau && kq.ve_dich && !da_vong && !s_vn.co &&      /* như ket_thuc_luot */
        mau_tof_so_o(&s_mau_ghi) >= (uint16_t)(duong_chieu_dai_cm(&g_duong_chinh) / MTL_O_CM * (float)MTL_DU_PHAN_TRAM / 100.0f)) {
        s_mau_l1 = s_mau_ghi;
        s_mau_l1.co = true;
    }
    return kq;
}

int main(int argc, char **argv)
{
    if (getenv("HOC_DAU") != NULL) s_hoc_dau = atoi(getenv("HOC_DAU"));
    if (getenv("QUET") != NULL) s_quet = atoi(getenv("QUET"));
    if (getenv("NHIEU") != NULL) (void)sscanf(getenv("NHIEU"), "%d,%d,%d", &s_nhieu_k, &s_nhieu_mm, &s_nhieu_ck);
    if (getenv("SUA_GOC") != NULL) s_sua_goc = atoi(getenv("SUA_GOC"));
    if (getenv("CRUISE") != NULL) s_cruise = (float)atof(getenv("CRUISE"));   /* thử tốc độ cột phải ($SET,CRUISE) */
    if (getenv("DAT_Y") != NULL) s_dat_y = (float)atof(getenv("DAT_Y"));
    if (argc >= 3) {                                  /* một vị trí, in diễn biến */
        s_vet = 1;
        khoi_t c = { (float)atof(argv[1]) - SAN_X0, (float)atof(argv[2]) - SAN_Y0 };
        float dx = argc >= 5 ? (float)atof(argv[3]) : 0.0f, dth = argc >= 5 ? (float)atof(argv[4]) : 0.0f;
        if (argc >= 7) { s_lech_khoi_cm = (float)atof(argv[5]); s_mau = atoi(argv[6]); }   /* khối cố định lệch, mẫu */
        s_vet = 0;
        s_khong_mau = argc >= 8 && argv[7][0] == 'm';         /* ... map: chỉ so với map, không mẫu */
        (void)chay((khoi_t){ -500.0f, -500.0f }, dx, dth);   /* Lượt 1 sân trống: ghi mẫu */
        s_vet = 1;
        s_dat_san = argc >= 8 && argv[7][0] == 'h';
        if (getenv("SAI_CM") != NULL) s_sai_cm = (float)atof(getenv("SAI_CM"));   /* ... chốt đầu sai (cm) */          /* ... hub: khối đặt sẵn trên Hub */
        printf("  mẫu Lượt 1: %s, %u đoạn\n", s_mau_l1.co ? "có" : "không", (unsigned)mau_tof_so_o(&s_mau_l1));
        kq_t kq = chay(c, dx, dth);
        printf("%s t=%.1f khe %.1f A* %d\n", kq.cham ? "CHẠM" : kq.ve_dich ? "VỀ ĐÍCH" : "DỪNG", (double)kq.t, (double)kq.khe_min, kq.so_tim_lai);
        return 0;
    }
    int tong_cham = 0;
    /* đặt lệch x (cm), góc (độ); khối cố định trên sân lệch +- cm, mẫu lệch; cách so: 0 = mẫu Lượt 1 (lượt
     * sân trống chạy trước), 1 = chỉ map (không có mẫu), 2 = mẫu Lượt 1 + lần chốt đầu sai 25 cm */
    static const float k_dat[][5] = { { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { 2.0f, 1.5f, 0.0f, 0.0f, 0.0f }, { -2.0f, -1.5f, 0.0f, 0.0f, 0.0f },
                                      { 0.0f, 0.0f, 2.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 2.0f, 2.0f, 0.0f },
                                      { 0.0f, 0.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 2.0f, 2.0f, 1.0f },
                                      { 0.0f, 0.0f, 0.0f, 0.0f, 2.0f }, { 0.0f, 0.0f, 2.0f, 2.0f, 2.0f },
                                      { 0.0f, 0.0f, 0.0f, 0.0f, 3.0f }, { 2.0f, 1.5f, 0.0f, 0.0f, 3.0f },
                                      /* 29/11: đặt lệch ngang 4 cm (chỉ đặt sau vạch, không khuôn): xe tự học ở đoạn đầu */
                                      { 4.0f, 0.0f, 0.0f, 0.0f, 0.0f }, { -4.0f, 0.0f, 0.0f, 0.0f, 0.0f },
                                      /* 29/11: đặt xa, nghiêng (quét xuất phát tự tìm ra chỗ đặt) */
                                      { 15.0f, -25.0f, 0.0f, 0.0f, 0.0f }, { -10.0f, 20.0f, 0.0f, 0.0f, 0.0f } };
    static const char *const k_cach[4] = { "mẫu Lượt 1", "chỉ map", "mẫu Lượt 1, chốt đầu sai 25 cm", "đặt khối trên Hub" };
    const char *chon_ch = getenv("CAU_HINH");          /* vd CAU_HINH=0,3: chỉ chạy các cấu hình đó (thử nhanh) */
    for (int d = 0; d < (int)(sizeof k_dat / sizeof k_dat[0]); d++) {
    if (chon_ch != NULL) {
        bool co = false;
        for (const char *q = chon_ch; *q != '\0'; ) {
            char *het;
            long v = strtol(q, &het, 10);
            if (het == q) { q++; continue; }
            co = co || v == d;
            q = het;
        }
        if (!co) continue;
    }
    int so = 0, dich = 0, dung = 0, cham = 0, ao = 0, luot_ao = 0;
    float tong_t = 0.0f;
    if (getenv("QUET") == NULL) s_quet = XQ_MAC_DINH || fabsf(k_dat[d][1]) > 5.0f;   /* như xe: quét tắt, trừ đặt nghiêng xa */
    s_lech_khoi_cm = k_dat[d][2];
    s_mau = (int)k_dat[d][3];
    int cach = (int)k_dat[d][4];
    s_khong_mau = cach == 1;
    s_sai_cm = 0.0f;
    s_dat_san = false;
    mau_tof_xoa(&s_mau_l1);
    /* Lượt 1: sân trống (khối ngẫu nhiên đặt xa ngoài sân). Phải về đích, không thấy khối ảo, và (trừ khi
     * chỉ map) ghi được mẫu cho các lượt sau. */
    kq_t trong = chay((khoi_t){ -500.0f, -500.0f }, k_dat[d][0], k_dat[d][1]);
    s_sai_cm = cach == 2 ? 25.0f : 0.0f;
    s_dat_san = cach == 3;
    printf("Khối ngẫu nhiên trong cột phải (toạ độ sân, cm), CRUISE %.0f cm/s, đặt lệch %+.1f cm %+.1f độ, khối cố định lệch +-%.1f cm (mẫu %d), %s\n",
           (double)s_cruise, (double)k_dat[d][0], (double)k_dat[d][1], (double)s_lech_khoi_cm, s_mau, k_cach[cach]);
    for (float y = 5.0f; y <= 115.0f; y += 5.0f) {
        for (float x = 125.0f; x <= 175.0f; x += 5.0f) {
            khoi_t c = { x - SAN_X0, y - SAN_Y0 };
            bool de = false;
            for (int i = 0; i < g_so_khoi_co_dinh; i++) {
                float fx = 0.1f * g_khoi_co_dinh[i].x_mm, fy = 0.1f * g_khoi_co_dinh[i].y_mm;
                float mien = 10.0f + s_lech_khoi_cm;    /* khối cố định lệch: không cho hai khối đè nhau */
                de = de || (fabsf(fx - c.x) < mien && fabsf(fy - c.y) < mien);
            }
            if (de) continue;                       /* đè khối cố định */
            kq_t kq = chay(c, k_dat[d][0], k_dat[d][1]);
            so++;
            dich += kq.ve_dich;
            tong_t += kq.ve_dich ? kq.t : 0.0f;
            dung += kq.dung || !kq.ve_dich;
            cham += kq.cham;
            ao += kq.ao;
            luot_ao += kq.ao > 0;
            printf("(%5.1f,%5.1f) %-8s t=%5.1fs khe %5.1f cm  ra ngoài %4.1f  A* %d  vòng %d  ảo %d%s\n", (double)x, (double)y,
                   kq.cham ? "CHẠM" : kq.ve_dich ? "VỀ ĐÍCH" : "DỪNG", (double)kq.t, (double)kq.khe_min,
                   (double)kq.ra_ngoai, kq.so_tim_lai, kq.re_vong, kq.ao, kq.cham ? "  <-- HỎNG" : "");
        }
    }
    printf("test_ngau_nhien (đặt lệch %+.1f cm %+.1f độ, khối lệch +-%.1f mẫu %d, %s): %d vị trí: về đích %d, dừng %d, chạm %d, "
           "khối ảo %d (ở %d lượt), trung bình %.1fs; Lượt 1 sân trống: %s %.1fs, ảo %d, mẫu %s %u đoạn\n",
           (double)k_dat[d][0], (double)k_dat[d][1], (double)s_lech_khoi_cm, s_mau, k_cach[cach], so, dich, dung, cham, ao, luot_ao, (double)(dich > 0 ? tong_t / (float)dich : 0.0f),
           trong.cham ? "CHẠM" : trong.ve_dich ? "về đích" : "DỪNG", (double)trong.t, trong.ao,
           s_mau_l1.co ? "có" : "không", (unsigned)mau_tof_so_o(&s_mau_l1));
    tong_cham += cham + trong.cham;
    }
    return tong_cham ? 1 : 0;
}
