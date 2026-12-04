/******************************************************************************
 * bluetooth.c - BLUETOOTH: module HM-10 và 2 giao thức với máy tính
 * Giao thức nhị phân (tay cầm Xbox qua Desktop Hub) và giao thức chữ $LỆNH,...*CS.
 * Gộp từ các file gốc: drivers/hm10.c, app/fmt.c, app/link.c, app/binlink.c
 ******************************************************************************/

#include <stdarg.h>
#include <stdbool.h>
#include <math.h>

#include "xe.h"

/* ===================================================================== */
/* Module HM-10  (file gốc: drivers/hm10.c) */
/* ===================================================================== */

/* Khởi động module Bluetooth HM-10, đặt tên UET-Team16. */
void bt_khoi_dong(void)
{
    /* Cố định tên BLE thành UET-Team16 khi khởi động (khi module chưa kết nối BLE).
     * HM-10 và clone AT-09/BT05 chỉ nhận AT khi chưa kết nối (đèn nháy).
     * Thử các cú pháp phổ biến để đảm bảo module lưu tên mới vào EEPROM. */
    chip_cho_ms(150);
    bt_ghi("AT+NAME=UET-Team16\r\n", 20);
    chip_cho_ms(50);
    bt_ghi("AT+NAMEUET-Team16\r\n", 19);
    chip_cho_ms(50);
    bt_ghi("AT+NAMEUET-Team16", 17);
    chip_cho_ms(50);
    bt_ghi("AT+RESET\r\n", 10);
    chip_cho_ms(100);

    /* Dọn sạch mọi phản hồi (OK, OK+Set...) để RX buffer bắt đầu ở trạng thái tinh khiết */
    while (bt_doc() >= 0) {}
}

/* Đọc 1 byte nhận từ Bluetooth (-1 nếu chưa có). */
int bt_doc(void) { return chip_uart_lay_ky_tu(); }

/* Gửi dữ liệu ra Bluetooth. */
void bt_ghi(const char *du_lieu, size_t do_dai) { (void)chip_uart_ghi(du_lieu, do_dai); }

/* In chữ có định dạng ra Bluetooth (giống printf). */
void bt_in(const char *dinh_dang, ...)
{
    char bo_dem[160];
    va_list ap;

    va_start(ap, dinh_dang);
    int n = in_chuoi_v(bo_dem, sizeof bo_dem, dinh_dang, ap);
    va_end(ap);
    if (n > 0) {
        bt_ghi(bo_dem, (size_t)n < sizeof bo_dem ? (size_t)n : sizeof bo_dem - 1U);
    }
}

/* ===================================================================== */
/* printf thu gọn  (file gốc: app/fmt.c) */
/* ===================================================================== */

typedef struct {
    char *bo_dem;
    size_t kich_thuoc, do_dai;
} dau_ra_t;

static void dat_ky_tu(dau_ra_t *o, char c)
{
    if (o->do_dai + 1U < o->kich_thuoc) {
        o->bo_dem[o->do_dai] = c;
    }
    o->do_dai++;
}

static void dat_so_nguyen(dau_ra_t *o, unsigned long v, unsigned co_so, bool chu_hoa, bool am, unsigned be_rong, char dem_ky_tu)
{
    const char *chu_so = chu_hoa ? "0123456789ABCDEF" : "0123456789abcdef";
    char tam[11];   /* 2^32 - 1 viết thập phân có 10 chữ số */
    unsigned n = 0;

    do {
        tam[n++] = chu_so[v % co_so];
        v /= co_so;
    } while (v != 0U && n < sizeof tam);

    unsigned tong = n + (am ? 1U : 0U);
    if (am && dem_ky_tu == '0') {
        dat_ky_tu(o, '-');                 /* in -0042, không in 00-42 */
    }
    for (; tong < be_rong; tong++) {
        dat_ky_tu(o, dem_ky_tu);
    }
    if (am && dem_ky_tu != '0') {
        dat_ky_tu(o, '-');
    }
    while (n > 0U) {
        dat_ky_tu(o, tam[--n]);
    }
}

