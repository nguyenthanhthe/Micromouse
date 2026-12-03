/******************************************************************************
 * bam_duong.c - BÁM ĐƯỜNG: thuật toán chính Pure Pursuit
 * Mỗi 10 ms: tìm chỗ xe đang đứng trên đường, nhìn trước 7,5-12 cm, tính độ cong, chọn tốc độ.
 * Gộp từ các file gốc: control/pure_pursuit.c, control/vel_profile.c, navigation/golden_path.c, navigation/tof_ray.c
 ******************************************************************************/

#include <math.h>
#include <string.h>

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
static float s_v_banh_toi_da = 0.0f;            /* 01/12 thi: > 0: tốc độ tối đa của bánh ngoài ở khúc cua (Lượt 1) */

void duong_dat_v_banh_toi_da(float v_cms)
{
    s_v_banh_toi_da = v_cms;
}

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

            if (s_v_banh_toi_da > 0.0f) {           /* bánh ngoài = v (1 + k vết/2) không vượt trần */
                float v_banh = s_v_banh_toi_da / (1.0f + k * (VET_BANH_CM * 0.5f));
                v_ngang = v_banh < v_ngang ? v_banh : v_ngang;
            }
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

/* Tia (px, py) hướng (dx, dy) chạm khối tâm (cx, cy) ở khoảng cách nào; < 0: không chạm. */
static float tia_cham_khoi(float px, float py, float dx, float dy, float cx, float cy)
{
    float tmin = 0.0f, tmax = 1e9f;
    const float p[2] = { px, py }, d[2] = { dx, dy };
    const float lo[2] = { cx - KHOI_NUA_CM, cy - KHOI_NUA_CM }, hi[2] = { cx + KHOI_NUA_CM, cy + KHOI_NUA_CM };

    for (int k = 0; k < 2; k++) {
        if (fabsf(d[k]) < 1e-6f) {
            if (p[k] < lo[k] || p[k] > hi[k]) {
                return -1.0f;
            }
        } else {
            float t1 = (lo[k] - p[k]) / d[k], t2 = (hi[k] - p[k]) / d[k];
            if (t1 > t2) {
                float t = t1;
                t1 = t2;
                t2 = t;
            }
            tmin = t1 > tmin ? t1 : tmin;
            tmax = t2 < tmax ? t2 : tmax;
            if (tmin > tmax) {
                return -1.0f;
            }
        }
    }
    return tmin;
}

float tof_du_kien_cm(const vi_tri_t *vi_tri, uint8_t cam_bien, float tam_cm)
{
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    float px = vi_tri->x + c * k_gan_x[cam_bien] - s * k_gan_y[cam_bien];
    float py = vi_tri->y + s * k_gan_x[cam_bien] + c * k_gan_y[cam_bien];
    float gan = tam_cm + 1.0f;

    for (int f = -4; f <= 4; f++) {                    /* 9 tia trải đều trong nón */
        float a = vi_tri->th + k_goc_gan[cam_bien] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
        float dx = cosf(a), dy = sinf(a);
        for (uint8_t i = 0; i < g_so_khoi_co_dinh; i++) {
            float cx = 0.1f * (float)g_khoi_co_dinh[i].x_mm, cy = 0.1f * (float)g_khoi_co_dinh[i].y_mm;
            float vx = cx - px, vy = cy - py;
            if (vx * vx + vy * vy > (tam_cm + KHOI_CHEO_CM) * (tam_cm + KHOI_CHEO_CM)) {
                continue;
            }
            float r = tia_cham_khoi(px, py, dx, dy, cx, cy);
            if (r >= 0.0f && r < gan) {
                gan = r;
            }
        }
    }
    return gan;
}

bool tof_sua_theo_khoi(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float lech_toi_da_cm,
                       float buoc_toi_da_cm, float *d_ngang_cm, float *d_doc_cm, float *d_goc_rad)
{
    const float h = 0.5f;
    float r = 0.1f * (float)khoang_cach_mm, tam = r + 2.0f * lech_toi_da_cm;

    *d_ngang_cm = *d_doc_cm = 0.0f;
    if (d_goc_rad != NULL) {
        *d_goc_rad = 0.0f;
    }
    if (khoang_cach_mm > SK_TOI_DA_MM || khoang_cach_mm < 20U || cam_bien >= SO_TOF) {
        return false;
    }
    float r0 = tof_du_kien_cm(vi_tri, cam_bien, tam);
    if (r0 > tam || fabsf(r - r0) > lech_toi_da_cm) {
        return false;                                  /* không phải khối đã biết (vật khác, hoặc lệch quá) */
    }
    /* Đạo hàm số đo theo dời ngang / dọc của xe (đo bằng chính mô hình nón): một số đo chỉ
     * cho biết lệch theo hướng mà nó nhạy, nên chỉ sửa theo hướng đó (bình phương nhỏ nhất). */
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    vi_tri_t p = *vi_tri;
    p.x -= h * s;
    p.y += h * c;
    float g_ngang = (tof_du_kien_cm(&p, cam_bien, tam + 1.0f) - r0) / h;
    p = *vi_tri;
    p.x += h * c;
    p.y += h * s;
    float g_doc = (tof_du_kien_cm(&p, cam_bien, tam + 1.0f) - r0) / h;
    float g2 = g_ngang * g_ngang + g_doc * g_doc;
    if (g2 < 0.09f || g2 > 25.0f) {
        return false;                                  /* số đo không nhạy, hoặc nhảy mép khối */
    }
    /* 29/11: độ nhạy theo góc, đổi ra cm bằng cánh tay SK_GOC_TAY_CM (1 cm ~ 1/SK_GOC_TAY_CM rad), để một bước
     * chia phần sai lệch cho ngang / dọc / góc theo đúng độ nhạy (số đo xa nhạy góc, số đo gần nhạy vị trí). */
    float g_goc = 0.0f;
    if (d_goc_rad != NULL) {
        p = *vi_tri;
        p.th += SK_GOC_H_RAD;
        g_goc = (tof_du_kien_cm(&p, cam_bien, tam + 1.0f) - r0) / SK_GOC_H_RAD / SK_GOC_TAY_CM;
        if (fabsf(g_goc) > 5.0f) {
            g_goc = 0.0f;                              /* nhảy mép khối khi xoay: không dùng cho góc */
        }
        g2 += g_goc * g_goc;
    }
    float k = SK_HE_SO * (r - r0) / g2;
    float dn = k * g_ngang, dd = k * g_doc, dg = k * g_goc, buoc = sqrtf(dn * dn + dd * dd + dg * dg);
    if (buoc > buoc_toi_da_cm) {
        dn *= buoc_toi_da_cm / buoc;
        dd *= buoc_toi_da_cm / buoc;
        dg *= buoc_toi_da_cm / buoc;
    }
    *d_ngang_cm = dn;
    *d_doc_cm = dd;
    if (d_goc_rad != NULL) {
        *d_goc_rad = dg / SK_GOC_TAY_CM;
    }
    return true;
}

void vn_dat_lai(vat_ngau_t *vn)
{
    memset(vn, 0, sizeof *vn);
}

void mau_tof_xoa(mau_tof_t *m)
{
    memset(m, 0, sizeof *m);
}

void mau_tof_ghi(mau_tof_t *m, float s_cm, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    int i = (int)(s_cm / MTL_O_CM);
    if (cam_bien >= SO_TOF || i < 0 || i >= MTL_SO_O) {
        return;
    }
    uint16_t v = khoang_cach_mm != 0U ? khoang_cach_mm : 1U;   /* 0 dành cho "chưa ghi" */
    if (m->mm[i][cam_bien] == 0U || v < m->mm[i][cam_bien]) {
        m->mm[i][cam_bien] = v;
    }
}

uint16_t mau_tof_so_o(const mau_tof_t *m)
{
    uint16_t n = 0U;
    for (int i = 0; i < MTL_SO_O; i++) {
        bool du = true;
        for (int k = 0; k < SO_TOF; k++) {
            du = du && m->mm[i][k] != 0U;
        }
        n = (uint16_t)(n + (du ? 1U : 0U));
    }
    return n;
}

uint32_t mau_tof_crc(const mau_tof_t *m)
{
    const uint8_t *b = (const uint8_t *)m->mm;
    uint32_t h = 2166136261U;                          /* FNV-1a 32 bit */
    for (uint32_t i = 0U; i < (uint32_t)sizeof m->mm; i++) {
        h = (h ^ b[i]) * 16777619U;
    }
    return h;
}

uint16_t mau_tof_lay(const mau_tof_t *m, float s_cm, uint8_t cam_bien)
{
    int i0 = (int)(s_cm / MTL_O_CM);
    uint16_t nho = 0U;
    if (cam_bien >= SO_TOF) {
        return 0U;
    }
    for (int i = i0 - MTL_CUA_SO; i <= i0 + MTL_CUA_SO; i++) {
        if (i >= 0 && i < MTL_SO_O && m->mm[i][cam_bien] != 0U && (nho == 0U || m->mm[i][cam_bien] < nho)) {
            nho = m->mm[i][cam_bien];
        }
    }
    return nho;
}

/* Số đo dự kiến (cm, gần nhất trong nón) tới MỘT khối tâm (cx, cy); > tam_cm: không thấy. */
static float du_kien_mot_khoi(const vi_tri_t *vi_tri, uint8_t cam_bien, float cx, float cy, float tam_cm)
{
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    float px = vi_tri->x + c * k_gan_x[cam_bien] - s * k_gan_y[cam_bien];
    float py = vi_tri->y + s * k_gan_x[cam_bien] + c * k_gan_y[cam_bien];
    float gan = tam_cm + 1.0f;

    for (int f = -4; f <= 4; f++) {
        float a = vi_tri->th + k_goc_gan[cam_bien] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
        float r = tia_cham_khoi(px, py, cosf(a), sinf(a), cx, cy);
        if (r >= 0.0f && r < gan) {
            gan = r;
        }
    }
    return gan;
}

