/******************************************************************************
 * bam_duong.c - BÁM ĐƯỜNG: thuật toán chính Pure Pursuit
 * Mỗi 10 ms: tìm chỗ xe đang đứng trên đường, nhìn trước 7,5-12 cm, tính độ cong, chọn tốc độ.
 * Gộp từ các file gốc: control/pure_pursuit.c, control/vel_profile.c, navigation/golden_path.c, navigation/tof_ray.c
 ******************************************************************************/

#include <math.h>

#include "xe.h"

/* ===================================================================== */
/* Pure Pursuit (THUẬT TOÁN CHÍNH)  (file gốc: control/pure_pursuit.c) */
/* ===================================================================== */

#define TIM_PHIA_SAU_CM    12.0f   /* chừa chỗ để bắt lại đường sau khi bộ an toàn lùi xe */
#define TIM_PHIA_TRUOC_CM   25.0f
#define SAI_SO_VE_DICH_CM 1.0f
#define KAPPA_TOI_DA_1CM     2.0f    /* giới hạn an toàn: không bao giờ ra lệnh bán kính nhỏ hơn 0,5 cm */
#define V_SAN_CMS       10.0f   /* kẹp tốc độ: chậm hơn mức này thì vòng tốc độ bánh tự lo việc quay */

/* THUẬT TOÁN CHÍNH: tìm điểm nhắm phía trước trên đường, tính độ cong cần quẹo. */
void bam_duong_cap_nhat(bam_duong_t *pp, const vi_tri_t *vi_tri, float nhin_truoc_cm,
                         float v_cms, bam_duong_ra_t *ra)
{
    const duong_t *duong = pp->duong;
    float chieu_dai = duong_chieu_dai_cm(duong);
    float tx, ty;
    tham_so_t ps;

    tham_so_chup(&ps);

    pp->s = duong_chieu_xe(duong, vi_tri->x, vi_tri->y, pp->s - TIM_PHIA_SAU_CM, pp->s + TIM_PHIA_TRUOC_CM, &ra->lech_ngang);

    /* Lệch ngang có dấu (cm, + = xe nằm bên trái đường), tính từ tiếp tuyến của đường tại
     * điểm chiếu. */
    float px, py;
    duong_diem_tai(duong, pp->s, &px, &py);
    float goc_duong = duong_huong_tai(duong, pp->s);
    float sai_so_co_dau = -(vi_tri->x - px) * sinf(goc_duong) + (vi_tri->y - py) * cosf(goc_duong);
    ra->lech_ngang_co_dau = sai_so_co_dau;
    ra->lech_ngang = fabsf(sai_so_co_dau);

    /* Điểm nhìn trước; nếu đã qua cuối đường thì tiếp tục nhắm theo tiếp tuyến cuối, để xe
     * chạy thẳng qua đích chứ không bẻ cong. */
    float s_muc_tieu = pp->s + nhin_truoc_cm;
    if (s_muc_tieu <= chieu_dai) {
        duong_diem_tai(duong, s_muc_tieu, &tx, &ty);
    } else {
        float th = duong_huong_tai(duong, chieu_dai);
        duong_diem_tai(duong, chieu_dai, &tx, &ty);
        tx += (s_muc_tieu - chieu_dai) * cosf(th);
        ty += (s_muc_tieu - chieu_dai) * sinf(th);
    }

    float dx = tx - vi_tri->x, dy = ty - vi_tri->y;
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    float xl = c * dx + s * dy;
    float yl = -s * dx + c * dy;
    float d2 = xl * xl + yl * yl;

    /* Bù lệch ngang: kéo điểm nhắm về phía đường một đoạn XTEK * e. Khi xe văng rộng ra
     * khỏi khúc cua nhanh, xe nằm ngoài đường, e đẩy điểm nhắm vào trong nên xe cắt vào
     * lại. Trên đoạn thẳng, việc này tương đương thu ngắn tầm nhìn trước sqrt(1 + XTEK)
     * lần. XTEK = 0 là Pure Pursuit thuần. Nếu có NaN thì nó lan vào d2, trượt phép thử d2
     * > 1 và cho độ cong bằng 0. */
    float kappa = 0.0f;
    if (d2 > 1.0f) {
        kappa = 2.0f * (yl - ps.lech_ngang_k * sai_so_co_dau) / d2;
    }

    /* Giới hạn gia tốc ngang: độ cong ra lệnh không bao giờ đòi hơn a_lat = v^2 * kappa ở
     * tốc độ hiện tại, để việc lái nằm trong khả năng bám của lốp và vòng tốc độ bánh. */
    float v_tham_chieu = v_cms > V_SAN_CMS ? v_cms : V_SAN_CMS;
    float k_max = KAPPA_TOI_DA_1CM;
    if (ps.gia_toc_ngang_cms2 > 1.0f) {
        float k_ngang = ps.gia_toc_ngang_cms2 / (v_tham_chieu * v_tham_chieu);

        if (k_ngang < k_max) {
            k_max = k_ngang;
        }
    }
    if (!(kappa == kappa)) {
        kappa = 0.0f;
    } else if (kappa > k_max) {
        kappa = k_max;
    } else if (kappa < -k_max) {
        kappa = -k_max;
    }

    ra->do_cong = kappa;
    ra->sai_huong = atan2f(yl, xl);
    ra->s = pp->s;
    ra->quang_con_lai = chieu_dai - pp->s;
    ra->xong = ra->quang_con_lai <= SAI_SO_VE_DICH_CM;
}