/* Bản va_list của in_chuoi. */
int in_chuoi_v(char *bo_dem, size_t kich_thuoc, const char *f, va_list ap)
{
    dau_ra_t o = { bo_dem, kich_thuoc, 0 };

    for (; *f != '\0'; f++) {
        if (*f != '%') {
            dat_ky_tu(&o, *f);
            continue;
        }
        f++;
        char dem_ky_tu = ' ';
        unsigned be_rong = 0;
        bool giu_lau = false;
        if (*f == '0') {
            dem_ky_tu = '0';
            f++;
        }
        while (*f >= '0' && *f <= '9') {
            be_rong = be_rong * 10U + (unsigned)(*f - '0');
            f++;
        }
        if (*f == 'l') {
            giu_lau = true;
            f++;
        }
        switch (*f) {
        case 'd':
        case 'i': {
            long v = giu_lau ? va_arg(ap, long) : (long)va_arg(ap, int);
            unsigned long do_lon = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
            dat_so_nguyen(&o, do_lon, 10U, false, v < 0, be_rong, dem_ky_tu);
            break;
        }
        case 'u':
            dat_so_nguyen(&o, giu_lau ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 10U, false, false, be_rong, dem_ky_tu);
            break;
        case 'x':
        case 'X':
            dat_so_nguyen(&o, giu_lau ? va_arg(ap, unsigned long) : va_arg(ap, unsigned), 16U, *f == 'X', false, be_rong, dem_ky_tu);
            break;
        case 'c':
            dat_ky_tu(&o, (char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            for (s = s ? s : "(null)"; *s != '\0'; s++) {
                dat_ky_tu(&o, *s);
            }
            break;
        }
        case '%':
            dat_ky_tu(&o, '%');
            break;
        case '\0':
            f--;                     /* dấu '%' đứng một mình ở cuối: để vòng lặp tự dừng */
            break;
        default:
            dat_ky_tu(&o, '%');
            dat_ky_tu(&o, *f);
            break;
        }
    }
    if (kich_thuoc > 0U) {
        bo_dem[o.do_dai < kich_thuoc ? o.do_dai : kich_thuoc - 1U] = '\0';
    }
    return (int)o.do_dai;
}

/* printf thu gọn vào bộ đệm (không dùng thư viện lớn). */
int in_chuoi(char *bo_dem, size_t kich_thuoc, const char *dinh_dang, ...)
{
    va_list ap;

    va_start(ap, dinh_dang);
    int n = in_chuoi_v(bo_dem, kich_thuoc, dinh_dang, ap);
    va_end(ap);
    return n;
}

/* ===================================================================== */
/* Giao thức chữ $...*CS  (file gốc: app/link.c) */
/* ===================================================================== */

static char s_dong[LENH_CHU_DONG_TOI_DA + 1U];
static uint8_t s_do_dai;
static bool s_dang_dung, s_tran;
static uint32_t s_bat_dau_ms;

static char chu_hoa(char c) { return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c; }

static int gia_tri_hex(char c)
{
    c = chu_hoa(c);
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

/* Tính mã kiểm tra XOR cho dòng lệnh chữ. */
uint8_t lenh_chu_tong_kiem(const char *s, size_t do_dai)
{
    uint8_t cs = 0;

    for (size_t i = 0; i < do_dai; i++) {
        cs ^= (uint8_t)s[i];
    }
    return cs;
}

/* So sánh 2 chuỗi không phân biệt hoa thường. */
bool lenh_chu_so_chuoi(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        if (chu_hoa(*a) != chu_hoa(*b)) {
            return false;
        }
    }
    return *a == *b;
}

/* Xoá bộ đệm dòng lệnh chữ đang nhận dở. */
void lenh_chu_dat_lai(void)
{
    s_dang_dung = false;
    s_do_dai = 0;
    s_tran = false;
}

/* Tách s_dong ngay tại chỗ: phần tổng kiểm ở cuối trước, rồi các trường cách nhau bằng dấu phẩy. */
static void phan_tich_dong(lenh_chu_t *lenh)
{
    size_t phan_than = s_do_dai;

    lenh->so_tham_so = 0;
    lenh->co_tong_kiem = false;
    lenh->dung_tong_kiem = false;

    for (size_t i = 0; i < s_do_dai; i++) {
        if (s_dong[i] == '*') {
            phan_than = i;
            lenh->co_tong_kiem = true;
            /* Sau dấu '*' phải đúng hai chữ số hex rồi hết dòng. */
            if (i + 3U == s_do_dai) {
                int hi = gia_tri_hex(s_dong[i + 1U]), lo = gia_tri_hex(s_dong[i + 2U]);
                lenh->dung_tong_kiem = hi >= 0 && lo >= 0 &&
                                   lenh_chu_tong_kiem(s_dong, i) == (uint8_t)((hi << 4) | lo);
            }
            break;
        }
    }
    s_dong[phan_than] = '\0';
    if (phan_than == 0U) {
        return;
    }

    char *p = s_dong;
    lenh->ds_tham_so[lenh->so_tham_so++] = p;
    for (; *p != '\0'; p++) {
        if (*p == ',') {
            *p = '\0';
            if (lenh->so_tham_so < LENH_CHU_SO_THAM_SO_TOI_DA) {
                lenh->ds_tham_so[lenh->so_tham_so++] = p + 1;
            }
        }
    }
    for (p = lenh->ds_tham_so[0]; *p != '\0'; p++) {
        *p = chu_hoa(*p);
    }
}

/* Ghép từng byte nhận được thành dòng lệnh $LỆNH,...*CS; đủ dòng thì phân tích. */
lenh_chu_nhan_t lenh_chu_nhan_byte(uint8_t c, uint32_t bay_gio_ms, lenh_chu_t *lenh)
{
    if (s_dang_dung && bay_gio_ms - s_bat_dau_ms > LENH_CHU_DONG_HET_GIO_MS) {
        s_dang_dung = false;           /* một dấu '$' lạc không được nuốt mất phím lái */
    }
    if (c == '$') {                 /* bắt đầu (lại) một dòng, kể cả khi đang giữa dòng */
        s_dang_dung = true;
        s_do_dai = 0;
        s_tran = false;
        s_bat_dau_ms = bay_gio_ms;
        return LENH_CHU_DANG_NHAN;
    }
    if (!s_dang_dung) {
        return LENH_CHU_CHUYEN_TIEP;
    }
    if (c == '\r' || c == '\n') {
        s_dang_dung = false;
        if (s_tran) {
            lenh->so_tham_so = 0;
            lenh->co_tong_kiem = lenh->dung_tong_kiem = false;
        } else {
            s_dong[s_do_dai] = '\0';
            phan_tich_dong(lenh);
        }
        return LENH_CHU_DU_DONG;
    }
    if (s_do_dai < LENH_CHU_DONG_TOI_DA) {
        s_dong[s_do_dai++] = (char)c;
    } else {
        s_tran = true;
    }
    return LENH_CHU_DANG_NHAN;
}

/* Gửi một dòng $... kèm mã kiểm tra. */
void lenh_chu_gui(const char *dinh_dang, ...)
{
    char bo_dem[1U + 120U + 5U];       /* '$' + nội dung + "*CS\n" + ký tự kết thúc */
    va_list ap;

    bo_dem[0] = '$';
    va_start(ap, dinh_dang);
    int n = in_chuoi_v(bo_dem + 1, 121U, dinh_dang, ap);
    va_end(ap);
    if (n < 0) {
        return;
    }
    size_t phan_than = (size_t)n < 120U ? (size_t)n : 120U;   /* câu bị cắt ngắn vẫn ra một khung hợp lệ */
    uint8_t cs = lenh_chu_tong_kiem(bo_dem + 1, phan_than);
    static const char hex[] = "0123456789ABCDEF";
    size_t k = 1U + phan_than;
    bo_dem[k++] = '*';
    bo_dem[k++] = hex[cs >> 4];
    bo_dem[k++] = hex[cs & 0x0FU];
    bo_dem[k++] = '\n';
    bt_ghi(bo_dem, k);
}

/* Đọc số nguyên dương từ chuỗi. */
bool lenh_chu_doc_so_nguyen(const char *s, uint32_t *ra)
{
    uint32_t v = 0;

    if (s == NULL || *s == '\0') {
        return false;
    }
    for (; *s != '\0'; s++) {
        if (*s < '0' || *s > '9' || v > 429496728U) {
            return false;
        }
        v = v * 10U + (uint32_t)(*s - '0');
    }
    *ra = v;
    return true;
}

/* Đọc số thực từ chuỗi. */
bool lenh_chu_doc_so_thuc(const char *s, float *ra)
{
    bool am = false, chu_so = false;
    uint32_t ip = 0, fp = 0, ti_le = 1;

    if (s == NULL) {
        return false;
    }
    if (*s == '+' || *s == '-') {
        am = *s == '-';
        s++;
    }
    for (; *s >= '0' && *s <= '9'; s++) {
        if (ip > 9999999U) {
            return false;               /* nằm rất xa mọi khoảng tham số */
        }
        ip = ip * 10U + (uint32_t)(*s - '0');
        chu_so = true;
    }
    if (*s == '.') {
        for (s++; *s >= '0' && *s <= '9'; s++) {
            if (ti_le < 10000000U) {    /* 7 chữ số thập phân; phần sau đó nhỏ hơn độ chính xác của float */
                fp = fp * 10U + (uint32_t)(*s - '0');
                ti_le *= 10U;
            }
            chu_so = true;
        }
    }
    if (!chu_so || *s != '\0') {
        return false;
    }
    float v = (float)ip + (float)fp / (float)ti_le;
    *ra = am ? -v : v;
    return true;
}

/* Viết số thực ra chuỗi. */
int lenh_chu_in_so_thuc(char *bo_dem, size_t kich_thuoc, float v)
{
    if (!(v == v)) {
        return in_chuoi(bo_dem, kich_thuoc, "0.00000");
    }
    if (v > 20000.0f) {
        v = 20000.0f;
    } else if (v < -20000.0f) {
        v = -20000.0f;
    }
    bool am = v < 0.0f;
    long q = lroundf((am ? -v : v) * 100000.0f);

    return in_chuoi(bo_dem, kich_thuoc, "%s%ld.%05ld", am ? "-" : "", q / 100000L, q % 100000L);
}

/* ===================================================================== */
/* Giao thức nhị phân với Desktop Hub  (file gốc: app/binlink.c) */
/* ===================================================================== */

#define HUB_CHU_KY_TELEMETRY_MS   100U      /* telemetry 10 Hz - nhẹ tải cho module BLE clone, không tràn FIFO */
#define HUB_PHIEN_MS      1000U     /* giữ phiên chừng nào khung còn tới */
#define HUB_PIN_YEU_V      PIN_YEU_V

static const hub_ham_xu_ly_t *s_ham_xu_ly;
static uint8_t s_bo_dem[HUB_DO_DAI_KHUNG];
static uint8_t s_chi_so;
static uint32_t s_khung_cuoi_ms;
static bool s_mat_song;
static int32_t s_encoder_cuoi_trai, s_encoder_cuoi_phai;
static uint32_t s_telemetry_cuoi_ms;
static uint32_t s_phanh_ms;         /* khung PHANH gần nhất (0 = không có) */
static uint8_t s_telemetry_so_thu_tu;           /* bộ đếm khung gửi lên */
static uint8_t s_xac_nhan;               /* mã lệnh MODE xử lý gần nhất, bit7 = bị từ chối */
static uint8_t s_nhan_so_thu_tu;            /* số thứ tự của khung nhận hợp lệ gần nhất */
static bool s_nhan_so_thu_tu_ok;            /* s_nhan_so_thu_tu có nghĩa (phiên còn sống) */
static bool s_da_thay;                 /* đã nhận được một khung hợp lệ kể từ lúc bật */
static uint8_t s_nhan_mat;           /* số khung từ Hub bị mất (quay vòng) */

#define HUB_DONG_BO_LAI_SO_THU_TU 64U      /* nhảy lớn hơn là Hub khởi động lại, không phải mất khung */

/* Tính mã CRC-8 cho khung nhị phân. */
uint8_t hub_crc8(const uint8_t *du_lieu, uint32_t do_dai)
{
    uint8_t crc = 0;

    for (uint32_t i = 0; i < do_dai; i++) {
        crc ^= du_lieu[i];
        for (uint8_t k = 0; k < 8U; k++) {
            if (crc & 0x80U) {
                crc = (uint8_t)(((crc << 1) ^ 0x07U) & 0xFFU);
            } else {
                crc = (uint8_t)((crc << 1) & 0xFFU);
            }
        }
    }
    return crc;
}

/* Khởi tạo giao thức nhị phân với Desktop Hub. */
void hub_khoi_dong(void)
{
    hub_dat_lai();
}

/* Xoá trạng thái nhận khung đang dở. */
void hub_dat_lai(void)
{
    s_chi_so = 0;
    s_khung_cuoi_ms = 0;
    s_mat_song = false;
    s_phanh_ms = 0;
    s_nhan_so_thu_tu_ok = false;
    dk_lay_tong_encoder(&s_encoder_cuoi_trai, &s_encoder_cuoi_phai);
}

/* Đăng ký các hàm xử lý lệnh lái, phanh, đổi chế độ từ Hub. */
void hub_dat_ham_xu_ly(const hub_ham_xu_ly_t *ham_xu_ly) { s_ham_xu_ly = ham_xu_ly; }

/* Hub có đang gửi lệnh đều không. */
bool hub_dang_noi(uint32_t bay_gio_ms)
{
    return s_khung_cuoi_ms != 0U && bay_gio_ms - s_khung_cuoi_ms <= HUB_PHIEN_MS;
}

/* Đã từng nhận được khung nào từ Hub chưa. */
bool hub_da_thay(void) { return s_da_thay; }

/* Có đang ở trạng thái mất sóng (tự phanh) không. */
bool hub_mat_song(void) { return s_mat_song; }

/* Hub có đang giữ nút dừng khẩn E-STOP không. */
bool hub_dang_dung_khan(uint32_t bay_gio_ms)
{
    return s_phanh_ms != 0U && bay_gio_ms - s_phanh_ms < HUB_GIU_DUNG_KHAN_MS;
}

/* Số khung lệnh bị mất (theo số thứ tự). */
uint8_t hub_so_khung_mat(void) { return s_nhan_mat; }

/* MODE: mỗi mã lệnh chỉ chạy một lần; gửi lại chỉ làm mới ACK. */
static void xu_ly_che_do(uint8_t yeu_cau, uint8_t ma_lenh, uint8_t tham_so)
{
    ma_lenh &= 0x7FU;
    if (ma_lenh == 0U || ma_lenh == (s_xac_nhan & 0x7FU) || s_ham_xu_ly == NULL || s_ham_xu_ly->che_do == NULL) {
        return;
    }
    s_xac_nhan = s_ham_xu_ly->che_do(yeu_cau, tham_so) ? ma_lenh : (uint8_t)(ma_lenh | HUB_ACK_TU_CHOI);
}

static void xu_ly_khung(uint32_t bay_gio_ms)
{
    const uint8_t lenh = s_bo_dem[2];
    const int8_t sl = (int8_t)s_bo_dem[3];
    const int8_t sr = (int8_t)s_bo_dem[4];
    const uint8_t co = s_bo_dem[5];
    const uint8_t so_thu_tu = s_bo_dem[6];

    /* Số thứ tự nhảy từ HUB_DONG_BO_LAI_SO_THU_TU trở lên (khoảng 2 s ở 30 Hz) là Hub khởi
     * động lại với số thứ tự mới, không phải mất khung. */
    if (s_nhan_so_thu_tu_ok) {
        uint8_t khe = (uint8_t)(so_thu_tu - s_nhan_so_thu_tu - 1U);
        if (khe < HUB_DONG_BO_LAI_SO_THU_TU) {
            s_nhan_mat = (uint8_t)(s_nhan_mat + khe);
        }
    }
    s_nhan_so_thu_tu = so_thu_tu;
    s_nhan_so_thu_tu_ok = true;
    s_khung_cuoi_ms = bay_gio_ms;
    s_da_thay = true;
    if (lenh == HUB_LENH_PHANH) {
        s_phanh_ms = bay_gio_ms != 0U ? bay_gio_ms : 1U;
    }
    if (s_mat_song) {
        s_mat_song = false;           /* một khung hợp lệ làm sống lại kết nối */
    }
    if (s_ham_xu_ly == NULL) {
        return;
    }
    switch (lenh) {
    case HUB_LENH_LAI:     s_ham_xu_ly->lai(sl, sr, co); break;
    case HUB_LENH_PHANH:     s_ham_xu_ly->phanh(); break;
    case HUB_LENH_DAT_TOC_DO: s_ham_xu_ly->dat_toc_do((uint8_t)sl); break;
    case HUB_LENH_HIEU_CHUAN_IMU: s_ham_xu_ly->hieu_chuan(); break;
    case HUB_LENH_DAT_PID:   s_ham_xu_ly->dat_pid((uint8_t)sl, (uint8_t)sr, co); break;
    case HUB_LENH_CHE_DO:      xu_ly_che_do((uint8_t)sl, (uint8_t)sr, co); break;
    default:
        break;                        /* lệnh lạ: vẫn đếm khung nhưng bỏ qua */
    }
}

/* Nhận 1 byte; đủ khung 8 byte hợp lệ (đúng CRC) thì xử lý lệnh. */
bool hub_nhan_byte(uint8_t c, uint32_t bay_gio_ms)
{
    if (s_chi_so == 0U) {
        if (c == '$') {
            /* Lệnh chữ bắt đầu bằng '$' giành lấy dòng: Hub vẫn gửi khung nhị phân nhịp tim liên
             * tục, nên nếu cứng nhắc "nhị phân giành hết" thì $RUN/$STOP sẽ không bao giờ tới được
             * khi Hub đang nối. Khung nhịp tim nối lại phiên ở cặp byte đồng bộ kế tiếp và bị nuốt
             * ở đây, không lọt vào bộ đọc lệnh chữ. */
            return false;
        }
        if (c != HUB_DONG_BO0) {
            return false;             /* byte chữ thường / phím lái tay */
        }
        s_bo_dem[0] = c;
        s_chi_so = 1U;
        return true;
    }
    if (s_chi_so == 1U) {
        if (c == HUB_DONG_BO1) {
            s_bo_dem[1] = c;
            s_chi_so = 2U;
            return true;
        }
        s_chi_so = (c == HUB_DONG_BO0) ? 1U : 0U;   /* AA AA ... hoặc nhiễu */
        if (s_chi_so == 1U) {
            s_bo_dem[0] = c;
        }
        return true;
    }
    s_bo_dem[s_chi_so++] = c;
    if (s_chi_so < HUB_DO_DAI_KHUNG) {
        return true;
    }
    s_chi_so = 0;
    if (hub_crc8(&s_bo_dem[2], 5U) != s_bo_dem[7]) {
        return true;                  /* khung hỏng: đọc xong thì bỏ */
    }
    xu_ly_khung(bay_gio_ms);
    return true;
}

/* Số xung kể từ khung trước, theo đơn vị EL/ER. Phần byte không chở hết (phần lẻ, hoặc
 * một đợt vượt phạm vi) để dành cho khung sau, nên tổng các byte không bao giờ trôi
 * khỏi tổng xung bánh. */
static int8_t encoder_buoc(int32_t tong, int32_t *cuoi)
{
    int32_t d = (tong - *cuoi) / HUB_TI_LE_ENCODER;

    if (d > 127) {
        d = 127;
    } else if (d < -127) {
        d = -127;
    }
    *cuoi += d * HUB_TI_LE_ENCODER;
    return (int8_t)d;
}

static void day_telemetry(uint32_t bay_gio_ms, uint8_t trang_thai_may)
{
    const uint16_t *tof = cb_tof_khoang_cach();
    float goc_chuc_do = 0.0f, goc_lac_do = 0.0f;
    int32_t encoder_trai, encoder_phai;
    uint8_t khung[HUB_DO_DAI_TELEMETRY];
    int16_t ph = 0, rl = 0, yw = 0;
    int8_t el = 0, er = 0;
    uint8_t tinh_trang = HUB_TT_CO_KET_NOI;
    float dien_ap_pin;

    cb_nghieng_do(&goc_chuc_do, &goc_lac_do);
    ph = (int16_t)lroundf(goc_chuc_do * 10.0f);
    rl = (int16_t)lroundf(goc_lac_do * 10.0f);
    /* Hướng thật: odometry trộn gyro MPU-6050 khi gyro còn tốt. */
    vi_tri_t odo;
    odo_lay(&odo);
    float goc_quay_do = (odo.th - XP_HUONG_RAD) * 57.29578f;   /* 0 = hướng lúc xuất phát, + = sang trái */
    while (goc_quay_do > 180.0f) {
        goc_quay_do -= 360.0f;
    }
    while (goc_quay_do <= -180.0f) {
        goc_quay_do += 360.0f;
    }
    yw = (int16_t)lroundf(goc_quay_do * 10.0f);

    dk_lay_tong_encoder(&encoder_trai, &encoder_phai);
    el = encoder_buoc(encoder_trai, &s_encoder_cuoi_trai);
    er = encoder_buoc(encoder_phai, &s_encoder_cuoi_phai);

    dien_ap_pin = cb_pin();
    if (dien_ap_pin < HUB_PIN_YEU_V) {
        tinh_trang |= HUB_TT_PIN_YEU;
    }
    if (s_mat_song) {
        tinh_trang |= HUB_TT_MAT_SONG;
    }
    if (trang_thai_may == 2U) {            /* TT_CHAY */
        tinh_trang |= HUB_TT_TU_DONG;
    }
    if (chip_nut_che_do_dang_bam()) {
        tinh_trang |= HUB_TT_NUT_SW3;
    }
    tinh_trang |= (uint8_t)((trang_thai_may & 0x07U) << 4);

    khung[0] = 0x55U;
    khung[1] = 0xAAU;
    khung[2] = (uint8_t)(ph >> 8);
    khung[3] = (uint8_t)(ph & 0xFFU);
    khung[4] = (uint8_t)(rl >> 8);
    khung[5] = (uint8_t)(rl & 0xFFU);
    khung[6] = (uint8_t)el;
    khung[7] = (uint8_t)er;
    /* Khoảng cách ToF theo cm, cả bốn cảm biến: 0xFFFF (không thấy vật) và mọi giá trị >=
     * 255 cm đều gói thành 0xFF. Thứ tự theo XSHUT_1..4: chéo trái +40, trước trái +10,
     * trước phải -10, chéo phải -40 độ. */
    for (int i = 0; i < 4; i++) {
        khung[8 + i] = tof[i] >= 2550U ? 0xFFU : (uint8_t)(tof[i] / 10U);
    }
    khung[12] = (uint8_t)lroundf(dien_ap_pin * 10.0f);
    khung[13] = tinh_trang;
    khung[14] = (uint8_t)(yw >> 8);
    khung[15] = (uint8_t)(yw & 0xFFU);
    khung[16] = s_telemetry_so_thu_tu++;
    khung[17] = s_xac_nhan;
    khung[18] = s_nhan_mat;
    khung[19] = hub_crc8(&khung[2], 17U);
    (void)bay_gio_ms;
    bt_ghi((const char *)khung, HUB_DO_DAI_TELEMETRY);
}

/* Gọi ở vòng lặp chính: kiểm tra mất sóng, gửi telemetry 10 lần/giây. */
void hub_phuc_vu(uint32_t bay_gio_ms, uint8_t trang_thai_may)
{
    /* Mất sóng: laptop im lặng -> báo ứng dụng một lần (ứng dụng dừng chế độ LÁI TAY). */
    if (!s_mat_song && s_khung_cuoi_ms != 0U &&
        bay_gio_ms - s_khung_cuoi_ms > HUB_MAT_SONG_MS) {
        s_mat_song = true;
        if (s_ham_xu_ly != NULL && s_ham_xu_ly->mat_ket_noi != NULL) {
            s_ham_xu_ly->mat_ket_noi();
        }
    }

    /* ponytail: gửi telemetry 10 Hz liên tục để thử cảm biến trực tiếp được ngay */
    if (bay_gio_ms - s_telemetry_cuoi_ms >= HUB_CHU_KY_TELEMETRY_MS) {
        s_telemetry_cuoi_ms = bay_gio_ms;
        day_telemetry(bay_gio_ms, trang_thai_may);
    }
}
