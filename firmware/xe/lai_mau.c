/******************************************************************************
 * lai_mau.c - LÁI MẪU RỒI CHẠY LẠI (Teach-and-Repeat)
 * Lượt 1 ghi lại đường người lái, Lượt 2 xe chạy lại; sửa lệch bằng ToF; đi vòng vật lạ.
 * Gộp từ các file gốc: navigation/path_rec.c, navigation/path_smooth.c
 ******************************************************************************/

#include <math.h>
#include <stdlib.h>

#include "xe.h"

/* ===================================================================== */
/* Ghi, lưu, chạy lại đường lái mẫu  (file gốc: navigation/path_rec.c) */
/* ===================================================================== */

#define DUNG_SO_DIEM_TOI_THIEU   5U      /* 10 cm: ngắn hơn là bấm nút nhầm */
#define DUNG_BUOC_MM      20U     /* bộ bám đường cần các điểm cách đều: quãng = chỉ số * bước */
#define LAM_MUOT_NUA        4       /* trung bình trượt +-8 cm, giống gen_golden_path.py */
#define LAM_MUOT_SO_LUOT      2
#define LUI_KHOANG       2U      /* so các dây cung 4 cm, từng bước 2 cm riêng lẻ chỉ là nhiễu */
#define LUI_COS        (-0.5f) /* gắt hơn 120 độ: xe đã lùi lại */
#define TOC_DO_MAX_BANG_CMS     45U     /* duong_toc_do_max_tai() cộng thêm giới hạn gia tốc ngang lúc chạy */

/* Sửa bằng ToF. Cửa sổ áp lên số đo lúc lái mẫu: xe trôi xa vật sẽ đọc xa hơn, đó đúng
 * là trường hợp cần sửa. */
#define SUA_TOI_THIEU_MM         30
#define SUA_TOI_DA_MM         500     /* lượt chạy lại thứ 3 chỉ có một đoạn dùng được với 300: quá muộn để giúp */
#define SUA_CHENH_TOI_DA_MM    60      /* chênh hơn mức này là vật khác, không phải độ lệch */
#define SUA_KHOANG           2       /* +-4 cm dọc theo đường */
#define SUA_DOC_TOI_DA_MM   140     /* dốc hơn là mép vật; đoạn tiến tới hộp đo được khoảng 130 */
#define SUA_SIN_TIA        0.707f  /* sin 45 độ (ToF chéo +-45 độ, J3/J6): mặt vật vuông góc với tia, độ lệch nhỏ nhất khớp được */
#define SUA_BUOC_TOI_DA_CM    0.2f
/* Sửa theo chiều dọc bằng ToF phía trước (thay cho cách lùi theo tường gần near_wall()
 * của micromouse-hust trên sàn trống): chỉ khi số đo lúc lái mẫu giảm nhanh đúng bằng
 * tốc độ xe chạy, tức là có mặt vật ngay phía trước. Mỗi 2*SUA_KHOANG điểm. */
#define DOC_DOC_MM       (2 * SUA_KHOANG * (int)DUNG_BUOC_MM)
#define DOC_DOC_TOI_THIEU_MM   (DOC_DOC_MM * 6 / 10)
#define DOC_DOC_TOI_DA_MM   (DOC_DOC_MM * 14 / 10)
#define XP_HAI_BEN_MM     20      /* hai ToF chéo phải khớp nhau về độ lệch xuất phát trong mức này */

/* Đi vòng. Rộng bao nhiêu lấy từ tham số: xe không nhìn thấy vạch băng dính. */
#define NE_VUOT_QUA_CM       13.0f   /* điểm chạm là mặt gần của vật: phải vượt qua khối 10 cm và phần đuôi */
#define NE_DAN_TRUOC_CM       3.0f    /* phải ra rộng trước mặt gần: góc bo cắt vào phía trong */
#define NE_NHAP_LAI_TOI_THIEU_CM 20.0f
#define NE_NHAP_LAI_KHOANG_CM 8.0f    /* điểm nhập lại phải nằm xa hơn nhánh ngang đoạn này */
#define NE_NHAP_LAI_TOI_DA_CM 35.0f   /* xa hơn mức này là bỏ qua những đoạn chưa ai lái: thà bỏ cuộc */
#define NE_KHOANG_TRONG_TOI_THIEU_MM   150U
#define NE_KHONG_CO_MM       600     /* giá trị coi là "không thấy gì" */
#define NE_TROI_MM      30      /* dưới mức này là xe đang ở đúng chỗ lúc lái mẫu */
#define NE_NHIN_CM       8       /* số đo lái mẫu quanh s, về hai phía */
#define TRUOC_SO_DIEM_NHIN       3       /* +-6 cm dọc theo đường */
#define TRUOC_GIONG_MM        60      /* số đo lái mẫu gần như vậy là cùng một vật */
#define HANG_RAO_CUA_SO_CM      40.0f   /* không bao giờ đo so với phía xa của chữ U */

static diem_duong_t s_diem[LAI_MAU_SO_DIEM_TOI_DA];
static uint8_t s_tof_tho[4][LAI_MAU_SO_DIEM_TOI_DA];
static uint8_t s_tof_hien[4] = { LAI_MAU_TOF_KHONG, LAI_MAU_TOF_KHONG, LAI_MAU_TOF_KHONG, LAI_MAU_TOF_KHONG };
static uint16_t s_n;
static bool s_sang;
static float s_x_cuoi, s_y_cuoi;

static diem_duong_t s_tam[2][LAI_MAU_SO_DIEM_TOI_DA];
static anh_lai_mau_t s_anh;
static uint8_t s_toc_do_max[LAI_MAU_SO_DIEM_TOI_DA];
static const uint16_t s_moc[1] = { 0U };
static duong_t s_nhin;
static bool s_hop_le;

static uint8_t ma_tof(uint16_t mm)
{
    return (mm < SUA_TOI_THIEU_MM || mm > SUA_TOI_DA_MM) ? LAI_MAU_TOF_KHONG : (uint8_t)(mm / 2U);
}

/* Gắn số đo ToF hiện tại vào điểm đang ghi. */
void lai_mau_dat_tof(uint16_t trai_mm, uint16_t phai_mm, uint16_t truoc_trai_mm, uint16_t truoc_phai_mm)
{
    s_tof_hien[0] = ma_tof(trai_mm);
    s_tof_hien[1] = ma_tof(phai_mm);
    s_tof_hien[LAI_MAU_TOF_TRUOC_TRAI] = ma_tof(truoc_trai_mm);
    s_tof_hien[LAI_MAU_TOF_TRUOC_PHAI] = ma_tof(truoc_phai_mm);
}

/* Bắt đầu ghi đường khi đang lái tay (Lượt 1). */
void lai_mau_bat_dau(void)
{
    s_n = 0U;
    for (unsigned k = 0U; k < 4U; k++) {
        s_tof_hien[k] = LAI_MAU_TOF_KHONG;
    }
    s_sang = true;
}

