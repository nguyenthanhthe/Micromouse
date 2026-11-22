/* Kế hoạch Lượt 2 (23/11/2026): bản đồ vật cản dọc đường dạy từ 4 ToF + tìm đường ngắn
 * nhất về đích. Giải thích chung ở mục KẾ HOẠCH LƯỢT 2 trong xe.h.
 *
 * Toạ độ: s = quãng dọc đường dạy (cm), d = lệch ngang có dấu (cm, + = bên trái).
 * Bản đồ: lưới ô 2 x 2 cm theo (s, d), mỗi ô một số "độ tin có vật" 0..KH_CHAM_TOI_DA.
 * Tìm đường: các hàng cách nhau KH_HANG_CM dọc s, cột 2 cm theo d, mỗi bước đổi tối đa một
 * cột (đi chéo ~27 độ). Trạng thái (hàng, cột, hướng) để thân xe được xét đúng hướng và để
 * tính phạt đổi hướng (đường mượt). Quy hoạch động ngược từ hàng cuối về xe. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "xe.h"

#define KH_NK      (2 * KH_K_TOI_DA + 1)           /* số cột cho tâm xe */
#define KH_J_TOI_DA 40                              /* >= KH_NHIN_CM / KH_HANG_CM + 2 */
#define KH_VO_CUC  1e30f
#define KH_NH (2 * KH_DOC_TOI_DA + 1)               /* số hướng: lệch -KH_DOC_TOI_DA..+KH_DOC_TOI_DA cột mỗi hàng */
#define KH_H0 KH_DOC_TOI_DA                        /* chỉ số hướng thẳng theo đường dạy */

/* Đường lần trước (cột theo hàng): lần tìm mới được thưởng nếu giữ gần nó, để xe không
 * đổi ý trái / phải mỗi lần tìm lại. */
static int8_t s_truoc_k[KH_J_TOI_DA + 1];
static int s_truoc_n;
static float s_truoc_s0, s_truoc_buoc;
/* Lớp tìm đường hiện tại và đường lần trước (xem kh_tim). */
static int s_lop_tim, s_lop_dem;
static bool s_dang_do, s_co_cu;
static ket_qua_kh_t s_ra_cu;
/* Chỗ hẹp nhất (s, d) của đường "vừa đủ" lần gần nhất; s_hep_ho >= 1e8 khi không có. */
static float s_hep_s, s_hep_d, s_hep_ho = 1e9f;

static float goc_lech_kh(float a)
{
    return atan2f(sinf(a), cosf(a));
}

static int hang_cua(float s)
{
    return (int)lroundf(s / KH_O_CM);
}

static int cot_cua(float d)
{
    return (int)lroundf(d / KH_O_CM) + KH_COT_GIUA;
}

void kh_bat_dau(ban_do_kh_t *bd, const duong_t *duong_day)
{
    memset(bd, 0, sizeof *bd);
    s_truoc_n = 0;
    s_hep_ho = 1e9f;
    s_lop_tim = 0;
    s_lop_dem = 0;
    s_dang_do = false;
    s_co_cu = false;
    bd->duong = duong_day;
    if (duong_day == NULL) {
        return;
    }
    bd->dai_cm = duong_chieu_dai_cm(duong_day);
    int n = hang_cua(bd->dai_cm) + 1;
    bd->so_hang = (uint16_t)(n > KH_SO_HANG ? KH_SO_HANG : n);
}

float kh_lech(const ban_do_kh_t *bd, float x, float y, float s_goi_y, float *s_ra)
{
    float px, py;
    float s = duong_chieu_xe(bd->duong, x, y, s_goi_y - 30.0f, s_goi_y + 60.0f, NULL);

    duong_diem_tai(bd->duong, s, &px, &py);
    float h = duong_huong_tai(bd->duong, s);
    float doc = (x - px) * cosf(h) + (y - py) * sinf(h);
    /* Ngoài hai đầu đường, hình chiếu bị kẹp vào đầu mút: cộng phần dọc còn thiếu. */
    if (s <= 0.01f || s >= bd->dai_cm - 0.01f) {
        s += doc;
    }
    if (s_ra != NULL) {
        *s_ra = s;
    }
    return -(x - px) * sinf(h) + (y - py) * cosf(h);
}

static void cong_o(ban_do_kh_t *bd, float s, float d, int cong, bool that)
{
    int r = hang_cua(s), c = cot_cua(d);

    if (r < 0 || r >= (int)bd->so_hang || c < 0 || c >= KH_SO_COT) {
        return;
    }
    /* Bit KH_LA_VAT là trạng thái, 7 bit thấp là độ tin. Có trễ: thành vật ở
     * KH_NGUONG_VAT, chỉ thành trống lại khi tụt về KH_NGUONG_TRONG, để ô không bật tắt
     * liên tục (đường kế hoạch sẽ lắc trái phải theo). */
    uint8_t cu = bd->o[r][c];
    bool la_vat = (cu & KH_LA_VAT) != 0U;
    int v = (int)(cu & 0x0FU) + cong;
    v = v < 0 ? 0 : (v > KH_CHAM_TOI_DA ? KH_CHAM_TOI_DA : v);
    bool moi = la_vat ? v > KH_NGUONG_TRONG : v >= KH_NGUONG_VAT;
    /* KH_THAY_THAT: tia đã chạm đúng ô này (không chỉ là bề dày giả định sau mặt vật). */
    uint8_t thay = (v == 0) ? 0U : (uint8_t)((cu & KH_THAY_THAT) | ((that && cong > 0) ? KH_THAY_THAT : 0U));
    /* KH_DA_XEM: một tia đã bay qua hoặc chạm ô này: không còn là chỗ chưa biết. */
    uint8_t xem = (uint8_t)((cu & KH_DA_XEM) | (that || cong < 0 ? KH_DA_XEM : 0U));
    bd->o[r][c] = (uint8_t)((uint8_t)v | (moi ? KH_LA_VAT : 0U) | thay | xem | (cu & KH_CAM));
    if (moi != la_vat) {
        bd->da_doi = true;
        bd->so_o_vat = (uint16_t)(moi ? bd->so_o_vat + 1U : bd->so_o_vat - 1U);
    }
}

static void cong_diem(ban_do_kh_t *bd, float x, float y, float s_goi_y, int cong)
{
    float s, d = kh_lech(bd, x, y, s_goi_y, &s);
    cong_o(bd, s, d, cong, true);
}