bool vn_nap(vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float goc_x_cm, float goc_y_cm,
            const duong_t *duong, float s_xe, const mau_tof_t *mau)
{
    const float tam = 0.1f * (float)VN_TAM_MM;
    bool la = false;

    if (cam_bien >= SO_TOF) {
        return false;
    }
    /* 28/11: thử so chặt với số đo dự kiến (nón) tới khối cố định: xe đặt lệch 2 cm thì nhận nhầm khối cố
     * định thành khối ngẫu nhiên (mô phỏng: 33-49 lượt dừng), nên giữ cách so có dư sai số. */
    if (khoang_cach_mm <= VN_TAM_MM && khoang_cach_mm >= 20U && !tia_tof_cham_khoi_co_dinh(vi_tri, cam_bien, khoang_cach_mm)) {
        float hx, hy;
        tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
        /* Chỉ trong cột phải trên sân: ToF nhìn ngang thấy cả đồ ngoài sân (tường, bàn, người). */
        la = vn_trong_vung(hx + goc_x_cm, hy + goc_y_cm);   /* 01/12: chỉ các ô làn trái cột phải */
        /* 29/11, như nhóm Tuấn: chỉ là vật lạ khi số đo NGẮN HƠN HẲN số đo dự kiến tới 17 khối (xe thật lệch
         * 2-3 cm đã nhận khối (125, 85) và một chỗ trống cạnh (145, 45) thành khối ngẫu nhiên rồi kẹt), và
         * điểm chạm nằm sát đường xe sắp đi (vật xa đường không cần né). */
        if (la) {
            /* Có mẫu Lượt 1 ở chỗ này: so với mẫu (ngắn hơn hẳn mới là vật mới); không thì so với map. */
            uint16_t r_mau = (mau != NULL && mau->co) ? mau_tof_lay(mau, s_xe, cam_bien) : 0U;
            if (r_mau != 0U) {
                float r = r_mau < 0xFFFFU ? 0.1f * (float)r_mau : VN_DU_KIEN_XA_CM;
                la = 0.1f * (float)khoang_cach_mm < r - VN_MAU_NGAN_HON_CM;
            } else {
                float r0 = tof_du_kien_cm(vi_tri, cam_bien, VN_DU_KIEN_XA_CM);
                la = 0.1f * (float)khoang_cach_mm < r0 - (VN_NGAN_HON_CM + VN_NGAN_HON_TL * r0);
            }
        }
        if (la && duong != NULL) {
            float kc = 0.0f;
            (void)duong_chieu_xe(duong, hx, hy, s_xe > VN_SAU_XE_CM ? s_xe - VN_SAU_XE_CM : 0.0f, duong_chieu_dai_cm(duong), &kc);
            la = kc <= VN_GAN_DUONG_CM;
        }
        if (la && !vn->dang_gom) {
            /* Thấy lần đầu: lưới vị trí thử quanh điểm chạm trên tia giữa, lùi nửa khối. */
            float a = vi_tri->th + k_goc_gan[cam_bien];
            vn->x0 = hx + KHOI_NUA_CM * cosf(a);
            vn->y0 = hy + KHOI_NUA_CM * sinf(a);
            memset(vn->loi, 0, sizeof vn->loi);
            vn->n = vn->n_cham = 0U;
            vn->dang_gom = true;
        }
    }
    if (!vn->dang_gom) {
        return false;
    }
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    float px = vi_tri->x + c * k_gan_x[cam_bien] - s * k_gan_y[cam_bien];
    float py = vi_tri->y + s * k_gan_x[cam_bien] + c * k_gan_y[cam_bien];
    if ((px - vn->x0) * (px - vn->x0) + (py - vn->y0) * (py - vn->y0) > VN_GOM_CM * VN_GOM_CM) {
        return false;
    }
    /* Số đo thật (cm, "không thấy" = tầm), số đo dự kiến của 17 khối cố định: tính một lần. */
    bool khong_thay = khoang_cach_mm >= 2000U;
    float m = khoang_cach_mm < VN_TAM_MM ? 0.1f * (float)khoang_cach_mm : tam;
    float r_co_dinh = tof_du_kien_cm(vi_tri, cam_bien, tam);
    /* Số đo gần đáng tin hơn (nón hẹp hơn): ở 60 cm chỉ bằng 1/3 số đo ở 20 cm.
     * Bề mặt đen/bạc nghiêng thỉnh thoảng rớt tia (65535): giảm trọng số mẫu mất tín hiệu để không xoá khối thật. */
    float trong_so = 20.0f / (m > 20.0f ? m : 20.0f);
    if (khong_thay) {
        trong_so *= 0.35f;
    }
    /* Tính sẵn 9 tia nón 1 lần thay vì 121 lần lượng giác trong vòng lặp (~20x nhanh hơn trên STM32). */
    float rdx[9], rdy[9];
    for (int f = -4; f <= 4; f++) {
        float a = vi_tri->th + k_goc_gan[cam_bien] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
        rdx[f + 4] = cosf(a);
        rdy[f + 4] = sinf(a);
    }
    int tot = 0;
    for (int i = 0; i < VN_UV_N * VN_UV_N; i++) {
        float cx = vn->x0 + VN_UV_BUOC_CM * (float)(i % VN_UV_N - VN_UV_N / 2);
        float cy = vn->y0 + VN_UV_BUOC_CM * (float)(i / VN_UV_N - VN_UV_N / 2);
        float p = tam + 1.0f;
        for (int f = 0; f < 9; f++) {
            float r = tia_cham_khoi(px, py, rdx[f], rdy[f], cx, cy);
            if (r >= 0.0f && r < p) {
                p = r;
            }
        }
        p = p < r_co_dinh ? p : r_co_dinh;
        p = p < tam ? p : tam;
        float e = fabsf(m - p);
        e = e < 10.0f ? e : 10.0f;
        vn->loi[i] += trong_so * e * e;
        if (vn->loi[i] < vn->loi[tot]) {
            tot = i;
        }
    }
    vn->n++;
    vn->n_cham = (uint16_t)(vn->n_cham + (la ? 1U : 0U));
    /* Chống khoá chết do 1 tia nhiễu: gom 24 mẫu mà vẫn chưa đủ VN_XAC_NHAN lần chạm lạ thì bỏ khung,
     * để xe còn nhận ra khối ngẫu nhiên thật ở phía trước. */
    if (!vn->co && vn->n >= 24U && vn->n_cham < VN_XAC_NHAN) {
        vn->dang_gom = false;
        vn->n = vn->n_cham = 0U;
        vn->so_doi_khung = 0U;
        return false;
    }
    float bx = vn->x0 + VN_UV_BUOC_CM * (float)(tot % VN_UV_N - VN_UV_N / 2);
    float by = vn->y0 + VN_UV_BUOC_CM * (float)(tot / VN_UV_N - VN_UV_N / 2);
    int cot = tot % VN_UV_N, hang = tot / VN_UV_N;
    if (vn->n >= VN_SO_DO_TOI_THIEU && vn->so_doi_khung < 2U && (cot == 0 || cot == VN_UV_N - 1 || hang == 0 || hang == VN_UV_N - 1)) {
        vn->so_doi_khung++;
        /* Chỗ khớp nhất nằm ở mép khung thử: khối thật có thể ở ngoài khung (thấy lần đầu từ xa, nón
         * rộng). Dời khung tới đó, gom lại từ đầu; chỗ đã chốt (nếu có) giữ tới khi khung mới chọn. */
        vn->x0 = bx;
        vn->y0 = by;
        memset(vn->loi, 0, sizeof vn->loi);
        vn->n = vn->n_cham = 0U;
        if (vn->co) {
            int cc = (int)lroundf((vn->x - vn->x0) / VN_UV_BUOC_CM) + VN_UV_N / 2;
            int hh = (int)lroundf((vn->y - vn->y0) / VN_UV_BUOC_CM) + VN_UV_N / 2;
            cc = cc < 0 ? 0 : (cc >= VN_UV_N ? VN_UV_N - 1 : cc);
            hh = hh < 0 ? 0 : (hh >= VN_UV_N ? VN_UV_N - 1 : hh);
            vn->k_chot = (int16_t)(hh * VN_UV_N + cc);
        } else {
            vn->k_chot = (int16_t)(VN_UV_N * VN_UV_N / 2);
        }
        return false;
    }
    if (vn->n < VN_SO_DO_TOI_THIEU || vn->n_cham < VN_XAC_NHAN) {
        return false;
    }
    if (!vn->co) {
        vn->co = true;
        vn->x = bx;
        vn->y = by;
        vn->k_chot = (int16_t)tot;
        return true;
    }
    /* Chỉ dời khi chỗ mới khớp RÕ hơn chỗ đang dùng: hai chỗ gần như ngang nhau thì giữ nguyên,
     * không tìm đường lại liên tục (mô phỏng 28/11: nhảy qua lại 2 chỗ, hết lượt tìm đường). */
    if ((bx - vn->x) * (bx - vn->x) + (by - vn->y) * (by - vn->y) > VN_DOI_CM * VN_DOI_CM &&
        vn->loi[vn->k_chot] > VN_DOI_LOI * vn->loi[tot] + 4.0f) {
        vn->x = bx;
        vn->y = by;
        vn->k_chot = (int16_t)tot;
        return true;
    }
    return false;
}

static float kc_hop(float x, float y, float cx, float cy)
{
    float dx = fabsf(x - cx) - KHOI_NUA_CM, dy = fabsf(y - cy) - KHOI_NUA_CM;
    dx = dx > 0.0f ? dx : 0.0f;
    dy = dy > 0.0f ? dy : 0.0f;
    return sqrtf(dx * dx + dy * dy);
}

bool vn_qua_gan(const vat_ngau_t *vn, const vi_tri_t *vi_tri, float le_cm)
{
    return vn->co && kc_hop(vi_tri->x, vi_tri->y, vn->x, vn->y) < le_cm;
}

