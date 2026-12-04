/******************************************************************************
 * nut_bam_led.c - NÚT BẤM SW3 VÀ LED TRẠNG THÁI
 * Chống dội phím, nhận bấm ngắn / giữ 0,5 s, các kiểu nháy LED.
 * Gộp từ các file gốc: app/ui.c
 ******************************************************************************/


#include "xe.h"

/* ===================================================================== */
/* Nút và LED  (file gốc: app/ui.c) */
/* ===================================================================== */

/* ---- thời gian các kiểu nháy LED ----------------------------------------- */
#define LED_NHIP_TIM_SANG_MS   100U
#define LED_NHIP_TIM_TAT_MS  900U
#define LED_NHAY_SANG_MS      100U
#define LED_NHAY_TAT_MS     100U
#define LED_NHANH_SANG_MS         50U
#define LED_NHANH_TAT_MS        50U
#define LED_DEM_NGUOC_SANG_MS   400U
#define LED_DEM_NGUOC_TAT_MS  100U
#define LED_DEM_SANG_MS       100U
#define LED_DEM_TAT_MS      100U
#define LED_DEM_NGHI_MS   1000U

/* Mỗi nút một máy trạng thái riêng. */
typedef struct {
    bool tho;           /* mức thô đọc lần trước từ tầng chip */
    bool xuong;          /* mức đã chống dội */
    uint32_t tho_ms;    /* lúc mức thô đổi lần cuối */
    uint32_t nhan_ms;  /* lúc mức thô xuống thấp (vừa nhấn thật) */
    uint32_t nha_ms;/* lúc mức thô lên cao (vừa nhả thật) */
    bool giu_xong;     /* lần nhấn này đã báo "giữ lâu" rồi */
    bool su_kien_nhan;      /* đang chờ báo sự kiện "vừa nhấn" */
    bool su_kien_bam;      /* đang chờ báo "bấm ngắn" */
    bool su_kien_giu;       /* đang chờ báo "giữ lâu" */
} nut_t;

static nut_t s_nut[SO_NUT];

typedef enum { KL_TAT = 0, KL_SANG, KL_NHAY } kieu_led_t;

static kieu_led_t s_che_do = KL_TAT;
static uint16_t s_sang_ms, s_tat_ms;
static uint8_t s_dem;             /* số lần nháy trong lớp đếm chồng lên */
static bool s_dem_dang_chay;
static bool s_dem_mot_lan;           /* lớp đếm kết thúc sau một vòng */
static uint32_t s_dem_ms;         /* pha của lớp đếm */
static bool s_bao_dong;                /* ép nháy rất nhanh */
static uint32_t s_pha_ms;         /* pha của kiểu nháy nền */
static uint32_t s_cuoi_ms;
static bool s_dong_ho_san_sang;

/* ------------------------------------------------------------------------ */
static void led_dat_kieu(kieu_led_t m, uint16_t sang_ms, uint16_t tat_ms)
{
    /* Chỉ khi kiểu nháy thật sự đổi mới khởi động lại: máy trạng thái gọi đặt kiểu mỗi 10
     * ms, không được xoá pha mỗi lần gọi. */
    if (s_che_do != m || s_sang_ms != sang_ms || s_tat_ms != tat_ms) {
        s_che_do = m;
        s_sang_ms = sang_ms;
        s_tat_ms = tat_ms;
        s_pha_ms = 0;
        s_dem_dang_chay = false;     /* kiểu nháy mới thì bỏ lớp đếm */
        s_dem_ms = 0;
    }
}