/* ===================================================================== */
/* Hồ sơ tốc độ (tăng / giảm tốc, chậm ở khúc cua)  (file gốc: control/vel_profile.c) */
/* ===================================================================== */

#define TAM_NHIN_CM 45.0f

/* Tốc độ tối đa cho phép ở vị trí này (chậm lại trước khúc cua và cuối đường). */
float ho_so_toc_do_gioi_han(const duong_t *duong, float s_cm, float v_chay, float giam_toc,
                        float gia_toc_ngang_cms2)
{
    if (duong == NULL || duong->buoc_mm == 0U) {
        return v_chay;
    }
    if (!(gia_toc_ngang_cms2 > 0.0f)) {
        gia_toc_ngang_cms2 = 0.0f;                   /* đầu vào NaN thì bỏ số hạng này */
    }
    float buoc = (float)duong->buoc_mm * 0.1f;
    if (buoc < 0.1f) {
        buoc = 0.1f;
    }
    float chieu_dai = duong_chieu_dai_cm(duong);
    float v = v_chay;

    for (float d = 0.0f; d <= TAM_NHIN_CM && s_cm + d <= chieu_dai; d += buoc) {
        float v_diem = duong_toc_do_max_tai(duong, s_cm + d, gia_toc_ngang_cms2);
        float tam_voi = sqrtf(v_diem * v_diem + 2.0f * giam_toc * d);
        if (tam_voi < v) {
            v = tam_voi;
        }
    }
    /* Về tới cuối đường ở tốc độ bò, không bao giờ dừng trước đích. */
    float quang_con_lai = chieu_dai - s_cm;
    if (quang_con_lai < 0.0f) {
        quang_con_lai = 0.0f;
    }
    float dung_lai = sqrtf(TOC_DO_TOI_THIEU_CMS * TOC_DO_TOI_THIEU_CMS + 2.0f * giam_toc * quang_con_lai);
    if (dung_lai < v) {
        v = dung_lai;
    }
    return v;
}

/* Tăng / giảm tốc độ từ từ theo gia tốc cho phép. */
float ho_so_toc_do_tang_dan(float v_hien_thoi, float v_muc_tieu, float gia_toc, float giam_toc, float dt)
{
    if (v_muc_tieu > v_hien_thoi) {
        v_hien_thoi += gia_toc * dt;
        return v_hien_thoi > v_muc_tieu ? v_muc_tieu : v_hien_thoi;
    }
    v_hien_thoi -= giam_toc * dt;
    return v_hien_thoi < v_muc_tieu ? v_muc_tieu : v_hien_thoi;
}

/* ===================================================================== */
/* Tra cứu điểm, hướng, độ cong trên đường  (file gốc: navigation/golden_path.c) */
/* ===================================================================== */

/* Chiều dài một đường đi (cm). */
float duong_chieu_dai_cm(const duong_t *duong) { return (float)(duong->n - 1U) * (float)duong->buoc_mm * 0.1f; }

/* Chỉ số đoạn và phần lẻ ứng với một quãng đường, kẹp trong phạm vi đường. */
static uint16_t dinh_vi(const duong_t *duong, float s_cm, float *phan_le)
{
    float f = s_cm * 10.0f / (float)duong->buoc_mm;

    if (f <= 0.0f) {
        *phan_le = 0.0f;
        return 0;
    }
    if (f >= (float)(duong->n - 1U)) {
        *phan_le = 1.0f;
        return (uint16_t)(duong->n - 2U);
    }
    uint16_t i = (uint16_t)f;
    *phan_le = f - (float)i;
    return i;
}