float vn_toc_do_vung(float cruise_cms, bool tren_duong_chinh, float san_x_cm)
{
    if (!VN_BAT || !tren_duong_chinh || san_x_cm >= VN_X_NHANH_CM) {
        return cruise_cms;
    }
    float v = cruise_cms * VN_HE_SO_NHANH;
    return v < VN_V_NHANH_TOI_DA_CMS ? v : VN_V_NHANH_TOI_DA_CMS;
}

bool vn_tof_sat(const uint16_t tof_mm[4])
{
    return tof_mm[1] < VN_SAT_TRUOC_MM || tof_mm[2] < VN_SAT_TRUOC_MM ||
           tof_mm[0] < VN_SAT_CHEO_MM || tof_mm[3] < VN_SAT_CHEO_MM;
}

bool xp_uoc_luong_map(const uint16_t tof_mm[4], float *dn, float *dd, float *dth, float *loi_cm, uint8_t *la_mask)
{
    const float tam = XP_MAP_TAM_CM;
    float m[SO_TOF];
    int so_thay = 0;
    float tot = 1e9f, bn = 0.0f, bd = 0.0f, bth = 0.0f;

    for (int k = 0; k < SO_TOF; k++) {
        m[k] = (tof_mm[k] < 2000U && 0.1f * (float)tof_mm[k] < tam) ? 0.1f * (float)tof_mm[k] : tam;
        so_thay += m[k] < tam ? 1 : 0;
    }
    *dn = *dd = *dth = 0.0f;
    *loi_cm = 1e9f;
    *la_mask = 0U;
    if (so_thay < 2) {
        return false;
    }
    /* Tìm độ lệch quanh chỗ xuất phát chuẩn (0, 0, XP_HUONG_RAD) trong ngang / dọc +-4 cm, góc +-4 độ:
     * so số đo thật với số đo dự kiến (nón ToF) tới các khối gần. Thô trước rồi tinh (~150 chỗ thử thay
     * vì 1377): 28/11 bản thử hết mất quá 200 ms, watchdog reset xe liên tục ở SẴN SÀNG. */
    /* Bước 0,5 x hệ số. 29/11: KHÔNG dò góc. Ở chỗ xuất phát, xoay 3 độ chỉ đổi số đo chéo trái / trước
     * phải / chéo phải dưới 1 cm (chỉ trước trái đổi mạnh, mà đó là tia mô hình bắt góc khối sai), nên
     * một khối góc sân lệch 2 cm đã làm bộ dò "sửa" góc xe sai 4 độ, và góc sai đó theo xe suốt lượt
     * (mô phỏng: khối ảo ở góc (125, 85), xe dừng). Góc xuất phát lấy từ khuôn đặt xe, như nhóm Tuấn. */
    static const struct { int8_t i0, i1, j0, j1, a0, a1; uint8_t buoc_n, buoc_d, buoc_a; } k_tang[] = {
        { -4, 4, -2, 2, 0, 0, 2, 4, 4 },     /* thô: ngang mỗi 1 cm, dọc mỗi 2 cm (45 chỗ) */
        { -2, 2, -2, 2, 0, 0, 1, 2, 2 },     /* ngang 0,5, dọc 1 cm quanh chỗ tốt nhất (25) */
        { -2, 2, -2, 2, 0, 0, 1, 1, 1 },     /* ngang, dọc 0,5 cm (25) */
    };
    for (unsigned t = 0U; t < sizeof k_tang / sizeof k_tang[0]; t++) {
        float n0 = bn, d0 = bd, a0 = bth;
        chip_watchdog_cho_an();
        for (int a = k_tang[t].a0; a <= k_tang[t].a1; a++) {
            float da = a0 + 0.5f * (float)(a * (int)k_tang[t].buoc_a) * 0.0174533f;
            if (fabsf(da) > 4.01f * 0.0174533f) {
                continue;
            }
            for (int j = k_tang[t].j0; j <= k_tang[t].j1; j++) {
                for (int i = k_tang[t].i0; i <= k_tang[t].i1; i++) {
                    float n = n0 + 0.5f * (float)(i * (int)k_tang[t].buoc_n), d = d0 + 0.5f * (float)(j * (int)k_tang[t].buoc_d);
                    if (fabsf(n) > 4.01f || fabsf(d) > 4.01f) {
                        continue;
                    }
                    vi_tri_t v;
                    v.x = d * cosf(XP_HUONG_RAD) - n * sinf(XP_HUONG_RAD);
                    v.y = d * sinf(XP_HUONG_RAD) + n * cosf(XP_HUONG_RAD);
                    v.th = XP_HUONG_RAD + da;
                    float loi = 0.0f;
                    for (uint8_t k = 0; k < SO_TOF && loi < tot; k++) {
                        float p = tof_du_kien_cm(&v, k, tam);
                        p = p < tam ? p : tam;
                        float e = fabsf(m[k] - p);
                        e = e < 8.0f ? e : 8.0f;
                        loi += e * e;
                    }
                    if (loi < tot) {
                        tot = loi;
                        bn = n;
                        bd = d;
                        bth = da;
                    }
                }
            }
        }
    }
    *dn = bn;
    *dd = bd;
    *dth = bth;
    *loi_cm = sqrtf(tot / (float)SO_TOF);
    vi_tri_t v;
    v.x = bd * cosf(XP_HUONG_RAD) - bn * sinf(XP_HUONG_RAD);
    v.y = bd * sinf(XP_HUONG_RAD) + bn * cosf(XP_HUONG_RAD);
    v.th = XP_HUONG_RAD + bth;
    for (uint8_t k = 0; k < SO_TOF; k++) {
        float p = tof_du_kien_cm(&v, k, tam);
        p = p < tam ? p : tam;
        if (m[k] < p - XP_MAP_LA_CM) {
            *la_mask = (uint8_t)(*la_mask | (1U << k));
        }
    }
    return true;
}

bool vn_lui_duoc(const vi_tri_t *vi_tri)
{
    float px = vi_tri->x - VN_LUI_DUOI_CM * cosf(vi_tri->th), py = vi_tri->y - VN_LUI_DUOI_CM * sinf(vi_tri->th);
    for (uint8_t i = 0; i < g_so_khoi_co_dinh; i++) {
        if (kc_hop(px, py, 0.1f * (float)g_khoi_co_dinh[i].x_mm, 0.1f * (float)g_khoi_co_dinh[i].y_mm) < VN_LUI_KHOI_CM) {
            return false;
        }
    }
    return true;
}

void vn_chot_lai(vat_ngau_t *vn)
{
    /* Đang gom mà chưa chốt (bộ an toàn đã phải phanh vì vật lạ): chốt luôn chỗ khớp nhất, để A*
     * biết có khối. 28/11: khung dời mãi, khối không bao giờ chốt, A* đi xuyên qua nó. */
    if (!vn->dang_gom || vn->n < 3U || vn->n_cham == 0U || (vn->co && vn->n < VN_SO_DO_TOI_THIEU)) {
        return;                                        /* chưa đủ số đo: giữ chỗ cũ */
    }
    vn->co = true;
    int tot = 0;
    for (int i = 1; i < VN_UV_N * VN_UV_N; i++) {
        if (vn->loi[i] < vn->loi[tot]) {
            tot = i;
        }
    }
    vn->x = vn->x0 + VN_UV_BUOC_CM * (float)(tot % VN_UV_N - VN_UV_N / 2);
    vn->y = vn->y0 + VN_UV_BUOC_CM * (float)(tot / VN_UV_N - VN_UV_N / 2);
    vn->k_chot = (int16_t)tot;
}

static const float k_luat_o[4][2] = { { 155.0f, 95.0f }, { 145.0f, 65.0f }, { LUAT_O3_X_CM, LUAT_O3_Y_CM }, { 135.0f, 55.0f } };

int luat_o(float x_san_cm, float y_san_cm, float ban_kinh_cm, float *tx, float *ty)
{
    int tot = 0;
    float d_tot = ban_kinh_cm;
    for (int i = 0; i < 4; i++) {
        float d = hypotf(x_san_cm - k_luat_o[i][0], y_san_cm - k_luat_o[i][1]);
        if (d <= d_tot) {
            d_tot = d;
            tot = i + 1;
        }
    }
    if (tot != 0 && tx != NULL && ty != NULL) {
        *tx = k_luat_o[tot - 1][0];
        *ty = k_luat_o[tot - 1][1];
    }
    return tot;
}

void luat_o_tam(int o, float *x, float *y)
{
    *x = k_luat_o[o - 1][0];
    *y = k_luat_o[o - 1][1];
}

void luat_danh_dau_cham(vat_ngau_t *vn, const vi_tri_t *vi_tri, const uint16_t tof_mm[4], float ox, float oy)
{
    int k_gan = -1;
    for (int k = 0; k < SO_TOF; k++) {
        if (tof_mm[k] >= TOF_RAC_MM && tof_mm[k] < CONG_LAN_SUA_TAM_MM && !tia_tof_cham_khoi_co_dinh(vi_tri, (uint8_t)k, tof_mm[k]) &&
            (k_gan < 0 || tof_mm[k] < tof_mm[k_gan])) {
            k_gan = k;
        }
    }
    if (k_gan >= 0) {
        float hx, hy;
        tia_tof_cham(vi_tri, (uint8_t)k_gan, tof_mm[k_gan], &hx, &hy);
        /* 10:30 (xe thật 10:22: khối ô 4 chặn, điểm chạm ở góc trên phải ô 4 gần tâm ô dưới hơn, đánh dấu nhầm ô dưới, A*
         * bỏ lối hẹp y 70): chỉ đánh dấu ô 4, khi điểm chạm sát hộp ô 4 và không sát hộp ô dưới. */
        const float X = hx + ox, Y = hy + oy;
        if (kc_hop(X, Y, k_luat_o[3][0], k_luat_o[3][1]) <= 2.0f && kc_hop(X, Y, k_luat_o[1][0], k_luat_o[1][1]) >= 3.0f) {
            vn->luat_mask |= 0x08U;
        }
    }
}