static bool muc_led(void)
{
    if (s_dem_dang_chay && s_dem > 0U) {
        uint32_t flash = (uint32_t)LED_DEM_SANG_MS + (uint32_t)LED_DEM_TAT_MS;
        uint32_t phan_than = (uint32_t)s_dem * flash;
        uint32_t t = s_dem_ms % (phan_than + (uint32_t)LED_DEM_NGHI_MS);

        /* Mỗi lần nháy sáng LED_DEM_SANG_MS, tắt LED_DEM_TAT_MS; phần còn lại của chu kỳ là
         * khoảng nghỉ. */
        return (t < phan_than) && ((t % flash) < (uint32_t)LED_DEM_SANG_MS);
    }
    if (s_bao_dong) {
        return (s_pha_ms % ((uint32_t)LED_NHANH_SANG_MS + (uint32_t)LED_NHANH_TAT_MS)) < LED_NHANH_SANG_MS;
    }
    switch (s_che_do) {
    case KL_SANG:
        return true;
    case KL_NHAY:
        if ((uint32_t)s_sang_ms + (uint32_t)s_tat_ms == 0U) {
            return false;
        }
        return (s_pha_ms % ((uint32_t)s_sang_ms + (uint32_t)s_tat_ms)) < (uint32_t)s_sang_ms;
    default:
        return false;
    }
}

static void led_cap_nhat(uint32_t bay_gio)
{
    uint32_t dt;

    if (!s_dong_ho_san_sang) {
        s_dong_ho_san_sang = true;
        s_cuoi_ms = bay_gio;
    }
    dt = bay_gio - s_cuoi_ms;
    s_cuoi_ms = bay_gio;
    if (dt > 1000U) {
        dt = 1000U;          /* bị kẹt lâu thì không được tua nhanh kiểu nháy */
    }
    s_pha_ms += dt;

    if (s_dem_dang_chay) {
        uint32_t flash = (uint32_t)LED_DEM_SANG_MS + (uint32_t)LED_DEM_TAT_MS;
        uint32_t chu_ky = (uint32_t)s_dem * flash + (uint32_t)LED_DEM_NGHI_MS;

        s_dem_ms += dt;
        if (s_dem_mot_lan && s_dem_ms >= chu_ky) {
            s_dem_dang_chay = false;
            s_dem_ms = 0;
        }
    }
    chip_led_dat(muc_led());
}

/* ------------------------------------------------------------------------ */
/* Gọi mỗi 1 ms: chống dội nút, nhận bấm ngắn / giữ lâu, nháy LED. */
void nut_cap_nhat(void)
{
#if BAT_NUT_BAM
    /* Đường SW4/PA15 bị chập xuống GND (kết luận từ $TEST,BTN) nên đầu vào này chết.
     * SW3/PB5 vẫn tốt nên gánh toàn bộ chức năng nút (xem may_trang_thai.c). */
    const bool tho[SO_NUT] = { false, chip_nut_che_do_dang_bam() };
#else
    const bool tho[SO_NUT] = { false, false };
#endif
    uint32_t bay_gio = chip_mili_giay();

    for (int i = 0; i < SO_NUT; i++) {
        nut_t *b = &s_nut[i];
        bool da_on_dinh;

        if (tho[i] != b->tho) {
            b->tho = tho[i];
            b->tho_ms = bay_gio;
            if (!tho[i]) {
                b->nha_ms = bay_gio;      /* lúc nhả thật */
            }
        }
        /* Chống dội cả hai cạnh: tiếp điểm rung vài mili giây không được trông như một lần
         * nhả. */
        da_on_dinh = (bay_gio - b->tho_ms) >= NUT_CHONG_DOI_MS;

        if (!b->xuong) {
            if (tho[i] && da_on_dinh) {
                b->xuong = true;
                b->nhan_ms = b->tho_ms;     /* lúc nhấn thật, không phải lúc chống dội xong */
                b->giu_xong = false;
                b->su_kien_nhan = true;
            }
        } else if (!tho[i] && da_on_dinh) {
            /* Đã nhả: lần nhấn nào chưa tới mức giữ lâu thì tính là bấm ngắn. */
            uint32_t dang_giu = b->nha_ms - b->nhan_ms;

            b->xuong = false;
            if (!b->giu_xong && dang_giu >= NUT_BAM_NGAN_TOI_THIEU_MS) {
                b->su_kien_bam = true;
            }
        } else if (!b->giu_xong && (bay_gio - b->nhan_ms) >= NUT_GIU_LAU_MS) {
            b->giu_xong = true;
            b->su_kien_giu = true;
        }
    }
    led_cap_nhat(bay_gio);
}