/* Toạ độ điểm trên đường ở quãng đường s. */
void duong_diem_tai(const duong_t *duong, float s_cm, float *x_cm, float *y_cm)
{
    float t;
    uint16_t i = dinh_vi(duong, s_cm, &t);
    const diem_duong_t *a = &duong->diem[i], *b = &duong->diem[i + 1U];

    *x_cm = 0.1f * ((float)a->x_mm + t * (float)(b->x_mm - a->x_mm));
    *y_cm = 0.1f * ((float)a->y_mm + t * (float)(b->y_mm - a->y_mm));
}

/* Hướng của đường ở quãng đường s. */
float duong_huong_tai(const duong_t *duong, float s_cm)
{
    float t;
    uint16_t i = dinh_vi(duong, s_cm, &t);
    const diem_duong_t *a = &duong->diem[i], *b = &duong->diem[i + 1U];

    return atan2f((float)(b->y_mm - a->y_mm), (float)(b->x_mm - a->x_mm));
}

/* Độ cong của đường tròn đi qua ba điểm liên tiếp trong bảng, đơn vị 1/cm. Với cung
 * 8,5 cm lấy mẫu mỗi 2 cm, cách này đọc lại bán kính thật sai dưới 1 %; đoạn thẳng cho
 * ~0. */
/* Độ cong của đường tại điểm thứ i. */
float duong_do_cong_tai(const duong_t *duong, uint16_t i)
{
    float v1x, v1y, v2x, v2y, tich_cheo, mau_so;

    if (duong == NULL || duong->diem == NULL || duong->n < 3U) {
        return 0.0f;
    }
    if (i < 1U) {
        i = 1U;
    }
    if (i > duong->n - 2U) {
        i = (uint16_t)(duong->n - 2U);
    }
    v1x = 0.1f * (float)(duong->diem[i].x_mm - duong->diem[i - 1U].x_mm);
    v1y = 0.1f * (float)(duong->diem[i].y_mm - duong->diem[i - 1U].y_mm);
    v2x = 0.1f * (float)(duong->diem[i + 1U].x_mm - duong->diem[i].x_mm);
    v2y = 0.1f * (float)(duong->diem[i + 1U].y_mm - duong->diem[i].y_mm);

    tich_cheo = v1x * v2y - v1y * v2x;
    mau_so = sqrtf(v1x * v1x + v1y * v1y) * sqrtf(v2x * v2x + v2y * v2y) *
          sqrtf((v1x + v2x) * (v1x + v2x) + (v1y + v2y) * (v1y + v2y));
    if (mau_so < 1e-6f) {
        return 0.0f;
    }
    return 2.0f * tich_cheo / mau_so;
}

/* Tốc độ tối đa tại quãng đường s theo độ cong. */
float duong_toc_do_max_tai(const duong_t *duong, float s_cm, float gia_toc_ngang_cms2)
{
    float t;
    uint16_t i = dinh_vi(duong, s_cm, &t);
    uint8_t a = duong->toc_do_max_cms[i], b = duong->toc_do_max_cms[i + 1U];
    float toc_do_max = (float)(a < b ? a : b);

    if (gia_toc_ngang_cms2 > 1.0f) {
        /* Bảng lưu toạ độ nguyên theo mm nên một đường tròn ba điểm đọc khá nhiễu (bán kính
         * +/- 20 % ở bước 2 cm). Lấy giá trị thận trọng nhất trong ba mẫu: giới hạn có thể
         * thấp hơn thật ~10 %, nhưng không bao giờ cao hơn đáng kể. */
        float k = fabsf(duong_do_cong_tai(duong, i));
        float k_truoc = fabsf(duong_do_cong_tai(duong, i > 0U ? (uint16_t)(i - 1U) : 0U));   /* tràn uint16 sẽ đọc nhầm cuối đường */
        float k_tiep = fabsf(duong_do_cong_tai(duong, i + 1U));

        if (k_truoc > k) {
            k = k_truoc;
        }
        if (k_tiep > k) {
            k = k_tiep;
        }
        if (k > 1e-4f) {
            float v_ngang = sqrtf(gia_toc_ngang_cms2 / k);

            if (v_ngang < toc_do_max) {
                toc_do_max = v_ngang;
            }
        }
    }
    return toc_do_max;
}