void kh_dat_vat(ban_do_kh_t *bd, float x, float y, float s_goi_y)
{
    cong_diem(bd, x, y, s_goi_y, KH_CHAM_TOI_DA);
}

void kh_nap_tof(ban_do_kh_t *bd, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float s_xe,
                bool ghi_cham)
{
    float ox, oy, hx, hy;

    if (bd->duong == NULL || cam_bien >= SO_TOF) {
        return;
    }
    tia_tof_cham(vi_tri, cam_bien, 0U, &ox, &oy);            /* gốc tia = chỗ gắn cảm biến */
    tia_tof_cham(vi_tri, cam_bien, 100U, &hx, &hy);          /* điểm cách 10 cm: lấy hướng */
    float ux = (hx - ox) / 10.0f, uy = (hy - oy) / 10.0f;
    bool thay = khoang_cach_mm < 2000U;
    float r = 0.1f * (float)khoang_cach_mm;
    bool cham = ghi_cham && thay && khoang_cach_mm <= KH_TAM_MM;

    /* ToF nhìn theo hình nón (~25 độ): số đo r nghĩa là TRONG CẢ NÓN không có gì gần hơn r,
     * còn vật nằm ở đâu đó trên cung bán kính r. Nên: xoá trống trên KH_NON_SO_TIA tia trải
     * đều trong nón tới r, và ghi điểm chạm thành một cung nhẹ (tia giữa nặng hơn). Vật thật
     * nằm trên giao của nhiều cung đo từ các chỗ khác nhau nên được cộng dồn; "vật ma" do mép
     * đồ hai bên lọt vào nón thì bị các lần đo sau xoá đi. Ghi cả nón lên tia giữa (bản trước)
     * thì mép hai vật bị ghi vào giữa khe hẹp: xe thật 23/11 thấy khe đủ rộng là bị chặn. */
    float het = thay ? r - KH_XOA_CACH_CHAM_CM : KH_XOA_TOI_DA_CM;
    if (het > KH_XOA_TOI_DA_CM) {
        het = KH_XOA_TOI_DA_CM;
    }
    for (int i = 0; i < KH_NON_SO_TIA; i++) {
        float a = KH_NON_NUA_RAD * (2.0f * (float)i / (float)(KH_NON_SO_TIA - 1) - 1.0f);
        float ca = cosf(a), sa = sinf(a);
        float vx = ux * ca - uy * sa, vy = ux * sa + uy * ca;
        for (float t = KH_O_CM; t <= het; t += KH_O_CM) {
            cong_diem(bd, ox + vx * t, oy + vy * t, s_xe, -1);
        }
        if (cham && i != KH_NON_SO_TIA / 2) {
            cong_diem(bd, ox + vx * r, oy + vy * r, s_xe, KH_CHAM_CONG_CUNG);
        }
    }
    if (!cham) {
        return;
    }
    /* Chạm: ô mặt vật, và vài ô phía sau mặt theo chiều đường dạy (ToF chỉ thấy mặt trước;
     * vật có bề dày). Kéo theo chiều s chứ không theo tia: tia chéo 40 độ kéo theo nó sẽ lấn
     * ngang sang làn bên cạnh và chặn mất đường né. */
    float sc, dc = kh_lech(bd, ox + ux * r, oy + uy * r, s_xe, &sc);
    /* Chỉ khi tia gần thẳng theo đường dạy (chạm mặt trước vật). Tia xiên chạm mặt bên: kéo
     * dài sẽ đẻ ra "vật ma" sau góc khối, chặn chỗ trống ngay sau nó. */
    float h = duong_huong_tai(bd->duong, sc < 0.0f ? 0.0f : (sc > bd->dai_cm ? bd->dai_cm : sc));
    bool thang_mat = ux * cosf(h) + uy * sinf(h) > KH_SAU_COS;
    for (float t = 0.0f; t <= (thang_mat ? KH_SAU_CM : 0.0f) + 0.01f; t += KH_O_CM) {
        cong_o(bd, sc + t, dc, KH_CHAM_CONG, t <= KH_SAU_CHAC_CM + 0.01f);   /* gần mặt vật: coi như thấy thật */
    }
}


/* ---- Tìm đường ---------------------------------------------------------------- */
/* Trường khoảng cách: mỗi ô trong vùng xét cách ô vật gần nhất bao xa (đơn vị 0,2 cm,
 * 255 = xa). Dựng một lần mỗi lần tìm bằng 2 lượt quét (chamfer 3-4), rồi mỗi nút chỉ tra
 * vài ô: nhanh hơn hàng chục lần so với duyệt mọi ô vật, đủ nhanh cho chip 100 MHz. */
#define KH_DF_HANG 96
static uint8_t s_df[KH_DF_HANG][KH_SO_COT];
static int s_df_r0, s_df_n;
static int s_so_vat;
static float s_v_sau[KH_NK][KH_NH], s_v_nay[KH_NK][KH_NH];
static int8_t s_chon[KH_J_TOI_DA][KH_NK][KH_NH];
static float s_hc[KH_NH], s_hs[KH_NH], s_hdai[KH_NH];   /* cos, sin, độ dài bước của từng hướng */
static int s_k_duong[KH_J_TOI_DA + 1];

static float lech_duong_cu(float s, int k)
{
    if (s_truoc_n == 0) {
        return 0.0f;
    }
    int i = (int)lroundf((s - s_truoc_s0) / s_truoc_buoc);
    if (i < 0 || i >= s_truoc_n) {
        return 0.0f;
    }
    return fabsf((float)(k - s_truoc_k[i])) * KH_O_CM;
}

/* Khoảng cách (cm) từ điểm (s, d) tới tâm ô vật gần nhất. */
static float df_cm(float s, float d)
{
    /* làm tròn nhanh (s >= -2, d >= -24 trong vùng xét), không gọi lroundf */
    int r = (int)(s * (1.0f / KH_O_CM) + 0.5f + 8.0f) - 8 - s_df_r0;
    int c = (int)(d * (1.0f / KH_O_CM) + (float)KH_COT_GIUA + 0.5f + 8.0f) - 8;

    if (r < 0 || r >= s_df_n || c < 0 || c >= KH_SO_COT) {
        return 100.0f;                                 /* ngoài vùng xét: coi là trống */
    }
    return 0.2f * (float)s_df[r][c];
}