/* Vừa bấm ngắn rồi nhả. */
bool nut_bam_ngan(nut_bam_t b)
{
    bool v = s_nut[b].su_kien_bam;

    s_nut[b].su_kien_bam = false;
    return v;
}

/* Vừa giữ nút đủ 0,5 s. */
bool nut_giu_lau(nut_bam_t b)
{
    bool v = s_nut[b].su_kien_giu;

    s_nut[b].su_kien_giu = false;
    return v;
}

/* Vừa bấm xuống (1 lần duy nhất cho mỗi lần bấm). */
bool nut_vua_nhan(nut_bam_t b)
{
    bool v = s_nut[b].su_kien_nhan;

    s_nut[b].su_kien_nhan = false;
    return v;
}

/* Nút đang được giữ không. */
bool nut_dang_bam(nut_bam_t b) { return s_nut[b].xuong; }

/* Xoá các sự kiện nút chưa xử lý. */
void nut_xoa_su_kien(void)
{
    for (int i = 0; i < SO_NUT; i++) {
        s_nut[i].su_kien_nhan = false;
        s_nut[i].su_kien_bam = false;
        s_nut[i].su_kien_giu = false;
    }
}

/* ------------------------------------------------------------------------ */
/* Chọn kiểu nháy LED. */
void led_kieu_nhay(kieu_nhay_led_t p)
{
    switch (p) {
    case LED_KIEU_TAT:          led_dat_kieu(KL_TAT, 0U, 0U); break;
    case LED_KIEU_SANG_LIEN:        led_dat_kieu(KL_SANG, 0U, 0U); break;
    case LED_KIEU_NHIP_TIM:    led_dat_kieu(KL_NHAY, LED_NHIP_TIM_SANG_MS, LED_NHIP_TIM_TAT_MS); break;
    case LED_KIEU_NHAY_NHANH:       led_dat_kieu(KL_NHAY, LED_NHAY_SANG_MS, LED_NHAY_TAT_MS); break;
    case LED_KIEU_NHAY_RAT_NHANH:  led_dat_kieu(KL_NHAY, LED_NHANH_SANG_MS, LED_NHANH_TAT_MS); break;
    case LED_KIEU_DEM_NGUOC:    led_dat_kieu(KL_NHAY, LED_DEM_NGUOC_SANG_MS, LED_DEM_NGUOC_TAT_MS); break;
    }
}

/* LED nháy đều. */
void led_nhay(uint16_t sang_ms, uint16_t tat_ms) { led_dat_kieu(KL_NHAY, sang_ms, tat_ms); }

/* LED sáng liên tục. */
void led_sang_lien(bool on) { led_kieu_nhay(on ? LED_KIEU_SANG_LIEN : LED_KIEU_TAT); }

/* LED nháy N lần rồi nghỉ (báo số vạch chia phần...). */
void led_dem(uint8_t n)
{
    if (n == 0U) {
        n = 1U;
    } else if (n > LED_DEM_TOI_DA) {
        n = LED_DEM_TOI_DA;
    }
    s_dem = n;
    s_dem_dang_chay = true;
    s_dem_mot_lan = false;
    s_dem_ms = 0;
}

/* LED nháy N lần một lượt. */
void led_dem_mot_lan(uint8_t n)
{
    led_dem(n);
    s_dem_mot_lan = true;
}

/* Bật/tắt kiểu nháy báo lỗi. */
void led_bao_loi(bool on)
{
    if (s_bao_dong != on) {
        s_bao_dong = on;
        s_pha_ms = 0;
    }
}