/* Hướng chạy của làn đường ở vạch chia phần (dùng khi đặt lại xe). */
float duong_huong_lan(float x_cm, float y_cm)
{
    if (x_cm < 60.0f) {
        return y_cm <= 60.0f ? 1.5707963f : atan2f(y_cm - 60.0f, x_cm - 60.0f) - 1.5707963f;
    }
    if (x_cm <= 120.0f) {
        return 0.0f;
    }
    return y_cm <= 60.0f ? -1.5707963f : atan2f(y_cm - 60.0f, x_cm - 120.0f) - 1.5707963f;
}

/* Tìm điểm trên đường gần xe nhất (trả quãng đường s và khoảng lệch). */
float duong_chieu_xe(const duong_t *duong, float x_cm, float y_cm, float s_tu, float s_den, float *kc_cm)
{
    float buoc = (float)duong->buoc_mm * 0.1f;
    float t;
    uint16_t i0 = dinh_vi(duong, s_tu, &t);
    uint16_t i1 = dinh_vi(duong, s_den, &t);
    float kc2_nho_nhat = 1e12f, s_tot_nhat = (float)i0 * buoc;

    for (uint16_t i = i0; i <= i1; i++) {
        float ax = 0.1f * (float)duong->diem[i].x_mm, ay = 0.1f * (float)duong->diem[i].y_mm;
        float ex = 0.1f * (float)duong->diem[i + 1U].x_mm - ax, ey = 0.1f * (float)duong->diem[i + 1U].y_mm - ay;
        float l2 = ex * ex + ey * ey;
        float u = l2 > 1e-6f ? ((x_cm - ax) * ex + (y_cm - ay) * ey) / l2 : 0.0f;

        if (u < 0.0f) {
            u = 0.0f;
        } else if (u > 1.0f) {
            u = 1.0f;
        }
        float dx = x_cm - (ax + u * ex), dy = y_cm - (ay + u * ey);
        float d2 = dx * dx + dy * dy;
        if (d2 < kc2_nho_nhat) {
            kc2_nho_nhat = d2;
            s_tot_nhat = ((float)i + u) * buoc;
        }
    }
    if (kc_cm) {
        *kc_cm = sqrtf(kc2_nho_nhat);
    }
    return s_tot_nhat;
}

/* ===================================================================== */
/* Hình học tia ToF, so với 17 khối đã biết  (file gốc: navigation/tof_ray.c) */
/* ===================================================================== */

#define KHOI_NUA_CM     5.0f
#define KHOI_CHEO_CM     7.1f
#define NON_DU_RAD   0.35f    /* CHỈNH: độ trôi hướng + mép nón mềm */

static const float k_gan_x[SO_TOF] = TOF_GAN_X_CM;
static const float k_gan_y[SO_TOF] = TOF_GAN_Y_CM;
static const float k_goc_gan[SO_TOF] = TOF_GOC_GAN_RAD;

/* Điểm chạm đó có trùng một trong 17 khối đã biết không. */
bool tia_tof_cham_khoi_co_dinh(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    float px = vi_tri->x + c * k_gan_x[cam_bien] - s * k_gan_y[cam_bien];
    float py = vi_tri->y + s * k_gan_x[cam_bien] + c * k_gan_y[cam_bien];
    float a = vi_tri->th + k_goc_gan[cam_bien];
    float dx = cosf(a), dy = sinf(a);
    float r = 0.1f * (float)khoang_cach_mm;

    for (uint8_t i = 0; i < g_so_khoi_co_dinh; i++) {
        float vx = 0.1f * (float)g_khoi_co_dinh[i].x_mm - px, vy = 0.1f * (float)g_khoi_co_dinh[i].y_mm - py;
        float doc_theo = vx * dx + vy * dy, theo_ngang = vx * dy - vy * dx;

        if (doc_theo <= 0.0f) {
            continue;                        /* nằm sau cảm biến */
        }
        /* Điểm gần nhất của khối, và khối trông rộng bao nhiêu từ chỗ này. */
        float ex = fabsf(vx) - KHOI_NUA_CM, ey = fabsf(vy) - KHOI_NUA_CM;
        float gan_nhat = sqrtf((ex > 0.0f ? ex * ex : 0.0f) + (ey > 0.0f ? ey * ey : 0.0f));
        float nua_be_rong = atan2f(KHOI_CHEO_CM, sqrtf(vx * vx + vy * vy));

        /* ponytail: chừa 3 cm phía gần để nuốt sai số +-2 cm của khối mà không che mất khối
         * ngẫu nhiên 10 cm nằm sát bên */
        if (fabsf(atan2f(theo_ngang, doc_theo)) <= TOF_NUA_GOC_NHIN_RAD + nua_be_rong + NON_DU_RAD &&
            r >= gan_nhat - 3.0f && r <= gan_nhat + KHOI_CHEO_CM + TOF_SAI_SO_KHOI_CM) {
            return true;
        }
    }
    return false;
}