/* Khoảng hở (cm) giữa thân xe (tâm trục tại (s, d), hướng h) và vật. Thân xe được bọc bằng
 * 3 hình tròn dọc thân (bán kính KH_TRON_R_CM, phủ kín cả 4 góc); trừ nửa ô cho chắc. */
static float ho_tai(float s, float d, int h)
{
    static const float k_u[3] = { KH_TRON_U0_CM, KH_TRON_U1_CM, KH_TRON_U2_CM };
    float best = 1e9f;

    for (int i = 0; i < 3; i++) {
        float k = df_cm(s + k_u[i] * s_hc[h], d + k_u[i] * s_hs[h]);
        best = k < best ? k : best;
    }
    return best - 0.5f * KH_O_CM - KH_TRON_R_CM;
}

static void khoang_ho(float s, float d, float ho[KH_NH])
{
    /* Mọi tâm tròn nằm trong KH_TRON_U2_CM quanh nút: nút đủ xa vật thì mọi hướng đều hở
     * thoải mái, khỏi tra từng hướng (phần lớn nút). */
    if (df_cm(s, d) - KH_TRON_U2_CM - KH_TRON_R_CM - 0.5f * KH_O_CM >= KH_HO_MEM_CM + 2.0f) {
        for (int h = 0; h < KH_NH; h++) {
            ho[h] = KH_HO_MEM_CM + 2.0f;
        }
        return;
    }
    for (int h = 0; h < KH_NH; h++) {
        ho[h] = ho_tai(s, d, h);
    }
}

static float khoang_ho1(float s, float d, int h)
{
    return ho_tai(s, d, h);
}

/* Khoảng hở của nút (s, d) tới bằng hướng h: nhỏ hơn của nút và điểm giữa bước tới nó. */
static void khoang_ho_nut(float s, float d, float buoc, float ho[KH_NH], float ho_diem[KH_NH])
{
    khoang_ho(s, d, ho);
    for (int h = 0; h < KH_NH; h++) {
        ho_diem[h] = ho[h];
    }
    for (int h = 0; h < KH_NH; h++) {
        /* Điểm giữa cách nút nửa bước: hở ở nút dư hơn nửa bước thì điểm giữa chắc chắn
         * vẫn hở đủ, khỏi tính (tiết kiệm phần lớn thời gian trên chip). */
        if (ho[h] - 0.5f * s_hdai[h] >= KH_HO_MEM_CM) {
            continue;
        }
        float g = khoang_ho1(s - 0.5f * buoc, d - 0.5f * (float)(h - KH_H0) * KH_O_CM, h);
        ho[h] = g < ho[h] ? g : ho[h];
    }
}

/* Chi phí đứng ở nút có khoảng hở `ho`: vô cực nếu chạm. */
static float s_ho_cung = KH_HO_CUNG_CM;           /* lớp "vừa đủ" hạ xuống KH_HO_CUNG_HEP_CM */

static float chi_phi_ho(float ho, bool cho_phep_sat)
{
    if (ho < s_ho_cung && !cho_phep_sat) {
        return KH_VO_CUC;
    }
    return ho < KH_HO_MEM_CM ? KH_CP_SAT * (KH_HO_MEM_CM - (ho > 0.0f ? ho : 0.0f)) * KH_HANG_CM : 0.0f;
}

static void diem_ra(const ban_do_kh_t *bd, float s, float d, diem_duong_t *p)
{
    float px, py;

    s = s < 0.0f ? 0.0f : (s > bd->dai_cm ? bd->dai_cm : s);
    duong_diem_tai(bd->duong, s, &px, &py);
    float h = duong_huong_tai(bd->duong, s);
    p->x_mm = (int16_t)lroundf((px - sinf(h) * d) * 10.0f);
    p->y_mm = (int16_t)lroundf((py + cosf(h) * d) * 10.0f);
}

/* lop 0: tính cả bề dày giả định và chỗ chưa xem cạnh vật; 1: bỏ chỗ chưa xem; 2: chỉ ô tia
 * chạm thật (cùng phần bề dày gần mặt vật). */