/* Dừng ghi. */
void lai_mau_dung(void) { s_sang = false; }
/* Có đang ghi đường không. */
bool lai_mau_dang_dung(void) { return s_sang; }
/* Số điểm đã ghi. */
uint16_t lai_mau_so_diem(void) { return s_n; }
/* Mảng các điểm đã ghi. */
const diem_duong_t *lai_mau_diem(void) { return s_diem; }

/* Ghi thêm 1 điểm (mỗi 2 cm) kèm số đo ToF. */
void lai_mau_nap_diem(float x_cm, float y_cm)
{
    if (!s_sang || s_n >= LAI_MAU_SO_DIEM_TOI_DA) {
        return;
    }
    if (s_n > 0U) {
        float dx = x_cm - s_x_cuoi, dy = y_cm - s_y_cuoi;

        if (dx * dx + dy * dy < LAI_MAU_BUOC_CM * LAI_MAU_BUOC_CM) {
            return;
        }
    }
    s_diem[s_n].x_mm = (int16_t)lroundf(x_cm * 10.0f);
    s_diem[s_n].y_mm = (int16_t)lroundf(y_cm * 10.0f);
    for (unsigned k = 0U; k < 4U; k++) {
        s_tof_tho[k][s_n] = s_tof_hien[k];
    }
    s_n++;
    s_x_cuoi = x_cm;
    s_y_cuoi = y_cm;
}

static void cong_bo(uint16_t n)
{
    for (uint16_t i = 0U; i < n; i++) {
        s_toc_do_max[i] = TOC_DO_MAX_BANG_CMS;
    }
    s_nhin.diem = s_anh.diem;
    s_nhin.toc_do_max_cms = s_toc_do_max;
    s_nhin.moc_s_mm = s_moc;
    s_nhin.n = n;
    s_nhin.buoc_mm = DUNG_BUOC_MM;
    s_hop_le = true;
}

/* Trung bình trượt; cửa sổ co lại ở hai đầu nên hai đầu giữ nguyên chỗ. */
static void lam_muot(const diem_duong_t *in, diem_duong_t *ra, uint16_t n)
{
    for (int i = 0; i < (int)n; i++) {
        int w = LAM_MUOT_NUA;
        int32_t sx = 0, sy = 0;

        if (w > i) {
            w = i;
        }
        if (w > (int)n - 1 - i) {
            w = (int)n - 1 - i;
        }
        for (int k = i - w; k <= i + w; k++) {
            sx += in[k].x_mm;
            sy += in[k].y_mm;
        }
        ra[i].x_mm = (int16_t)lroundf((float)sx / (float)(2 * w + 1));
        ra[i].y_mm = (int16_t)lroundf((float)sy / (float)(2 * w + 1));
    }
}

/* Làm mượt đường vừa ghi và lưu vào flash. */
const char *lai_mau_dung_duong(void)
{
    if (s_n < DUNG_SO_DIEM_TOI_THIEU) {
        return "too short";
    }
    for (uint16_t i = LUI_KHOANG; i + LUI_KHOANG < s_n; i++) {
        float ax = (float)(s_diem[i].x_mm - s_diem[i - LUI_KHOANG].x_mm);
        float ay = (float)(s_diem[i].y_mm - s_diem[i - LUI_KHOANG].y_mm);
        float bx = (float)(s_diem[i + LUI_KHOANG].x_mm - s_diem[i].x_mm);
        float by = (float)(s_diem[i + LUI_KHOANG].y_mm - s_diem[i].y_mm);
        float la = sqrtf(ax * ax + ay * ay), lb = sqrtf(bx * bx + by * by);

        if (la > 1.0f && lb > 1.0f && (ax * bx + ay * by) / (la * lb) < LUI_COS) {
            return "the car backed up: drive it again without reversing";
        }
    }

    const diem_duong_t *in = s_diem;
    for (int p = 0; p < LAM_MUOT_SO_LUOT; p++) {
        lam_muot(in, s_tam[p], s_n);
        in = s_tam[p];
    }

    /* Đi dọc đường gấp khúc đã làm mượt và cứ mỗi DUNG_BUOC_MM thì phát ra một điểm. Lái
     * nhanh làm các điểm thô cách nhau hơn 2 cm (70 điểm thô ra 73 điểm ở đây), nên vòng
     * lặp có giới hạn riêng: một vòng 3 m còn xa mới tới bảng 10 m. */
    uint16_t n = 0U;
    float tiep = 0.0f, da_di = 0.0f;

    for (uint16_t i = 0U; i + 1U < s_n; i++) {
        float ax = (float)in[i].x_mm, ay = (float)in[i].y_mm;
        float ex = (float)in[i + 1U].x_mm - ax, ey = (float)in[i + 1U].y_mm - ay;
        float doan = sqrtf(ex * ex + ey * ey);

        while (doan > 1e-3f && tiep <= da_di + doan && n < LAI_MAU_SO_DIEM_TOI_DA) {
            float t = (tiep - da_di) / doan;

            uint16_t gan = t < 0.5f ? i : (uint16_t)(i + 1U);

            s_anh.diem[n].x_mm = (int16_t)lroundf(ax + t * ex);
            s_anh.diem[n].y_mm = (int16_t)lroundf(ay + t * ey);
            for (unsigned k = 0U; k < 4U; k++) {
                s_anh.tof[k][n] = s_tof_tho[k][gan];
            }
            n++;
            tiep += (float)DUNG_BUOC_MM;
        }
        da_di += doan;
    }
    if (n < 3U) {
        s_hop_le = false;
        return "too short";
    }
    cong_bo(n);
    return NULL;
}

/* Đường lái mẫu đã lưu (NULL nếu chưa có - khi đó xe dùng golden path). */
const duong_t *lai_mau_duong(void) { return s_hop_le ? &s_nhin : NULL; }

/* Ảnh dữ liệu đường (để lưu flash). */
const anh_lai_mau_t *lai_mau_anh(void) { return &s_anh; }

/* Mã kiểm tra dữ liệu đường. */
uint32_t lai_mau_crc(const anh_lai_mau_t *anh)
{
    uint32_t h = 2166136261U;              /* băm FNV-1a */
    const uint8_t *b = (const uint8_t *)anh;

    for (uint32_t i = 0U; i < (uint32_t)sizeof(*anh); i++) {
        h = (h ^ b[i]) * 16777619U;
    }
    return h;
}

/* Nạp đường đã lưu từ flash lúc khởi động. */
bool lai_mau_nap_flash(const anh_lai_mau_t *anh, uint16_t n, uint32_t crc)
{
    if (n < 3U || n > LAI_MAU_SO_DIEM_TOI_DA || lai_mau_crc(anh) != crc) {
        return false;
    }
    s_anh = *anh;
    cong_bo(n);
    return true;
}

/* Xoá đường đã lưu. */
void lai_mau_xoa(void) { s_hop_le = false; }

