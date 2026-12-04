/******************************************************************************
 * an_toan.c - AN TOÀN: phanh khi chạm vạch / gặp vật, lùi và thử lại
 * Chạy trong ngắt 1 kHz, được quyền giành bánh xe khỏi thuật toán bám đường.
 * Gộp từ các file gốc: control/safety_guard.c
 ******************************************************************************/


#include "xe.h"

/* ===================================================================== */
/* Lớp an toàn  (file gốc: control/safety_guard.c) */
/* ===================================================================== */

typedef enum {
    AT_THONG = 0,
    AT_VACH_CHO,    /* ngắt đã phanh; đang chờ nhịp 1 kHz xác nhận */
    AT_VACH_PHANH,
    AT_VACH_LUI,
    AT_VACH_XOAY,
    AT_VACH_BO_CUOC,
    AT_TOF_DUNG,
    AT_TOF_LUI,
    AT_TOF_BO_CUOC,
} trang_thai_an_toan_t;

/* Ai được ghi: s_trang_thai và các bộ đếm dưới đây chỉ do nhịp 1 kHz ghi (hoặc vòng
 * lặp chính ghi trong vùng tắt ngắt). Ngắt ADC có mức ưu tiên cao hơn, có thể chen vào
 * giữa lúc nhịp đang chạy, nên nó không bao giờ đụng s_trang_thai: nó chỉ phanh và bật
 * cờ s_vach_chot, rồi nhịp 1 kHz đọc cờ này. */
static volatile trang_thai_an_toan_t s_trang_thai;
static volatile bool s_vach_chot;
static volatile bool s_vach_da_bat, s_tof_da_bat;
static volatile bool s_tof_bi_chan;
static uint16_t s_hen_gio_ms;
static uint8_t s_xac_nhan_mau, s_thong;
static bool s_cham_trai, s_cham_phai;
static uint8_t s_vach_so_lan_thu;
static uint8_t s_tof_chuoi, s_tof_so_lan_thu;
static uint8_t s_tof_toi_da_thu = AT_TOF_SO_LAN_THU;   /* 29/11: đặt theo chế độ chạy (an_toan_dat_so_lan_thu_tof) */
static uint16_t s_tof_chan_ms, s_tof_thong_ms;   /* thời gian bị chặn cộng dồn / thông liên tục */
static volatile uint16_t s_vach_so_lan, s_tof_so_lan;

static const uint16_t k_dung_mm[SO_TOF] = TOF_DUNG_MM;
static bool s_vat_la_gan[SO_TOF];
static uint16_t s_cheo_dung_mm;         /* 0 = TOF_DUNG_MM; hai ToF chéo là cảm biến đầu và cuối */
static uint16_t s_truoc_dung_mm;        /* 0 = TOF_DUNG_MM; hai ToF trước (đường dạy: né ở 50 mm nên phanh cứng hạ xuống) */

static void vao(trang_thai_an_toan_t st)
{
    s_trang_thai = st;
    s_hen_gio_ms = 0;
}

/* Khởi tạo lớp an toàn. */
void an_toan_khoi_dong(void)
{
    s_vach_da_bat = s_tof_da_bat = false;
    an_toan_dat_lai();
}

/* Vòng lặp chính: tắt ngắt để nhịp 1 kHz không thấy bộ an toàn bị xoá dở dang. */
/* Xoá trạng thái an toàn (bắt đầu lượt mới). */
void an_toan_dat_lai(void)
{
    uint32_t pm = chip_ngat_tam_tat();
    s_trang_thai = AT_THONG;
    s_vach_chot = false;
    s_hen_gio_ms = 0;
    s_xac_nhan_mau = s_thong = 0;
    s_vach_so_lan_thu = 0;
    s_tof_bi_chan = false;
    s_tof_chuoi = s_tof_so_lan_thu = 0;
    s_tof_chan_ms = s_tof_thong_ms = 0;
    s_vach_so_lan = s_tof_so_lan = 0;
    for (uint8_t i = 0; i < SO_TOF; i++) {
        s_vat_la_gan[i] = false;
    }
    chip_ngat_khoi_phuc(pm);
}