static bool tim(ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe, ket_qua_kh_t *ra, int lop)
{
    float s0;

    memset(ra, 0, sizeof *ra);
    if (bd->duong == NULL) {
        return false;
    }
    float d0 = kh_lech(bd, vi_tri->x, vi_tri->y, s_xe, &s0);
    float con = bd->dai_cm - s0;
    if (con < KH_HANG_CM) {
        s_truoc_n = 0;
        ra->tren_duong_day = true;                     /* sát đích: bám đường dạy cho xong */
        ra->toi_dich = true;
        return true;
    }
    int J = (int)(KH_NHIN_CM / KH_HANG_CM);
    ra->toi_dich = con <= KH_NHIN_CM;
    if (ra->toi_dich) {
        J = (int)ceilf(con / KH_HANG_CM);
    }
    if (J > KH_J_TOI_DA - 1) {
        J = KH_J_TOI_DA - 1;
    }
    float buoc = ra->toi_dich ? con / (float)J : KH_HANG_CM;   /* hàng cuối đúng ở đích */
    for (int h = 0; h < KH_NH; h++) {
        float lat = (float)(h - KH_H0) * KH_O_CM;
        s_hdai[h] = sqrtf(buoc * buoc + lat * lat);
        s_hc[h] = buoc / s_hdai[h];
        s_hs[h] = lat / s_hdai[h];
    }

    /* Ô vật trong vùng xét -> trường khoảng cách. */
    s_so_vat = 0;
    int r_tu = hang_cua(s0 - 12.0f), r_den = hang_cua(s0 + (float)J * buoc + 12.0f);
    r_tu = r_tu < 0 ? 0 : r_tu;
    r_den = r_den >= (int)bd->so_hang ? (int)bd->so_hang - 1 : r_den;
    if (r_den - r_tu + 1 > KH_DF_HANG) {
        r_den = r_tu + KH_DF_HANG - 1;
    }
    s_df_r0 = r_tu;
    s_df_n = r_den - r_tu + 1;
    for (int r = r_tu; r <= r_den; r++) {
        for (int c = 0; c < KH_SO_COT; c++) {
            uint8_t o = bd->o[r][c];
            bool vat = ((o & KH_LA_VAT) != 0U && (lop < 2 || (o & KH_THAY_THAT) != 0U)) || (o & KH_CAM) != 0U;
            /* Chỗ chưa xem ngay cạnh vật (cùng hàng, trong KH_KE_CHUA_XEM ô): vật có thể còn
             * kéo dài sang đó mà ToF chưa thấy, ví dụ nửa kia của khối bị chính nó che. */
            if (!vat && lop == 0 && (o & (KH_LA_VAT | KH_DA_XEM)) == 0U) {
                for (int dc = 1; dc <= KH_KE_CHUA_XEM && !vat; dc++) {
                    for (int sg = -1; sg <= 1; sg += 2) {
                        int c2 = c + sg * dc;
                        if (c2 >= 0 && c2 < KH_SO_COT && (bd->o[r][c2] & KH_THAY_THAT) != 0U) {
                            vat = true;
                        }
                    }
                }
            }
            s_df[r - r_tu][c] = vat ? 0U : 255U;
            s_so_vat += vat ? 1 : 0;
        }
    }
    /* Chamfer 3-4 (10 = 2 cm thẳng, 14 = chéo), lượt xuôi rồi lượt ngược. */
    for (int r = 0; r < s_df_n; r++) {
        for (int c = 0; c < KH_SO_COT; c++) {
            int v = s_df[r][c];
            if (c > 0 && s_df[r][c - 1] + 10 < v) v = s_df[r][c - 1] + 10;
            if (r > 0) {
                if (s_df[r - 1][c] + 10 < v) v = s_df[r - 1][c] + 10;
                if (c > 0 && s_df[r - 1][c - 1] + 14 < v) v = s_df[r - 1][c - 1] + 14;
                if (c < KH_SO_COT - 1 && s_df[r - 1][c + 1] + 14 < v) v = s_df[r - 1][c + 1] + 14;
            }
            s_df[r][c] = (uint8_t)v;
        }
    }
    for (int r = s_df_n - 1; r >= 0; r--) {
        for (int c = KH_SO_COT - 1; c >= 0; c--) {
            int v = s_df[r][c];
            if (c < KH_SO_COT - 1 && s_df[r][c + 1] + 10 < v) v = s_df[r][c + 1] + 10;
            if (r < s_df_n - 1) {
                if (s_df[r + 1][c] + 10 < v) v = s_df[r + 1][c] + 10;
                if (c < KH_SO_COT - 1 && s_df[r + 1][c + 1] + 14 < v) v = s_df[r + 1][c + 1] + 14;
                if (c > 0 && s_df[r + 1][c - 1] + 14 < v) v = s_df[r + 1][c - 1] + 14;
            }
            s_df[r][c] = (uint8_t)v;
        }
    }

    int k_xe = (int)lroundf(d0 / KH_O_CM) + KH_K_TOI_DA;
    k_xe = k_xe < 0 ? 0 : (k_xe >= KH_NK ? KH_NK - 1 : k_xe);
    float gh = goc_lech_kh(vi_tri->th - duong_huong_tai(bd->duong, s0 < 0.0f ? 0.0f : s0));
    int h_xe = KH_H0;                                  /* hướng gần nhất với hướng xe */
    for (int h = 0; h < KH_NH; h++) {
        if (fabsf(atan2f(s_hs[h], s_hc[h]) - gh) < fabsf(atan2f(s_hs[h_xe], s_hc[h_xe]) - gh)) {
            h_xe = h;
        }
    }

    /* Không có vật nào phía trước và xe đang trên đường: chính đường dạy là tốt nhất. */
    if (s_so_vat == 0 && fabsf(d0) < 1.0f && h_xe == KH_H0) {
        s_truoc_n = 0;
        ra->tren_duong_day = true;
        return true;
    }

    /* Hàng cuối: ở đích thì phải về đúng đường dạy; chưa tới đích thì chỉ nên gần nó. */
    for (int k = 0; k < KH_NK; k++) {
        float d = (float)(k - KH_K_TOI_DA) * KH_O_CM, ho[KH_NH], ho_diem[KH_NH];
        khoang_ho_nut(s0 + (float)J * buoc, d, buoc, ho, ho_diem);
        for (int h = 0; h < KH_NH; h++) {
            float cp = chi_phi_ho(ho[h], false);
            if (cp < KH_VO_CUC) {
                cp += (ra->toi_dich ? KH_CP_DICH : KH_CP_CUOI) * fabsf(d) + KH_CP_RE * (float)abs(h - KH_H0);
            }
            s_v_sau[k][h] = cp;
        }
    }
    /* Ngược từ hàng J-1 về hàng 0 (chỗ xe). Nút (j, k, h): đứng ở hàng j cột k, tới đó bằng
     * hướng h. Hàng 0 chỉ có nút của xe; hàng 1 được phép sát vật (xe đã ở đó, phải ra được). */
    /* Phạt theo hướng (dài bước + dốc) và theo số nấc đổi hướng: tính một lần. */
    float cp_huong[KH_NH], cp_re[KH_NH];
    for (int h = 0; h < KH_NH; h++) {
        cp_huong[h] = s_hdai[h] + KH_CP_DOC * (float)((h - KH_H0) * (h - KH_H0));
        cp_re[h] = KH_CP_RE * (float)h;
    }
    for (int j = J - 1; j >= 0; j--) {
        float s = s0 + (float)j * buoc;
        /* Chi phí của mọi cạnh đi vào hàng j+1 trừ phần phụ thuộc hướng cũ: tính một lần cho
         * cả hàng, vòng trong chỉ còn phép cộng. */
        static float s_canh[KH_NK][KH_NH];
        for (int k2 = 0; k2 < KH_NK; k2++) {
            float d2 = (float)(k2 - KH_K_TOI_DA) * KH_O_CM;
            float cot = KH_CP_LECH * fabsf(d2) * buoc + KH_CP_GIU * lech_duong_cu(s + buoc, k2) * buoc;
            for (int h2 = 0; h2 < KH_NH; h2++) {
                s_canh[k2][h2] = s_v_sau[k2][h2] >= KH_VO_CUC ? KH_VO_CUC : s_v_sau[k2][h2] + cot + cp_huong[h2];
            }
        }
        for (int k = 0; k < KH_NK; k++) {
            float d = (float)(k - KH_K_TOI_DA) * KH_O_CM, ho[KH_NH], ho_diem[KH_NH], xoay[KH_NH];
            if (j == 0 && k != k_xe) {
                for (int h = 0; h < KH_NH; h++) {
                    s_v_nay[k][h] = KH_VO_CUC;
                }
                continue;
            }
            /* Đổi hướng tại nút này: thân xe xoay sang hướng mới ngay tại đây, góc thân quét
             * theo, nên hướng mới cũng phải hở ở chính nút này (xoay[h2]). */
            for (int h = 0; h < KH_NH; h++) {
                xoay[h] = 0.0f;
            }
            if (j > 0) {
                khoang_ho_nut(s, d, buoc, ho, ho_diem);
                for (int h2 = 0; h2 < KH_NH; h2++) {
                    xoay[h2] = chi_phi_ho(ho_diem[h2], j <= 1);
                }
            }
            for (int h = 0; h < KH_NH; h++) {
                float nut = j == 0 ? 0.0f : chi_phi_ho(ho[h], j <= 1);
                float best = KH_VO_CUC;
                int8_t chon = 0;
                if (nut < KH_VO_CUC && !(j == 0 && h != h_xe)) {
                    for (int h2 = 0; h2 < KH_NH; h2++) {
                        int k2 = k + (h2 - KH_H0);
                        if (k2 < 0 || k2 >= KH_NK) {
                            continue;
                        }
                        float cp = s_canh[k2][h2];
                        if (h2 != h) {
                            if (xoay[h2] >= KH_VO_CUC) {
                                continue;
                            }
                            cp += xoay[h2] + cp_re[h2 > h ? h2 - h : h - h2];
                        }
                        if (cp < best) {
                            best = cp;
                            chon = (int8_t)(h2 - KH_H0);
                        }
                    }
                }
                s_v_nay[k][h] = best < KH_VO_CUC ? best + nut : KH_VO_CUC;
                s_chon[j][k][h] = chon;
            }
        }
        memcpy(s_v_sau, s_v_nay, sizeof s_v_sau);
    }
    if (s_v_sau[k_xe][h_xe] >= KH_VO_CUC) {
        s_truoc_n = 0;
        return false;
    }

    /* Lần theo lựa chọn, rồi chỉ giữ các đỉnh (chỗ đổi hướng) và điểm cuối. */
    bool thang = fabsf(d0) < 1.0f && k_xe == KH_K_TOI_DA;
    int k = k_xe, h = h_xe;
    s_k_duong[0] = k;
    for (int j = 0; j < J; j++) {
        int dh = s_chon[j][k][h];
        k += dh;
        h = dh + KH_H0;
        s_k_duong[j + 1] = k;
        thang = thang && k == KH_K_TOI_DA;
        float lech = fabsf((float)(k - KH_K_TOI_DA) * KH_O_CM);
        ra->lech_max_cm = lech > ra->lech_max_cm ? lech : ra->lech_max_cm;
        /* Nhớ chỗ hẹp nhất của đường "vừa đủ": nếu xe tới đó mà không lọt thì kh_cam_truoc
         * cấm đúng chỗ đó (không phải chỗ mũi xe đang chĩa). */
        if (s_ho_cung < KH_HO_CUNG_CM && j + 1 >= 2) {
            float sj = s0 + (float)(j + 1) * buoc, dj = (float)(k - KH_K_TOI_DA) * KH_O_CM;
            float ho = ho_tai(sj, dj, h);
            if (ho < s_hep_ho) {
                s_hep_ho = ho;
                s_hep_s = sj;
                s_hep_d = dj;
            }
        }
    }
    ra->tren_duong_day = thang;
    for (int j = 0; j <= J; j++) {
        s_truoc_k[j] = (int8_t)s_k_duong[j];
    }
    s_truoc_n = J + 1;
    s_truoc_s0 = s0;
    s_truoc_buoc = buoc;
    ra->diem[0].x_mm = (int16_t)lroundf(vi_tri->x * 10.0f);
    ra->diem[0].y_mm = (int16_t)lroundf(vi_tri->y * 10.0f);
    ra->n = 1;
    for (int j = 1; j <= J && ra->n < KH_DIEM_TOI_DA; j++) {
        bool dinh = j == J || (s_k_duong[j + 1] - s_k_duong[j]) != (s_k_duong[j] - s_k_duong[j - 1]);
        if (dinh) {
            diem_ra(bd, s0 + (float)j * buoc, (float)(s_k_duong[j] - KH_K_TOI_DA) * KH_O_CM, &ra->diem[ra->n]);
            ra->n++;
        }
    }
    return true;
}