static int hien_thoi_mm(uint16_t mm) { return mm >= NE_KHONG_CO_MM ? NE_KHONG_CO_MM : (int)mm; }

/* Vật gần nhất đã thấy lúc lái mẫu ở phía này quanh s, theo mm. */
static int lm_gan_mm(uint8_t ben, float s_cm)
{
    int i0 = (int)lroundf((s_cm - (float)NE_NHIN_CM) * 10.0f / (float)DUNG_BUOC_MM);
    int i1 = (int)lroundf((s_cm + (float)NE_NHIN_CM) * 10.0f / (float)DUNG_BUOC_MM);
    int tot_nhat = NE_KHONG_CO_MM;

    if (i0 < 0) {
        i0 = 0;
    }
    if (i1 > (int)s_nhin.n - 1) {
        i1 = (int)s_nhin.n - 1;
    }
    for (int i = i0; i <= i1; i++) {
        if (s_anh.tof[ben][i] != LAI_MAU_TOF_KHONG && 2 * (int)s_anh.tof[ben][i] < tot_nhat) {
            tot_nhat = 2 * (int)s_anh.tof[ben][i];
        }
    }
    return tot_nhat;
}

/* ToF trước thấy vật mà lúc lái mẫu không có (vật mới chắn đường). */
bool lai_mau_vat_la_phia_truoc(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm)
{
    return lai_mau_khac_lan1(phia_truoc, s_cm, khoang_cach_mm, TRUOC_GIONG_MM);
}

bool lai_mau_gan_hon_lan1(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm, int hon_mm)
{
    if (!s_hop_le || phia_truoc > LAI_MAU_TOF_TRUOC_PHAI) {
        return false;
    }
    int c = (int)lroundf(s_cm * 10.0f / (float)DUNG_BUOC_MM);

    /* Gần hơn mọi số đo Lượt 1 quanh s ít nhất hon_mm (Lượt 1 không thấy gì cũng tính là xa). */
    for (int i = c - TRUOC_SO_DIEM_NHIN; i <= c + TRUOC_SO_DIEM_NHIN; i++) {
        if (i < 0 || i >= (int)s_nhin.n || s_anh.tof[phia_truoc][i] == LAI_MAU_TOF_KHONG) {
            continue;
        }
        if ((int)khoang_cach_mm > 2 * (int)s_anh.tof[phia_truoc][i] - hon_mm) {
            return false;
        }
    }
    return true;
}

bool lai_mau_khac_lan1(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm, int giong_mm)
{
    if (!s_hop_le || phia_truoc > LAI_MAU_TOF_TRUOC_PHAI) {   /* 0, 1 = chéo trái/phải; 2, 3 = trước */
        return false;
    }
    int c = (int)lroundf(s_cm * 10.0f / (float)DUNG_BUOC_MM);

    for (int i = c - TRUOC_SO_DIEM_NHIN; i <= c + TRUOC_SO_DIEM_NHIN; i++) {
        if (i < 0 || i >= (int)s_nhin.n || s_anh.tof[phia_truoc][i] == LAI_MAU_TOF_KHONG) {
            continue;
        }
        int d = (int)khoang_cach_mm - 2 * (int)s_anh.tof[phia_truoc][i];

        if (d >= -giong_mm && d <= giong_mm) {
            return false;
        }
    }
    return true;
}

/* Một điểm nằm cách đoạn đường lái mẫu quanh s bao xa. */
static float kc_hang_rao(float x, float y, float s_cm)
{
    float d;

    (void)duong_chieu_xe(&s_nhin, x, y, s_cm - HANG_RAO_CUA_SO_CM, s_cm + HANG_RAO_CUA_SO_CM, &d);
    return d;
}

/* Chọn đi vòng bên trái hay bên phải vật chắn. */
int lai_mau_ben_ne(float s_cm, uint16_t trai_mm, uint16_t phai_mm)
{
    int ben;

    if (!s_hop_le) {
        return 0;
    }
    int l = hien_thoi_mm(trai_mm), r = hien_thoi_mm(phai_mm);
    int troi = (l - lm_gan_mm(0U, s_cm)) - (r - lm_gan_mm(1U, s_cm));

    if (troi > NE_TROI_MM) {
        ben = 1;                       /* xa vật bên trái hơn lúc lái mẫu: xe đang lệch phải so với đường */
    } else if (troi < -NE_TROI_MM) {
        ben = -1;
    } else if (l == r) {
        ben = 1;
    } else {
        ben = l > r ? 1 : -1;
    }
    return (ben > 0 ? l : r) >= (int)NE_KHOANG_TRONG_TOI_THIEU_MM ? ben : 0;
}

/* Dựng đường vòng ngắn quanh vật rồi nhập lại đường lái mẫu. */
bool lai_mau_duong_ne(float x, float y, float th, float hx, float hy, int ben,
                          diem_duong_t dong[LAI_MAU_NE_SO_DIEM], float *s_nhap_lai_cm)
{
    if (!s_hop_le || (ben != 1 && ben != -1)) {
        return false;
    }
    float c = cosf(th), s = sinf(th);
    float ne_rong = tham_so_xe()->ne_sang_ben_cm * (float)ben;
    float ax = hx - s * ne_rong - c * NE_DAN_TRUOC_CM;
    float ay = hy + c * ne_rong - s * NE_DAN_TRUOC_CM;
    float bx = ax + c * (NE_DAN_TRUOC_CM + NE_VUOT_QUA_CM), by = ay + s * (NE_DAN_TRUOC_CM + NE_VUOT_QUA_CM);
    float do_dai = duong_chieu_dai_cm(&s_nhin);
    float s_cham = duong_chieu_xe(&s_nhin, hx, hy, 0.0f, do_dai, NULL);

    if (kc_hang_rao(ax, ay, s_cham) > tham_so_xe()->hang_rao_cm || kc_hang_rao(bx, by, s_cham) > tham_so_xe()->hang_rao_cm) {
        return false;
    }
    /* Đo dọc theo đường, không theo hướng xe: ở khúc chữ S, xe chĩa lệch 40 độ sẽ thấy "đã
     * qua vật" xa thêm 70 cm, băng qua những đoạn chưa ai lái. */
    float tan = duong_huong_tai(&s_nhin, s_cham);
    float tc = cosf(tan), ts = sinf(tan);
    float qua = bx * tc + by * ts + NE_NHAP_LAI_KHOANG_CM;

    for (float rs = s_cham + NE_NHAP_LAI_TOI_THIEU_CM;; rs += 2.0f) {
        float rx, ry;

        if (rs > do_dai || rs > s_cham + NE_NHAP_LAI_TOI_DA_CM) {
            return false;
        }
        duong_diem_tai(&s_nhin, rs, &rx, &ry);
        if (rx * tc + ry * ts >= qua) {
            dong[0].x_mm = (int16_t)lroundf(x * 10.0f);
            dong[0].y_mm = (int16_t)lroundf(y * 10.0f);
            dong[1].x_mm = (int16_t)lroundf(ax * 10.0f);
            dong[1].y_mm = (int16_t)lroundf(ay * 10.0f);
            dong[2].x_mm = (int16_t)lroundf(bx * 10.0f);
            dong[2].y_mm = (int16_t)lroundf(by * 10.0f);
            dong[3].x_mm = (int16_t)lroundf(rx * 10.0f);
            dong[3].y_mm = (int16_t)lroundf(ry * 10.0f);
            *s_nhap_lai_cm = rs;
            return true;
        }
    }
}