/* Vòng lặp chính: tắt ngắt vì việc bật đọc-sửa-ghi ADC1->CR1, mà ngắt ADC và nhịp 1
 * kHz cũng ghi thanh ghi này. */
/* Bật/tắt phanh khi chạm vạch và khi ToF thấy vật lạ. */
void an_toan_bat(bool dong, bool tof)
{
    uint32_t pm = chip_ngat_tam_tat();
    s_tof_da_bat = tof;
    if (dong != s_vach_da_bat) {
        s_vach_da_bat = dong;
        mat_vach_bat_ngat(dong);
    }
    chip_ngat_khoi_phuc(pm);
}

/* Ngắt ưu tiên cao nhất: dừng bánh trước, tính sau. */
/* Gọi trong ngắt chạm vạch: phanh ngay lập tức. */
void an_toan_ngat_vach(void)
{
    if (!s_vach_da_bat) {
        return;
    }
    dong_co_phanh();
    s_vach_chot = true;
}

/* Gọi mỗi 1 ms: chạy máy trạng thái phanh - lùi - thử lại. */
void an_toan_nhip_1khz(bool trai_tren_vach, bool phai_tren_vach)
{
    /* Canh gác ADC chỉ bắn một lần: hàm ngắt ADC tự tắt AWDIE. Phải bật lại ở mọi trạng
     * thái, nếu không phản xạ vạch sẽ "mù" suốt cả pha PHANH + LÙI + XOAY (~350 ms). */
    if (s_vach_da_bat) {
        mat_vach_bat_ngat(true);
    }

    bool vach = trai_tren_vach || phai_tren_vach;

    if (s_vach_chot) {
        /* Ngắt bắn lần hai trước khi xoá cờ này vẫn là cùng một lần chạm vạch. */
        s_vach_chot = false;
        if (s_trang_thai == AT_THONG || s_trang_thai == AT_TOF_DUNG) {
            s_xac_nhan_mau = s_thong = 0;
            vao(AT_VACH_CHO);
        }
    }

    switch (s_trang_thai) {
    case AT_THONG:
        if (s_vach_da_bat && vach) {
            /* Bình thường ngắt canh gác tới trước; đoạn này bắt trường hợp vạch đã nằm dưới cảm
             * biến ngay lúc bật canh gác. */
            s_xac_nhan_mau = s_thong = 0;
            vao(AT_VACH_CHO);
        } else {
            if (s_tof_da_bat && s_tof_bi_chan) {
                s_tof_so_lan++;
                /* Chỉ thông được một lúc ngắn (số đo dao động quanh ngưỡng): vẫn là lần chặn cũ, đếm
                 * tiếp thời gian chặn thay vì đếm lại từ 0, nếu không xe đứng im mãi. */
                if (s_tof_thong_ms >= AT_TOF_THONG_MS) {
                    s_tof_chan_ms = 0;
                }
                s_tof_thong_ms = 0;
                vao(AT_TOF_DUNG);
            } else if (s_tof_thong_ms < AT_TOF_THONG_MS) {
                s_tof_thong_ms++;
                if (s_tof_chan_ms != 0U && s_tof_chan_ms < AT_TOF_CHAN_MS) {
                    s_tof_chan_ms++;          /* khoảng thông ngắn giữa hai lần chặn vẫn tính giờ chờ */
                }
            }
        }
        break;

    case AT_VACH_CHO:
        if (vach) {
            s_thong = 0;
            if (++s_xac_nhan_mau >= VACH_SO_MAU_XAC_NHAN) {
                s_cham_trai = trai_tren_vach;
                s_cham_phai = phai_tren_vach;
                s_vach_so_lan++;
                vao(AT_VACH_PHANH);
            }
        } else {
            s_xac_nhan_mau = 0;
            if (++s_thong >= VACH_SO_MAU_XAC_NHAN) {     /* nhiễu: thả ra */
                vao(AT_THONG);
            }
        }
        break;

    case AT_VACH_PHANH:
        s_cham_trai = s_cham_trai || trai_tren_vach;
        s_cham_phai = s_cham_phai || phai_tren_vach;
        if (++s_hen_gio_ms >= AT_PHANH_MS) {
            vao(AT_VACH_LUI);
        }
        break;

    case AT_VACH_LUI:
        if (++s_hen_gio_ms >= AT_LUI_MS) {
            /* Cả hai mắt cùng thấy vạch: mũi xe vuông góc với vạch, chỉ lùi thẳng là an toàn,
             * nhưng vẫn phải đếm số lần thử để không lặp vô hạn khi đâm vuông góc vào vạch. */
            if (s_cham_trai && s_cham_phai) {
                if (s_vach_so_lan_thu >= AT_VACH_SO_LAN_THU) {
                    s_vach_so_lan_thu++;
                    vao(AT_VACH_BO_CUOC);
                } else {
                    s_vach_so_lan_thu++;
                    vao(AT_THONG);
                }
            } else {
                vao(AT_VACH_XOAY);
            }
        }
        break;

    case AT_VACH_XOAY:
        if (++s_hen_gio_ms >= AT_XOAY_MS) {
            /* Không được lặp mãi trên cùng một vạch: đếm số lần thử rồi trả xe cho người điều
             * khiển. */
            if (s_vach_so_lan_thu >= AT_VACH_SO_LAN_THU) {
                s_vach_so_lan_thu++;
                vao(AT_VACH_BO_CUOC);
            } else {
                s_vach_so_lan_thu++;
                vao(AT_THONG);
            }
        }
        break;

    case AT_TOF_DUNG:
        if (!s_tof_bi_chan || !s_tof_da_bat) {
            vao(AT_THONG);
        } else if (++s_tof_chan_ms >= AT_TOF_CHAN_MS) {
            s_tof_chan_ms = 0;
            if (s_tof_so_lan_thu >= s_tof_toi_da_thu) {
                vao(AT_TOF_BO_CUOC);
            } else {
                s_tof_so_lan_thu++;
                vao(AT_TOF_LUI);
            }
        }
        break;

    case AT_TOF_LUI:
        if (++s_hen_gio_ms >= AT_LUI_MS) {
            vao(AT_THONG);
        }
        break;

    case AT_VACH_BO_CUOC:
    case AT_TOF_BO_CUOC:
    default:
        break;
    }
}