bool kh_tim(ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe, ket_qua_kh_t *ra)
{
    /* Thận trọng nhất trước; bị chặn thì nới dần. Đi theo đường nới thì ToF chéo sẽ thấy
     * mặt bên thật của vật, bản đồ tự sửa và lần tìm sau lại thận trọng như cũ. */
    /* Lớp 3 "vừa đủ": chỉ ô chạm thật, và chấp nhận khe chỉ vừa thân xe (khoảng hở cứng
     * KH_HO_CUNG_HEP_CM); phạt sát vật vẫn đẩy xe vào giữa khe, bên gọi chạy thật chậm. */
    /* Mỗi lần gọi chỉ chạy MỘT lớp (chạy liền cả 4 lớp mất tới ~90 ms trên chip lúc bế tắc).
     * Bị chặn: lần sau nới thêm một lớp (ra->dang_thu = true: bên gọi đứng yên chờ). Lớp 3 là
     * lớp dễ nhất; nó cũng bế tắc thì mới thật là hết đường. Đang đi ở lớp nới: cứ
     * KH_THU_LOP_THAP_LAN lần thì thử lại lớp thận trọng hơn; thử không được thì giữ đường cũ. */
    int lop = s_lop_tim;
    s_ho_cung = lop == 3 ? KH_HO_CUNG_HEP_CM : KH_HO_CUNG_CM;
    float hep_cu = s_hep_ho, hep_s_cu = s_hep_s, hep_d_cu = s_hep_d;
    s_hep_ho = 1e9f;                                   /* tim() ghi chỗ hẹp mới nếu là lớp 3 */
    bool co = tim(bd, vi_tri, s_xe, ra, lop == 3 ? 2 : lop);
    s_ho_cung = KH_HO_CUNG_CM;
    if (!co) {
        s_hep_ho = hep_cu;                             /* lần tìm hỏng: giữ chỗ hẹp của đường đang đi */
        s_hep_s = hep_s_cu;
        s_hep_d = hep_d_cu;
    }
    if (co) {
        ra->bo_gia_dinh = lop > 0;
        ra->hep = lop == 3;
        s_dang_do = false;
        if (lop > 0 && ++s_lop_dem >= KH_THU_LOP_THAP_LAN) {
            s_lop_dem = 0;
            s_lop_tim = lop - 1;
            s_dang_do = true;
        }
        s_ra_cu = *ra;
        s_co_cu = true;
        return true;
    }
    if (s_dang_do && s_co_cu) {
        s_dang_do = false;                             /* lớp thận trọng hơn chưa qua được: giữ đường cũ */
        if (s_ra_cu.hep) {
            s_hep_ho = hep_cu;
            s_hep_s = hep_s_cu;
            s_hep_d = hep_d_cu;
        }
        s_lop_tim = lop + 1;
        *ra = s_ra_cu;
        return true;
    }
    s_dang_do = false;
    s_co_cu = false;
    s_lop_dem = 0;
    if (lop < 3) {
        s_lop_tim = lop + 1;
        ra->dang_thu = true;
    }
    return false;
}