/* Né khi tới gần: chọn hướng theo cảm biến nào thấy vật. Thứ tự cảm biến: chéo trái
 * (+40 độ), trước trái (+10), trước phải (-10), chéo phải (-40).
 *
 *   Thấy vật                         Né
 *   chỉ trước trái (± chéo trái)     PHẢI  (vật lệch trái)
 *   chỉ trước phải (± chéo phải)     TRÁI  (vật lệch phải)
 *   hai trước                        bên chéo KHÔNG thấy vật; cả hai chéo trống thì bên
 *                                    chéo đọc xa hơn (rộng hơn)
 *   hai trước + chéo trái            PHẢI
 *   hai trước + chéo phải            TRÁI
 *   cả hai chéo (dù 1 hay 2 trước)   bên có chéo + trước xa hơn; cả hai chéo < NE_GAN_KET_MM
 *                                    thì 0: kẹt hai bên, không né
 *   không ToF trước nào              0: vật ở bên cạnh, không chắn đường
 */
int lai_mau_chon_ben_gan(uint16_t cheo_trai, uint16_t truoc_trai, uint16_t truoc_phai, uint16_t cheo_phai)
{
    bool tt = truoc_trai <= NE_GAN_TRUOC_THAY_MM, tp = truoc_phai <= NE_GAN_TRUOC_THAY_MM;
    bool ct = cheo_trai <= NE_GAN_CHEO_THAY_MM, cp = cheo_phai <= NE_GAN_CHEO_THAY_MM;
    int ben;

    if (!tt && !tp) {
        return 0;
    }
    if (ct && cp) {
        /* Cả hai chéo thấy: thường là cùng một mặt vật (nón ToF 25 độ), không phải kẹt.
         * Chỉ bỏ cuộc khi cả hai chéo đều sát; còn lại chọn bên có tổng chéo + trước xa hơn
         * (ToF trước bên đó xa hơn = phần vật bên đó lùi xa hơn). Xe thật 22/11: DL 61 FL 91
         * FR 44 DR 70 mm, bản cũ dừng "blocked near". */
        if (cheo_trai < NE_GAN_KET_MM && cheo_phai < NE_GAN_KET_MM) {
            return 0;
        }
        uint32_t trai = (uint32_t)cheo_trai + truoc_trai, phai = (uint32_t)cheo_phai + truoc_phai;
        return trai >= phai ? 1 : -1;
    }
    if (tt && !tp) {
        ben = -1;
    } else if (tp && !tt) {
        ben = 1;
    } else if (ct) {
        ben = -1;
    } else if (cp) {
        ben = 1;
    } else {
        ben = cheo_trai >= cheo_phai ? 1 : -1;
    }
    /* Bên định né mà ToF chéo bên đó cũng thấy vật thì đổi sang bên kia (bên kia trống,
     * vì trường hợp kẹt cả hai bên đã bị loại ở trên). */
    if ((ben > 0 && ct) || (ben < 0 && cp)) {
        ben = -ben;
    }
    return ben;
}

/* ---- Bộ "luồn" qua vật khi tới gần ------------------------------------------------ */
static float goc_lech(float a)
{
    return atan2f(sinf(a), cosf(a));
}

static float kep(float v, float m)
{
    return v > m ? m : (v < -m ? -m : v);
}

/* Bắt đầu luồn: nhớ chỗ đứng, hướng đường dạy và bên né. */
void lai_mau_luon_bat_dau(luon_t *l, float x, float y, float th_duong, int ben, float ngang_cm, float con_lai_cm)
{
    l->pha = LUON_LUI;
    l->ben = ben >= 0 ? 1 : -1;
    l->ngang = (float)l->ben * ngang_cm;
    l->doc_lui = -1e9f;
    l->con_lai = con_lai_cm;
    l->dem_moi = 0U;
    l->so_lan_doi = 0U;
    l->lui_them = 0.0f;
    l->da_lui_them = false;
    l->x0 = x;
    l->y0 = y;
    l->th0 = th_duong;
    l->t = 0.0f;
    l->vuot_tu = 0.0f;
    l->mat_dau = -1e9f;
    l->da_thay = false;
}

/* Xoay tại chỗ về hướng `dich`: true khi đã tới (lệch < 3 độ). */
static bool xoay_toi(float th, float dich, float *v, float *w)
{
    float e = goc_lech(dich - th);

    *v = 0.0f;
    *w = kep(3.0f * e, LUON_XOAY_RADS);
    if (fabsf(*w) < 0.6f) {
        *w = e > 0.0f ? 0.6f : -0.6f;  /* đủ mạnh để thắng ma sát tĩnh */
    }
    return fabsf(e) < 0.05f;
}

/* Đang luồn mà gặp vật mới phía trước: chọn lại bên, đổi đích ngang (trong hàng rào), lùi
 * rồi luồn lại. false: không còn đường (bên gọi cho xe dừng). */
static bool luon_doi_huong(luon_t *l, float ngang, const uint16_t tof_mm[4])
{
    int ben = lai_mau_chon_ben_gan(tof_mm[0], tof_mm[1], tof_mm[2], tof_mm[3]);

    if (l->so_lan_doi >= LUON_DOI_TOI_DA) {
        return false;
    }
    if (ben == 0) {
        ben = ngang > 0.0f ? -1 : 1;          /* không rõ: về phía đường dạy */
    }
    /* Đích ngang: cùng phía thì xa thêm LUON_NGANG_CM; sang phía bên kia đường dạy thì làn
     * đối xứng (vật cũ còn chắn ở giữa). Ra ngoài hàng rào thì thử bên kia. */
    float dich = (float)ben * ngang > 0.0f ? ngang + (float)ben * LUON_NGANG_CM : (float)ben * LUON_NGANG_CM;
    if (fabsf(dich) > LUON_RAO_CM) {
        ben = -ben;
        dich = (float)ben * ngang > 0.0f ? ngang + (float)ben * LUON_NGANG_CM : (float)ben * LUON_NGANG_CM;
        if (fabsf(dich) > LUON_RAO_CM) {
            return false;
        }
    }
    l->so_lan_doi++;
    l->pha = LUON_LUI;
    l->ben = ben;
    l->ngang = dich;
    l->doc_lui = -1e9f;
    l->t = 0.0f;
    l->dem_moi = 0U;
    l->mat_dau = -1e9f;
    l->da_thay = false;
    l->lui_them = 0.0f;
    l->da_lui_them = false;
    return true;
}