/* Có lệnh phanh khẩn đang chờ thực hiện không. */
bool an_toan_cho_phanh(void) { return s_trang_thai == AT_VACH_CHO || s_vach_chot; }

/* Lớp an toàn có đang giành quyền bánh xe không (phanh / lùi / xoay). */
lenh_an_toan_t an_toan_lenh(float *v_trai, float *v_phai)
{
    switch (s_trang_thai) {
    case AT_THONG:
        return AT_LENH_KHONG;

    case AT_VACH_LUI:
        /* Lùi lại, bánh phía chạm vạch chạy chậm hơn để mũi xe quay ra xa vạch. */
        *v_trai = -AT_LUI_CMS * ((s_cham_trai && !s_cham_phai) ? 0.5f : 1.0f);
        *v_phai = -AT_LUI_CMS * ((s_cham_phai && !s_cham_trai) ? 0.5f : 1.0f);
        return AT_LENH_VAN_TOC;

    case AT_VACH_XOAY:
        /* Vạch bên trái thì quay phải (thuận kim đồng hồ), và ngược lại. */
        *v_trai = s_cham_trai ? AT_XOAY_CMS : -AT_XOAY_CMS;
        *v_phai = -*v_trai;
        return AT_LENH_VAN_TOC;

    case AT_TOF_LUI:
        *v_trai = *v_phai = -AT_LUI_CMS;
        return AT_LENH_VAN_TOC;

    default:
        return AT_LENH_PHANH;
    }
}