int luat_o_kh(const vat_ngau_t *vn, float x, float y, float ox, float oy, float *kx, float *ky)
{
    /* 08:55 (xe thật 08:56 / 08:58): ước lượng khối ô 4 trôi (136, 55) .. (142, 59); dời hẳn ước lượng về tâm ô thì số đo
     * vào góc khối thật không còn giải thích được (vật lạ giả ở (149, 69)). Chỉ lập đường theo tâm ô. */
    const float X = x + ox, Y = y + oy;
    const float d4 = hypotf(X - k_luat_o[3][0], Y - k_luat_o[3][1]), d2 = hypotf(X - k_luat_o[1][0], Y - k_luat_o[1][1]);
    int o = 0;
    if (((vn->luat_mask & 0x08U) != 0U && d4 <= LUAT_O4_BIET_CM) || (d4 <= LUAT_O4_GAN_CM && d4 < d2)) {
        o = 4;
    } else {
        o = luat_o(X, Y, LUAT_O_GAN_CM, NULL, NULL);
    }
    *kx = x;
    *ky = y;
    if (o != 0) {
        *kx = k_luat_o[o - 1][0] - ox;
        *ky = k_luat_o[o - 1][1] - oy;
    }
    return o;
}

void luat_dat_o(vat_ngau_t *vn, float ox, float oy)
{
    /* 08:45 / 08:55: nhớ ô đã có khối (không sửa ước lượng) */
    for (int i = -1; i < (int)vn->so_cu; i++) {
        if (i < 0 && !vn->co) {
            continue;
        }
        float kx, ky;
        int o = luat_o_kh(vn, i < 0 ? vn->x : vn->cu_x[i], i < 0 ? vn->y : vn->cu_y[i], ox, oy, &kx, &ky);
        if (o != 0) {
            vn->luat_mask |= (uint8_t)(1U << (o - 1));
            if (LUAT_DOI_UOC_LUONG && i < 0) {
                vn->x = kx;
                vn->y = ky;
            } else if (LUAT_DOI_UOC_LUONG) {
                vn->cu_x[i] = kx;
                vn->cu_y[i] = ky;
            }
        }
    }
}

bool luat_dong_khe(const vat_ngau_t *vn, float ox, float oy, const duong_t *duong_chinh)
{
    bool co_o = vn->luat_mask != 0U, co_o4 = (vn->luat_mask & 0x08U) != 0U;   /* 08:45: ô đã nhớ */
    for (int i = -1; i < (int)vn->so_cu; i++) {
        if (i < 0 && !vn->co) {
            continue;
        }
        float cx, cy;
        int o = luat_o_kh(vn, i < 0 ? vn->x : vn->cu_x[i], i < 0 ? vn->y : vn->cu_y[i], ox, oy, &cx, &cy);
        co_o = co_o || o != 0 || luat_o(cx + ox, cy + oy, LUAT_O_THUOC_CM, NULL, NULL) != 0;
        /* 09:10: chắn đường chính chỉ tính là ô 4 khi gần ô 4 nhất (mô phỏng 2&3: khối ô dưới chốt lệch tới (138, 73) bị
         * tính là ô 4, mở khe, đâm ô 3) */
        co_o4 = co_o4 || o == 4 ||
                (vn_khe_duong(duong_chinh, 0.0f, cx, cy) < VN_GIU_DUONG_LE_CM && luat_o(cx + ox, cy + oy, 1e9f, NULL, NULL) == 4);
    }
    return co_o && !co_o4;
}

bool vn_trong_vung(float x_san_cm, float y_san_cm)
{
    if (LUAT_4_O) {
        int o = luat_o(x_san_cm, y_san_cm, LUAT_O_VUNG_CM, NULL, NULL);   /* 08:20: ô trên và ô 3 ở ngoài các ô đỏ cũ */
        if (o == 1 || o == 3) {
            return true;
        }
    }
    return x_san_cm >= VN_VUNG_X0_CM && x_san_cm <= VN_VUNG_X1_CM && y_san_cm >= VN_VUNG_Y0_CM && y_san_cm <= VN_VUNG_Y1_CM;
}

uint8_t vn_chot_tai_vat_chan(vat_ngau_t *vn, const vi_tri_t *vi_tri, const uint16_t tof_mm[SO_TOF], const uint16_t *mau_mm,
                             float *x_cm, float *y_cm)
{
    int k_gan = -1;
    for (int k = 0; k < SO_TOF; k++) {
        if (tof_mm[k] >= 20U && tof_mm[k] < VN_CHAN_LAI_MM && !tia_tof_cham_khoi_co_dinh(vi_tri, (uint8_t)k, tof_mm[k]) &&
            !vn_giai_thich(vn, vi_tri, (uint8_t)k, tof_mm[k]) &&
            !tia_tof_ngoai_vach(vi_tri, (uint8_t)k, tof_mm[k], 0.1f * (float)g_goc_duong_tren_san.y_mm) &&   /* 30/11: ngoài sân */
            !(mau_mm != NULL && mau_mm[k] != 0U && tof_mm[k] + (uint16_t)(VN_MAU_GIONG_CM * 10.0f) >= mau_mm[k]) &&   /* vật cũ lượt 1 */
            (k_gan < 0 || tof_mm[k] < tof_mm[k_gan])) {
            k_gan = k;
        }
    }
    if (k_gan < 0) {
        return VN_CHAN_KHONG;
    }
    float hx, hy, a = vi_tri->th + k_goc_gan[k_gan];
    tia_tof_cham(vi_tri, (uint8_t)k_gan, tof_mm[k_gan], &hx, &hy);
    float cx = hx + KHOI_NUA_CM * cosf(a), cy = hy + KHOI_NUA_CM * sinf(a);   /* tâm khối sau mặt chạm */
    if (vn->co && (cx - vn->x) * (cx - vn->x) + (cy - vn->y) * (cy - vn->y) <= VN_CHAN_LAI_XA_CM * VN_CHAN_LAI_XA_CM) {
        return VN_CHAN_KHONG;                          /* vẫn là khối đang chốt */
    }
    /* 30/11 (xe thật, sân trường): khối ngẫu nhiên đã chốt ở (126, 66), xe bị chặn ở (158-166; 20-26) gần T16 / T17
     * rồi chốt lại khối ở đó, quên khối thật, đường vòng lật qua lại 4 lần (39,6 s). Luật chỉ có một khối ngẫu
     * nhiên: đã chốt rồi mà vật chặn gần một khối cố định của map thì đó là khối cố định đặt lệch (hoặc xe lệch
     * vị trí). Giữ khối đã chốt, thêm vật này vào danh sách cần tránh (cu_x/cu_y, A* chặn cả chúng). */
    /* 01/12: tâm vật ngoài vùng các ô đỏ thì không thể là khối ngẫu nhiên: tránh nó, không chốt lại khối ở đó. */
    bool ngoai_vung = !vn_trong_vung(cx + 0.1f * (float)g_goc_duong_tren_san.x_mm, cy + 0.1f * (float)g_goc_duong_tren_san.y_mm);
    if (vn->co || ngoai_vung) {
        float gan = ngoai_vung ? 0.0f : 1e9f;
        for (uint8_t i = 0; i < g_so_khoi_co_dinh; i++) {
            float ex = cx - 0.1f * (float)g_khoi_co_dinh[i].x_mm, ey = cy - 0.1f * (float)g_khoi_co_dinh[i].y_mm;
            gan = fminf(gan, ex * ex + ey * ey);
        }
        if (gan <= VN_LECH_MAP_CM * VN_LECH_MAP_CM) {
            for (uint8_t i = 0; i < vn->so_cu; i++) {
                float ex = cx - vn->cu_x[i], ey = cy - vn->cu_y[i];
                if (ex * ex + ey * ey <= VN_CHAN_LAI_XA_CM * VN_CHAN_LAI_XA_CM) {
                    return VN_CHAN_KHONG;              /* đã tránh vật này rồi */
                }
            }
            if (vn->so_cu >= VN_CU_TOI_DA) {           /* đầy: bỏ vật cũ nhất */
                for (uint8_t i = 1U; i < VN_CU_TOI_DA; i++) {
                    vn->cu_x[i - 1U] = vn->cu_x[i];
                    vn->cu_y[i - 1U] = vn->cu_y[i];
                }
                vn->so_cu = VN_CU_TOI_DA - 1U;
            }
            vn->cu_x[vn->so_cu] = cx;
            vn->cu_y[vn->so_cu] = cy;
            vn->so_cu++;
            *x_cm = cx;
            *y_cm = cy;
            return VN_CHAN_KHOI_LECH;
        }
    }
    vn_chot_tai(vn, cx, cy);
    *x_cm = cx;
    *y_cm = cy;
    return VN_CHAN_CHOT_LAI;
}

bool tia_tof_ngoai_vach(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float goc_y_cm)
{
    float hx, hy;
    tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
    (void)hx;
    return hy + goc_y_cm < 0.0f;
}