/* Có điểm chạm tia ToF nào nằm trong làn xe đang chạy (theo hướng th của xe) và cách mũi
 * <= LUON_CHAN_TRUOC_CM? Bắt cả góc vật lấn vào làn mà ToF trước (chụm giữa) không thấy. */
static bool lan_bi_chan(float x, float y, float th, const uint16_t tof_mm[4])
{
    vi_tri_t vt = { 0 };
    float c = cosf(th), s = sinf(th);

    vt.x = x;
    vt.y = y;
    vt.th = th;
    for (uint8_t i = 0U; i < 4U; i++) {
        float hx, hy;
        if (tof_mm[i] >= 2000U) {
            continue;
        }
        tia_tof_cham(&vt, i, tof_mm[i], &hx, &hy);
        float truoc = (hx - x) * c + (hy - y) * s - XE_MUI_CM;
        float ngang = -(hx - x) * s + (hy - y) * c;
        if (truoc > -1.0f && truoc <= LUON_CHAN_TRUOC_CM && fabsf(ngang) <= XE_NUA_RONG_CM + LUON_CHAN_LE_CM) {
            return true;
        }
    }
    return false;
}

/* Một bước luồn. Lệch ngang/dọc đo theo đường mốc: qua điểm đường dạy chỗ bắt đầu, hướng th0. */
pha_luon_t lai_mau_luon_buoc(luon_t *l, float x, float y, float th, const uint16_t tof_mm[4], float dt,
                             float *v, float *w)
{
    float c = cosf(l->th0), s = sinf(l->th0);
    float doc = (x - l->x0) * c + (y - l->y0) * s;
    float ngang = -(x - l->x0) * s + (y - l->y0) * c;      /* + = bên trái đường */
    uint16_t truoc = tof_mm[1] < tof_mm[2] ? tof_mm[1] : tof_mm[2];
    /* Phía có vật = phía ngược bên né: né trái thì vật ở bên phải xe. */
    uint16_t cheo_vat = l->ben > 0 ? tof_mm[3] : tof_mm[0];
    uint16_t truoc_vat = l->ben > 0 ? tof_mm[2] : tof_mm[1];

    *v = 0.0f;
    *w = 0.0f;
    l->t += dt;
    switch (l->pha) {
    case LUON_LUI:
        if (l->doc_lui < -1e8f) {
            l->doc_lui = doc;
        }
        doc -= l->doc_lui;                    /* trong pha lùi: đã lùi bao xa */
        /* Lùi thẳng cho có chỗ xoay: phía sau là đoạn đường vừa đi qua nên trống. */
        /* Luôn lùi ít nhất LUON_LUI_TOI_THIEU_CM: vật lệch hẳn sang bên thì ToF trước không
         * thấy, nhưng góc mũi xe vẫn quét vào vật khi xoay. */
        if ((doc <= -fmaxf(LUON_LUI_TOI_THIEU_CM, l->lui_them) && truoc >= LUON_LUI_DU_MM && cheo_vat >= LUON_LUI_CHEO_DU_MM) ||
            doc <= -(LUON_LUI_TOI_DA_CM + l->lui_them) || l->t > 2.5f + l->lui_them / LUON_LUI_CMS) {
            l->pha = LUON_XOAY_RA;
            l->t = 0.0f;
        } else {
            *v = -LUON_LUI_CMS;
            *w = kep(2.0f * goc_lech(l->th0 - th), 1.0f);
        }
        break;

    case LUON_XOAY_RA:
        if (xoay_toi(th, l->th0 + (float)l->ben * LUON_GOC_RAD, v, w) || l->t > 3.0f) {
            l->pha = LUON_DI_NGANG;
            l->t = 0.0f;
        }
        break;

    case LUON_DI_NGANG:
        if ((float)l->ben * (ngang - l->ngang) >= 0.0f) {
            l->pha = LUON_XOAY_VE;
            l->t = 0.0f;
        } else if (truoc < 60U || l->t > 4.0f) {
            /* Có vật chắn phía đi ngang (thường là vật cũ còn ngay bên cạnh): xoay về, lùi xa
             * hơn một lần rồi đi ngang lại; lần hai vẫn chặn thì dừng. */
            if (!l->da_lui_them) {
                l->da_lui_them = true;
                l->lui_them = LUON_LUI_XA_CM;
                l->pha = LUON_XOAY_LUI;
                l->t = 0.0f;
            } else {
                l->pha = LUON_THAT_BAI;
            }
        } else {
            *v = LUON_V_CMS;
            *w = kep(2.5f * goc_lech(l->th0 + (float)l->ben * LUON_GOC_RAD - th), 1.5f);
        }
        break;

    case LUON_XOAY_LUI:
        if (xoay_toi(th, l->th0, v, w) || l->t > 3.0f) {
            l->pha = LUON_LUI;
            l->doc_lui = -1e9f;
            l->t = 0.0f;
        }
        break;

    case LUON_XOAY_VE:
        if (xoay_toi(th, l->th0, v, w) || l->t > 3.0f) {
            l->pha = LUON_VUOT;
            l->t = 0.0f;
            l->vuot_tu = doc;
        }
        break;

    case LUON_VUOT: {
        float da_di = doc - l->vuot_tu;

        if (cheo_vat < LUON_HET_THAY_MM || truoc_vat < LUON_HET_THAY_MM) {
            l->da_thay = true;
            l->mat_dau = -1e9f;
        } else if (l->da_thay && l->mat_dau < -1e8f) {
            l->mat_dau = doc;                /* vừa hết thấy vật */
        }
        /* Vật mới chắn phía trước làn đang đi: ToF trước bên né (phía không có vật cũ) hoặc
         * cả hai ToF trước thấy sát. Xe thật 22/11: vật thứ 2 trên làn né bị đâm thẳng. */
        uint16_t truoc_ben = l->ben > 0 ? tof_mm[1] : tof_mm[2];
        bool moi = truoc_ben <= LUON_VAT_MOI_MM || (tof_mm[1] <= LUON_VAT_MOI_MM && tof_mm[2] <= LUON_VAT_MOI_MM) ||
                   lan_bi_chan(x, y, th, tof_mm);
        l->dem_moi = moi ? (uint8_t)(l->dem_moi + 1U) : 0U;
        if (l->dem_moi >= LUON_VAT_MOI_BUOC) {
            if (!luon_doi_huong(l, ngang, tof_mm)) {
                l->pha = LUON_THAT_BAI;
            }
            break;
        }
        bool qua = da_di >= LUON_QUA_TOI_THIEU_CM &&
                   (!l->da_thay || (l->mat_dau > -1e8f && doc - l->mat_dau >= LUON_QUA_THEM_CM));
        if (qua || da_di >= LUON_QUA_TOI_DA_CM || doc >= l->con_lai) {   /* hết đường dạy: về luôn */
            l->pha = LUON_VE;
            l->t = 0.0f;
            l->dem_moi = 0U;
            break;
        }
        *v = LUON_V_CMS;
        /* Giữ hướng đường dạy; quá sát vật thì bẻ ra xa (về phía bên né). */
        *w = kep(2.0f * goc_lech(l->th0 - th), 0.8f);
        if (cheo_vat < LUON_GIU_CHEO_MM || truoc_vat < LUON_GIU_TRUOC_MM) {
            *w = (float)l->ben * 0.9f;
            *v = LUON_V_CMS * 0.6f;
        }
        break;
    }

    case LUON_VE: {
        /* Chéo về đường dạy: lệch càng nhiều càng chéo (tối đa 40 độ), gần tới thì thẳng
         * dần nên không vọt qua. Bộ bám đường tự về thì quá chậm: đường ngắn là về đích
         * khi còn lệch. Vẫn thấy vật sát bên thì giữ thẳng, không quặt vào vật. */
        if (fabsf(ngang) < LUON_VE_XONG_CM && fabsf(goc_lech(l->th0 - th)) < 0.15f) {
            l->pha = LUON_XONG;
            break;
        }
        if (l->t > 5.0f || doc >= l->con_lai + 10.0f) {
            l->pha = LUON_XONG;              /* hết giờ / quá cuối đường: để bộ bám đường lo tiếp */
            break;
        }
        /* Phía đường dạy còn vật (vật thứ hai ngay sau vật cũ): chạy thẳng tiếp trong làn,
         * qua hết rồi mới về. */
        if (doc < l->con_lai && (cheo_vat <= LUON_BEN_DUONG_MM || truoc_vat <= LUON_BEN_DUONG_MM) &&
            (float)l->ben * ngang > LUON_VE_XONG_CM + 3.0f) {
            l->pha = LUON_VUOT;
            l->t = 0.0f;
            l->vuot_tu = doc;
            l->da_thay = true;
            l->mat_dau = -1e9f;
            l->dem_moi = 0U;
            break;
        }
        l->dem_moi = (truoc <= LUON_VAT_MOI_MM || lan_bi_chan(x, y, th, tof_mm)) ? (uint8_t)(l->dem_moi + 1U) : 0U;
        if (l->dem_moi >= LUON_VAT_MOI_BUOC) {
            if (!luon_doi_huong(l, ngang, tof_mm)) {
                l->pha = LUON_THAT_BAI;
            }
            break;
        }
        float huong = l->th0 - kep(LUON_VE_HE_SO * ngang, LUON_VE_GOC_RAD);
        if (cheo_vat < LUON_GIU_CHEO_MM || truoc_vat < LUON_GIU_TRUOC_MM) {
            huong = l->th0;
        }
        *v = LUON_V_CMS;
        *w = kep(2.5f * goc_lech(huong - th), 1.5f);
        break;
    }

    default:
        break;
    }
    return l->pha;
}