/* Lách khe: bản đồ bế tắc nhưng ngay trước mũi vẫn trống. 4 ToF nón 25 độ không phân biệt
 * được khe hẹp với vật chắn khi còn cách xa (hai ToF trước luôn bắt mép hai bên khe), nên
 * xe bò chậm theo hướng đường dạy (e_huong = lệch hướng tới hướng cần đi), dùng hai ToF chéo
 * căn giữa khe và hai ToF trước nghiêng về phía trống hơn. Lớp an toàn vẫn phanh cứng nếu
 * sắp chạm. false: có vật ngay trước mũi, không phải khe. */
bool kh_lach_khe(const uint16_t tof_mm[4], float e_huong, float lech_cm, float *v, float *w)
{
    uint16_t tl = tof_mm[1], tp = tof_mm[2];
    uint16_t truoc = tl < tp ? tl : tp;

    if (truoc < KH_KHE_TRUOC_MM) {
        return false;
    }
    /* Khe quá hẹp (ToF chéo đã sát mép: còn dưới ~1,5 cm mỗi bên) hoặc đã ra gần hàng rào:
     * không chui vào, để bên gọi lùi / dừng chứ không được chạm. */
    if (tof_mm[0] < KH_KHE_CHEO_MIN_MM || tof_mm[3] < KH_KHE_CHEO_MIN_MM || fabsf(lech_cm) > KH_KHE_RAO_CM) {
        return false;
    }
    float wc = KH_KHE_K_HUONG * e_huong;
    float cl = (float)(tof_mm[0] < KH_KHE_BEN_MM ? tof_mm[0] : KH_KHE_BEN_MM);
    float cr = (float)(tof_mm[3] < KH_KHE_BEN_MM ? tof_mm[3] : KH_KHE_BEN_MM);
    wc += KH_KHE_K_BEN * (cl - cr);                   /* bên nào hẹp hơn thì tránh ra (+ = trái) */
    float fl = (float)(tl < KH_KHE_BEN_MM ? tl : KH_KHE_BEN_MM);
    float fr = (float)(tp < KH_KHE_BEN_MM ? tp : KH_KHE_BEN_MM);
    wc += KH_KHE_K_TRUOC * (fl - fr);                 /* phía trước bên nào trống hơn thì nghiêng sang */
    *w = wc > KH_KHE_W_TOI_DA ? KH_KHE_W_TOI_DA : (wc < -KH_KHE_W_TOI_DA ? -KH_KHE_W_TOI_DA : wc);
    *v = KH_V_KHE_CMS;
    return true;
}

/* Khe không lọt: đánh dấu CẤM vùng ngay trước mũi xe (rộng bằng thân xe, dài KH_CAM_DAI_CM)
 * để lần tìm sau phải chọn lối khác, kể cả khi ToF thấy khe vẫn hở. Tia ToF không xoá được
 * ô cấm. Mỗi lượt tối đa KH_CAM_TOI_DA lần, để xe không tự xây tường chắn hết đường.
 * false: đã cấm đủ số lần. */
bool kh_cam_truoc(ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe)
{
    if (bd->duong == NULL || bd->so_lan_cam >= KH_CAM_TOI_DA) {
        return false;
    }
    float c = cosf(vi_tri->th), sn = sinf(vi_tri->th);
    for (float u = XE_MUI_CM; u <= XE_MUI_CM + KH_CAM_DAI_CM + 0.01f; u += 0.5f * KH_O_CM) {
        for (float w = -XE_NUA_RONG_CM; w <= XE_NUA_RONG_CM + 0.01f; w += 0.5f * KH_O_CM) {
            float x = vi_tri->x + u * c - w * sn, y = vi_tri->y + u * sn + w * c, s;
            float dd = kh_lech(bd, x, y, s_xe, &s);
            int r = hang_cua(s), cc = cot_cua(dd);
            if (r >= 0 && r < (int)bd->so_hang && cc >= 0 && cc < KH_SO_COT) {
                bd->o[r][cc] |= KH_CAM;
            }
        }
    }
    /* Đường "vừa đủ" vừa chọn có chỗ hẹp nhất VÀ xe đang ở ngay trước chỗ đó (đã thử đi qua
     * mà không lọt): cấm luôn chỗ đó. Xe ở chỗ khác (ví dụ đang lách khe nơi khác) thì không:
     * thử ngày 23/11 trong mô phỏng, cấm nhầm như vậy chặn mất lối vòng duy nhất. */
    float s_xe_ra, d_xe_ra = kh_lech(bd, vi_tri->x, vi_tri->y, s_xe, &s_xe_ra);
    bool gan_hep = s_hep_ho < 1e8f && s_hep_s - s_xe_ra > -2.0f && s_hep_s - s_xe_ra < KH_CAM_GAN_CM &&
                   fabsf(s_hep_d - d_xe_ra) < KH_CAM_GAN_NGANG_CM;
    if (gan_hep) {
        for (float ds = -KH_O_CM; ds <= KH_O_CM + 0.01f; ds += KH_O_CM) {
            for (float dd = -XE_NUA_RONG_CM; dd <= XE_NUA_RONG_CM + 0.01f; dd += KH_O_CM) {
                int r = hang_cua(s_hep_s + ds), cc = cot_cua(s_hep_d + dd);
                if (r >= 0 && r < (int)bd->so_hang && cc >= 0 && cc < KH_SO_COT) {
                    bd->o[r][cc] |= KH_CAM;
                }
            }
        }
        s_hep_ho = 1e9f;
    }
    bd->so_lan_cam++;
    bd->da_doi = true;
    return true;
}