bool vn_som_vat_tren_duong(vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm,
                           const duong_t *duong, float s_xe, float goc_y_cm, float *x_cm, float *y_cm)
{
    if (!VN_SOM_BAT || !vn->co || duong == NULL || cam_bien >= SO_TOF || khoang_cach_mm < VN_SOM_MIN_MM || khoang_cach_mm > VN_SOM_MAX_MM ||
        tia_tof_cham_khoi_co_dinh(vi_tri, cam_bien, khoang_cach_mm) || vn_giai_thich(vn, vi_tri, cam_bien, khoang_cach_mm)) {
        return false;
    }
    float hx, hy, a = vi_tri->th + k_goc_gan[cam_bien];
    tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
    if (hy + goc_y_cm < 0.0f) {
        return false;                                  /* ngoài vạch đích: ngoài sân */
    }
    float cx = hx + KHOI_NUA_CM * cosf(a), cy = hy + KHOI_NUA_CM * sinf(a);
    if (!vn_trong_vung(hx + 0.1f * (float)g_goc_duong_tren_san.x_mm, hy + goc_y_cm)) {
        return false;                                  /* 01/12: ngoài các ô đỏ: không phải khối ngẫu nhiên */
    }
    const float xa2 = VN_CHAN_LAI_XA_CM * VN_CHAN_LAI_XA_CM;
    if ((cx - vn->x) * (cx - vn->x) + (cy - vn->y) * (cy - vn->y) <= xa2) {
        return false;                                  /* khối đã chốt */
    }
    for (uint8_t i = 0; i < vn->so_cu; i++) {
        if ((cx - vn->cu_x[i]) * (cx - vn->cu_x[i]) + (cy - vn->cu_y[i]) * (cy - vn->cu_y[i]) <= xa2) {
            return false;                              /* đã tránh rồi */
        }
    }
    float kc = 1e9f;
    float het = duong_chieu_dai_cm(duong);
    (void)duong_chieu_xe(duong, hx, hy, s_xe, fminf(het, s_xe + VN_SOM_TRUOC_CM), &kc);
    if (kc > VN_SOM_LE_CM) {
        return false;                                  /* không nằm trên đường sắp đi */
    }
    if (vn->som_dem > 0U && (cx - vn->som_x) * (cx - vn->som_x) + (cy - vn->som_y) * (cy - vn->som_y) <= 16.0f) {
        vn->som_dem++;
    } else {
        vn->som_x = cx;
        vn->som_y = cy;
        vn->som_dem = 1U;
    }
    if (vn->som_dem < VN_SOM_XAC_NHAN) {
        return false;
    }
    vn->som_dem = 0U;
    if (vn->so_cu >= VN_CU_TOI_DA) {                   /* đầy: bỏ vật cũ nhất */
        for (uint8_t i = 1U; i < VN_CU_TOI_DA; i++) {
            vn->cu_x[i - 1U] = vn->cu_x[i];
            vn->cu_y[i - 1U] = vn->cu_y[i];
        }
        vn->so_cu = VN_CU_TOI_DA - 1U;
    }
    vn->cu_x[vn->so_cu] = cx;
    vn->cu_y[vn->so_cu] = cy;
    vn->so_cu++;
    *x_cm = cx;
    *y_cm = cy;
    return true;
}

void vn_chot_tai(vat_ngau_t *vn, float cx, float cy)
{
    /* 30/11: chốt lại không quên khối đã chốt trước (thường là khối ngẫu nhiên thật, còn vật đang chặn là
     * khối cố định đặt lệch so với map): giữ nó trong danh sách để A* tránh cả hai. */
    float cu_x[VN_CU_TOI_DA], cu_y[VN_CU_TOI_DA];
    uint8_t so_cu = vn->so_cu;
    memcpy(cu_x, vn->cu_x, sizeof cu_x);
    memcpy(cu_y, vn->cu_y, sizeof cu_y);
    if (vn->co && so_cu < VN_CU_TOI_DA) {
        cu_x[so_cu] = vn->x;
        cu_y[so_cu] = vn->y;
        so_cu++;
    }
    /* 03/12: ô luật đã biết có khối và trạng thái dò ô 4 nhớ suốt lượt (trước: chốt lại là quên) */
    const uint8_t luat_mask = vn->luat_mask, o4_co = vn->o4_co, o4_trong = vn->o4_trong;
    const int8_t o4 = vn->o4;
    memset(vn, 0, sizeof *vn);
    vn->luat_mask = luat_mask;
    vn->o4 = o4;
    vn->o4_co = o4_co;
    vn->o4_trong = o4_trong;
    memcpy(vn->cu_x, cu_x, sizeof cu_x);
    memcpy(vn->cu_y, cu_y, sizeof cu_y);
    vn->so_cu = so_cu;
    vn->x0 = vn->x = cx;
    vn->y0 = vn->y = cy;
    vn->co = vn->dang_gom = true;
    vn->k_chot = (int16_t)(VN_UV_N * VN_UV_N / 2);
    vn->so_doi_khung = 2U;                             /* khung đặt đúng chỗ này: không dời nữa */
}