/* So ToF chéo với lúc lái mẫu để sửa lệch ngang khi chạy lại. */
float lai_mau_sua_ngang_tof(uint8_t ben, float s_cm, uint16_t khoang_cach_mm)
{
    if (!s_hop_le || ben > 1U || s_cm < 0.0f || khoang_cach_mm < SUA_TOI_THIEU_MM || khoang_cach_mm >= 8190U) {
        return 0.0f;
    }
    int i = (int)lroundf(s_cm * 10.0f / (float)DUNG_BUOC_MM);

    if (i < SUA_KHOANG || i + SUA_KHOANG >= (int)s_nhin.n) {
        return 0.0f;
    }
    const uint8_t *tof = s_anh.tof[ben];
    if (tof[i] == LAI_MAU_TOF_KHONG || tof[i - SUA_KHOANG] == LAI_MAU_TOF_KHONG || tof[i + SUA_KHOANG] == LAI_MAU_TOF_KHONG) {
        return 0.0f;
    }
    int do_doc_mm = 2 * ((int)tof[i + SUA_KHOANG] - (int)tof[i - SUA_KHOANG]);
    int chenh_mm = (int)khoang_cach_mm - 2 * (int)tof[i];

    if (do_doc_mm > SUA_DOC_TOI_DA_MM || do_doc_mm < -SUA_DOC_TOI_DA_MM ||
        chenh_mm > SUA_CHENH_TOI_DA_MM || chenh_mm < -SUA_CHENH_TOI_DA_MM) {
        return 0.0f;
    }
    /* Bên trái đọc ngắn hơn nghĩa là xe đang lệch trái so với lúc lái mẫu. */
    float do_lech_cm = 0.1f * (float)chenh_mm * SUA_SIN_TIA * (ben == 0U ? -1.0f : 1.0f);

    return fminf(fmaxf(tham_so_xe()->he_so_sua * do_lech_cm, -SUA_BUOC_TOI_DA_CM), SUA_BUOC_TOI_DA_CM);
}

/* So ToF trước với lúc lái mẫu để sửa lệch dọc (đi thiếu / thừa). */
float lai_mau_sua_doc(uint8_t phia_truoc, float s_cm, uint16_t khoang_cach_mm)
{
    if (!s_hop_le || (phia_truoc != LAI_MAU_TOF_TRUOC_TRAI && phia_truoc != LAI_MAU_TOF_TRUOC_PHAI) || s_cm < 0.0f ||
        khoang_cach_mm < SUA_TOI_THIEU_MM || khoang_cach_mm > SUA_TOI_DA_MM) {
        return 0.0f;
    }
    int i = (int)lroundf(s_cm * 10.0f / (float)DUNG_BUOC_MM);

    if (i < SUA_KHOANG || i + SUA_KHOANG >= (int)s_nhin.n) {
        return 0.0f;
    }
    const uint8_t *tof = s_anh.tof[phia_truoc];
    if (tof[i] == LAI_MAU_TOF_KHONG || tof[i - SUA_KHOANG] == LAI_MAU_TOF_KHONG || tof[i + SUA_KHOANG] == LAI_MAU_TOF_KHONG ||
        !(tof[i - SUA_KHOANG] > tof[i] && tof[i] > tof[i + SUA_KHOANG])) {
        return 0.0f;                 /* không phải mặt vật mà xe đang tiến tới */
    }
    int giam_mm = 2 * ((int)tof[i - SUA_KHOANG] - (int)tof[i + SUA_KHOANG]);
    int chenh_mm = (int)khoang_cach_mm - 2 * (int)tof[i];

    if (giam_mm < DOC_DOC_TOI_THIEU_MM || giam_mm > DOC_DOC_TOI_DA_MM || chenh_mm > SUA_CHENH_TOI_DA_MM || chenh_mm < -SUA_CHENH_TOI_DA_MM) {
        return 0.0f;
    }
    /* Đọc ngắn hơn nghĩa là xe đã đi xa hơn odometry nói. */
    float phia_truoc_cm = -0.1f * (float)chenh_mm * (float)DOC_DOC_MM / (float)giam_mm;

    return fminf(fmaxf(tham_so_xe()->he_so_sua * phia_truoc_cm, -SUA_BUOC_TOI_DA_CM), SUA_BUOC_TOI_DA_CM);
}