/* Lùi được không: xe không có cảm biến phía sau, nên xem bản đồ (đã ghi các vật xe vừa đi
 * ngang) trong vùng ngay sau đuôi và hai bên đuôi. Có ô vật hay ô cấm thì không lùi. Thử
 * ngày 23/11 trong mô phỏng: lùi mù khi đang nghiêng cạnh một khối vừa vượt, góc đuôi quệt. */
bool kh_lui_duoc(const ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe)
{
    float c = cosf(vi_tri->th), sn = sinf(vi_tri->th);

    if (bd->duong == NULL) {
        return true;
    }
    for (float u = -XE_DUOI_CM - KH_LUI_SAU_CM; u <= XE_MUI_CM * 0.5f; u += 0.5f * KH_O_CM) {
        for (float w = -XE_NUA_RONG_CM - KH_LUI_LE_CM; w <= XE_NUA_RONG_CM + KH_LUI_LE_CM + 0.01f; w += 0.5f * KH_O_CM) {
            float x = vi_tri->x + u * c - w * sn, y = vi_tri->y + u * sn + w * c, s;
            float dd = kh_lech(bd, x, y, s_xe, &s);
            int r = hang_cua(s), cc = cot_cua(dd);
            if (r < 0 || r >= (int)bd->so_hang || cc < 0 || cc >= KH_SO_COT) {
                continue;
            }
            if ((bd->o[r][cc] & (KH_LA_VAT | KH_CAM)) != 0U) {
                return false;
            }
        }
    }
    return true;
}

/* ================= Thoát khi bị bịt (kiểu Bug2) =================================== */
/* Thân xe ở tư thế (x, y, th), nới thêm le_cm, có đè ô vật / ô cấm nào trên bản đồ không. */
static bool than_trong(const ban_do_kh_t *bd, float x, float y, float th, float s_goi_y, float le_cm)
{
    float c = cosf(th), sn = sinf(th);
    float u0 = -XE_DUOI_CM - le_cm, u1 = XE_MUI_CM + le_cm, w0 = XE_NUA_RONG_CM + le_cm;

    for (float u = u0; u <= u1 + 0.01f; u += KH_O_CM) {
        for (int bien = -1; bien <= 1; bien += 2) {
            float w = (float)bien * w0;
            float px = x + u * c - w * sn, py = y + u * sn + w * c, s;
            float dd = kh_lech(bd, px, py, s_goi_y, &s);
            int r = hang_cua(s), cc = cot_cua(dd);
            if (r >= 0 && r < (int)bd->so_hang && cc >= 0 && cc < KH_SO_COT && (bd->o[r][cc] & (KH_LA_VAT | KH_CAM)) != 0U) {
                return false;
            }
        }
    }
    for (float w = -w0; w <= w0 + 0.01f; w += KH_O_CM) {
        for (int dau = 0; dau < 2; dau++) {
            float u = dau ? u1 : u0;
            float px = x + u * c - w * sn, py = y + u * sn + w * c, s;
            float dd = kh_lech(bd, px, py, s_goi_y, &s);
            int r = hang_cua(s), cc = cot_cua(dd);
            if (r >= 0 && r < (int)bd->so_hang && cc >= 0 && cc < KH_SO_COT && (bd->o[r][cc] & (KH_LA_VAT | KH_CAM)) != 0U) {
                return false;
            }
        }
    }
    return true;
}

/* Lệnh (v, w) có đưa thân xe đè lên vật đã biết trong KH_DOAN_S giây tới không. */
static bool lenh_an_toan(const ban_do_kh_t *bd, const vi_tri_t *vt, float s_xe, float v, float w)
{
    float x = vt->x, y = vt->y, th = vt->th;
    const float b = KH_DOAN_S / 3.0f;

    for (int i = 0; i < 3; i++) {
        x += v * cosf(th) * b;
        y += v * sinf(th) * b;
        th += w * b;
        if (!than_trong(bd, x, y, th, s_xe, KH_DOAN_LE_CM)) {
            return false;
        }
    }
    return true;
}

/* Men vật: thân xe không được thấy ở mọi phía (ToF chéo chỉ nhìn chéo ra trước), nên mỗi lệnh
 * được thử trước trên bản đồ; đè vật thì thử đi thẳng, xoay ngược, xoay xuôi, không được thì
 * đứng yên. Mô phỏng 23/11: không thử trước thì quẹo vào góc khối 7 lần. */
static void chon_lenh_an_toan(const ban_do_kh_t *bd, const vi_tri_t *vt, float s_xe, float *v, float *w)
{
    const float thu[4][2] = { { *v, *w }, { *v, 0.0f }, { 0.0f, -*w }, { 0.0f, *w } };

    for (int i = 0; i < 4; i++) {
        if ((thu[i][0] != 0.0f || thu[i][1] != 0.0f) && lenh_an_toan(bd, vt, s_xe, thu[i][0], thu[i][1])) {
            *v = thu[i][0];
            *w = thu[i][1];
            return;
        }
    }
    *v = 0.0f;
    *w = 0.0f;
}
static float goc_kep(float a, float m)
{
    return a > m ? m : (a < -m ? -m : a);
}

void kh_thoat_dat_lai(thoat_t *t)
{
    memset(t, 0, sizeof *t);
}

void kh_vet_ghi(thoat_t *t, float x, float y)
{
    if (t->vet_n > 0) {
        float dx = x - t->vx[t->vet_cuoi], dy = y - t->vy[t->vet_cuoi];
        if (dx * dx + dy * dy < KH_O_CM * KH_O_CM) {
            return;
        }
    }
    t->vet_cuoi = (t->vet_cuoi + 1) % KH_VET_N;
    t->vx[t->vet_cuoi] = x;
    t->vy[t->vet_cuoi] = y;
    t->vet_n = t->vet_n < KH_VET_N ? t->vet_n + 1 : KH_VET_N;
}