bool vn_giai_thich(const vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    if (!vn->co || khoang_cach_mm >= 2000U || cam_bien >= SO_TOF) {
        return false;
    }
    float m = 0.1f * (float)khoang_cach_mm;
    float p = du_kien_mot_khoi(vi_tri, cam_bien, vn->x, vn->y, m + 2.0f * VN_GIAI_THICH_CM);
    if (fabsf(m - p) <= VN_GIAI_THICH_CM) {
        return true;
    }
    /* 01/12 09:20 (LUAT_4_O): số đo khớp một khối ở ô luật đã biết có khối cũng là vật đã biết (xe thật 08:56 / 09:07:
     * vật lạ giả ở (148, 65), ngay cạnh khối ô 4 thật, làm xe bỏ lối hẹp). */
    /* 03/12: ô 4 có khối mà chưa biết khối kia ở ô 1 hay ô 2: cả hai là chỗ đã biết có thể có khối (A* đã tránh cả hai) */
    const uint8_t mask = (uint8_t)(vn->luat_mask | (((vn->luat_mask & 0x08U) != 0U && (vn->luat_mask & 0x03U) == 0U) ? 0x03U : 0x00U));
    for (int o = 1; LUAT_4_O && o <= 4; o++) {
        if ((mask & (1U << (o - 1))) == 0U) {
            continue;
        }
        float sx, sy;
        luat_o_tam(o, &sx, &sy);
        sx -= 0.1f * (float)g_goc_duong_tren_san.x_mm;
        sy -= 0.1f * (float)g_goc_duong_tren_san.y_mm;
        float q = du_kien_mot_khoi(vi_tri, cam_bien, sx, sy, m + 2.0f * VN_GIAI_THICH_CM);
        if (fabsf(m - q) <= VN_GIAI_THICH_CM) {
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
#define TOF_SIN_CHEO 0.70710678f     /* sin 45 độ: hai ToF chéo nghiêng +-45 độ (J3/J6 trên PCB), xem TOF_GOC_GAN_RAD */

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

/* ---- 29/11: tìm chỗ đặt xe bằng một lượt quét tại chỗ lúc xuất phát -----------------------------
 * Đội chỉ cần đặt xe sau vạch xuất phát: lệch ngang tới XQ_NGANG_CM (một gang tay), nghiêng tới
 * XQ_GOC_TOI_DA_RAD. Xe xoay tại chỗ qua lại, mỗi số đo ToF kèm góc gyro so với lúc bắt đầu quét;
 * tìm tư thế lúc bắt đầu quét (x, y, góc trong hệ xuất phát) khớp nhất với 17 khối của map. Thô: điểm
 * chạm theo trục tia, khoảng cách tới mặt khối gần nhất (nhanh). Tinh: mô hình nón ToF (đúng cả ở mép
 * khối), dò từng trục quanh vài chỗ tốt nhất. Sai số mỗi số đo chặn ở XQ_CHAN_CM (vật ngoài sân, như
 * giường cạnh mép trái, không kéo lệch kết quả). */
#define XQ_CHAN_CM      3.0f
#define XQ_SO_THO       96U          /* số mẫu dùng ở bước thô */
#define XQ_SO_TINH      72U          /* ... ở bước tinh */
#define XQ_SO_KHOI_GAN  8U
#define XQ_SO_UNG       6            /* số chỗ tốt nhất ở bước thô đem đi tinh (nhiều chỗ: tránh nhầm chỗ đối xứng) */

static float kc2_mat_hop(float x, float y, float cx, float cy)
{
    float dx = fabsf(x - cx) - KHOI_NUA_CM, dy = fabsf(y - cy) - KHOI_NUA_CM;
    if (dx > 0.0f || dy > 0.0f) {
        float ex = dx > 0.0f ? dx : 0.0f, ey = dy > 0.0f ? dy : 0.0f;
        return ex * ex + ey * ey;
    }
    float sau = dx > dy ? dx : dy;               /* bên trong: độ sâu tới mặt gần nhất (âm) */
    return sau * sau;
}

#ifdef CHAY_TREN_MAY_TINH
unsigned long g_xq_so_non, g_xq_so_tho;   /* test: số lần gọi mô hình nón / điểm thô */
#endif
/* Như tof_du_kien_cm, nhưng chỉ với các khối gần chỗ xuất phát và chỉ 2 lần lượng giác cho cả 9 tia (xoay tia giữa
 * theo bảng): xe thật 29/11 tính lượt quét mất 4,5 s với tof_du_kien_cm (18 lần sinf/cosf mỗi số đo). */
static float xq_du_kien(float x, float y, float th, uint8_t k, const float *kx, const float *ky, uint8_t so_khoi)
{
    static bool s_co_bang;
    static float s_cg[SO_TOF], s_sg[SO_TOF], s_cf[9], s_sf[9];
    if (!s_co_bang) {
        for (uint8_t j = 0U; j < SO_TOF; j++) {
            s_cg[j] = cosf(k_goc_gan[j]);
            s_sg[j] = sinf(k_goc_gan[j]);
        }
        for (int f = -4; f <= 4; f++) {
            s_cf[f + 4] = cosf((float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f));
            s_sf[f + 4] = sinf((float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f));
        }
        s_co_bang = true;
    }
    float c = cosf(th), s = sinf(th);
    float px = x + c * k_gan_x[k] - s * k_gan_y[k], py = y + s * k_gan_x[k] + c * k_gan_y[k];
    float ca = c * s_cg[k] - s * s_sg[k], sa = s * s_cg[k] + c * s_sg[k];
    float gan = XQ_TAM_CM + 1.0f;
    const float han = (XQ_TAM_CM + KHOI_CHEO_CM) * (XQ_TAM_CM + KHOI_CHEO_CM);
    for (uint8_t j = 0U; j < so_khoi; j++) {
        float vx = kx[j] - px, vy = ky[j] - py;
        if (vx * vx + vy * vy > han) {
            continue;
        }
        for (int f = 0; f < 9; f++) {
            float dx = ca * s_cf[f] - sa * s_sf[f], dy = sa * s_cf[f] + ca * s_sf[f];
            float r = tia_cham_khoi(px, py, dx, dy, kx[j], ky[j]);
            if (r >= 0.0f && r < gan) {
                gan = r;
            }
        }
    }
    return gan;
}

static float xq_gia_tinh(const mau_quet_t *m, uint16_t n, uint16_t buoc, float x, float y, float th, uint16_t *so_khop,
                         const float *kx, const float *ky, uint8_t so_khoi)
{
#ifdef CHAY_TREN_MAY_TINH
    g_xq_so_non += (unsigned long)((n + buoc - 1U) / buoc);
#endif
    float tong = 0.0f;
    uint16_t khop = 0U;
    for (uint16_t i = 0U; i < n; i += buoc) {
        float r0 = xq_du_kien(x, y, th + 0.001f * (float)m[i].goc_mrad, m[i].cam_bien < SO_TOF ? m[i].cam_bien : 0U, kx, ky, so_khoi);
        float r = 0.1f * (float)m[i].mm;
        bool thay = r <= XQ_TAM_CM, du_kien = r0 <= XQ_TAM_CM;
        float e;
        if (!thay && !du_kien) {
            continue;                                 /* không thấy gì, map cũng không có gì: không thông tin */
        } else if (thay != du_kien) {
            e = XQ_CHAN_CM * XQ_CHAN_CM;
        } else {
            e = (r - r0) * (r - r0);
            if (e < 4.0f) {
                khop++;
            }
            e = e < XQ_CHAN_CM * XQ_CHAN_CM ? e : XQ_CHAN_CM * XQ_CHAN_CM;
        }
        tong += e;
    }
    if (so_khop != NULL) {
        *so_khop = khop;
    }
    return tong;
}

bool xp_quet_uoc_luong(const mau_quet_t *m, uint16_t n, vi_tri_t *xp, float *loi_cm, uint16_t *so_khop)
{
    static float ex[XQ_SO_THO], ey[XQ_SO_THO];
    float kx[XQ_SO_KHOI_GAN], ky[XQ_SO_KHOI_GAN];
    uint8_t so_khoi = 0U;
    uint16_t so_tho = 0U, so_thay = 0U;

    xp->x = 0.0f;
    xp->y = 0.0f;
    xp->th = XP_HUONG_RAD;
    *loi_cm = 1e9f;
    *so_khop = 0U;
    for (uint8_t i = 0U; i < g_so_khoi_co_dinh && so_khoi < XQ_SO_KHOI_GAN; i++) {
        float cx = 0.1f * (float)g_khoi_co_dinh[i].x_mm, cy = 0.1f * (float)g_khoi_co_dinh[i].y_mm;
        float tam = XQ_TAM_CM + XQ_NGANG_CM + 10.0f;
        if (cx * cx + cy * cy < tam * tam) {
            kx[so_khoi] = cx;
            ky[so_khoi] = cy;
            so_khoi++;
        }
    }
    for (uint16_t i = 0U; i < n; i++) {
        so_thay += 0.1f * (float)m[i].mm <= XQ_TAM_CM ? 1U : 0U;
    }
    if (so_thay < XQ_KHOP_TOI_THIEU || so_khoi == 0U) {
        return false;
    }
    /* Điểm chạm của mỗi số đo trong hệ "mũi xe lúc bắt đầu quét = trục x", rải đều trong lượt quét. */
    uint16_t buoc_tho = (uint16_t)((so_thay + XQ_SO_THO - 1U) / XQ_SO_THO);
    uint16_t dem = 0U;
    for (uint16_t i = 0U; i < n && so_tho < XQ_SO_THO; i++) {
        float r = 0.1f * (float)m[i].mm;
        if (r > XQ_TAM_CM || dem++ % buoc_tho != 0U) {
            continue;
        }
        uint8_t k = m[i].cam_bien < SO_TOF ? m[i].cam_bien : 0U;
        float phi = 0.001f * (float)m[i].goc_mrad, c = cosf(phi), s = sinf(phi);
        float lx = k_gan_x[k] + r * cosf(k_goc_gan[k]), ly = k_gan_y[k] + r * sinf(k_goc_gan[k]);
        ex[so_tho] = c * lx - s * ly;
        ey[so_tho] = s * lx + c * ly;
        so_tho++;
    }
    /* Thô: ngang mỗi 2,5 cm, dọc mỗi 2 cm, góc mỗi 3 độ. Giữ chỗ tốt nhất của TỪNG góc, rồi đem đi tinh XQ_SO_UNG góc
     * tốt nhất cách nhau ít nhất 6 độ: chỗ khớp gần như nhau ở hai góc xa nhau (đặt nghiêng 30 độ cạnh mép trái: bộ thô
     * thích góc 4 độ) thì cả hai đều được tinh bằng mô hình nón, mô hình nón chọn đúng. */
    enum { XQ_SO_GOC = 25 };
    float dai_g[XQ_SO_GOC], dai_x[XQ_SO_GOC], dai_y[XQ_SO_GOC];
    const float chan2 = XQ_CHAN_CM * XQ_CHAN_CM;
    for (int a = 0; a < XQ_SO_GOC; a++) {
        float th = XP_HUONG_RAD + (float)(a - XQ_SO_GOC / 2) * (XQ_GOC_TOI_DA_RAD / (float)(XQ_SO_GOC / 2)), c = cosf(th), s = sinf(th);
        dai_g[a] = 1e30f;
        dai_x[a] = dai_y[a] = 0.0f;
        chip_watchdog_cho_an();
        for (float x = -XQ_NGANG_TRAI_CM; x <= XQ_NGANG_CM + 1e-4f; x += 2.5f) {
            for (float y = -XQ_DOC_SAU_CM; y <= XQ_DOC_TRUOC_CM + 1e-4f; y += 2.0f) {
                float g = 0.0f;
                for (uint16_t i = 0U; i < so_tho && g < dai_g[a]; i++) {
                    float px = x + c * ex[i] - s * ey[i], py = y + s * ex[i] + c * ey[i];
                    float d2 = chan2;
#ifdef CHAY_TREN_MAY_TINH
                    g_xq_so_tho++;
#endif
                    for (uint8_t j = 0U; j < so_khoi; j++) {
                        float e = kc2_mat_hop(px, py, kx[j], ky[j]);
                        d2 = e < d2 ? e : d2;
                    }
                    g += d2;
                }
                if (g < dai_g[a]) {
                    dai_g[a] = g;
                    dai_x[a] = x;
                    dai_y[a] = y;
                }
            }
        }
    }
    float tot_g[XQ_SO_UNG], tot_x[XQ_SO_UNG], tot_y[XQ_SO_UNG], tot_th[XQ_SO_UNG];
    int chon[XQ_SO_UNG];
    int so_chon = 0;
    for (int q = 0; q < XQ_SO_UNG; q++) {
        int tot = -1;
        for (int a = 0; a < XQ_SO_GOC; a++) {
            bool gan = false;
            for (int p = 0; p < so_chon; p++) {
                gan = gan || (a - chon[p] <= 1 && chon[p] - a <= 1);
            }
            if (!gan && dai_g[a] < 1e29f && (tot < 0 || dai_g[a] < dai_g[tot])) {
                tot = a;
            }
        }
        tot_g[q] = 1e30f;
        tot_x[q] = tot_y[q] = tot_th[q] = 0.0f;
        if (tot >= 0) {
            chon[so_chon++] = tot;
            tot_g[q] = dai_g[tot];
            tot_x[q] = dai_x[tot];
            tot_y[q] = dai_y[tot];
            tot_th[q] = XP_HUONG_RAD + (float)(tot - XQ_SO_GOC / 2) * (XQ_GOC_TOI_DA_RAD / (float)(XQ_SO_GOC / 2));
        }
    }
    /* Tinh: mô hình nón, dò từng trục, bước giảm dần. */
    uint16_t buoc_tinh = (uint16_t)((n + XQ_SO_TINH - 1U) / XQ_SO_TINH);
    float best = 1e30f;
    static const int8_t k_doi[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    for (int q = 0; q < XQ_SO_UNG; q++) {
        if (tot_g[q] > 1e29f) {
            continue;
        }
        float x = tot_x[q], y = tot_y[q], th = tot_th[q];
        float g = xq_gia_tinh(m, n, buoc_tinh, x, y, th, NULL, kx, ky, so_khoi);
        float bx = 1.0f, bth = 0.035f;
        for (int lap = 0; lap < 40 && bx > 0.2f; lap++) {
            chip_watchdog_cho_an();
            bool doi = false;
            for (int d = 0; d < 6; d++) {
                float nx = x + bx * (float)k_doi[d][0], ny = y + bx * (float)k_doi[d][1], nth = th + bth * (float)k_doi[d][2];
                if (nx < -XQ_NGANG_TRAI_CM || nx > XQ_NGANG_CM + 1.0f) {
                    continue;                         /* ngoài vùng đặt xe được */
                }
                float gn = xq_gia_tinh(m, n, buoc_tinh, nx, ny, nth, NULL, kx, ky, so_khoi);
                if (gn < g) {
                    g = gn;
                    x = nx;
                    y = ny;
                    th = nth;
                    doi = true;
                }
            }
            if (!doi) {
                bx *= 0.5f;
                bth *= 0.5f;
            }
        }
        if (g < best) {
            best = g;
            xp->x = x;
            xp->y = y;
            xp->th = th;
        }
    }
    if (best > 1e29f) {
        return false;
    }
    uint16_t khop = 0U, so_dung = 0U;
    float g = xq_gia_tinh(m, n, 1U, xp->x, xp->y, xp->th, &khop, kx, ky, so_khoi);
    for (uint16_t i = 0U; i < n; i++) {
        bool thay = 0.1f * (float)m[i].mm <= XQ_TAM_CM;
        bool du_kien = xq_du_kien(xp->x, xp->y, xp->th + 0.001f * (float)m[i].goc_mrad, m[i].cam_bien < SO_TOF ? m[i].cam_bien : 0U,
                                  kx, ky, so_khoi) <= XQ_TAM_CM;
        so_dung += (thay || du_kien) ? 1U : 0U;
    }
    *loi_cm = so_dung > 0U ? sqrtf(g / (float)so_dung) : 1e9f;
    *so_khop = khop;
    return khop >= XQ_KHOP_TOI_THIEU && *loi_cm <= XQ_LOI_TOI_DA_CM;
}

uint8_t dd_gop_goc(diem_duong_t *d, uint8_t n)
{
    if (n < 3U) {
        return n;
    }
    const float gop_mm2 = (10.0f * DD_GOP_GOC_CM) * (10.0f * DD_GOP_GOC_CM);
    uint8_t m = 1U;
    for (uint8_t i = 1U; i + 1U < n; i++) {
        float dx = (float)(d[i].x_mm - d[m - 1U].x_mm), dy = (float)(d[i].y_mm - d[m - 1U].y_mm);
        if (m > 1U && dx * dx + dy * dy < gop_mm2) {
            d[m - 1U].x_mm = (int16_t)((d[m - 1U].x_mm + d[i].x_mm) / 2);   /* gộp vào góc trước: lấy điểm giữa */
            d[m - 1U].y_mm = (int16_t)((d[m - 1U].y_mm + d[i].y_mm) / 2);
        } else {
            d[m++] = d[i];
        }
    }
    d[m++] = d[n - 1U];
    return m;
}

float xoay_em(float w_truoc, float sai_huong_rad, float dt)
{
    float muc = XOAY_KP * fabsf(sai_huong_rad);
    muc = muc < XOAY_OMEGA_MIN_RADS ? XOAY_OMEGA_MIN_RADS : (muc > XOAY_OMEGA_RADS ? XOAY_OMEGA_RADS : muc);
    muc = sai_huong_rad > 0.0f ? muc : -muc;
    float buoc = XOAY_GIA_TOC_RADS2 * dt, d = muc - w_truoc;
    d = d > buoc ? buoc : (d < -buoc ? -buoc : d);
    return w_truoc + d;
}

/* 01/12: cổng T17-T16. Đường A* đi vào hộp khe (lấy mẫu mỗi ~1 cm trên từng đoạn). */
bool cong_duong_qua_khe(const ds_diem_den_t *wp)
{
    for (uint8_t i = 0; i + 1U < wp->n; i++) {
        float dx = wp->x_cm[i + 1U] - wp->x_cm[i], dy = wp->y_cm[i + 1U] - wp->y_cm[i];
        int so = (int)(sqrtf(dx * dx + dy * dy)) + 1;
        for (int k = 0; k <= so; k++) {
            float x = wp->x_cm[i] + dx * (float)k / (float)so, y = wp->y_cm[i] + dy * (float)k / (float)so;
            if (x > CONG_HOP_X0_CM && x < CONG_HOP_X1_CM && y > CONG_HOP_Y0_CM && y < CONG_HOP_Y1_CM) {
                return true;
            }
        }
    }
    return false;
}

/* Tâm khe = giữa mặt phải T17 (map) và mặt trái T16 đo bằng ToF chéo trái (xe nhìn xuống thì tia chéo trái
 * chĩa xuống - phải, vào mặt trái T16). Tìm x mặt trái T16 sao cho số đo dự kiến theo nón ToF (9 tia, như
 * tof_du_kien_cm) khớp số đo; nhiều x cùng khớp thì lấy giữa. Không thấy thì dùng map. */
float cong_tam_x(const vi_tri_t *vi_tri, uint16_t mm_cheo_trai, float ox, float oy, float *x16_ra, bool *thay_ra)
{
    float x16 = CONG_T16_TRAI_CM;
    bool thay = false;
    if (mm_cheo_trai > 0U && mm_cheo_trai < CONG_THAY_MM) {
        float r = 0.1f * (float)mm_cheo_trai;
        float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
        float px = vi_tri->x + c * k_gan_x[TOF_CHEO_TRAI] - s * k_gan_y[TOF_CHEO_TRAI];
        float py = vi_tri->y + s * k_gan_x[TOF_CHEO_TRAI] + c * k_gan_y[TOF_CHEO_TRAI];
        float tot = 1e9f, x_dau = 0.0f, x_cuoi = 0.0f;
        for (float xt = CONG_T17_PHAI_CM + 8.0f; xt <= CONG_T16_TRAI_CM + 3.01f; xt += 0.25f) {
            float du = 1e9f;
            for (int f = -4; f <= 4; f++) {
                float a = vi_tri->th + k_goc_gan[TOF_CHEO_TRAI] + (float)f * (TOF_NUA_GOC_NHIN_RAD / 4.0f);
                float d = tia_cham_khoi(px, py, cosf(a), sinf(a), xt + DD_NUA_KHOI_CM - ox, 25.0f - oy);
                if (d >= 0.0f && d < du) {
                    du = d;
                }
            }
            float e = fabsf(du - r);
            if (e < tot - 0.2f) {
                tot = e;
                x_dau = x_cuoi = xt;
            } else if (e <= tot + 0.2f) {
                x_cuoi = xt;
                tot = e < tot ? e : tot;
            }
        }
        if (tot < 1.5f) {
            x16 = 0.5f * (x_dau + x_cuoi);
            thay = true;
        }
    }
    if (x16_ra != NULL) {
        *x16_ra = x16;
    }
    if (thay_ra != NULL) {
        *thay_ra = thay;
    }
    float xc = 0.5f * (CONG_T17_PHAI_CM + x16);
    /* T17 không đo được: giữ cách mặt phải T17 (map) ít nhất nửa thân + 1,5 cm */
    float x_min = CONG_T17_PHAI_CM + XE_NUA_RONG_TOF_CM + 1.5f;
    return xc < x_min ? x_min : (xc > CONG_X_CM + 2.0f ? CONG_X_CM + 2.0f : xc);
}

/* 01/12 06:20: qua khe T17-T16 bằng ToF. Xe nhìn thẳng xuống (-90 độ): ToF chéo trái nhìn xuống - đông (mặt trái T16),
 * ToF chéo phải nhìn xuống - tây (mặt phải T17). Ở giữa khe 20 cm cả hai đọc ~CONG_LUON_D0_MM. Lệch (+ = cần sang trái
 * xe = sang đông) đổi thành hướng đích quanh -90 độ; không dùng x của odometry. ToF trước gần hẳn một bên: tránh ra. */
bool cong_qua_lech(const uint16_t tof_mm[4], float *lech_ra)
{
    float lech = 0.0f;
    bool thay = false;
    const uint16_t dl = tof_mm[TOF_CHEO_TRAI], dr = tof_mm[TOF_CHEO_PHAI], fl = tof_mm[1], fr = tof_mm[2];

    if (dl >= TOF_RAC_MM && dl < CONG_LUON_THAY_MM) {
        lech += (float)dl - CONG_LUON_D0_MM;           /* gần T16 (bên trái xe): âm, sang phải */
        thay = true;
    }
    if (dr >= TOF_RAC_MM && dr < CONG_LUON_THAY_MM) {
        lech -= (float)dr - CONG_LUON_D0_MM;           /* gần T17 (bên phải xe): dương, sang trái */
        thay = true;
    }
    if (fl >= TOF_RAC_MM && fl < CONG_LUON_TRUOC_MM && (uint32_t)fl + 30U < (uint32_t)fr) {
        lech -= (float)(CONG_LUON_TRUOC_MM - fl);      /* vật trước - trái: sang phải */
        thay = true;
    }
    if (fr >= TOF_RAC_MM && fr < CONG_LUON_TRUOC_MM && (uint32_t)fr + 30U < (uint32_t)fl) {
        lech += (float)(CONG_LUON_TRUOC_MM - fr);      /* vật trước - phải: sang trái */
        thay = true;
    }
    *lech_ra = lech;
    return thay;
}

float cong_qua_w(const vi_tri_t *vi_tri, const uint16_t tof_mm[4])
{
    float lech;
    (void)cong_qua_lech(tof_mm, &lech);
    float g = CONG_LUON_K * lech;
    g = g > CONG_LUON_GOC_TOI_DA ? CONG_LUON_GOC_TOI_DA : (g < -CONG_LUON_GOC_TOI_DA ? -CONG_LUON_GOC_TOI_DA : g);
    float d = (-1.5707963f + g) - vi_tri->th;
    d = atan2f(sinf(d), cosf(d));
    float w = CONG_LUON_KW * d;
    return w > CONG_LUON_W_TOI_DA ? CONG_LUON_W_TOI_DA : (w < -CONG_LUON_W_TOI_DA ? -CONG_LUON_W_TOI_DA : w);
}

float cong_lan_sua_x(const vi_tri_t *vi_tri, const uint16_t tof_mm[4], float ox, float oy)
{
    int k_gan = -1;
    for (int k = 0; k < SO_TOF; k++) {
        if (tof_mm[k] >= TOF_RAC_MM && tof_mm[k] < CONG_LAN_SUA_TAM_MM && (k_gan < 0 || tof_mm[k] < tof_mm[k_gan])) {
            k_gan = k;
        }
    }
    if (k_gan < 0) {
        return 0.0f;
    }
    float hx, hy;
    tia_tof_cham(vi_tri, (uint8_t)k_gan, tof_mm[k_gan], &hx, &hy);
    hx += ox;
    hy += oy;
    /* Vật thật bên trái khe (T17 / T15, mặt phải x 150) hay bên phải (T16, mặt trái x 170): điểm chạm phải nằm trên
     * hoặc sau mặt đó, nên xe tưởng lệch ít nhất (mặt - điểm chạm).
     * 10:30 (Hưng, xe thật 09:08 / 09:53 / 10:22: "né vật 16 thay vì rẽ vào trong xe rẽ ra ngoài, out sân"; log: sửa
     * -8 cm mỗi lần): xe thật ở trên T16 (lệch phải), ToF trước thấy mặt trên T16 ở x tưởng < 160, trước đây bị coi là mặt
     * phải T17 / T15, sửa x sang trái, xe lái ra mép phải. Khối nào xét theo phía ToF và độ cao y điểm chạm (x điểm chạm
     * sai đúng vì xe lệch), và chỉ khi xe hướng xuống. */
    if (sinf(vi_tri->th) > -0.7f || hy < 6.0f) {
        return 0.0f;
    }
    /* Như trước: điểm chạm ở x tưởng < 160 là mặt phải T17 / T15, không thì mặt trái T16; trừ khi điểm chạm ở độ cao mặt
     * trên T16 (y 27..33, ở đó chỉ có T16) thì luôn là T16. */
    bool dong = hx >= CONG_X_CM || (hy >= CONG_T16_TREN_Y_CM - 3.0f && hy <= CONG_T16_TREN_Y_CM + 3.0f);
    float d = dong ? CONG_T16_TRAI_CM - hx : CONG_T17_PHAI_CM - hx;
    if (dong ? d < 0.0f : d > 0.0f) {
        return 0.0f;                                   /* điểm chạm đã đúng phía mặt khối: không sai */
    }
    if (fabsf(d) < 1.0f) {
        return 0.0f;
    }
    return d > CONG_LAN_SUA_TOI_DA_CM ? CONG_LAN_SUA_TOI_DA_CM : (d < -CONG_LAN_SUA_TOI_DA_CM ? -CONG_LAN_SUA_TOI_DA_CM : d);
}

uint8_t cong_lan_thang(float x_cm, float y_cm, float *xs, float *ys)
{
    /* 01/12 07:50 (xe thật 07:40): đường thẳng chéo từ (172, 45) về (160, -16) cắt góc trên trái T16. */
    uint8_t n = 0U;
    xs[n] = x_cm;
    ys[n] = y_cm;
    n++;
    float yc = y_cm - 2.0f < CONG_LAN_CAN_Y_CM ? y_cm - 2.0f : CONG_LAN_CAN_Y_CM;
    if (fabsf(x_cm - CONG_X_CM) > CONG_LAN_CAN_LECH_CM && y_cm > CONG_T16_TREN_Y_CM &&
        hypotf(x_cm - CONG_X_CM, y_cm - yc) >= CONG_LAN_CAN_DOAN_CM) {
        xs[n] = CONG_X_CM;
        ys[n] = yc;
        n++;
    }
    xs[n] = CONG_X_CM;
    ys[n] = CONG_RA_Y_CM;
    n++;
    return n;
}

float vn_khe_duong(const duong_t *duong, float s_tu, float cx, float cy)
{
    float l = duong_chieu_dai_cm(duong), kc = 1e9f;
    for (float s = s_tu < 0.0f ? 0.0f : s_tu; s <= l; s += 1.0f) {
        float x, y;
        duong_diem_tai(duong, s, &x, &y);
        float k = kc_hop(x, y, cx, cy);
        kc = k < kc ? k : kc;
    }
    return kc;
}

bool cong_trong_lan(const vi_tri_t *vi_tri, float ox, float oy)
{
    return vi_tri->x + ox > CONG_LAN_X0_CM && vi_tri->y + oy < CONG_LAN_TREN_Y_CM + 3.0f && sinf(vi_tri->th) < -0.8f;
}

void cong_bat_dau_xoay(cong_t *c)
{
    c->pha = CONG_XOAY;
    c->huong = -1.5707963f;
    c->sau_xoay = CONG_DO;
    c->dem = 0U;
}

bool cong_buoc(cong_t *c, const vi_tri_t *vi_tri, uint16_t mm_cheo_trai, float ox, float oy, float w_truoc, float dt, float *v, float *w,
               bool *vao_qua)
{
    *v = 0.0f;
    *w = 0.0f;
    *vao_qua = false;
    if (c->pha == CONG_XOAY) {
        float d = c->huong - vi_tri->th;
        float sai = atan2f(sinf(d), cosf(d));
        *w = xoay_em(w_truoc, sai, dt);
        if (fabsf(sai) < CONG_GOC_RAD) {
            if (++c->dem >= 2U) {
                *w = 0.0f;
                c->dem = 0U;
                c->pha = c->sau_xoay;
                c->t_s = 0.0f;
                c->tong_mm = 0.0f;
                c->so_mm = 0U;
                c->x0 = vi_tri->x;
                c->y0 = vi_tri->y;
                if (c->pha == CONG_QUA) {
                    *vao_qua = true;
                    return false;
                }
            }
        } else {
            c->dem = 0U;
        }
        return true;
    }
    if (c->pha == CONG_DO) {
        if (c->so_mm == 0U && c->t_s == 0.0f && vi_tri->y + oy > CONG_DO_Y_CM) {
            float d = -1.5707963f - vi_tri->th;
            *v = 4.0f;                                 /* nhích xuống tới chỗ đo, giữ hướng */
            *w = 3.0f * atan2f(sinf(d), cosf(d));
            return true;
        }
        c->t_s += dt;
        if (mm_cheo_trai > 0U && mm_cheo_trai < CONG_THAY_MM) {
            c->tong_mm += (float)mm_cheo_trai;
            c->so_mm++;
        }
        if (c->t_s * 1000.0f < (float)CONG_DO_MS) {
            return true;
        }
        uint16_t tb = c->so_mm > 0U ? (uint16_t)(c->tong_mm / (float)c->so_mm + 0.5f) : 0U;
        bool thay = false;
        c->xc = cong_tam_x(vi_tri, tb, ox, oy, &c->x16, &thay);
        c->sua_x = 0.0f;
        if (CONG_SUA_VI_TRI && thay && fabsf(CONG_T16_TRAI_CM - c->x16) <= CONG_SUA_TOI_DA_CM) {
            /* 01/12: chênh map - đo là sai số vị trí xe (+ = xe thật ở bên phải chỗ xe tưởng). Bên gọi dời
             * odometry chừng này; tâm khe theo map. */
            c->sua_x = CONG_T16_TRAI_CM - c->x16;
            c->xc = CONG_X_CM;
        }
        /* 01/12 06:20: CONG_LUON_BAT: đi thẳng vào pha qua khe, căn giữa bằng ToF (cong_qua_w), không lùi - dời ngang */
        if (CONG_LUON_BAT || fabsf(c->xc - (vi_tri->x + ox + c->sua_x)) < CONG_LECH_CM) {
            c->pha = CONG_QUA;
            *vao_qua = true;
            return false;
        }
        c->pha = CONG_LUI;
        c->x0 = vi_tri->x + c->sua_x;                  /* chỗ xe sau khi bên gọi dời odometry */
        c->y0 = vi_tri->y;
        return true;
    }
    if (c->pha == CONG_LUI) {
        *v = -CONG_CHAM_CMS;
        if (hypotf(vi_tri->x - c->x0, vi_tri->y - c->y0) >= CONG_LUI_CM) {
            float d = c->xc - (vi_tri->x + ox);
            c->huong = atan2f(-CONG_TIEN_DOC_CM, d);
            c->quang = hypotf(d, CONG_TIEN_DOC_CM);
            c->sau_xoay = CONG_TIEN;
            c->pha = CONG_XOAY;
            c->dem = 0U;
            *v = 0.0f;
        }
        return true;
    }
    if (c->pha == CONG_TIEN) {
        float d = c->huong - vi_tri->th;
        *v = CONG_CHAM_CMS;
        *w = 3.0f * atan2f(sinf(d), cosf(d));   /* giữ hướng */
        if (hypotf(vi_tri->x - c->x0, vi_tri->y - c->y0) >= c->quang) {
            *v = 0.0f;
            *w = 0.0f;
            c->huong = -1.5707963f;
            c->sau_xoay = CONG_QUA;
            c->pha = CONG_XOAY;
            c->dem = 0U;
        }
        return true;
    }
    return false;
}

bool luat_o4_nap(vat_ngau_t *vn, const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm, float ox, float oy)
{
    if (vn->o4 != 0 || cam_bien >= SO_TOF) {
        return false;
    }
    const float cx = k_luat_o[3][0] - ox, cy = k_luat_o[3][1] - oy;   /* tâm ô 4, toạ độ đường */
    float c = cosf(vi_tri->th), s = sinf(vi_tri->th);
    float px = vi_tri->x + c * k_gan_x[cam_bien] - s * k_gan_y[cam_bien];
    float py = vi_tri->y + s * k_gan_x[cam_bien] + c * k_gan_y[cam_bien];
    float a = vi_tri->th + k_goc_gan[cam_bien], dx = cosf(a), dy = sinf(a);
    float t = (cx - px) * dx + (cy - py) * dy;                        /* tâm ô chiếu lên tia */
    float lech = fabsf((cx - px) * dy - (cy - py) * dx);              /* tâm ô cách tia */
    if (t <= DD_NUA_KHOI_CM || t > LUOT2_O4_TAM_CM || lech > LUOT2_O4_LOI_CM) {
        return false;                                                 /* tia không đi qua lõi ô 4 */
    }
    float d = tia_cham_khoi(px, py, dx, dy, cx, cy);                  /* tới mặt khối nếu ô 4 có khối */
    if (d < 0.0f) {
        return false;
    }
    float r = khoang_cach_mm >= TOF_RAC_MM && khoang_cach_mm < 0xFFFFU ? 0.1f * (float)khoang_cach_mm : 1e9f;
    const float hx = px + r * dx + ox, hy = py + r * dy + oy;         /* điểm chạm, toạ độ sân */
    if (fabsf(r - d) <= LUOT2_O4_KHOP_CM && kc_hop(hx, hy, k_luat_o[3][0], k_luat_o[3][1]) <= LUOT2_O4_SAT_CM &&
        kc_hop(hx, hy, k_luat_o[1][0], k_luat_o[1][1]) >= LUOT2_O4_XA_O2_CM && !tia_tof_cham_khoi_co_dinh(vi_tri, cam_bien, khoang_cach_mm)) {
        vn->o4_trong = 0U;
        if (++vn->o4_co >= LUOT2_O4_CO) {
            vn->o4 = 1;
            vn->luat_mask |= 0x08U;
            if (!vn->co) {
                vn_chot_tai(vn, cx, cy);
            }
            return true;
        }
    } else if (r > d + LUOT2_O4_DU_CM) {
        vn->o4_co = 0U;
        if (++vn->o4_trong >= LUOT2_O4_TRONG) {
            vn->o4 = -1;
        }
    }
    return false;
}