/* So một số đo lái mẫu tại điểm 0 với số đo hiện tại, theo mm; INT32_MIN nếu không dùng được. */
static int xp_chenh_mm(unsigned k, uint16_t hien_thoi_mm)
{
    if (s_anh.tof[k][0] == LAI_MAU_TOF_KHONG || hien_thoi_mm < SUA_TOI_THIEU_MM || hien_thoi_mm > SUA_TOI_DA_MM) {
        return INT32_MIN;
    }
    int d = (int)hien_thoi_mm - 2 * (int)s_anh.tof[k][0];

    return (d > SUA_CHENH_TOI_DA_MM || d < -SUA_CHENH_TOI_DA_MM) ? INT32_MIN : d;
}

/* Lúc đặt xe: so ToF với điểm đầu lúc lái mẫu, tính xe đang lệch bao nhiêu. */
uint8_t lai_mau_lech_cho_dat_xe(const uint16_t hien_thoi_mm[4], float *ngang_cm, float *doc_cm)
{
    uint8_t da_lay = 0U;

    *ngang_cm = *doc_cm = 0.0f;
    if (!s_hop_le) {
        return 0U;
    }
    int dl = xp_chenh_mm(0U, hien_thoi_mm[0]), dr = xp_chenh_mm(1U, hien_thoi_mm[1]);
    float ll = dl == INT32_MIN ? 0.0f : -0.1f * (float)dl * SUA_SIN_TIA;   /* + = xe lệch trái */
    float lr = dr == INT32_MIN ? 0.0f : 0.1f * (float)dr * SUA_SIN_TIA;

    if (dl != INT32_MIN && dr != INT32_MIN) {
        if (fabsf(ll - lr) * 10.0f <= (float)XP_HAI_BEN_MM) {
            *ngang_cm = 0.5f * (ll + lr);
            da_lay |= LAI_MAU_LECH_NGANG;
        }                            /* nếu không thì hai bên không khớp: xe đã quay, hoặc vật bị dịch chỗ */
    } else if (dl != INT32_MIN || dr != INT32_MIN) {
        *ngang_cm = ll + lr;
        da_lay |= LAI_MAU_LECH_NGANG;
    }
    int fl = xp_chenh_mm(LAI_MAU_TOF_TRUOC_TRAI, hien_thoi_mm[LAI_MAU_TOF_TRUOC_TRAI]);
    int fr = xp_chenh_mm(LAI_MAU_TOF_TRUOC_PHAI, hien_thoi_mm[LAI_MAU_TOF_TRUOC_PHAI]);
    int nf = (fl != INT32_MIN) + (fr != INT32_MIN);

    if (nf > 0) {
        *doc_cm = -0.1f * (float)((fl != INT32_MIN ? fl : 0) + (fr != INT32_MIN ? fr : 0)) / (float)nf;
        da_lay |= LAI_MAU_LECH_DOC;
        if (nf == 2 && abs(fl - fr) <= XP_HAI_BEN_MM) {
            da_lay |= LAI_MAU_LECH_DOC_CHAC;   /* cùng một mặt vật, xe không bị xoay: tin được */
        }
    }
    return da_lay;
}

/* ===================================================================== */
/* Làm mượt đường (bo góc, chia điểm đều)  (file gốc: navigation/path_smooth.c) */
/* ===================================================================== */

#define BO_GOC_TOI_THIEU_RAD 0.02f   /* dưới mức này chỗ nối coi là thẳng */
#define TOC_DO_KHONG_GIOI_HAN 255U

/* Bộ phát điểm: đi dọc hình học và cứ mỗi `step` quãng đường thả một điểm, nên khoảng
 * cách đều nhau trên cả đoạn thẳng lẫn cung tròn. (px, py) là điểm đầu của đoạn hiện
 * tại (cuối đoạn trước) và s là quãng đường tại điểm đó - cả hai không phụ thuộc điểm
 * nào đã được phát. */
typedef struct {
    lam_muot_t *o;
    uint16_t n;        /* số điểm đã phát */
    float s;           /* quãng đường tại đầu đoạn hiện tại, cm */
    float tiep;        /* quãng đường của điểm kế tiếp sẽ phát, cm */
    float buoc;        /* khoảng cách giữa các điểm, cm */
    float px, py;      /* điểm đầu đoạn, cm */
} bo_phat_t;

static bool phat_diem(bo_phat_t *e, float x_cm, float y_cm, uint8_t toc_do_max)
{
    if (e->n >= LAM_MUOT_SO_DIEM_TOI_DA) {
        return false;
    }
    e->o->diem[e->n].x_mm = (int16_t)lroundf(x_cm * 10.0f);
    e->o->diem[e->n].y_mm = (int16_t)lroundf(y_cm * 10.0f);
    e->o->toc_do_max_cms[e->n] = toc_do_max;
    e->n++;
    return true;
}

/* Đoạn thẳng từ đầu đoạn hiện tại tới (x_cm, y_cm), không gồm điểm cuối. */
static bool phat_doan_thang(bo_phat_t *e, float x_cm, float y_cm)
{
    float dx = x_cm - e->px, dy = y_cm - e->py;
    float d = sqrtf(dx * dx + dy * dy);

    if (d > 1e-6f) {
        while (e->tiep <= e->s + d - 1e-6f) {
            float t = e->tiep - e->s;

            if (!phat_diem(e, e->px + t * dx / d, e->py + t * dy / d, TOC_DO_KHONG_GIOI_HAN)) {
                return false;
            }
            e->tiep += e->buoc;
        }
    }
    e->s += d;
    e->px = x_cm;
    e->py = y_cm;
    return true;
}

/* Cung tròn quét `phi` rad quanh (cx, cy) bán kính r, rẽ trái khi side > 0. th1 là góc
 * cực của điểm vào cung, phải trùng với đầu đoạn hiện tại. Tốc độ tối đa lấy từ giới
 * hạn gia tốc ngang tại bán kính r. */
static bool phat_cung(bo_phat_t *e, float cx, float cy, float r, float th1,
                   float ben, float goc_phi, uint8_t toc_do_max)
{
    float do_dai_cung = r * goc_phi;
    float goc_cuoi = th1 + ben * goc_phi;

    if (do_dai_cung > 1e-6f) {
        while (e->tiep <= e->s + do_dai_cung - 1e-6f) {
            float th = th1 + ben * goc_phi * ((e->tiep - e->s) / do_dai_cung);

            if (!phat_diem(e, cx + r * cosf(th), cy + r * sinf(th), toc_do_max)) {
                return false;
            }
            e->tiep += e->buoc;
        }
    }
    e->s += do_dai_cung;
    e->px = cx + r * cosf(goc_cuoi);       /* cung kết thúc đúng tại T2 */
    e->py = cy + r * sinf(goc_cuoi);
    return true;
}