/* Toạ độ điểm mà tia ToF chạm vào vật. */
void tia_tof_cham(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float *x_cm, float *y_cm)
{
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    float a = vi_tri->th + k_goc_gan[cam_bien];
    float r = 0.1f * (float)khoang_cach_mm;

    *x_cm = vi_tri->x + c * k_gan_x[cam_bien] - s * k_gan_y[cam_bien] + r * cosf(a);
    *y_cm = vi_tri->y + s * k_gan_x[cam_bien] + c * k_gan_y[cam_bien] + r * sinf(a);
}

/* ---- định vị lại bằng tường ------------------------------------------------ */
#define TOF_SIN_CHEO 0.64278761f     /* sin 40 độ: hai ToF chéo nghiêng +-40 độ, xem TOF_GOC_GAN_RAD */

/* Dùng 2 ToF chéo đo vật hai bên để kéo vị trí xe về giữa hành lang. */
bool tof_canh_tuong_buoc(const tia_tof_t *tia, vi_tri_t *vi_tri_vao_ra, float dt)
{
    if (tia == NULL || vi_tri_vao_ra == NULL || !(dt > 0.0f) || dt > 0.1f) {
        return false;
    }
    if (!(tia->omega_rads == tia->omega_rads) || fabsf(tia->omega_rads) > TOF_CANH_LAI_OMEGA_TOI_DA) {
        return false;                    /* đang quay: tia quét ngang, hình học không còn đúng */
    }
    if (tia->d_trai_mm == TOF_NGOAI_TAM || tia->d_phai_mm == TOF_NGOAI_TAM) {
        return false;                    /* một bên trống: không có hành lang */
    }

    /* Khoảng cách theo tia xiên -> khoảng hở vuông góc tới tường. */
    float diem_trai = (float)tia->d_trai_mm * TOF_SIN_CHEO;
    float diem_phai = (float)tia->d_phai_mm * TOF_SIN_CHEO;
    if (diem_trai < (float)TOF_TUONG_TOI_THIEU_MM || diem_trai > (float)TOF_TUONG_TOI_DA_MM ||
        diem_phai < (float)TOF_TUONG_TOI_THIEU_MM || diem_phai > (float)TOF_TUONG_TOI_DA_MM) {
        return false;                    /* nằm ngoài cửa sổ hành lang */
    }

    /* Độ lệch ngang so với giữa hành lang, + = xe lệch trái. Khi hai tia đều nghiêng 45 độ
     * so với tường song song hướng đi, (d_phai - d_trai)/2 là nửa hiệu khoảng cách xiên;
     * hai cảm biến gắn không đối xứng (trái +38,6 mm, phải -30,0 mm so với trục bánh) nên
     * xe ở giữa vẫn không đọc 0, phần chênh được bù ở đây. */
    float sai_so_y = 0.05f * ((float)tia->d_phai_mm - (float)tia->d_trai_mm);   /* cm */
    float do_lech = TOF_SIN_CHEO * sai_so_y - 0.5f * (k_gan_y[TOF_CHEO_TRAI] + k_gan_y[TOF_CHEO_PHAI]);

    float d_ngang = TOF_CANH_LAI_HE_SO * do_lech * dt;
    if (d_ngang > TOF_CANH_LAI_BUOC_TOI_DA_CM) {
        d_ngang = TOF_CANH_LAI_BUOC_TOI_DA_CM;
    } else if (d_ngang < -TOF_CANH_LAI_BUOC_TOI_DA_CM) {
        d_ngang = -TOF_CANH_LAI_BUOC_TOI_DA_CM;
    }

    /* Đẩy nhẹ theo trục ngang của xe, không theo trục của sân. */
    float c = cosf(vi_tri_vao_ra->th), s = sinf(vi_tri_vao_ra->th);
    vi_tri_vao_ra->x -= d_ngang * s;
    vi_tri_vao_ra->y += d_ngang * c;
    return true;
}