/* Báo có vật lạ (không thuộc 17 khối) ở gần. */
void an_toan_tof_vat_la(uint8_t cam_bien, bool dong_lai)
{
    if (cam_bien < SO_TOF) {
        s_vat_la_gan[cam_bien] = dong_lai;
    }
}

/* Đặt ngưỡng phanh cho 2 ToF chéo (đường lái mẫu dùng ngưỡng nhỏ hơn). */
void an_toan_dat_dung_cheo(uint16_t mm) { s_cheo_dung_mm = mm; }

/* Đặt ngưỡng phanh cứng cho 2 ToF trước, 0 = quay về TOF_DUNG_MM. */
void an_toan_dat_dung_truoc(uint16_t mm) { s_truoc_dung_mm = mm; }

/* Đưa số đo ToF vào lớp an toàn (quá gần thì phanh). */
void an_toan_cap_nhat_tof(const uint16_t khoang_cach_mm[], uint8_t dem)
{
    bool dong_lai = false, het_vat_can = true;

    for (uint8_t i = 0; i < dem && i < SO_TOF; i++) {
        bool lm_cheo = s_cheo_dung_mm != 0U && (i == 0U || i == SO_TOF - 1U);
        bool lm_truoc = s_truoc_dung_mm != 0U && (i == 1U || i == 2U);
        uint16_t dung = lm_cheo ? s_cheo_dung_mm : (lm_truoc ? s_truoc_dung_mm : k_dung_mm[i]);
        /* Chạy lại đường lái mẫu cố ý đi sát bên vật: nếu chờ ToF chéo đọc xa thêm 3 cm thì xe
         * từng đứng 11 s cạnh một cái chai. */
        uint16_t thong = lm_cheo ? dung : (uint16_t)(dung + TOF_DUNG_THONG_THEM_MM);

        if (khoang_cach_mm[i] < dung || s_vat_la_gan[i]) {
            dong_lai = true;
        }
        if (khoang_cach_mm[i] < thong || s_vat_la_gan[i]) {
            het_vat_can = false;
        }
    }
    if (dong_lai) {
        if (s_tof_chuoi < 255U) {
            s_tof_chuoi++;
        }
        if (s_tof_chuoi >= TOF_DUNG_SO_MAU) {
            s_tof_bi_chan = true;
        }
    } else {
        s_tof_chuoi = 0;
        if (het_vat_can) {
            s_tof_bi_chan = false;
        }
    }
}

/* Lớp an toàn đang can thiệp không. */
bool an_toan_dang_giu_banh(void) { return s_trang_thai != AT_THONG; }
/* Số lần chạm vạch trong lượt. */
uint16_t an_toan_so_lan_vach(void) { return s_vach_so_lan; }
/* Số lần ToF phải phanh trong lượt. */
uint16_t an_toan_so_lan_tof(void) { return s_tof_so_lan; }
/* Đã thử lùi 3 lần mà vẫn bị chặn (cần tìm đường khác). */
bool an_toan_tof_bo_cuoc(void) { return s_trang_thai == AT_TOF_BO_CUOC; }
void an_toan_dat_so_lan_thu_tof(uint8_t n) { s_tof_toi_da_thu = n; }
/* Chạm vạch 3 lần liên tiếp (dừng hẳn). */
bool an_toan_vach_bo_cuoc(void) { return s_trang_thai == AT_VACH_BO_CUOC; }
/* Trạng thái hiện tại của lớp an toàn. */
uint8_t an_toan_trang_thai(void) { return (uint8_t)s_trang_thai; }