/* Biến danh sách góc thành đường cong mượt (bo góc, chia điểm đều). */
bool lam_muot_dung(lam_muot_t *ra, const diem_duong_t *wp, uint16_t so_diem_den,
                       uint16_t buoc_mm, float ban_kinh_vong_cm,
                       const uint8_t *chi_so_moc, uint8_t so_moc)
{
    bo_phat_t e;
    float t_truoc;
    uint8_t moc_k;
    uint16_t j;

    if (ra == NULL || wp == NULL || so_diem_den < 2U || buoc_mm == 0U ||
        ban_kinh_vong_cm < 0.5f || so_moc > LAM_MUOT_SO_MOC_TOI_DA ||
        (chi_so_moc == NULL && so_moc != 0U)) {
        return false;
    }
    e.o = ra;
    e.n = 0U;
    e.s = 0.0f;
    e.buoc = 0.1f * (float)buoc_mm;
    if (e.buoc < 0.1f) {
        e.buoc = 0.1f;
    }
    e.tiep = e.buoc;
    e.px = 0.1f * (float)wp[0].x_mm;
    e.py = 0.1f * (float)wp[0].y_mm;
    ra->so_moc = 0U;
    moc_k = 0U;
    t_truoc = 0.0f;

    if (!phat_diem(&e, e.px, e.py, TOC_DO_KHONG_GIOI_HAN)) {
        return false;
    }
    while (moc_k < so_moc && chi_so_moc[moc_k] == 0U) {
        ra->moc_s_mm[moc_k++] = 0U;
    }

    for (j = 1U; j + 1U < so_diem_den; j++) {
        float vao_x = 0.1f * (float)(wp[j].x_mm - wp[j - 1U].x_mm);
        float vao_y = 0.1f * (float)(wp[j].y_mm - wp[j - 1U].y_mm);
        float ra_x = 0.1f * (float)(wp[j + 1U].x_mm - wp[j].x_mm);
        float ra_y = 0.1f * (float)(wp[j + 1U].y_mm - wp[j].y_mm);
        float trai_vao = sqrtf(vao_x * vao_x + vao_y * vao_y);
        float trai_ra = sqrtf(ra_x * ra_x + ra_y * ra_y);
        float tich_cheo, tich_vo_huong, goc_phi, tan_nua, t, r, ben;
        float t1x, t1y, nx, ny, cx, cy, th1;

        if (trai_vao < 1e-4f || trai_ra < 1e-4f) {
            return false;                    /* điểm đến bị lặp */
        }
        vao_x /= trai_vao;
        vao_y /= trai_vao;
        ra_x /= trai_ra;
        ra_y /= trai_ra;

        tich_cheo = vao_x * ra_y - vao_y * ra_x; /* + : rẽ trái */
        tich_vo_huong = vao_x * ra_x + vao_y * ra_y;
        goc_phi = atan2f(fabsf(tich_cheo), tich_vo_huong);

        if (goc_phi < BO_GOC_TOI_THIEU_RAD) {
            if (!phat_doan_thang(&e, 0.1f * (float)wp[j].x_mm, 0.1f * (float)wp[j].y_mm)) {
                return false;
            }
            t_truoc = 0.0f;
            continue;
        }

        /* Độ dài tiếp tuyến tính từ đỉnh góc: t = R * tan(phi/2) (tam giác vuông đỉnh - tiếp
         * điểm - tâm). Giới hạn lại để hai góc bo ở hai đầu một cạnh không bao giờ chồng lên
         * nhau: góc j-1 đã dùng t_truoc ở đầu cạnh này, nên t <= trai_vao - t_truoc (góc sau
         * tự giới hạn theo phần góc này chừa lại). */
        tan_nua = tanf(0.5f * goc_phi);
        t = ban_kinh_vong_cm * tan_nua;
        if (t > trai_vao - t_truoc) {
            t = trai_vao - t_truoc;
        }
        if (t > trai_ra) {
            t = trai_ra;
        }
        if (t < 0.5f * e.buoc) {             /* không đủ chỗ: đi thẳng qua */
            if (!phat_doan_thang(&e, 0.1f * (float)wp[j].x_mm, 0.1f * (float)wp[j].y_mm)) {
                return false;
            }
            t_truoc = 0.0f;
            continue;
        }
        r = t / tan_nua;                    /* bán kính đã thu nhỏ R_eff */
        ben = tich_cheo > 0.0f ? 1.0f : -1.0f;

        t1x = 0.1f * (float)wp[j].x_mm - vao_x * t;
        t1y = 0.1f * (float)wp[j].y_mm - vao_y * t;
        nx = -ben * vao_y;                   /* pháp tuyến hướng vào trong của cạnh đi vào */
        ny = ben * vao_x;
        cx = t1x + r * nx;
        cy = t1y + r * ny;
        th1 = atan2f(t1y - cy, t1x - cx);

        if (!phat_doan_thang(&e, t1x, t1y)) {
            return false;
        }
        while (moc_k < so_moc && chi_so_moc[moc_k] == j) {
            /* giữa cung: điểm lấy mẫu gần góc nhất */
            ra->moc_s_mm[moc_k++] = (uint16_t)lroundf(10.0f * (e.s + 0.5f * r * goc_phi));
        }

        {
            float v_cung = sqrtf(GIA_TOC_NGANG_TOI_DA_CMS2 * r);
            uint8_t toc_do_max = v_cung > (float)TOC_DO_KHONG_GIOI_HAN ? TOC_DO_KHONG_GIOI_HAN : (uint8_t)(v_cung < 1.0f ? 1.0f : v_cung);

            if (!phat_cung(&e, cx, cy, r, th1, ben, goc_phi, toc_do_max)) {
                return false;
            }
        }
        t_truoc = t;
    }

    if (!phat_doan_thang(&e, 0.1f * (float)wp[so_diem_den - 1U].x_mm, 0.1f * (float)wp[so_diem_den - 1U].y_mm)) {
        return false;
    }
    if (!phat_diem(&e, 0.1f * (float)wp[so_diem_den - 1U].x_mm, 0.1f * (float)wp[so_diem_den - 1U].y_mm,
                TOC_DO_KHONG_GIOI_HAN)) {
        return false;
    }
    while (moc_k < so_moc && chi_so_moc[moc_k] == so_diem_den - 1U) {
        ra->moc_s_mm[moc_k++] = (uint16_t)lroundf(10.0f * e.s);
    }
    ra->so_moc = moc_k;

    ra->duong.diem = ra->diem;
    ra->duong.toc_do_max_cms = ra->toc_do_max_cms;
    ra->duong.moc_s_mm = ra->moc_s_mm;
    ra->duong.n = e.n;
    ra->duong.buoc_mm = buoc_mm;
    return e.n >= 2U;
}