/* Phía có vật để men: ToF chéo bên nào gần hơn; không thấy gì thì men để vật bên phải. */
static int chon_tuong(const uint16_t tof_mm[4])
{
    return tof_mm[0] < tof_mm[3] ? 1 : -1;
}

void kh_thoat_bat_dau(thoat_t *t, float s_xe, const uint16_t tof_mm[4])
{
    t->s_cham = s_xe;
    t->t = 0.0f;
    t->da_lui = 0.0f;
    t->so_phia = 1;
    t->tuong = chon_tuong(tof_mm);
    t->vet_lui = t->vet_cuoi;
    t->pha = t->vet_n >= 2 ? THOAT_LUI_VET : THOAT_MEN;
}

pha_thoat_t kh_thoat_buoc(thoat_t *t, const ban_do_kh_t *bd, const vi_tri_t *vi_tri, float s_xe, float d_xe,
                          const uint16_t tof_mm[4], float dt, float *v, float *w)
{
    *v = 0.0f;
    *w = 0.0f;
    t->t += dt;
    switch (t->pha) {
    case THOAT_LUI_VET: {
        /* Lùi về điểm vệt phía sau; tới gần thì nhắm điểm trước nó nữa. */
        float tx = t->vx[t->vet_lui], ty = t->vy[t->vet_lui];
        float dx = tx - vi_tri->x, dy = ty - vi_tri->y, kc = sqrtf(dx * dx + dy * dy);
        if (kc < 1.5f) {
            int con = t->vet_n - 1;          /* số điểm còn phía sau tính từ điểm mới nhất */
            int da = (t->vet_cuoi - t->vet_lui + KH_VET_N) % KH_VET_N;
            if (da >= con) {
                t->pha = THOAT_MEN;          /* hết vệt */
                t->t = 0.0f;
                break;
            }
            t->vet_lui = (t->vet_lui - 1 + KH_VET_N) % KH_VET_N;
            break;
        }
        if (t->da_lui >= KH_THOAT_LUI_CM || t->t > KH_THOAT_LUI_CM / KH_THOAT_V_CMS + 3.0f ||
            !kh_lui_duoc(bd, vi_tri, s_xe)) {
            t->pha = THOAT_MEN;
            t->t = 0.0f;
            t->tuong = chon_tuong(tof_mm);
            break;
        }
        /* Đuôi xe hướng về điểm vệt: hướng cần có = hướng tới điểm + pi. */
        float can = atan2f(dy, dx) + 3.1415927f;
        float e = atan2f(sinf(can - vi_tri->th), cosf(can - vi_tri->th));
        *w = goc_kep(2.5f * e, 1.5f);
        *v = fabsf(e) < 0.6f ? -KH_THOAT_V_CMS : 0.0f;   /* lệch nhiều thì xoay tại chỗ trước */
        t->da_lui += fabsf(*v) * dt;
        break;
    }
    case THOAT_MEN: {
        /* Bug2: gặp lại đường dạy ở chỗ gần đích hơn chỗ bị chặn thì nhập lại. */
        if (fabsf(d_xe) < KH_THOAT_NHAP_CM && s_xe > t->s_cham + KH_THOAT_QUA_CM) {
            t->pha = THOAT_XONG;
            break;
        }
        /* Ra tới hàng rào hoặc men quá lâu: phía này không thoát, quay đầu thử phía kia. */
        if (fabsf(d_xe) > (float)KH_K_TOI_DA * KH_O_CM || t->t > 0.001f * (float)KH_THOAT_MEN_MS) {
            if (t->so_phia >= 2) {
                t->pha = THOAT_HET;
                break;
            }
            t->so_phia++;
            t->pha = THOAT_QUAY;
            t->t = 0.0f;
            t->th_quay = vi_tri->th + 3.1415927f;
            t->tuong = -t->tuong;
            break;
        }
        uint16_t cheo = t->tuong > 0 ? tof_mm[0] : tof_mm[3];
        uint16_t truoc = tof_mm[1] < tof_mm[2] ? tof_mm[1] : tof_mm[2];
        float tg = (float)t->tuong;
        if (truoc < KH_THOAT_TRUOC_MM) {
            *v = 0.0f;                       /* vật ngay trước mặt: xoay ra xa phía vật */
            *w = -tg * 1.2f;
        } else if (cheo > KH_THOAT_MAT_MM) {
            *v = KH_THOAT_V_CMS;             /* mất mép vật: vòng vào phía vật */
            *w = tg * 0.9f;
        } else {
            float e = (float)cheo - (float)KH_THOAT_CACH_MM;     /* xa quá thì quẹo vào */
            *v = KH_THOAT_V_CMS;
            *w = goc_kep(tg * KH_THOAT_K * e, 1.0f);
        }
        /* Không cho thân xe ra quá hàng rào: gần rào thì bẻ về phía đường dạy. */
        if (fabsf(d_xe) > (float)KH_K_TOI_DA * KH_O_CM - 2.0f) {
            float h_ve = duong_huong_tai(bd->duong, s_xe < 0.0f ? 0.0f : (s_xe > bd->dai_cm ? bd->dai_cm : s_xe)) -
                         (d_xe > 0.0f ? 0.6f : -0.6f);
            float e = atan2f(sinf(h_ve - vi_tri->th), cosf(h_ve - vi_tri->th));
            *w = goc_kep(2.0f * e, 1.2f);
        }
        chon_lenh_an_toan(bd, vi_tri, s_xe, v, w);
        break;
    }
    case THOAT_QUAY: {
        float e = atan2f(sinf(t->th_quay - vi_tri->th), cosf(t->th_quay - vi_tri->th));
        if (fabsf(e) < 0.15f || t->t > 4.0f) {
            t->pha = THOAT_MEN;
            t->t = 0.0f;
            break;
        }
        *w = e > 0.0f ? 1.5f : -1.5f;
        chon_lenh_an_toan(bd, vi_tri, s_xe, v, w);
        if (*v == 0.0f && *w == 0.0f) {
            t->pha = THOAT_MEN;              /* không xoay được tại chỗ: men tiếp phía mới */
            t->t = 0.0f;
        }
        break;
    }
    default:
        break;
    }
    return t->pha;
}
