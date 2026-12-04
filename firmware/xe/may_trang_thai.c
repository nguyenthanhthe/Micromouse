/******************************************************************************
 * may_trang_thai.c - MÁY TRẠNG THÁI ĐIỀU KHIỂN LƯỢT THI (file lớn nhất)
 * 7 trạng thái: ARMED, CALIBRATE, START_DELAY, RUN, RECOVERY, FINISHED, MANUAL.
 * buoc_chay(): mỗi 10 ms gọi bám đường, đổi đường vòng, A*, hàng rào ảo, về đích.
 * Ngoài ra: lái tay, hiệu chuẩn, bảo vệ pin, xử lý mọi lệnh từ Bluetooth, telemetry.
 * Gộp từ các file gốc: app/app_fsm.c
 ******************************************************************************/

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "xe.h"

/* ===================================================================== */
/* Máy trạng thái  (file gốc: app/app_fsm.c) */
/* ===================================================================== */

#define BUOC_MS 10U
#define BUOC_DT 0.01f
#define THONG_KE_CUA_SO_MS 1000U

/* Hiệu chuẩn tại sân, không cần máy tính: xe tự đo độ lệch gyro và ngưỡng vạch trong
 * lúc người điều khiển giữ xe. */
#define HIEU_CHUAN_GYRO_MS        2000U   /* đứng yên */
#define HIEU_CHUAN_GYRO_SO_MAU   500U    /* số mẫu gyro phải nhận được */
#define HIEU_CHUAN_GYRO_CHO_MS  2000U   /* cho thêm thời gian khi IMU chậm */
#define HIEU_CHUAN_VACH_MS        2000U   /* trượt xe qua nền trắng và qua vạch đen */
#define HIEU_CHUAN_XONG_MS        1000U   /* LED sáng liên tục trước khi về SẴN SÀNG */

/* Dưới mức này pin gần cạn: LED chuyển sang nháy báo lỗi để người điều khiển thấy
 * trước khi chạy. */
#define PIN_LOI_V         6.8f

#define UL(x) ((unsigned long)(x))

typedef enum { TT_SAN_SANG, TT_CHO_XUAT_PHAT, TT_CHAY, TT_PHUC_HOI, TT_VE_DICH, TT_LAI_TAY, TT_HIEU_CHUAN } trang_thai_t;

/* Các bước con của hiệu chuẩn tại sân. */
typedef enum { HC_CHO_NHA_NUT, HC_GYRO, HC_VACH, HC_XONG } hieu_chuan_t;

static trang_thai_t s_trang_thai;
static uint32_t s_trang_thai_ms;          /* thời gian đã ở trong trạng thái hiện tại */
static hieu_chuan_t s_hieu_chuan;
static uint32_t s_hieu_chuan_ms;

/* Lượt 2 */
static bam_duong_t s_bd = { &g_duong_chinh, 0.0f };
static float s_v_lenh;
static uint32_t s_chay_t0_ms, s_nha_ms;
/* Đang đi thẳng qua vạch đích sau điểm cuối đường dạy (KH_QUA_DICH_CM). */
static bool s_qua_dich;
static float s_qua_x, s_qua_y, s_qua_h;
static vi_tri_t s_vi_tri_xuat_phat;
static bool s_chay_tiep;
static uint8_t s_moc;               /* vạch chia phần mà lần phục hồi sẽ chạy tiếp từ đó */
static uint8_t s_moc_chon;           /* vạch chia phần mà lượt chạy sau xuất phát từ đó */
static bool s_cho_nha;

/* Tìm đường lại ngay trên chip (A*, chỉ trong vòng lặp chính): khi bộ an toàn ToF bỏ
 * cuộc ở một đoạn bị chặn, tìm đường vòng qua những gì cảm biến đã đánh dấu rồi chạy
 * tiếp. Bảng đường trong RAM nằm ở đây; còn lưới nằm trong tim_duong_astar.cpp. */
#define DD_SO_LAN_TIM_LAI 20U  /* 01/12: 10 -> 20 (vật ảo không còn ăn lượt tìm) */  /* 28/11: 3 -> 6, A* chạy cả lúc đang chạy (khối ngẫu nhiên). 29/11: 10, không bỏ cuộc dễ */
static lam_muot_t s_tim_lai;
static uint8_t s_so_lan_tim_lai;
static uint8_t s_so_lan_lui_khoi;       /* 29/11: số lần lùi + dời đường ở vùng chỉ có khối cố định */
static float s_day_tong_cm;             /* ... tổng đã dời (+ = trái) */
static float s_khoi_cham_den_s = -1.0f; /* 01/12: bị chặn ở vùng khối cố định: tới chỗ này trên đường chính thì chạy chậm */
static float s_sua_goc_rad;             /* 29/11: tổng góc đã sửa bằng ToF trong lượt */
static float s_w_xoay;                  /* 29/11: tốc độ quay lệnh lần trước (xoay tại chỗ tăng dần từ đó) */
static bool s_dang_xoay;                /* trễ đóng/mở xoay tại chỗ: tránh rung dừng-chạy trên cung A* */
/* 29/11: quét tại chỗ lúc xuất phát (XQ_BAT): xe tự tìm chỗ mình được đặt. */
enum { QUET_XONG = 0, QUET_TRAI, QUET_PHAI, QUET_DUNG };
static uint8_t s_quet_pha;
static uint16_t s_quet_n;
static mau_quet_t s_quet_mau[XQ_SO_MAU_TOI_DA];
static vi_tri_t s_quet_dau;             /* vị trí xe tưởng lúc bắt đầu quét */
static uint32_t s_quet_t0_ms, s_quet_ms;
static bool s_quet_bat = XQ_BAT && XQ_MAC_DINH;   /* $SCAN,0 / $SCAN,1 (chỉ RAM, về mặc định khi khởi động) */
static bool s_luoi_san_sang;            /* đã vẽ các khối cố định vào lưới ít nhất một lần */

/* Né sớm ở Lượt 2: một tia phía trước ở khoảng VONG_TOI_THIEU_MM..VONG_TOI_DA_MM mà
 * không khối công bố nào giải thích được, xác nhận đủ VONG_SO_MAU_XAC_NHAN mẫu liên
 * tiếp và rơi đúng một vị trí bốc thăm, chính là khối ngẫu nhiên đang còn ở xa. Chuyển
 * bộ bám đường sang đường vòng đã tính sẵn trong khi xe vẫn chạy - lệnh dừng 110 mm
 * khi gặp vật lạ của bộ an toàn không bao giờ kích hoạt, nên xe không phanh. Chạy
 * trong vòng lặp chính (cb_doc_luan_phien và bước bám đường dùng chung ngữ cảnh
 * vong_lap_chinh); không ngắt nào đọc s_bd. */
#define VONG_TOI_THIEU_MM          150U   /* gần hơn mức này thì bộ an toàn lo */
#define VONG_TOI_DA_MM          250U
#define VONG_SO_MAU_XAC_NHAN 3U
#define NE_SOM_SO_MAU_XAC_NHAN 5U   /* vật mới trên đường lái mẫu: số mẫu liên tiếp trước khi né khi đang chạy */
#define NE_KHOANG_TRONG_TOI_THIEU_MM_MTT 150U   /* = NE_KHOANG_TRONG_TOI_THIEU_MM trong lai_mau.c: bên né phải trống ít nhất chừng này */
#define VONG_SAI_SO_NOI_CM     8.0f   /* khoảng cách tối đa để chiếu xe lên đường vòng */
#define VONG_SAI_SO_VI_TRI_CM     10.0f  /* từ điểm chạm tới tâm vị trí; nửa đường chéo khối là 7,1 cm */
#define TOF_TRUOC_TRAI         1U     /* hai ToF trước +-10 độ, bảng vị trí gắn trong cau_hinh.h */
#define TOF_TRUOC_PHAI        2U
/* Mỗi ToF trước một chuỗi đếm riêng: nón của ToF trước còn lại thường cùng lúc thấy
 * một khối công bố, nếu dùng chung bộ đếm thì mỗi mẫu nó lại bị xoá. */
static uint8_t s_vong_chuoi[SO_TOF];
static uint8_t s_vong_k;
static vat_ngau_t s_vn;                 /* khối ngẫu nhiên trong cột phải (VN_BAT) */
static cong_t s_cong;                   /* 01/12: cổng T17-T16 (CONG_*) */
static bool s_da_phong;                 /* 01/12: lượt này đã báo "# SPRINT" (VN_PHONG_*) */
/* Mốc nhịp bám đường cuối (buoc_chay canh "tracker stalled"). 01/12 (xe thật 00:45-00:48, 3 lượt): A* tìm 229-251 ms
 * trong buoc_chay làm nhịp sau trễ hơn 200 ms -> RECOVERY (tracker stalled) dù không có gì treo; tìm xong thì đặt lại. */
static uint32_t s_bam_duong_cuoi_ms;
static mau_tof_t s_mau, s_mau_moi;      /* mẫu ToF Lượt 1 đang dùng / đang ghi (chỉ trong RAM: tắt nguồn là mất) */
static bool s_ghi_mau;                  /* lượt này ghi mẫu (chưa có mẫu): sân phải chưa có khối ngẫu nhiên */
/* Khối ngẫu nhiên đặt tay trên bản đồ Hub ($CUBE,x,y, hệ xuất phát cm): lượt chạy biết trước chỗ khối, vào
 * cột phải thì tìm đường quanh nó (nếu nó chắn đường chính). Chỉ ở RAM, $CUBE,0 xoá. */
static bool s_kn_co, s_kn_cho;
static float s_kn_x, s_kn_y;
static bool s_lui_ve_duong;             /* lượt 1 bị chặn: lùi ra rồi bám lại đường chính (không tìm đường mới) */
static bool s_duong_hep;                 /* 01/12 11:05: đường đang đi chọn ở mức lề hẹp / sát */
static bool s_cam_hep;                   /* ... đã bị chặn trên đường đó: lượt này không chọn lề hẹp / sát nữa */
static uint8_t s_lan_thu;               /* 01/12 07:10: số lần đã sửa x vì bị chặn trong làn qua khe */
static bool s_lan_di_thang;             /* ... lùi xong thì đi thẳng xuống làn (không tìm đường A*) */
static float s_lan_giu_tong;            /* ... tổng đã dời x theo ToF chéo trong làn (CONG_LAN_GIU_*) */

/* Dời x của vị trí xe tưởng d cm (toạ độ sân), giữ nguyên y, ở hướng bất kỳ. */
static void odo_dich_x(float d, float th)
{
    odo_dich_ngang(-d * sinf(th));
    odo_dich_doc(d * cosf(th));
}
static bool s_da_vong;                  /* lượt này đã đi đường vòng A* (mẫu lượt 1 không lưu được) */
static bool s_vn_can_tim;               /* vừa chốt khối: tìm đường quanh nó ở bước chạy tới */
static uint32_t s_vn_lui_den_ms;
static int8_t s_cal_tof_k = -1;         /* $CAL,TOF: ToF đang hiệu chuẩn, -1 = không */
static float s_cal_tof_mm, s_cal_tof_tong;
static uint16_t s_cal_tof_dem;
static int32_t s_cal_odo_trai, s_cal_odo_phai;   /* $CAL,ODO,0: đếm encoder lúc bắt đầu đẩy */        /* != 0: đang lùi ra khỏi khối ngẫu nhiên tới lúc này, rồi tìm đường */
static bool s_vong_xong;

/* Lượt 1 */
static uint8_t s_lai_tay_so = 5;    /* 1..9, tốc độ = MAN_V * số / 5 */
static uint32_t s_lai_tay_t0_ms, s_lai_tay_lenh_ms;
static bool s_lai_tay_dang_di;

static const char *s_ly_do_reset = "?";
static uint8_t s_so_lan_bao_khoi_dong = 3U;
static uint32_t s_bao_khoi_dong_ms;

/* Thử động cơ trên bàn ($TEST,MOTOR): PWM thô, buông tay quá 1500 ms là dừng. */
static bool s_thu_dong_co_bat;
static uint32_t s_thu_dong_co_t0_ms;
static int32_t s_encoder_cuoi_trai, s_encoder_cuoi_phai;   /* tổng xung ở lần $TEST,ENC trước */

/* Liên lạc */
static uint32_t s_telemetry_chu_ky_ms = LENH_CHU_TELEMETRY_MAC_DINH_HZ ? 1000U / LENH_CHU_TELEMETRY_MAC_DINH_HZ : 0U;
static uint32_t s_telemetry_ms;
static float s_telemetry_s_cm, s_telemetry_lech_cm;     /* đầu ra gần nhất của bộ bám đường, ngoài lượt chạy là 0 */
static uint32_t s_cs_ms, s_cs_ban_us, s_cs_tof;
static uint8_t s_hub_phan_tram_toc_do = 100U; /* giới hạn từ xa áp cho khung LÁI của Hub */

static uint32_t s_cuoi_ms, s_buoc_cuoi_ms, s_cham_ms;

/* Đường lái mẫu */
#define GHI_BAT_DAU_LAP_MS 1000U
#define GHI_XUAT_CHU_KY_MS  50U     /* mỗi dòng 25 byte: 500 byte/s, cộng telemetry 200 byte/s vẫn dưới 960 byte/s của 9600
                                     * baud */
static uint32_t s_ghi_bat_dau_ms, s_xuat_ms, s_xuat_i;
static bool s_xuat_bat;
static bool s_ghi_da_luu;            /* bản ghi đã dựng xong và nằm trong flash: gửi lại $REC,STOP không làm gì */
static float s_lech_ngang_max_cm;          /* lệch ngang lớn nhất của lượt này, để in ở dòng FINISH */
static float s_tof_sua_cm;          /* tổng mức dịch bằng ToF trong lượt này */
static uint16_t s_tof_sua_n;
static float s_sua_doc_cm;          /* tổng mức dịch dọc từ ToF phía trước */
static uint16_t s_sua_doc_n;
static uint32_t s_bat_dau_tong[4];     /* ToF lấy trung bình trong lúc đếm ngược xuất phát, theo thứ tự của phần lái mẫu */
static uint16_t s_bat_dau_dem[4];
static bool s_chay_lai_mau;           /* lượt này đi theo đường lái mẫu, hoặc một đường vòng tách ra từ đó */
static float s_chan_hx, s_chan_hy; /* những gì hai ToF trước thấy gần nhất trên đoạn đường phía trước */
static bool s_chan_hop_le;
static float s_ne_nhap_lai_cm;
static uint8_t s_so_lan_ne;
static bool s_ne_som, s_ne_som_tat; /* đã thấy kịp một vật mới / một lần né sớm đã thất bại */
static uint8_t s_gan_chuoi[SO_TOF];  /* né khi tới gần: số mẫu liên tiếp mỗi ToF trước thấy vật mới <= NE_GAN_KICH_MM */
static bool s_ne_gan;                /* đã đủ mẫu: vòng lặp chính phải né ngay */
static uint8_t s_ne_gan_cb;          /* ToF nào báo cú né đó */
static luon_t s_luon;
/* Kế hoạch Lượt 2 (LM_KE_HOACH, ke_hoach.c): bản đồ ToF dọc đường dạy + tìm đường. */
static ban_do_kh_t s_kh;
static ket_qua_kh_t s_kh_ra;
static float s_kh_s;                 /* quãng của xe trên đường dạy */
static float s_kh_tien_s;            /* chỗ xa nhất đã tới trên đường dạy */
static float s_kh_da_lui;            /* đã lùi bao xa vì không có đường (từ lần tiến gần nhất) */
static uint32_t s_kh_ms, s_kh_tien_ms, s_kh_cho_ms;
static float s_kh_mu_den_s = -1.0f;
static bool s_kh_da_xoa_cam;          /* lần bế tắc này đã xoá ô cấm để tìm lại chưa */

/* Ghi bản đồ quanh xe vào log (vì sao không thấy lối). */
static void kh_log_ban_do(const char *vi_sao)
{
    char dong[KH_SO_COT + 1];

    bt_in("# MAP %s at %d cm (left .. right, '|' = lap-1 path, # old, x new, c closed):\n", vi_sao, (int)lroundf(s_kh_s));
    for (int i = KH_LOG_BAN_DO_DONG - 1; i >= 0; i--) {        /* xa nhất in trước, như nhìn từ trên */
        float s = s_kh_s + KH_LOG_BAN_DO_TU_CM + 4.0f * (float)i;
        kh_dong_ban_do(&s_kh, s, dong);
        bt_in("#  %4d %s\n", (int)lroundf(s), dong);
    }
}   /* tới chỗ này: bám đường dạy chậm, không tìm đường (thoát hết cách, KH_MU_CM) */
static bool s_kh_co, s_kh_tren_day, s_kh_toi_dich;
static uint32_t s_kh_giu_den_ms;      /* tới lúc này: giữ đường vừa tìm được sau khi lùi (KH_GIU_SAU_LUI_MS) */
static float s_kh_tien_that_s;        /* chỗ xa nhất thật sự đã tới, lúc tới (trần KH_BE_TAC_TOI_DA_MS) */
static uint32_t s_kh_tien_that_ms;
static bool s_kh_da_luon, s_kh_dang_khe, s_kh_da_bao, s_kh_het_khe;
static thoat_t s_thoat;              /* thoát khi bị bịt: lùi theo vệt, men vật (kiểu Bug2) */  /* đã thử cú luồn / đang lách khe trong lần bế tắc này */
static uint32_t s_kh_so_lan, s_kh_us_max;
static uint8_t s_luon_doi;           /* số lần đổi hướng đã báo qua Bluetooth */                /* bộ luồn qua vật; pha LUON_KHONG khi không luồn */
#define THAM_SO_MA_LUU   0x50415231U
#define GHI_MA_LUU     0x54415549U   /* đổi theo anh_lai_mau_t: không được nạp ảnh cũ */
#define TOF_SUA_HUONG_TOI_DA 0.26f   /* rad; lệch khỏi đường hơn mức này thì tia ToF rơi chỗ khác */
#define TOF_SUA_TOC_DO_TOI_THIEU_CMS     3.0f
#define LM_PHIA_TRUOC_CM     40.0f

static int mm(float cm) { return (int)lroundf(cm * 10.0f); }
static int tram_do(float rad) { return (int)lroundf(rad * 5729.578f); }

static uint32_t s_pin_sut_ms;       /* thời gian ở dưới PIN_CAT_KHI_CHAY_V trong trạng thái này */

/* Pin dưới 6,6 V: không cho xuất phát. */
static bool pin_yeu(void)
{
    return cb_co_pin() && cb_pin() < PIN_TRUOC_CHAY_TOI_THIEU_V;
}

static void dat_trang_thai(trang_thai_t st)
{
    s_trang_thai = st;
    s_trang_thai_ms = 0;
    s_pin_sut_ms = 0;
    if (st != TT_PHUC_HOI) {         /* PHỤC HỒI cắt các tải này, rời trạng thái bằng đường nào cũng bật lại */
        dong_co_bat(true);
        chip_led_do_vach_bat(true);
    }
}

/* Toạ độ sân = toạ độ XUẤT PHÁT + gốc đã công bố (cm). */
static void goc_san_cm(float *goc_x_cm, float *goc_y_cm)
{
    *goc_x_cm = 0.1f * (float)g_goc_duong_tren_san.x_mm;
    *goc_y_cm = 0.1f * (float)g_goc_duong_tren_san.y_mm;
}

/* Đường lái mẫu thay cho bản đồ: các khối công bố không có nghĩa trên sàn này, nên
 * việc nắn theo tường, đường vòng tính sẵn và tìm đường A* đều tắt. */
static bool chay_duong_lai_mau(void) { return s_chay_lai_mau; }

/* Đường này đã được lái qua mà không vướng, nên những gì đứng bên cạnh có thể vẫn đứng
 * đó. Chỉ tia chạm trên đoạn còn ở phía trước, trong hành lang mà xe sẽ quét qua, mới
 * là cản đường. Hai ToF chéo nhìn thứ xe đang đi ngang: ở khúc cua tia của chúng rơi
 * lên đoạn đường phía trước dù vật nằm cạnh xe. Hai ToF trước sẽ kịp quét vào vật cản
 * thật, và TOF_DUNG_MM vẫn lo trường hợp ToF chéo tới thật gần. */
static bool lm_bi_chan(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    float hx, hy, d;

    if (cam_bien != TOF_TRUOC_TRAI && cam_bien != TOF_TRUOC_PHAI) {
        return false;
    }
    /* Thứ lúc lái mẫu cũng thấy ở đây thì đã được lái qua: không phải vật cản. */
    if (s_bd.duong == lai_mau_duong() &&
        !lai_mau_vat_la_phia_truoc(cam_bien == TOF_TRUOC_TRAI ? LAI_MAU_TOF_TRUOC_TRAI : LAI_MAU_TOF_TRUOC_PHAI, s_bd.s, khoang_cach_mm)) {
        return false;
    }
    tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
    (void)duong_chieu_xe(s_bd.duong, hx, hy, s_bd.s, s_bd.s + LM_PHIA_TRUOC_CM, &d);
    if (d > tham_so_xe()->hanh_lang_cm) {
        return false;
    }
    s_chan_hx = hx;
    s_chan_hy = hy;
    s_chan_hop_le = true;
    return true;
}

/* Sàn nhà, không phải bản đồ, cho biết xe đang ở đâu: khớp với những gì hai ToF chéo
 * đọc tại chỗ này lúc lái mẫu. */
static void lm_sua_tof(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    bool phia_truoc = cam_bien == TOF_TRUOC_TRAI || cam_bien == TOF_TRUOC_PHAI;

    if ((!phia_truoc && cam_bien != TOF_CHEO_TRAI && cam_bien != TOF_CHEO_PHAI) || s_v_lenh < TOF_SUA_TOC_DO_TOI_THIEU_CMS ||
        an_toan_dang_giu_banh() || s_bd.duong != lai_mau_duong() || s_luon.pha != LUON_KHONG) {
        return;                      /* số đo thuộc về đường lái mẫu, không thuộc đường vòng / lúc luồn */
    }
    float loi = vi_tri->th - duong_huong_tai(s_bd.duong, s_bd.s);

    loi = atan2f(sinf(loi), cosf(loi));
    if (fabsf(loi) > TOF_SUA_HUONG_TOI_DA) {
        return;
    }
    if (phia_truoc) {                     /* theo chiều dọc đường: lỗi dừng sớm của lượt chạy lại 08/11 */
        float doc = lai_mau_sua_doc(cam_bien == TOF_TRUOC_TRAI ? LAI_MAU_TOF_TRUOC_TRAI : LAI_MAU_TOF_TRUOC_PHAI,
                                       s_bd.s, khoang_cach_mm);

        if (doc != 0.0f && fabsf(s_sua_doc_cm + doc) <= tham_so_xe()->sua_toi_da_cm) {
            s_sua_doc_cm += doc;
            s_sua_doc_n++;
            odo_dich_doc(doc);
        }
        return;
    }
    float buoc = lai_mau_sua_ngang_tof(cam_bien == TOF_CHEO_TRAI ? 0U : 1U, s_bd.s, khoang_cach_mm);

    if (buoc != 0.0f && fabsf(s_tof_sua_cm + buoc) <= tham_so_xe()->sua_toi_da_cm) {
        s_tof_sua_cm += buoc;
        s_tof_sua_n++;
        odo_dich_ngang(buoc);
    }
}

/* Có gì mới trên đường, thấy được khi còn đủ chỗ để lách qua mà không phải dừng: từ 25
 * cm xe rẽ nhẹ, đợi tới 11 cm của bộ an toàn thì phải bẻ gần vuông góc với làn. Chỉ
 * tính những gì lúc lái mẫu không thấy: ở tầm này tia sai lệch tới 5 cm, và một vật đã
 * biết nằm cạnh đường sẽ trông như đang nằm trên đường. */
static void lm_phat_hien_som(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    /* NE_THEO_TOA_DO_SAN_THI: luật thi đảm bảo Ô 1-3 không có vật ngẫu nhiên (x <= 85 cm).
     * Tắt thì phát hiện ở mọi đoạn: sa bàn tập ở nhà và vật đặt bất kỳ đâu. */
    if (s_ne_som_tat || (NE_THEO_TOA_DO_SAN_THI && vi_tri->x <= 85.0f) || (float)s_so_lan_ne >= tham_so_xe()->ne_toi_da ||
        s_bd.duong != lai_mau_duong() || (cam_bien != TOF_TRUOC_TRAI && cam_bien != TOF_TRUOC_PHAI)) {
        return;
    }
    if ((float)khoang_cach_mm < tham_so_xe()->som_toi_thieu_mm || (float)khoang_cach_mm > tham_so_xe()->som_toi_da_mm ||
        !lm_bi_chan(vi_tri, cam_bien, khoang_cach_mm)) {
        s_vong_chuoi[cam_bien] = 0;
        return;
    }
    /* Cần nhiều mẫu hơn đường vòng tính sẵn (3): phát hiện giờ chạy ở mọi đoạn đường nên
     * phải chắc là vật thật (5 mẫu ~ 0,17 s, xe đi chưa tới 2 cm ở 10 cm/s). */
    if (++s_vong_chuoi[cam_bien] >= NE_SOM_SO_MAU_XAC_NHAN) {
        s_vong_chuoi[cam_bien] = 0;
        s_ne_som = true;
    }
}

/* Blocked for good on a taught run: go around, then pick the taught path up
 * again behind the obstacle. Main loop only.
 * Implements deterministic IF-ELSE checkpoint avoidance for the 1 random obstacle in Ô 4 or Ô 5. */
/* Đang chạy đường lái mẫu mà bị chặn: đi vòng sang bên rồi nhập lại đường. */
static bool lm_ne_vat(bool dang_lan)
{
    vi_tri_t vi_tri;
    diem_duong_t dong[LAI_MAU_NE_SO_DIEM];
    const duong_t *lai_mau = lai_mau_duong();
    const uint16_t *ds_khoang_cach = cb_tof_khoang_cach();
    float nhap_lai = 0.0f;
    bool built = false;
    int ben = 1;

    /* Competition rule: 1 random obstacle in Ô 4 or Ô 5. Allow at least 1 detour. */
    float phat_hien_max = tham_so_xe()->ne_toi_da > 0.0f ? tham_so_xe()->ne_toi_da : 1.0f;
    if ((float)s_so_lan_ne >= phat_hien_max || !s_chan_hop_le || lai_mau == NULL) {
        return false;
    }
    odo_lay(&vi_tri);
    float do_dai = duong_chieu_dai_cm(lai_mau);
    float s = s_bd.duong == lai_mau ? s_bd.s : duong_chieu_xe(lai_mau, vi_tri.x, vi_tri.y, 0.0f, do_dai, NULL);
    float con_lai = do_dai - s;

    /* ponytail: phân vùng theo toạ độ + quãng đường cho nhánh phải (Ô 4/Ô 5); pose.y < 55
     * cm tránh việc đường dài nhận nhầm Ô 5 thành Ô 4 */
    if (NE_THEO_TOA_DO_SAN_THI && vi_tri.x > 85.0f && (con_lai < 55.0f || vi_tri.y < 55.0f)) {
        /* IF-ELSE CHECKPOINT 1: ZONE Ô 5 (Approach to finish line, rem < 55 cm or pose.y < 55 cm).
         * If on inner/center corridor (pose.x < 128 cm), a 12 cm shift (~121 cm) hits static
         * cube #17 at start-frame (125.5, 22.0) [x: 120.5..130.5]. Thread the 30 cm outer
         * chute (x_start = 140 cm, arena x = 159.5 cm) between #16 (150.5, 42.0) and #17. */
        float day = (con_lai < 55.0f ? con_lai : 55.0f) + 15.0f;
        dong[0].x_mm = (int16_t)lroundf(vi_tri.x * 10.0f);
        dong[0].y_mm = (int16_t)lroundf(vi_tri.y * 10.0f);
        if (vi_tri.x < 128.0f) {
            float y1 = vi_tri.y - 8.0f;
            float y2 = fminf(vi_tri.y - 20.0f, 22.0f);
            float yf = vi_tri.y - day;
            dong[1].x_mm = (int16_t)lroundf(fmaxf(vi_tri.x + 14.0f, 128.0f) * 10.0f);
            dong[1].y_mm = (int16_t)lroundf(y1 * 10.0f);
            dong[2].x_mm = 1400;
            dong[2].y_mm = (int16_t)lroundf(y2 * 10.0f);
            dong[3].x_mm = 1400;
            dong[3].y_mm = (int16_t)lroundf(yf * 10.0f);
            ben = 1;
        } else {
            float c = cosf(vi_tri.th), st = sinf(vi_tri.th);
            ben = -1; /* đã ở làn ngoài: dịch vào trong (-x), tránh vạch ngoài (160,5 cm) */
            float ne_rong = -12.0f;
            float doc_ve_dich = day;
            dong[1].x_mm = (int16_t)lroundf((vi_tri.x - st * ne_rong + c * 6.0f) * 10.0f);
            dong[1].y_mm = (int16_t)lroundf((vi_tri.y + c * ne_rong + st * 6.0f) * 10.0f);
            dong[2].x_mm = (int16_t)lroundf((vi_tri.x - st * ne_rong + c * 22.0f) * 10.0f);
            dong[2].y_mm = (int16_t)lroundf((vi_tri.y + c * ne_rong + st * 22.0f) * 10.0f);
            dong[3].x_mm = (int16_t)lroundf((vi_tri.x - st * ne_rong + c * doc_ve_dich) * 10.0f);
            dong[3].y_mm = (int16_t)lroundf((vi_tri.y + c * ne_rong + st * doc_ve_dich) * 10.0f);
        }
        nhap_lai = do_dai;
        built = lam_muot_dung(&s_tim_lai, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0);
        bt_in("# IF-ELSE DETOUR: O5 (finish) -> punch finish chute (rem=%d cm)\n", (int)lroundf(con_lai));
    }
    /* IF-ELSE CHECKPOINT 2: ZONE Ô 4 (Right branch upper half) */
    else if (NE_THEO_TOA_DO_SAN_THI && vi_tri.x > 85.0f && vi_tri.y >= 55.0f) {
        /* Đang đi về phía Nam trong nhánh phải rộng 60 cm. Nếu ở làn trong/giữa (pose.x < 128
         * cm), TRÁI (+1) dẫn ra làn ngoài trống, còn PHẢI (-1) dẫn về vạch giữa chữ U bị cấm
         * (x_start = 91,8 cm). */
        ben = (vi_tri.x < 128.0f) ? 1 : -1;
        built = lai_mau_duong_ne(vi_tri.x, vi_tri.y, vi_tri.th, s_chan_hx, s_chan_hy, ben, dong, &nhap_lai) &&
                lam_muot_dung(&s_tim_lai, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0);
        if (!built) {
            float c = cosf(vi_tri.th), st = sinf(vi_tri.th);
            float ne_rong = 12.0f * (float)ben;
            dong[0].x_mm = (int16_t)lroundf(vi_tri.x * 10.0f);
            dong[0].y_mm = (int16_t)lroundf(vi_tri.y * 10.0f);
            dong[1].x_mm = (int16_t)lroundf((vi_tri.x - st * ne_rong + c * 6.0f) * 10.0f);
            dong[1].y_mm = (int16_t)lroundf((vi_tri.y + c * ne_rong + st * 6.0f) * 10.0f);
            dong[2].x_mm = (int16_t)lroundf((vi_tri.x - st * ne_rong + c * 28.0f) * 10.0f);
            dong[2].y_mm = (int16_t)lroundf((vi_tri.y + c * ne_rong + st * 28.0f) * 10.0f);
            float nhap_lai_s = s + 42.0f;
            if (nhap_lai_s > do_dai) { nhap_lai_s = do_dai; }
            float rx, ry;
            duong_diem_tai(lai_mau, nhap_lai_s, &rx, &ry);
            dong[3].x_mm = (int16_t)lroundf(rx * 10.0f);
            dong[3].y_mm = (int16_t)lroundf(ry * 10.0f);
            nhap_lai = nhap_lai_s;
            built = lam_muot_dung(&s_tim_lai, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0);
        }
        bt_in("# IF-ELSE DETOUR: O4 -> bypass %s (s=%d cm)\n", ben > 0 ? "left" : "right", (int)lroundf(s));
    }
    /* NGƯỢC LẠI: né kiểu thông thường cho các đoạn khác */
    else {
        ben = lai_mau_ben_ne(s, ds_khoang_cach[TOF_CHEO_TRAI], ds_khoang_cach[TOF_CHEO_PHAI]);
        if (ben == 0) {
            bt_in("# DETOUR: no room, left %u right %u mm\n", ds_khoang_cach[TOF_CHEO_TRAI], ds_khoang_cach[TOF_CHEO_PHAI]);
            return false;
        }
        built = lai_mau_duong_ne(vi_tri.x, vi_tri.y, vi_tri.th, s_chan_hx, s_chan_hy, ben, dong, &nhap_lai) &&
                lam_muot_dung(&s_tim_lai, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0);
        if (!built) {
            /* Bên đã chọn vượt hàng rào hoặc không nhập lại được đường: thử bên kia trước khi
             * bỏ cuộc (dừng hẳn là mất cả lượt, đi vòng bên kia còn có cơ hội về đích). */
            uint16_t mm_kia = ds_khoang_cach[ben > 0 ? TOF_CHEO_PHAI : TOF_CHEO_TRAI];
            if (mm_kia >= (uint16_t)NE_KHOANG_TRONG_TOI_THIEU_MM_MTT) {
                ben = -ben;
                built = lai_mau_duong_ne(vi_tri.x, vi_tri.y, vi_tri.th, s_chan_hx, s_chan_hy, ben, dong, &nhap_lai) &&
                        lam_muot_dung(&s_tim_lai, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0);
            }
        }
    }

    if (!built) {
        bt_in("# DETOUR: no route back to the path inside the fence\n");
        return false;
    }
    if (!dang_lan) {
        uint32_t pm = chip_ngat_tam_tat();
        dk_dat_van_toc(0.0f, 0.0f);
        dk_dat_che_do(DK_VAN_TOC);
        chip_ngat_khoi_phuc(pm);
        an_toan_dat_lai();
        s_v_lenh = 0.0f;
    }
    s_bd.duong = &s_tim_lai.duong;
    s_bd.s = 0.0f;
    s_ne_nhap_lai_cm = nhap_lai;
    s_chan_hop_le = false;
    s_so_lan_ne++;
    bt_in("# DETOUR %u %s%s at %d cm, joins at %d cm, left %u right %u mm\n", (unsigned)s_so_lan_ne,
                ben > 0 ? "left" : "right", dang_lan ? " rolling" : "", (int)s, (int)nhap_lai, ds_khoang_cach[TOF_CHEO_TRAI], ds_khoang_cach[TOF_CHEO_PHAI]);
    return true;
}

/* Né khi tới gần (22/11/2026): một ToF trước thấy vật mới (lúc dạy không có) nằm trên
 * đường, trong hành lang, ở <= NE_GAN_KICH_MM, đủ NE_GAN_SO_MAU mẫu liền nhau. Vật ở xa,
 * chân người đi qua hay vật cạnh đường không tính: chỉ thứ đã sát mũi xe mới là vật cản. */
/* ToF chéo thấy vật mới sát mũi và điểm chạm nằm trong hành lang: vật lệch 7-9 cm mà hai
 * ToF trước (chụm giữa) không thấy, nếu cứ chạy thẳng thì sườn xe quẹt vào. */
static bool lm_cheo_chan(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    float hx, hy, d;

    if (!lai_mau_vat_la_phia_truoc(cam_bien == TOF_CHEO_TRAI ? 0U : 1U, s_bd.s, khoang_cach_mm)) {
        return false;
    }
    tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
    (void)duong_chieu_xe(s_bd.duong, hx, hy, s_bd.s, s_bd.s + LM_PHIA_TRUOC_CM, &d);
    return d <= tham_so_xe()->hanh_lang_cm + NE_GAN_CHEO_THEM_CM;
}

static void lm_phat_hien_gan(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    bool truoc = cam_bien == TOF_TRUOC_TRAI || cam_bien == TOF_TRUOC_PHAI;

    if (cam_bien >= SO_TOF || s_bd.duong != lai_mau_duong() || s_luon.pha != LUON_KHONG ||
        (float)s_so_lan_ne >= tham_so_xe()->ne_toi_da) {
        return;
    }
    bool chan = truoc ? (khoang_cach_mm <= NE_GAN_KICH_MM && lm_bi_chan(vi_tri, cam_bien, khoang_cach_mm))
                      : (khoang_cach_mm <= NE_GAN_CHEO_KICH_MM && lm_cheo_chan(vi_tri, cam_bien, khoang_cach_mm));
    if (!chan) {
        s_gan_chuoi[cam_bien] = 0;
        return;
    }
    if (++s_gan_chuoi[cam_bien] >= NE_GAN_SO_MAU) {
        s_gan_chuoi[cam_bien] = 0;
        s_ne_gan = true;
        s_ne_gan_cb = cam_bien;
    }
}

/* Né ngay: chọn hướng theo cảm biến nào thấy vật, phanh, rồi giao bánh xe cho bộ luồn
 * (lùi - xoay - đi ngang - xoay về - chạy qua giữ khoảng cách bằng ToF - nhập lại).
 * false: không có bên nào để né, bên gọi cho xe dừng. */
static bool lm_ne_gan(void)
{
    const uint16_t *r = cb_tof_khoang_cach();
    vi_tri_t vi_tri;
    int ben = lai_mau_chon_ben_gan(r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI], r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);

    /* Chỉ một ToF chéo báo (vật lệch trong hành lang): né về phía kia nếu phía kia trống. */
    if (ben == 0 && (s_ne_gan_cb == TOF_CHEO_TRAI || s_ne_gan_cb == TOF_CHEO_PHAI)) {
        uint8_t ben_kia = s_ne_gan_cb == TOF_CHEO_TRAI ? TOF_CHEO_PHAI : TOF_CHEO_TRAI;
        if (r[ben_kia] > NE_GAN_CHEO_THAY_MM) {
            ben = s_ne_gan_cb == TOF_CHEO_TRAI ? -1 : 1;
        }
    }
    if (ben == 0) {
        bt_in("# DETOUR near: no way (DL %u FL %u FR %u DR %u mm)\n", r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI],
              r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);
        return false;
    }
    odo_lay(&vi_tri);
    uint32_t pm = chip_ngat_tam_tat();
    dk_dat_van_toc(0.0f, 0.0f);
    dk_dat_che_do(DK_VAN_TOC);
    chip_ngat_khoi_phuc(pm);
    an_toan_dat_lai();
    s_v_lenh = 0.0f;
    /* Cả hai ToF trước thấy: vật chắn giữa đường, có thể lấn sang bên né, đi ngang xa hơn. */
    bool hai_truoc = r[TOF_TRUOC_TRAI] <= NE_GAN_TRUOC_THAY_MM && r[TOF_TRUOC_PHAI] <= NE_GAN_TRUOC_THAY_MM;
    /* Mốc ngang là đường dạy (điểm đường tại s), không phải chỗ xe đứng: xe đang lệch
     * đường lúc phanh thì vẫn về đúng đường. Xe thật 22/11: về đích còn lệch 8 cm. */
    const duong_t *tp = lai_mau_duong();
    float mx, my, dai = 0.1f * (float)tp->buoc_mm * (float)(tp->n > 0U ? tp->n - 1U : 0U);
    duong_diem_tai(tp, s_bd.s, &mx, &my);
    lai_mau_luon_bat_dau(&s_luon, mx, my, duong_huong_tai(tp, s_bd.s), ben,
                         hai_truoc ? LUON_NGANG_HAI_TRUOC_CM : LUON_NGANG_CM, dai - s_bd.s);
    s_luon_doi = 0U;
    s_so_lan_ne++;
    bt_in("# DETOUR %u near %s at %d cm (DL %u FL %u FR %u DR %u mm)\n", (unsigned)s_so_lan_ne,
          ben > 0 ? "left" : "right", (int)lroundf(s_bd.s),
          r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI], r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);
    return true;
}

static void vao_phuc_hoi(const char *ly_do);

/* Đang luồn: bộ luồn lái bánh trực tiếp. true = bước này đã xử lý xong (bên gọi
 * return), false = luồn xong, chạy tiếp theo đường dạy ngay trong bước này. */
static bool lm_dang_luon(void)
{
    vi_tri_t vi_tri;
    float v, w;

    if (s_luon.pha == LUON_KHONG) {
        return false;
    }
    if (an_toan_dang_giu_banh()) {
        dk_dat_van_toc(0.0f, 0.0f);      /* bộ an toàn đang phanh / lùi: chờ nó xong */
        return true;
    }
    odo_lay(&vi_tri);
    pha_luon_t pha = lai_mau_luon_buoc(&s_luon, vi_tri.x, vi_tri.y, vi_tri.th, cb_tof_khoang_cach(), BUOC_DT, &v, &w);

    if (s_luon.so_lan_doi != s_luon_doi) {
        const uint16_t *r = cb_tof_khoang_cach();
        s_luon_doi = s_luon.so_lan_doi;
        bt_in("# DETOUR new object while passing: now %s to %d cm off the path (DL %u FL %u FR %u DR %u mm)\n",
              s_luon.ben > 0 ? "left" : "right", (int)lroundf(fabsf(s_luon.ngang)), r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI],
              r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);
    }

    if (pha == LUON_XONG) {
        const duong_t *tp = lai_mau_duong();
        float s_tu = s_bd.s;

        s_luon.pha = LUON_KHONG;
        s_bd.duong = tp;
        s_bd.s = duong_chieu_xe(tp, vi_tri.x, vi_tri.y, s_tu, s_tu + 80.0f, NULL);
        s_v_lenh = 0.0f;
        bt_in("# DETOUR done, back on the taught path at %d cm\n", (int)lroundf(s_bd.s));
        return false;
    }
    if (pha == LUON_THAT_BAI) {
        s_luon.pha = LUON_KHONG;
        vao_phuc_hoi("blocked while passing");
        return true;
    }
    dk_dat_van_toc(v, w);
    return true;
}

#if LM_KE_HOACH
/* Một bước kế hoạch Lượt 2: tìm lại đường khi tới kỳ hoặc khi bản đồ đổi, chọn bám đường
 * dạy hay đường kế hoạch. true = bước này đã tự lái bánh (không có đường: lùi chậm rồi
 * đứng chờ) hoặc đã dừng lượt; bên gọi return. */
static bool kh_buoc(const vi_tri_t *vi_tri)
{
    const duong_t *tp = lai_mau_duong();
    uint32_t bay_gio = chip_mili_giay();
    float d = kh_lech(&s_kh, vi_tri->x, vi_tri->y, s_kh_s, &s_kh_s);

    if (s_kh_s > s_kh_tien_s + KH_TIEN_CM) {           /* có tiến: xoá đếm lùi và đếm chờ */
        s_kh_tien_s = s_kh_s;
        s_kh_tien_ms = bay_gio;
        s_kh_da_lui = 0.0f;
        s_kh_cho_ms = 0U;
        s_kh_da_luon = false;
        s_kh_het_khe = false;
        s_kh_da_xoa_cam = false;
    }
    if (s_thoat.pha != THOAT_KHONG) {
        s_kh_tien_ms = bay_gio;                        /* bộ thoát có giới hạn thời gian riêng */
    }
    /* Trần tuyệt đối, chỉ đặt lại khi xe thật sự tiến trên đường dạy (mô phỏng: lặp lùi - thấy
     * đường - mất đường mãi thì đồng hồ trên không bao giờ hết, xe không dừng). */
    if (s_kh_s > s_kh_tien_that_s + KH_TIEN_CM) {
        s_kh_tien_that_s = s_kh_s;
        s_kh_tien_that_ms = bay_gio;
    }
    if (bay_gio - s_kh_tien_that_ms > KH_BE_TAC_TOI_DA_MS) {
        vao_phuc_hoi("no way through (gave up)");
        return true;
    }
    if (bay_gio - s_kh_tien_ms > KH_KHONG_TIEN_MS) {
        vao_phuc_hoi("no way through");
        return true;
    }
    if (s_kh_s < s_kh_mu_den_s) {
        return false;                                  /* đang bám đường dạy chậm sau khi thoát hết cách */
    }
    /* Đang nới lớp (s_kh_ra.dang_thu): tìm lại ngay nhịp sau. Hết đường hẳn: chỉ thử lại mỗi
     * KH_CHU_KY_MIN_MS (trước đây mỗi 10 ms, chip bị kín việc đúng lúc cần phản ứng). */
    bool dang_men = s_thoat.pha == THOAT_MEN || s_thoat.pha == THOAT_QUAY;
    if (!dang_men && (s_kh_ra.dang_thu || bay_gio - s_kh_ms >= KH_CHU_KY_MS ||
                      ((!s_kh_co || s_kh.da_doi) && bay_gio - s_kh_ms >= KH_CHU_KY_MIN_MS))) {
        s_kh.da_doi = false;
        s_kh_ms = bay_gio;
        uint32_t c0 = chip_so_chu_ky();
        bool co = kh_tim(&s_kh, vi_tri, s_kh_s, &s_kh_ra);
        uint32_t mhz = chip_chu_ky_moi_us();
        uint32_t us = mhz != 0U ? (chip_so_chu_ky() - c0) / mhz : 0U;
        s_kh_us_max = us > s_kh_us_max ? us : s_kh_us_max;
        s_kh_so_lan++;
        const uint16_t *r_giu = cb_tof_khoang_cach();
        if (!co && s_kh_co && !s_kh_tren_day && (int32_t)(s_kh_giu_den_ms - bay_gio) > 0 &&
            r_giu[TOF_TRUOC_TRAI] >= KH_GIU_TRUOC_MM && r_giu[TOF_TRUOC_PHAI] >= KH_GIU_TRUOC_MM &&
            !kh_moi_chan_truoc(&s_kh, vi_tri, s_kh_s, KH_GIU_CHAN_CM)) {
            /* Vừa lùi xong và tìm được đường: vài lần tìm sau không ra (bản đồ đang được ToF sửa lại)
             * thì vẫn đi tiếp đường đó, không lùi lại ngay. Lớp an toàn vẫn phanh nếu sắp chạm. */
        } else if (!co) {
            s_kh_co = false;
            if (s_kh_ra.dang_thu) {
                s_v_lenh = 0.0f;                      /* còn lớp nới để thử: đứng yên một nhịp */
                dk_dat_van_toc(0.0f, 0.0f);
                return true;
            }
            if (!s_kh_da_bao) {
                s_kh_da_bao = true;
                bt_in("# PLAN: no way through at %d cm, backing up and looking again (%u obstacle cells)\n",
                      (int)lroundf(s_kh_s), (unsigned)s_kh.so_o_vat);
                kh_log_ban_do("no way");
            }
            if (s_kh_cho_ms == 0U) {
                s_kh_cho_ms = bay_gio;
            }
        } else if (s_kh_ra.tren_duong_day) {
            if (!s_kh_tren_day || s_bd.duong != tp) {
                s_bd.duong = tp;
                s_bd.s = s_kh_s > 0.0f ? s_kh_s : 0.0f;
                bt_in("# PLAN back on the taught path at %d cm\n", (int)lroundf(s_bd.s));
            }
            s_kh_co = true;
            s_kh_tren_day = true;
            s_kh_toi_dich = true;
        } else if (lam_muot_dung(&s_tim_lai, s_kh_ra.diem, s_kh_ra.n, 20U, 6.0f, NULL, 0)) {
            if (s_kh_tren_day) {
                bt_in("# PLAN around obstacles at %d cm: up to %d cm off the path, %u obstacle cells%s\n",
                      (int)lroundf(s_kh_s), (int)lroundf(s_kh_ra.lech_max_cm), (unsigned)s_kh.so_o_vat,
                      s_kh_ra.bo_gia_dinh ? ", tight (slow)" : "");
            }
            s_bd.duong = &s_tim_lai.duong;
            s_bd.s = 0.0f;
            s_kh_co = true;
            s_kh_tren_day = false;
            s_kh_toi_dich = s_kh_ra.toi_dich;
        }
    }
    if (s_kh_co) {
        if (s_thoat.pha == THOAT_LUI_VET) {
            s_thoat.pha = THOAT_KHONG;
            bt_in("# ESCAPE: found a way while backing up, at %d cm\n", (int)lroundf(s_kh_s));
            s_kh_giu_den_ms = chip_mili_giay() + KH_GIU_SAU_LUI_MS;
        }
        s_kh_dang_khe = false;
        s_kh_da_bao = false;
        if (s_v_lenh > 0.5f) {
            kh_vet_ghi(&s_thoat, vi_tri->x, vi_tri->y);   /* vệt để lùi lại nếu bị bịt */
        }
        return false;
    }
    /* Bế tắc nhưng ngay trước mũi vẫn trống: lách khe (bò chậm theo hướng đường dạy, ToF
     * chéo căn giữa). 4 ToF nón 25 độ luôn bắt mép hai bên một khe hẹp nên bản đồ tưởng khe
     * bị chắn; xe thật 23/11 dừng trước một khe vẫn đủ rộng. */
    {
        const uint16_t *r = cb_tof_khoang_cach();
        float hd = duong_huong_tai(tp, s_kh_s > 0.0f ? s_kh_s : 0.0f) - (d > 6.25f ? 0.5f : (d < -6.25f ? -0.5f : 0.08f * d));
        float e = atan2f(sinf(hd - vi_tri->th), cosf(hd - vi_tri->th));
        float v_khe, w_khe;
        if (!s_kh_het_khe && (KH_MOI_CHAN_CM <= 0.0f || !kh_moi_chan_truoc(&s_kh, vi_tri, s_kh_s, KH_MOI_CHAN_CM)) && kh_lach_khe(&s_kh, vi_tri, s_kh_s, r, e, d, &v_khe, &w_khe)) {
            if (!s_kh_dang_khe) {
                bt_in("# PLAN: squeezing through a gap at %d cm (DL %u FL %u FR %u DR %u mm)\n", (int)lroundf(s_kh_s),
                      r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI], r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);
            }
            s_kh_dang_khe = true;
            s_v_lenh = 0.0f;
            dk_dat_van_toc(v_khe, w_khe);
            return true;
        }
        s_kh_dang_khe = false;
        /* Lách khe đã từ chối (khe hẹp hơn thân xe + lề, hoặc vật ngay trước mũi): cấm chỗ đó
         * để tìm lối khác, và không lách lại trong lần bế tắc này (nếu không xe cứ nhích tới
         * lùi lui quanh ngưỡng 60 mm mà không lùi đủ xa để đi vòng). */
        if (!s_kh_het_khe) {
            s_kh_het_khe = true;
            if (kh_cam_truoc(&s_kh, vi_tri, s_kh_s)) {
                bt_in("# PLAN: gap too narrow at %d cm, marked closed, looking for another way (DL %u FL %u FR %u DR %u mm)\n",
                      (int)lroundf(s_kh_s), r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI], r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);
                s_kh_ms = 0U;                         /* tìm lại ngay với khe đã cấm */
            }
        }
    }
    /* Không có đường: thử cú luồn bản 22/11 (lùi, xoay, đi ngang, qua vật bằng ToF, về đường),
     * cách đã chạy được trên xe. lm_dang_luon() lái bánh từ bước sau; luồn xong thì kế hoạch
     * tìm lại đường như thường. */
    /* 28/11: tắt (KH_LUON_CU 0). Bài luồn không dùng bản đồ: lùi, xoay 80 độ, đi ngang, đổi bên mỗi
     * lần thấy vật khác; xe thật quay đúng lối rồi lại lùi / quay đi. Bị chặn thì lùi theo vệt và tìm
     * trên bản đồ (bên dưới). */
    if (KH_LUON_CU && !s_kh_da_luon && s_luon.pha == LUON_KHONG && (float)s_so_lan_ne < tham_so_xe()->ne_toi_da) {
        const duong_t *tp_luon = lai_mau_duong();
        s_kh_da_luon = true;                          /* mỗi lần bế tắc chỉ thử một lần */
        s_bd.duong = tp_luon;
        s_bd.s = s_kh_s > 0.0f ? s_kh_s : 0.0f;
        s_ne_gan_cb = TOF_TRUOC_TRAI;
        if (lm_ne_gan()) {
            s_kh_tren_day = true;
            s_kh_co = false;
            s_kh_ms = 0U;
            return true;
        }
    }
    /* Bị bịt: thoát kiểu Bug2 (ke_hoach.c): lùi theo đúng vệt vừa đi, rồi men theo mép vật
     * cản tới khi gặp lại đường dạy ở chỗ gần đích hơn; một phía không thoát thì quay đầu thử
     * phía kia; cả hai không thoát thì dừng hẳn. Mỗi lần đổi chế độ đều ghi log. */
    {
        static const char *const k_ten[] = { "-", "backing along the trail", "following the obstacle",
                                             "turning around to try the other side", "back on the taught path", "no way out" };
        const uint16_t *r = cb_tof_khoang_cach();
        float v = 0.0f, w = 0.0f;
        static float s_lui_bao_cm;
        pha_thoat_t cu = s_thoat.pha;
        if (cu == THOAT_KHONG) {
            kh_thoat_bat_dau(&s_thoat, s_kh_s, r);
            s_lui_bao_cm = KH_LUI_BAO_CM;
        }
        pha_thoat_t ph = kh_thoat_buoc(&s_thoat, &s_kh, vi_tri, s_kh_s, d, r, BUOC_DT, &v, &w);
        if (ph == THOAT_LUI_VET && s_thoat.da_lui >= s_lui_bao_cm) {
            s_lui_bao_cm += KH_LUI_BAO_CM;
            bt_in("# ESCAPE: backed %d cm, now at %d cm, %d cm off the path, no way yet (%u obstacle cells, DL %u FL %u FR %u DR %u mm)\n",
                  (int)lroundf(s_thoat.da_lui), (int)lroundf(s_kh_s), (int)lroundf(d), (unsigned)s_kh.so_o_vat,
                  r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI], r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);
        }
        if (ph != cu) {
            bt_in("# ESCAPE: %s at %d cm, %d cm off the path%s%s (DL %u FL %u FR %u DR %u mm)\n", k_ten[ph],
                  (int)lroundf(s_kh_s), (int)lroundf(d),
                  ph == THOAT_MEN ? (s_thoat.tuong > 0 ? ", obstacle on the left" : ", obstacle on the right") : "",
                  ph == THOAT_MEN && s_thoat.so_phia > 1 ? " (second side)" : "", r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI],
                  r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI]);
        }
        if (ph == THOAT_XONG) {
            s_thoat.pha = THOAT_KHONG;
            s_bd.duong = tp;
            s_bd.s = s_kh_s > 0.0f ? s_kh_s : 0.0f;
            s_kh_co = true;
            s_kh_tren_day = true;
            s_kh_toi_dich = true;
            s_kh_ms = 0U;                             /* tìm lại ngay từ chỗ đã thoát */
            return false;
        }
        if (ph == THOAT_HET && !s_kh_da_xoa_cam) {
            /* 28/11: lùi hết vệt vẫn không thấy lối: ô cấm là dấu ảo, có thể đang đè đúng lối trống.
             * Xoá hết rồi tìm lại một lần. */
            s_kh_da_xoa_cam = true;
            kh_log_ban_do("no way out");
            unsigned n = kh_xoa_cam(&s_kh);
            bt_in("# ESCAPE: cleared %u closed cells, looking again at %d cm\n", n, (int)lroundf(s_kh_s));
            s_thoat.pha = THOAT_KHONG;
            s_kh_het_khe = false;
            s_kh_co = false;
            s_kh_ms = 0U;
            dk_dat_van_toc(0.0f, 0.0f);
            return true;
        }
        /* Đi chậm theo đường dạy chỉ khi tới tận chỗ bị chặn (và 10 cm sau đó) không có vật mới:
         * 28/11 xe thật chỉ xét 30 cm, chạy lại vào đúng chỗ bị chặn rồi lùi ra. */
        float xet_cm = s_thoat.s_cham - s_kh_s + 10.0f;
        xet_cm = xet_cm > KH_MU_CM ? xet_cm : KH_MU_CM;
        if (ph == THOAT_HET && !kh_duong_day_trong(&s_kh, s_kh_s, xet_cm)) {
            vao_phuc_hoi("no way out (new object on the taught path)");
            return true;
        }
        if (ph == THOAT_HET) {
            /* 28/11: không dừng giữa chừng. Bám lại đường dạy (Lượt 1 đã qua được), chậm, lớp an toàn
             * vẫn phanh nếu thật sự có vật; an toàn bỏ cuộc hoặc trần KH_BE_TAC_TOI_DA_MS mới dừng. */
            s_thoat.pha = THOAT_KHONG;
            s_bd.duong = tp;
            s_bd.s = s_kh_s > 0.0f ? s_kh_s : 0.0f;
            s_kh_co = true;
            s_kh_tren_day = true;
            s_kh_toi_dich = true;
            s_kh_mu_den_s = s_kh_s + xet_cm;
            bt_in("# ESCAPE: no way found, following the taught path slowly to %d cm\n", (int)lroundf(s_kh_mu_den_s));
            return false;
        }
        s_v_lenh = 0.0f;
        dk_dat_van_toc(v, w);
        return true;
    }
}
#endif

/* Vẽ 17 khối cố định đã công bố vào lưới A*. */
static void luoi_dung_khoi_noi(float noi_cm)
{
    float ox, oy;

    goc_san_cm(&ox, &oy);
    luoi_dat_lai();
    for (uint8_t i = 0; i < g_so_khoi_co_dinh; i++) {
        luoi_chan_khoi_noi_cm(0.1f * (float)g_khoi_co_dinh[i].x_mm + ox,
                              0.1f * (float)g_khoi_co_dinh[i].y_mm + oy, noi_cm);
    }
}

static void luoi_dung_khoi_co_dinh(void)
{
    luoi_dung_khoi_noi(VN_NOI_CM);
}

/* 29/11: vùng chỉ có khối cố định: trên đường chính, trước cột phải (luật: khối ngẫu nhiên chỉ ở cột phải).
 * Ở đây vật nào ToF thấy cũng là khối của map, nên lệch thì sửa vị trí mạnh tay, bị chặn thì lùi ra rồi
 * bám lại đường chính (A* không lọt các khe chéo 18 cm: xe thật 29/11 "REPLAN: no route" 7 lần rồi RECOVERY). */
static bool vung_khoi_co_dinh(const vi_tri_t *vi_tri)
{
    float ox, oy;

    goc_san_cm(&ox, &oy);
    return s_bd.duong == &g_duong_chinh && vi_tri->x + ox < VN_X_NHANH_CM;
}

/* Tìm đường A* từ chỗ xe tới vạch đích (nhiều điểm trên vạch, lấy đường ngắn nhất), quanh 17
 * khối và khối ngẫu nhiên đã chốt (hình khối 10 cm, lề VN_NOI_CM). dung: đứng lại khi thay
 * đường (sau khi bộ an toàn bỏ cuộc); không: thay đường ngay khi đang chạy. */
static bool tim_duong_quanh_vat_tinh(bool dung);
static bool tim_duong_quanh_vat(bool dung)
{
    bool co = tim_duong_quanh_vat_tinh(dung);
    if (s_bam_duong_cuoi_ms != 0U) {
        s_bam_duong_cuoi_ms = chip_mili_giay();   /* thời gian A* không phải bộ bám đường treo */
    }
    return co;
}

/* 01/12 08:45: dựng lưới A* cho một bước lề (buoc_lan 0..4: lề rộng chặn / mở lối phải, lề thường chặn / mở, lề hẹp). */
static void dung_luoi_buoc(int buoc_lan, int bo_cu, float ox, float oy, bool dong_khe)
{
    /* 30/11: mỗi mức lề (rộng, thường) thử trước khi chặn lối ra đáy làn phải, rồi mới mở nó ở cùng mức lề; lề hẹp thì
     * luôn mở. Chặn hẳn ở cả hai mức đầu thì các ca bắt buộc đi lối đó rơi xuống lề hẹp và chạm T15 (mô phỏng: đặt
     * lệch 4 cm, khối (125, 20)). */
    const int lan = buoc_lan < 4 ? buoc_lan / 2 : buoc_lan - 2;   /* 10:50: buoc_lan 5 = lề sát (lan 3) */
    const bool chan_loi_phai = buoc_lan < 4 && (buoc_lan % 2) == 0;
    /* 29/11: lần đầu chừa xa mọi khối (VN_NOI_XA_CM) khi cột phải còn chỗ: đường đi giữa làn, quẹo rộng (xe thật quẹo
     * góc 90 độ sát khối (145, 45)); không lọt thì lề thường, rồi lề hẹp. */
    float noi = lan == 0 ? VN_NOI_XA_CM : (lan == 1 ? VN_NOI_RONG_CM : (lan == 2 ? VN_NOI_CM : VN_NOI_SAT_CM)), noi_khoi = noi;
    chip_watchdog_cho_an();
    luoi_bo_goc(lan >= 2);                            /* 10:55: lề hẹp / sát: nới bo góc, khe chéo T14 - ô dưới thông */
    luoi_dung_khoi_noi(noi);
    for (int i = -1; i < (int)s_vn.so_cu; i++) {     /* 08:55: khối thuộc ô luật thì lập đường theo tâm ô */
        if ((i < 0 && !s_vn.co) || (i >= 0 && bo_cu != 0)) {
            continue;
        }
        float ux = i < 0 ? s_vn.x : s_vn.cu_x[i], uy = i < 0 ? s_vn.y : s_vn.cu_y[i], kx = ux, ky = uy;
        /* 09:45 (xe thật 09:53: ước lượng khối ô 4 trôi (136, 56) -> (142, 60); chặn cả ước lượng lẫn tâm ô thì lối giữa
         * T14 và ô 4, ngoài sân rộng 20 cm, bị bít, xe vòng xa): khối thuộc ô luật thì chỉ chặn tâm ô. */
        if (LUAT_4_O) {
            (void)luat_o_kh(&s_vn, ux, uy, ox, oy, &kx, &ky);
        }
        luoi_chan_khoi_noi_cm(kx + ox, ky + oy, noi_khoi);
    }
    if (LUAT_4_O && (s_vn.luat_mask & 0x08U) != 0U && (s_vn.luat_mask & 0x03U) == 0U) {
        float tx, ty;                                  /* 03/12: ô 4 có khối thì khối kia ở ô 1 hoặc ô 2: chặn cả hai */
        luat_o_tam(1, &tx, &ty);
        luoi_chan_khoi_noi_cm(tx, ty, noi_khoi);
        luat_o_tam(2, &tx, &ty);
        luoi_chan_khoi_noi_cm(tx, ty, noi_khoi);
    }
    for (int o = 1; LUAT_4_O && o <= 4; o++) {         /* 08:45: ô luật đã biết có khối */
        if ((s_vn.luat_mask & (1U << (o - 1))) != 0U) {
            float tx, ty;
            luat_o_tam(o, &tx, &ty);
            luoi_chan_khoi_noi_cm(tx, ty, noi_khoi);
        }
    }
    if (dong_khe) {
        luoi_chan_khoi_noi_cm(LUAT_O3_X_CM, LUAT_O3_Y_CM, noi_khoi);   /* 08:20: ô 3 */
    }
    /* 30/11 (xe thật, sân trường, 3 lượt): lối ra đáy làn phải giữa T17 và T16 hẹp hơn map (xe bị chặn ở (158-166; 20-26),
     * lùi, tìm lại). Có đường khác cùng mức lề thì không đi lối đó: xuống làn phải tới y ~30 rồi cắt sang trái xuống làn
     * trái. */
    if (chan_loi_phai) {
        luoi_chan_khoi_noi_cm(VN_LOI_PHAI_X_CM, VN_LOI_PHAI_Y_CM, VN_LOI_PHAI_NUA_CM - DD_NUA_KHOI_CM);
    }
    luoi_bo_goc(false);
}

static bool tim_duong_quanh_vat_tinh(bool dung)
{
    float ox, oy, ex, ey;
    float dich_x[5], dich_y[5];
    uint8_t so_dich = 0U;
    vi_tri_t vi_tri;
    ds_diem_den_t wp;
    diem_duong_t dong[DD_SO_DIEM_TOI_DA];

    goc_san_cm(&ox, &oy);
    duong_diem_tai(&g_duong_chinh, duong_chieu_dai_cm(&g_duong_chinh), &ex, &ey);
    {
        /* Vạch đích là cả mép dưới cột phải: thử cuối đường chính và vài điểm khác trên vạch,
         * bỏ điểm nằm ngay sau khối ngẫu nhiên đặt sát vạch. */
        static const float k_x[5] = { 0.0f, 135.0f, 145.0f, 155.0f, 165.0f };
        for (uint8_t k = 0; k < 5U; k++) {
            float gx = k == 0U ? ex + ox : k_x[k];
            if (s_vn.co && s_vn.y + oy < 25.0f && fabsf(gx - (s_vn.x + ox)) < DD_NUA_KHOI_CM + VN_NOI_CM + 1.0f) {
                continue;
            }
            bool sau_cu = false;                       /* 30/11: cả các khối lạ đã chốt trước */
            for (uint8_t i = 0; i < s_vn.so_cu; i++) {
                sau_cu = sau_cu || (s_vn.cu_y[i] + oy < 25.0f && fabsf(gx - (s_vn.cu_x[i] + ox)) < DD_NUA_KHOI_CM + VN_NOI_CM + 1.0f);
            }
            if (sau_cu) {
                continue;
            }
            dich_x[so_dich] = gx;
            dich_y[so_dich] = ey + oy;
            so_dich++;
        }
    }
    odo_lay(&vi_tri);
    uint32_t c0 = chip_so_chu_ky();
    /* 01/12 08:20 (LUAT_4_O): khối về đúng tâm ô luật; chưa có khối ở ô 4 thì ô 3 có thể có khối: đóng khe T17-T16. */
    if (LUAT_4_O) {
        luat_dat_o(&s_vn, ox, oy);
    }
    const bool dong_khe = LUAT_4_O && luat_dong_khe(&s_vn, ox, oy, &g_duong_chinh);
    /* 01/12 11:10 (mô phỏng ô dưới + ô 4: vào thẳng làn ở x 160 thì xe lệch trái 7 cm sượt khối ô dưới): ô dưới có khối thì
     * vào làn bằng góc ngoài; không thì vào thẳng (line xanh của Hưng, 1&4). */
    cong_lan_vt_tam(LUAT_4_O && (s_vn.luat_mask & 0x02U) != 0U);
    if (dong_khe) {
        bt_in("# RULE: no cube at spot 4, so spot 3 (above the T17-T16 gap) may hold one: gap closed\n");
    }
    /* Lề rộng trước (đường đi giữa khe), không có đường thì lề hẹp. */
    bool co = false;
    int lan_dung = 0;
    static ds_diem_den_t wp_thu;                   /* 01/12 07:50: đường lề hẹp hơn, so với đường lề rộng */
    bool co_xa = false;                            /* ... đã có đường lề rộng trong wp, đang thử lề thường / hẹp */
    bool da_lan1 = false;                          /* 08:45: đã có đường lề thường (bỏ bước lề thường thứ hai) */
    float l_tot = 0.0f;                            /* ... độ dài đường đang chọn */
    int lan_chon = 0, buoc_chon = 0;
    /* 30/11: lượt đầu chặn cả các khối lạ đã chốt trước (s_vn.cu_*); không ra đường thì bỏ chúng, chỉ giữ khối
     * đang chốt (một khối nhớ sai không được làm xe kẹt). */
    for (int bo_cu = 0; bo_cu < (s_vn.so_cu > 0U ? 2 : 1) && !co; bo_cu++) {
        for (int buoc_lan = 0; buoc_lan < 6 && !co; buoc_lan++) {
            const int lan = buoc_lan < 4 ? buoc_lan / 2 : buoc_lan - 2;
            if (co_xa && lan == 1 && da_lan1) {
                continue;
            }
            lan_dung = lan;
            dung_luoi_buoc(buoc_lan, bo_cu, ox, oy, dong_khe);
            /* 30/11: đoạn đầu theo hướng xe (không bắt xe đứng xoay khi đổi đường lúc đang chạy) */
            bool ra = luoi_tim_duong_theo_huong_cm(vi_tri.x + ox, vi_tri.y + oy, vi_tri.th, dich_x, dich_y, so_dich,
                                                   co_xa ? &wp_thu : &wp);
            if (!co_xa && ra && lan <= 2 && VN_LE_THUONG_HON_CM > 0.0f) {
                /* 10:55: đường đầu tiên tìm được ở mức lề nào cũng so tiếp với các mức hẹp hơn (trước: chỉ khi có đường lề
                 * rộng; mô phỏng 1&4 khối "1" ở ô dưới: lề 9 cm ra đường vòng 229 cm, không thử khe chéo ~140 cm) */
                /* 01/12 07:50 (Hưng: "khe còn lọt thì xe vẫn đi qua"): có đường lề rộng rồi, thử lề thường (buoc_lan 2,
                 * 3) và 08:45 lề hẹp (buoc_lan 4, Hưng: "xe phải luồn qua khe hẹp được"); ngắn hơn hẳn thì đi đường đó. */
                co_xa = true;
                l_tot = cong_do_dai_cm(&wp);
                lan_chon = lan;
                buoc_chon = buoc_lan;
                buoc_lan = lan == 0 ? 1 : (lan == 1 ? 3 : 4);   /* bước kế: mức lề hẹp hơn */
                continue;
            }
            if (!co_xa) {
                co = ra;
                s_duong_hep = ra && lan >= 2;
                continue;
            }
            if (ra) {
                float l_thu = cong_do_dai_cm(&wp_thu),
                      nguong = lan == 1 ? VN_LE_THUONG_HON_CM : (lan == 2 ? VN_LE_HEP_HON_CM : VN_LE_SAT_HON_CM);
                if (nguong > 0.0f && l_thu + nguong <= l_tot && !(s_cam_hep && lan >= 2)) {
                    bt_in("# REPLAN: the %s gap is shorter (%d cm, %d cm before), taking it\n",
                          lan == 1 ? "closer" : (lan == 2 ? "narrow" : "tight"), (int)l_thu, (int)l_tot);
                    wp = wp_thu;
                    l_tot = l_thu;
                    lan_chon = lan;
                    buoc_chon = buoc_lan;
                }
                da_lan1 = da_lan1 || lan == 1;
            }
            if (buoc_lan >= 5) {
                co = true;
                lan_dung = lan_chon > 2 ? 2 : lan_chon;
                s_duong_hep = lan_chon >= 2;
                if (buoc_chon != 5) {
                    dung_luoi_buoc(buoc_chon, bo_cu, ox, oy, dong_khe);   /* lưới của đường đã chọn (cho làn qua khe) */
                }
            }
        }
    }
    if (!co) {
        bt_in("# REPLAN: no route (%uB planner RAM)\n", luoi_so_byte_ram());
        return false;
    }
    if (s_cong.pha >= CONG_XOAY && s_cong.pha <= CONG_QUA) {
        s_cong.pha = CONG_XONG;                        /* bị chặn giữa cổng: thôi cổng, đi như cũ */
    }
    if (CONG_BAT) {
        /* 01/12 (xe thật 30/11: kẹt ở khe T17-T16, 10 lần tìm cùng một đường): đường qua khe thì chỉ tới điểm đứng
         * phía trên khe; tới đó xe dừng, xoay thẳng xuống, đo T16 rồi đi thẳng qua giữa khe đo được. */
        bool qua_khe = (s_cong.pha <= CONG_TOI || s_cong.pha == CONG_LAN) && cong_duong_qua_khe(&wp);
        if ((s_cong.pha == CONG_TOI || s_cong.pha == CONG_LAN) && !qua_khe) {
            s_cong.pha = CONG_KHONG;
        }
        /* 01/12 07:40 (Hưng: "chọn đường ngắn nhất"): A* né khe T17-T16 (lề hẹp, chan_loi_phai) nên có khi xuống tới
         * ngay trên khe rồi lại sang lối trái. Thử làn qua khe; ngắn hơn đường A* thì đi làn. */
        static ds_diem_den_t wp_lan;
        bool co_lan = false;
        if (CONG_LIEN && CONG_LAN_SO_SANH && !dong_khe && !qua_khe && s_cong.pha <= CONG_TOI && s_lan_thu < CONG_LAN_THU_TOI_DA &&
            cong_lan_tao(vi_tri.x + ox, vi_tri.y + oy, vi_tri.th, &wp_lan)) {
            float l_ast = cong_do_dai_cm(&wp), l_lan = cong_do_dai_cm(&wp_lan);
            if (l_lan < l_ast) {
                co_lan = qua_khe = true;
                bt_in("# GATE: the lane through the T17-T16 gap is shorter (%d cm, A* route %d cm)\n", (int)l_lan, (int)l_ast);
            }
        }
        if (qua_khe && CONG_LIEN) {
            /* 01/12 06:50: không dừng ở điểm đứng: một làn thẳng qua giữa khe (căn giữa bằng ToF khi đã ở trong làn). */
            static ds_diem_den_t wp2;
            bool trong = vi_tri.x + ox > CONG_LAN_X0_CM && vi_tri.y + oy < CONG_LAN_TREN_Y_CM + 3.0f;
            if (trong) {
                /* đã ở trong làn: đi thẳng xuống từ chỗ này; 07:50: lệch x làn thì về làn trước (không cắt góc T16) */
                wp2.n = cong_lan_thang(vi_tri.x + ox, vi_tri.y + oy, wp2.x_cm, wp2.y_cm);
            } else if (co_lan) {
                wp2 = wp_lan;
            }
            if (trong || co_lan || cong_lan_tao(vi_tri.x + ox, vi_tri.y + oy, vi_tri.th, &wp2)) {
                wp = wp2;
                s_cong.pha = CONG_LAN;
                lan_dung = 2;
                bt_in("# GATE: straight lane through the T17-T16 gap at x %d cm from y %d cm, no stop\n", (int)CONG_X_CM,
                      (int)CONG_LAN_TREN_Y_CM);
            } else {
                bt_in("# GATE: cannot reach the lane top, keeping the route\n");
            }
        } else if (qua_khe) {
            float cx = CONG_X_CM, cy = CONG_Y_CM;
            static ds_diem_den_t wp2;
            if (luoi_tim_duong_theo_huong_cm(vi_tri.x + ox, vi_tri.y + oy, vi_tri.th, &cx, &cy, 1U, &wp2)) {
                wp = wp2;
                s_cong.pha = CONG_TOI;
                lan_dung = 2;
                bt_in("# GATE: route goes through the T17-T16 gap, stopping above it at (%d, %d) cm first\n", (int)cx, (int)cy);
            } else {
                bt_in("# GATE: cannot reach the stand point, keeping the route\n");
            }
        }
    }
    for (uint8_t i = 0; i < wp.n; i++) {
        dong[i].x_mm = (int16_t)lroundf((wp.x_cm[i] - ox) * 10.0f);
        dong[i].y_mm = (int16_t)lroundf((wp.y_cm[i] - oy) * 10.0f);
    }
    uint8_t n_gop = dd_gop_goc(dong, wp.n);  /* 29/11: góc sát nhau thành một, làm tròn được (wp giữ nguyên cho Hub) */
    /* 29/11: đường chừa xa khối thì làm tròn góc rộng hơn (vẫn cách khối xa hơn lề thường) */
    if (!lam_muot_dung(&s_tim_lai, dong, n_gop, 20U, lan_dung == 0 ? VN_TRON_XA_CM : (lan_dung == 1 ? VN_TRON_CM : 8.0f), NULL, 0)) {
        bt_in("# REPLAN: smoothing failed\n");
        return false;
    }
    {
        /* Gửi các góc của đường mới (toạ độ sân, cm) cho Hub vẽ: mỗi dòng tối đa 10 điểm. */
        char dong_in[150];
        uint8_t so_dong = (uint8_t)((wp.n + 9U) / 10U);
        for (uint8_t d = 0; d < so_dong; d++) {
            int n = in_chuoi(dong_in, sizeof dong_in, "# PLAN %u/%u:", (unsigned)(d + 1U), (unsigned)so_dong);
            for (uint8_t i = (uint8_t)(d * 10U); i < wp.n && i < (uint8_t)(d * 10U + 10U) && n > 0 && n < (int)sizeof dong_in - 12; i++) {
                n += in_chuoi(dong_in + n, sizeof dong_in - (size_t)n, " %d,%d", (int)lroundf(wp.x_cm[i]), (int)lroundf(wp.y_cm[i]));
            }
            bt_in("%s\n", dong_in);
        }
    }
    if (dung) {
        /* Cho bánh đứng yên trong lúc đường mới thay vào, rồi giao nó cho bộ bám đường y như
         * một lượt chạy mới. */
        uint32_t pm = chip_ngat_tam_tat();
        dk_dat_van_toc(0.0f, 0.0f);
        dk_dat_che_do(DK_VAN_TOC);
        chip_ngat_khoi_phuc(pm);
        an_toan_dat_lai();
        s_v_lenh = 0.0f;
        s_w_xoay = 0.0f;
        s_dang_xoay = false;
        s_bd.duong = &s_tim_lai.duong;
        s_bd.s = 0.0f;
    } else {
        /* Đổi đường khi đang chạy: chiếu lại vị trí mới nhất sau khi A* chạy xong và xoá cờ vật lạ cũ
         * để bộ an toàn không phanh nhầm trong 20 ms đầu của đường vòng mới. */
        for (uint8_t k = 0U; k < SO_TOF; k++) {
            an_toan_tof_vat_la(k, false);
        }
        odo_lay(&vi_tri);
        s_bd.duong = &s_tim_lai.duong;
        s_bd.s = duong_chieu_xe(&s_tim_lai.duong, vi_tri.x, vi_tri.y, 0.0f, 25.0f, NULL);
    }
    s_so_lan_tim_lai++;
    s_da_vong = true;
    uint32_t mhz = chip_chu_ky_moi_us();
    bt_in("# REPLAN %u%s: %u corners, %d cm to finish, end x %d cm, planned in %lu ms\n", (unsigned)s_so_lan_tim_lai,
          dung ? "" : " (rolling)", (unsigned)wp.n, (int)duong_chieu_dai_cm(&s_tim_lai.duong),
          (int)lroundf(wp.x_cm[wp.n - 1U]), (unsigned long)((chip_so_chu_ky() - c0) / (mhz ? mhz * 1000U : 1U)));
    return true;
}

/* Tìm đường lại trên chip: bộ an toàn đã bỏ cuộc, nên tìm đường vòng qua mọi thứ dãy
 * ToF đã đánh dấu và chạy tiếp trên đường mới. Chỉ trong vòng lặp chính (không bao giờ
 * từ nhịp 1 kHz); vượt giới hạn nào của bộ tìm đường cũng báo thất bại và bên gọi quay
 * về phục hồi, như cách cũ. */
/* Bị chặn hẳn: chạy A* tìm đường mới từ chỗ xe đang đứng. */
static bool thu_tim_duong_lai(void)
{
    float ox, oy, dich_x_cm, dich_y_cm;
    vi_tri_t vi_tri;
    ds_diem_den_t wp;
    diem_duong_t dong[DD_SO_DIEM_TOI_DA];

    if (chay_duong_lai_mau()) {
        return false;
    }
    odo_lay(&vi_tri);
    if (VN_BAT && (s_ghi_mau || vung_khoi_co_dinh(&vi_tri))) {
        /* 29/11: lượt 1 (chưa có khối ngẫu nhiên) hoặc vùng chỉ có khối cố định. Bị chặn sát nghĩa là xe đang lệch
         * đường cạnh một khối của map (hoặc khối đặt hơi lệch map): lùi ra, dời đường một chút về phía thoáng (phía
         * ToF thấy xa hơn), rồi bám lại đường chính. Không tìm đường A* (đường vòng chạy sát biên; khe chéo thì A*
         * không lọt). */
        if (s_so_lan_lui_khoi >= VN_SO_LAN_LUI_KHOI) {
            return false;
        }
        s_so_lan_lui_khoi++;
        const uint16_t *r = cb_tof_khoang_cach();
        uint16_t trai = r[TOF_CHEO_TRAI] < r[TOF_TRUOC_TRAI] ? r[TOF_CHEO_TRAI] : r[TOF_TRUOC_TRAI];
        uint16_t phai = r[TOF_CHEO_PHAI] < r[TOF_TRUOC_PHAI] ? r[TOF_CHEO_PHAI] : r[TOF_TRUOC_PHAI];
        /* Vật bên trái gần hơn: xe thật lệch trái. Dời vị trí xe tin là mình đang ở sang trái (+) thì bộ bám đường
         * lái xe sang phải, xa khối ra. */
        float day = trai < phai ? VN_DAY_CM : -VN_DAY_CM;
        if (fabsf(s_day_tong_cm + day) <= VN_DAY_TOI_DA_CM) {
            odo_dich_ngang(day);
            s_day_tong_cm += day;
        }
        if (s_bd.duong == &g_duong_chinh) {
            s_khoi_cham_den_s = s_bd.s + KHOI_CHAM_QUA_CM;   /* 01/12: thử lại chậm qua đúng chỗ vừa bị chặn */
        }
        if (vn_lui_duoc(&vi_tri)) {
            s_vn_lui_den_ms = chip_mili_giay() + VN_LUI_MS;
            s_lui_ve_duong = true;
        }
        an_toan_dat_lai();
        bt_in("# BLOCKED by a fixed block (DL %u FL %u FR %u DR %u mm): backing off, route moved %d mm to the %s"
              " (total %d mm), try %u/%u\n", r[TOF_CHEO_TRAI], r[TOF_TRUOC_TRAI], r[TOF_TRUOC_PHAI], r[TOF_CHEO_PHAI],
              (int)lroundf(fabsf(day) * 10.0f), day > 0.0f ? "right" : "left", (int)lroundf(s_day_tong_cm * 10.0f),
              (unsigned)s_so_lan_lui_khoi, (unsigned)VN_SO_LAN_LUI_KHOI);
        return true;
    }
    if (s_so_lan_tim_lai >= DD_SO_LAN_TIM_LAI) {
        return false;
    }
    {
        /* 01/12 11:05 (mô phỏng 1&4, khối ô dưới đặt lệch 2 cm về phía T14 / xe lệch 7 cm: bị chặn ở cửa khe hẹp hay trước khi
         * vào làn rồi tìm lại đúng đường đó tới hết lượt): thử luồn, không lọt thì đổi lối. */
        float ox_b, oy_b;
        goc_san_cm(&ox_b, &oy_b);
        odo_lay(&vi_tri);
        if (s_duong_hep && !s_cam_hep) {
            s_cam_hep = true;
            bt_in("# PLAN: blocked on a narrow-gap route, wider routes from now on\n");
        }
        if (CONG_VT_BAT && CONG_LIEN && s_cong.pha == CONG_LAN && vi_tri.y + oy_b >= CONG_LAN_TREN_Y_CM + 3.0f) {
            cong_lan_cam_vt(true);
            bt_in("# GATE: blocked before the lane, entering it by the outer corner from now on\n");
        }
    }
    if (VN_BAT && CONG_BAT && CONG_LIEN && s_cong.pha == CONG_LAN && s_lan_thu < CONG_LAN_THU_TOI_DA) {
        /* 01/12 07:10 (xe thật 06:54 / 07:05): bị chặn trong làn qua khe bởi góc khối bên cạnh: xe tưởng sai x. Suy ra
         * lệch từ ToF gần nhất, sửa x, lùi rồi đi thẳng xuống lại (không thêm vật cản, không bịt khe). */
        float ox_l, oy_l;
        goc_san_cm(&ox_l, &oy_l);
        odo_lay(&vi_tri);
        if (vi_tri.x + ox_l > CONG_LAN_X0_CM && vi_tri.y + oy_l < CONG_LAN_TREN_Y_CM + 3.0f) {
            float d = cong_lan_sua_x(&vi_tri, cb_tof_khoang_cach(), ox_l, oy_l);
            /* 08:55 (xe thật 08:58: sửa x rồi bị chặn lần nữa, A* no route, RECOVERY): đã sửa trong làn một lần thì
             * bị chặn lại vẫn lùi rồi đi thẳng xuống (không thêm vật cản vào khe), tới CONG_LAN_THU_TOI_DA lần. */
            if (d != 0.0f || s_lan_thu > 0U) {
                s_lan_thu++;
                s_so_lan_tim_lai++;
                odo_dich_x(d, vi_tri.th);
                s_vn_lui_den_ms = chip_mili_giay() + VN_LUI_MS;
                s_lan_di_thang = true;
                an_toan_dat_lai();
                bt_in("# LANE: blocked in the gap lane, position x moved by %d mm (- = car is further left than it thought),"
                      " backing off, straight down again (try %u/%u)\n", (int)lroundf(d * 10.0f), (unsigned)s_lan_thu,
                      (unsigned)CONG_LAN_THU_TOI_DA);
                return true;
            }
        }
    }
    if (VN_BAT) {
        float cx, cy, ox_c, oy_c;
        odo_lay(&vi_tri);
        uint16_t mau_mm[SO_TOF] = { 0U, 0U, 0U, 0U };
        bool co_mau = s_mau.co && s_bd.duong == &g_duong_chinh;
        for (uint8_t k = 0; co_mau && k < SO_TOF; k++) {
            mau_mm[k] = mau_tof_lay(&s_mau, s_bd.s, k);
        }
        if (LUAT_4_O) {
            float ox_m, oy_m;
            goc_san_cm(&ox_m, &oy_m);
            luat_danh_dau_cham(&s_vn, &vi_tri, cb_tof_khoang_cach(), ox_m, oy_m);   /* 08:45: vật chặn ở ô luật nào */
        }
        uint8_t chan = vn_chot_tai_vat_chan(&s_vn, &vi_tri, cb_tof_khoang_cach(), co_mau ? mau_mm : NULL, &cx, &cy);
        if (chan == VN_CHAN_CHOT_LAI) {
            goc_san_cm(&ox_c, &oy_c);
            bt_in("# RANDOM cube re-aimed at arena (%d, %d) cm: that is what blocks the car\n", (int)lroundf(cx + ox_c),
                  (int)lroundf(cy + oy_c));
        } else if (chan == VN_CHAN_KHOI_LECH) {
            goc_san_cm(&ox_c, &oy_c);
            bt_in("# FIXED cube off its map spot at arena (%d, %d) cm: avoiding it too, random cube stays at (%d, %d)\n",
                  (int)lroundf(cx + ox_c), (int)lroundf(cy + oy_c), (int)lroundf(s_vn.x + ox_c), (int)lroundf(s_vn.y + oy_c));
        } else {
            vn_chot_lai(&s_vn);                        /* bị chặn: chỗ khối đang dùng đã sai, lấy chỗ khớp nhất */
        }
        if ((vn_qua_gan(&s_vn, &vi_tri, VN_NOI_CM) || vn_tof_sat(cb_tof_khoang_cach())) && vn_lui_duoc(&vi_tri)) {
            /* Sát khối: tìm đường từ đây thì đường vẫn sát; lùi ra trước (buoc_chay), rồi mới tìm. */
            s_vn_lui_den_ms = chip_mili_giay() + VN_LUI_MS;
            s_so_lan_tim_lai++;
            an_toan_dat_lai();
            bt_in("# RANDOM cube close: backing off before planning\n");
            return true;
        }
        return tim_duong_quanh_vat(true);
    }
    goc_san_cm(&ox, &oy);
    duong_diem_tai(&g_duong_chinh, duong_chieu_dai_cm(&g_duong_chinh), &dich_x_cm, &dich_y_cm);
    odo_lay(&vi_tri);
    if (!luoi_tim_duong_cm(vi_tri.x + ox, vi_tri.y + oy, dich_x_cm + ox, dich_y_cm + oy, &wp)) {
        bt_in("# REPLAN: no route (%uB planner RAM)\n", luoi_so_byte_ram());
        return false;
    }
    for (uint8_t i = 0; i < wp.n; i++) {
        dong[i].x_mm = (int16_t)lroundf((wp.x_cm[i] - ox) * 10.0f);
        dong[i].y_mm = (int16_t)lroundf((wp.y_cm[i] - oy) * 10.0f);
    }
    uint8_t n_gop = dd_gop_goc(dong, wp.n);  /* 29/11: góc sát nhau thành một, làm tròn được (wp giữ nguyên cho Hub) */
    if (!lam_muot_dung(&s_tim_lai, dong, n_gop, 20U, 8.0f, NULL, 0)) {
        bt_in("# REPLAN: smoothing failed\n");
        return false;
    }
    /* Cho bánh đứng yên trong lúc đường mới thay vào, rồi giao nó cho bộ bám đường y như
     * một lượt chạy mới. */
    uint32_t pm = chip_ngat_tam_tat();
    dk_dat_van_toc(0.0f, 0.0f);
    dk_dat_che_do(DK_VAN_TOC);
    chip_ngat_khoi_phuc(pm);
    an_toan_dat_lai();
    s_bd.duong = &s_tim_lai.duong;
    s_bd.s = 0.0f;
    s_v_lenh = 0.0f;
    s_so_lan_tim_lai++;
    s_da_vong = true;
    bt_in("# REPLAN %u: %u corners, %d cm to finish\n", (unsigned)s_so_lan_tim_lai,
                (unsigned)wp.n, (int)duong_chieu_dai_cm(&s_tim_lai.duong));
    return true;
}

/* Đúng khi tia này là khối bốc thăm mà đường vòng đang đi né: điểm chạm rơi vào vị trí
 * bốc thăm (vị trí là tâm khối, nên tia chạm mặt nào cũng cách không quá nửa đường
 * chéo, 7,1 cm). Trong lúc đang né, khối dự kiến không được bật cờ "vật lạ ở gần" của
 * bộ an toàn - nếu không xe sẽ dừng đúng chỗ đường vòng đang làm việc. */
/* Số đo ToF này có phải chính khối mà đường vòng đang né không. */
static bool vong_giai_thich(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    float hx, hy, dx, dy;

    if (!s_vong_xong) {
        return false;
    }
    tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
    dx = 0.1f * (float)g_vi_tri_boc_tham[s_vong_k].x_mm - hx;
    dy = 0.1f * (float)g_vi_tri_boc_tham[s_vong_k].y_mm - hy;
    return dx * dx + dy * dy <= VONG_SAI_SO_VI_TRI_CM * VONG_SAI_SO_VI_TRI_CM;
}

/* Điểm chạm của số đo này nằm quanh một vị trí bốc thăm không. */
static bool gan_vi_tri_boc_tham(const vi_tri_t *vi_tri, uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    float hx, hy;

    tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
    for (uint8_t k = 0; k < g_so_duong_vong; k++) {
        float dx = 0.1f * (float)g_vi_tri_boc_tham[k].x_mm - hx, dy = 0.1f * (float)g_vi_tri_boc_tham[k].y_mm - hy;
        if (dx * dx + dy * dy <= VONG_SAI_SO_VI_TRI_CM * VONG_SAI_SO_VI_TRI_CM) {
            return true;
        }
    }
    return false;
}

/* Nạp một mẫu ToF phía trước; tới lần thứ ba liên tiếp có tia không giải thích được
 * trong dải 15-25 cm rơi vào một vị trí bốc thăm, thì giao cho bộ bám đường đường vòng
 * của vị trí đó. Xe không bao giờ dừng: s_v_lenh giữ nguyên và Pure Pursuit tự chiếu
 * lại lên đoạn đầu trùng nhau của nhánh vòng. */
/* Thấy khối ngẫu nhiên ở 15-25 cm, đúng vị trí bốc thăm: đổi sang đường vòng tính sẵn. */
static void vong_phat_hien(uint8_t cam_bien, uint16_t khoang_cach_mm, const vi_tri_t *vi_tri)
{
    bool trong_dai;

    if (VN_BAT || s_vong_xong || s_bd.duong != &g_duong_chinh ||
        (cam_bien != TOF_TRUOC_TRAI && cam_bien != TOF_TRUOC_PHAI)) {
        return;
    }
    trong_dai = khoang_cach_mm >= VONG_TOI_THIEU_MM && khoang_cach_mm <= VONG_TOI_DA_MM &&
              !tia_tof_cham_khoi_co_dinh(vi_tri, cam_bien, khoang_cach_mm);
    if (!trong_dai) {
        s_vong_chuoi[cam_bien] = 0;
        return;
    }
    if (++s_vong_chuoi[cam_bien] < VONG_SO_MAU_XAC_NHAN) {
        return;
    }
    s_vong_chuoi[cam_bien] = 0;

    float hx, hy, dx, dy;
    tia_tof_cham(vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
    for (uint8_t k = 0; k < g_so_duong_vong; k++) {
        dx = 0.1f * (float)g_vi_tri_boc_tham[k].x_mm - hx;
        dy = 0.1f * (float)g_vi_tri_boc_tham[k].y_mm - hy;
        if (dx * dx + dy * dy > VONG_SAI_SO_VI_TRI_CM * VONG_SAI_SO_VI_TRI_CM) {
            continue;
        }
        float kc_cm;
        float s = duong_chieu_xe(&g_duong_vong[k], vi_tri->x, vi_tri->y, 0.0f,
                               duong_chieu_dai_cm(&g_duong_vong[k]), &kc_cm);
        if (kc_cm > VONG_SAI_SO_NOI_CM) {
            return;    /* chưa tới gần nhánh: xác nhận lại ở các mẫu sau */
        }
        s_bd.duong = &g_duong_vong[k];
        s_bd.s = s;
        s_vong_k = k;
        s_vong_xong = true;
        bt_in("# BYPASS %u: join %d cm off the golden path, %d cm to go\n",
                    (unsigned)k, (int)lroundf(kc_cm),
                    (int)(duong_chieu_dai_cm(&g_duong_vong[k]) - s));
        return;
    }
}

/* ------------------------------------------------------------------------ */
static void ghi_ket_thuc(void);
static void vao_san_sang(void);

/* Rời LÁI TAY trong lúc lái mẫu thì lưu đường (phím Y, SW3, Hub ARM): trước đây chỉ
 * BACK / $REC,STOP mới lưu, còn Y thì vứt bỏ cả Lượt 1. */
static void roi_lai_tay(void)
{
    if (s_trang_thai == TT_LAI_TAY && lai_mau_dang_dung()) {
        ghi_ket_thuc();                /* kết thúc ở SẴN SÀNG thông qua ghi_dung_banh() */
    } else {
        vao_san_sang();
    }
}

/* Chuyển về ARMED. */
static void vao_san_sang(void)
{
    dk_dat_che_do(DK_THA_TROI);
    dk_dat_van_toc(0.0f, 0.0f);
    an_toan_bat(false, false);
    an_toan_dat_lai();
    cb_dat_dung_yen(true);
    mat_vach_hieu_chuan_xoa();
    nut_xoa_su_kien();
    led_kieu_nhay(LED_KIEU_SANG_LIEN);
    s_telemetry_s_cm = s_telemetry_lech_cm = 0.0f;
    dat_trang_thai(TT_SAN_SANG);
    bt_in("# ARMED: SW3 hold 0.5 s = run, SW3 tap = %s\n", CHE_DO_BAN_THU ? "MANUAL" : "part line");
}

static void vao_lai_tay(void)
{
    const vi_tri_t vi_tri = { 0.0f, 0.0f, XP_HUONG_RAD };   /* gốc toạ độ = chỗ xe đang đứng */

    lai_mau_dung();             /* một bản ghi không bao giờ trải qua hai gốc odometry */
    odo_dat_lai(&vi_tri);
    cb_dat_dung_yen(false);
    an_toan_bat(false, false);
    an_toan_dat_lai();
    dk_dat_van_toc(0.0f, 0.0f);
    dk_dat_che_do(DK_VAN_TOC);
    s_lai_tay_t0_ms = s_lai_tay_lenh_ms = chip_mili_giay();
    s_lai_tay_dang_di = false;
    led_kieu_nhay(LED_KIEU_NHIP_TIM);
    nut_xoa_su_kien();
    dat_trang_thai(TT_LAI_TAY);
    bt_in("# MANUAL: SW3 tap = ARMED, W/A/S/D drive, Space stop, 1-9 speed\n");
}

/* Hiệu chuẩn tại sân: xe tự học độ lệch gyro và ngưỡng vạch. Người điều khiển chỉ cần
 * giữ xe đứng yên rồi trượt nó qua nền trắng và qua vạch. */
/* Chuyển sang CALIBRATE. */
static void vao_hieu_chuan(void)
{
    dk_dat_che_do(DK_THA_TROI);
    dk_dat_van_toc(0.0f, 0.0f);
    an_toan_bat(false, false);
    an_toan_dat_lai();
    cb_dat_dung_yen(true);
    imu_do_lech_hoc_lai();          /* ước lượng mới, không dùng cái từ lúc SẴN SÀNG */
    mat_vach_ghi_xoa();
    s_hieu_chuan = HC_CHO_NHA_NUT;
    s_hieu_chuan_ms = 0;
    nut_xoa_su_kien();
    led_kieu_nhay(LED_KIEU_NHAY_NHANH);
    dat_trang_thai(TT_HIEU_CHUAN);
    bt_in("# CALIBRATE: release the buttons, stand still (gyro), then slide over white and black (line)\n");
}

/* Luật 5 để đội tự đặt vị trí ngang, nhưng xe chạy tiếp từ đường chính, nên phải báo
 * cho người điều khiển biết đường đó ở đâu. */
static void in_dong_phan(uint8_t k)
{
    float x, y, ox, oy;

    duong_diem_tai(&g_duong_chinh, 0.1f * (float)g_duong_chinh.moc_s_mm[k], &x, &y);
    goc_san_cm(&ox, &oy);
    bt_in("# part line %u: axle at arena (%d, %d) cm, nose along the lane\n", (unsigned)k,
                (int)lroundf(x + ox), (int)lroundf(y + oy));
}

/* Bắt đầu (hoặc chạy tiếp) một lượt. Từ chối khi Hub đang gửi PHANH: E-STOP của Hub
 * đang chốt và khung kế tiếp cũng sẽ huỷ lượt chạy. */
/* Bắt đầu (hoặc chạy tiếp) một lượt: chọn đường lái mẫu hoặc golden path, kiểm tra pin. */
static bool bat_dau_chay(bool chay_tiep, uint8_t moc, const char *nguon)
{
    const duong_t *duong = (!CHAY_THEO_MAP && lai_mau_duong() != NULL) ? lai_mau_duong() : &g_duong_chinh;
    bool lai_mau = duong != &g_duong_chinh;
    bool vua_ne = s_bd.duong == &s_tim_lai.duong;

    if (hub_dang_dung_khan(chip_mili_giay())) {
        bt_in("# RUN refused (%s): hub E-STOP latched, press A on the pad\n", nguon);
        return false;
    }
    /* Ở đây xe đang đứng yên, nên đây là điện áp nghỉ của pin. */
    if (pin_yeu()) {
        bt_in("# RUN REFUSED: battery low (%dmV < %dmV)\n", (int)lroundf(cb_pin() * 1000.0f),
                    (int)lroundf(PIN_TRUOC_CHAY_TOI_THIEU_V * 1000.0f));
        led_bao_loi(true);
        return false;
    }
    bt_in("# RUN request from %s\n", nguon);
    /* Đường lái mẫu không có vạch chia phần: chạy tiếp nghĩa là "đi tiếp từ chỗ xe đang
     * đứng", và chỉ từ PHỤC HỒI. */
    if (lai_mau && s_trang_thai != TT_PHUC_HOI) {
        chay_tiep = false;
    }
    bt_in("# path: %s, %d cm%s\n", lai_mau ? "TAUGHT" : "golden", (int)duong_chieu_dai_cm(duong), chay_tiep ? ", resume" : "");
    s_chay_tiep = chay_tiep;
    s_chay_lai_mau = lai_mau;
    an_toan_dat_dung_cheo(lai_mau ? (uint16_t)tham_so_xe()->cheo_dung_mm : 0U);
    an_toan_dat_dung_truoc((lai_mau && !NE_SOM_TU_XA) ? LM_TRUOC_DUNG_MM : 0U);
    s_bd.duong = duong;
    memset(s_vong_chuoi, 0, sizeof s_vong_chuoi);
    s_vong_xong = false;          /* lần chạy tiếp có cơ hội riêng để thấy khối */
    memset(s_gan_chuoi, 0, sizeof s_gan_chuoi);
    s_ne_gan = false;
    s_luon.pha = LUON_KHONG;
    s_qua_dich = false;
    if (lai_mau) {
        kh_bat_dau(&s_kh, duong);
        kh_nap_lan1(&s_kh, lai_mau_anh(), duong->n);   /* bản đồ Lượt 1 có sẵn từ đầu lượt */
        bt_in("# MAP: lap-1 objects %s from the taught run (old / new check by position)\n",
              s_kh.co_lan1 ? "loaded" : "NOT available (no ToF in lap 1)");
        s_kh_s = 0.0f;
        s_kh_tien_s = 0.0f;
        s_kh_da_lui = 0.0f;
        s_kh_ms = 0U;
        s_kh_tien_ms = chip_mili_giay();
        s_kh_cho_ms = 0U;
        s_kh_co = false;
        s_kh_tren_day = true;
        s_kh_toi_dich = true;
        s_kh_da_luon = false;
        s_kh_dang_khe = false;
        s_kh_da_bao = false;
        s_kh_het_khe = false;
        s_kh_mu_den_s = -1.0f;
        s_kh_da_xoa_cam = false;
        s_kh_giu_den_ms = chip_mili_giay();
        s_kh_tien_that_s = 0.0f;
        s_kh_tien_that_ms = chip_mili_giay();
        kh_thoat_dat_lai(&s_thoat);
        memset(&s_kh_ra, 0, sizeof s_kh_ra);
        s_kh_so_lan = 0U;
        s_kh_us_max = 0U;
    }
    /* 29/11: đếm lại cả khi chạy tiếp (trước đây chạy tiếp sau RECOVERY là hết lượt thử, bỏ cuộc ngay). */
    s_so_lan_tim_lai = 0U;
    s_so_lan_lui_khoi = 0U;
    s_day_tong_cm = 0.0f;
    s_khoi_cham_den_s = -1.0f;
    s_sua_goc_rad = 0.0f;
    s_w_xoay = 0.0f;
    memset(&s_cong, 0, sizeof s_cong);
    s_da_phong = false;
    s_lan_thu = 0U;
    s_duong_hep = false;
    s_cam_hep = false;
    cong_lan_cam_vt(false);
    s_lan_di_thang = false;
    s_lan_giu_tong = 0.0f;
    s_dang_xoay = false;
    s_vn_can_tim = false;
    s_vn_lui_den_ms = 0U;
    s_lui_ve_duong = false;
    s_ghi_mau = false;
    duong_chon_bang_luot1(false);                 /* 01/12 thi: mặc định bảng Lượt 2 */
    duong_dat_v_banh_toi_da(0.0f);
    s_kn_cho = false;
    an_toan_dat_so_lan_thu_tof((CHAY_THEO_MAP && !lai_mau) ? VN_AT_SO_LAN_THU : (uint8_t)AT_TOF_SO_LAN_THU);
    if (!chay_tiep) {
        bool san_ok = mat_vach_hieu_chuan_chot();
        bt_in("# START: gyro bias %d mdps (%s), line thr %u (%s)\n",
                    (int)lroundf(imu_do_lech_dps() * 1000.0f), cb_gyro_san_sang() ? "ok" : "NOT READY",
                    mat_vach_nguong(), san_ok ? "calibrated" : (mat_vach_da_hieu_chuan() ? "kept last" : "NOT CALIBRATED - line guard off"));
        bt_in("# origin (0,0) = here; arena = pose + (%d,%d) mm\n", g_goc_duong_tren_san.x_mm,
                    g_goc_duong_tren_san.y_mm);
        /* Bảng đường lưu tương đối so với điểm đầu của chính nó, nên lượt chạy bắt đầu ở (0,
         * 0) bất kể đội đặt xe ở đâu. */
        s_vi_tri_xuat_phat.x = s_vi_tri_xuat_phat.y = 0.0f;
        s_vi_tri_xuat_phat.th = XP_HUONG_RAD;
        s_bd.s = 0.0f;
        s_so_lan_tim_lai = 0U;
        vn_dat_lai(&s_vn);
        s_vn_can_tim = false;
        s_vn_lui_den_ms = 0U;
        s_ghi_mau = CHAY_THEO_MAP && !lai_mau && !s_mau.co && !s_kn_co;
        duong_chon_bang_luot1(s_ghi_mau || LUOT2_NHANH);   /* 01/12 thi: Lượt 1 bảng tốc độ nhanh; 03/12: cả Lượt 2 */
        duong_dat_v_banh_toi_da((s_ghi_mau || LUOT2_NHANH) ? LUOT1_V_BANH_CMS : 0.0f);
        s_kn_cho = false;
        s_lui_ve_duong = false;
        s_da_vong = false;
        if (s_ghi_mau) {
            mau_tof_xoa(&s_mau_moi);
            bt_in("# REF: no run-1 reference yet, this run records one (field must have NO random cube)\n");
        } else if (CHAY_THEO_MAP && !lai_mau && s_mau.co) {
            bt_in("# REF: using the run-1 reference (%u of %d bins)\n", (unsigned)mau_tof_so_o(&s_mau), MTL_SO_O);
        }
        if (CHAY_THEO_MAP && !lai_mau && s_kn_co) {
            float ox_k, oy_k;
            goc_san_cm(&ox_k, &oy_k);
            vn_chot_tai(&s_vn, s_kn_x, s_kn_y);
            s_kn_cho = true;
            bt_in("# CUBE: placed on the Hub at arena (%d, %d) cm, the car plans around it\n", (int)lroundf(s_kn_x + ox_k),
                  (int)lroundf(s_kn_y + oy_k));
        }
        s_lech_ngang_max_cm = 0.0f;
        s_tof_sua_cm = 0.0f;
        s_tof_sua_n = 0U;
        s_sua_doc_cm = 0.0f;
        s_sua_doc_n = 0U;
        memset(s_bat_dau_tong, 0, sizeof s_bat_dau_tong);
        memset(s_bat_dau_dem, 0, sizeof s_bat_dau_dem);
        s_so_lan_ne = 0U;
        s_chan_hop_le = false;
        s_ne_som = s_ne_som_tat = false;
    } else if (lai_mau) {
        odo_lay(&s_vi_tri_xuat_phat);     /* s_bd.s vẫn nhớ chỗ nó đã dừng */
        if (vua_ne) {            /* trừ khi nó đang đếm dọc một đường vòng */
            s_bd.s = duong_chieu_xe(duong, s_vi_tri_xuat_phat.x, s_vi_tri_xuat_phat.y, 0.0f, duong_chieu_dai_cm(duong), NULL);
        }
    } else {
        float s = 0.1f * (float)duong->moc_s_mm[moc], ox, oy;

        duong_diem_tai(duong, s, &s_vi_tri_xuat_phat.x, &s_vi_tri_xuat_phat.y);
        goc_san_cm(&ox, &oy);
        /* Luật 5: mũi xe hướng theo làn, ở đây có thể lệch tới 41 độ so với đường. */
        s_vi_tri_xuat_phat.th = duong_huong_lan(s_vi_tri_xuat_phat.x + ox, s_vi_tri_xuat_phat.y + oy);
        s_bd.s = s;
        bt_in("# RESUME from part line %u\n", moc);
    }
    /* Lượt mới thì bản đồ mới; chạy tiếp thì giữ các điểm ToF đánh dấu của lượt bị ngắt
     * (chính chúng đã chặn xe). Dựng ít nhất một lần để phiên bắt đầu bằng chạy tiếp vẫn
     * có viền sân được nới rộng. */
    if (!lai_mau && (!chay_tiep || !s_luoi_san_sang)) {
        luoi_dung_khoi_co_dinh();
        s_luoi_san_sang = true;
    }
    s_nha_ms = 0;
    nut_xoa_su_kien();
    led_kieu_nhay(LED_KIEU_DEM_NGUOC);     /* không phải nháy lỗi 10 Hz của PHỤC HỒI */
    dat_trang_thai(TT_CHO_XUAT_PHAT);
    return true;
}

/* Chuyển sang RECOVERY và in lý do dừng. */
static void vao_phuc_hoi(const char *ly_do)
{
    /* Dừng khẩn: cắt lực kéo và đoản mạch cuộn dây để hãm. Lệnh phanh được ghi trong lúc
     * tắt ngắt, nên vòng tốc độ không chen được xung lái vào sau nó. */
    uint32_t pm = chip_ngat_tam_tat();

    dk_dat_van_toc(0.0f, 0.0f);
    dk_dat_che_do(DK_PHANH);
    dong_co_phanh();
    chip_ngat_khoi_phuc(pm);

    an_toan_bat(false, false);
    cb_dat_dung_yen(true);
    chip_led_do_vach_bat(false);      /* cắt tải; driver ngủ trong buoc_phuc_hoi */

    if (chay_duong_lai_mau()) {
        s_cho_nha = true;
        led_kieu_nhay(LED_KIEU_NHAY_RAT_NHANH);
        dat_trang_thai(TT_PHUC_HOI);
        bt_in("# RECOVERY (%s): taught path, %d cm along it, tof_fix=%dmm n=%u fwd_fix=%dmm n=%u. Clear the way, then SW3 hold or $RESUME goes on from here\n",
                    ly_do, (int)s_bd.s, mm(s_tof_sua_cm), (unsigned)s_tof_sua_n, mm(s_sua_doc_cm), (unsigned)s_sua_doc_n);
        return;
    }
    /* Mặc định lấy mốc gần nhất đã ở sau lưng xe. Đường tìm lại không có mốc
     * (lam_muot_dung với so_moc = 0), nên dùng bảng của đường chính - đằng nào người điều
     * khiển cũng đặt xe lại lên một vạch chia phần đã công bố. */
    const duong_t *ck = (s_bd.duong == &s_tim_lai.duong) ? &g_duong_chinh : s_bd.duong;
    float s_moc_hien = s_bd.s;
    if (ck != s_bd.duong) {
        /* s_bd.s đếm từ chỗ bắt đầu tìm đường lại, không đếm dọc đường chính. */
        vi_tri_t vi_tri;

        odo_lay(&vi_tri);
        s_moc_hien = duong_chieu_xe(ck, vi_tri.x, vi_tri.y, 0.0f, duong_chieu_dai_cm(ck), NULL);
    }
    s_moc = 0;
    for (uint8_t k = 0; k < g_so_moc_duong; k++) {
        if (0.1f * (float)ck->moc_s_mm[k] <= s_moc_hien) {
            s_moc = k;
        }
    }
    s_cho_nha = true;
    led_kieu_nhay(LED_KIEU_NHAY_RAT_NHANH);   /* nháy báo lỗi */
    dat_trang_thai(TT_PHUC_HOI);
    bt_in("# RECOVERY (%s): put the car just past part line %u, MODE tap = next line, MODE hold = resume\n", ly_do, s_moc);
    in_dong_phan(s_moc);
}

/* Bảo vệ pin khi đang chạy, mỗi bước 10 ms của CHẠY và LÁI TAY. Sụt áp khi vào cua
 * (100-200 ms) hồi lại trước khi hết thời gian chống dội; pin mà cứ thấp mãi là đã
 * cạn. nSLEEP kéo xuống ngay: không phanh, nhưng cũng không còn dòng. Trả về true khi
 * đã dừng xe. */
static bool cat_pin(void)
{
    if (!cb_co_pin()) {
        return false;                /* đang thử bằng USB, từ lúc bật chưa thấy pin */
    }
    float v = cb_pin();
    const char *ly_do = NULL;

    if (cb_pin_nhanh() < PIN_SUT_NGUY_HIEM_V) {
        ly_do = "battery brownout";
    } else if (v >= PIN_CAT_KHI_CHAY_V) {
        s_pin_sut_ms = 0;
    } else if ((s_pin_sut_ms += BUOC_MS) >= PIN_SUT_CHONG_DOI_MS) {
        ly_do = "battery depleted";
    }
    if (ly_do == NULL) {
        return false;
    }
    vao_phuc_hoi(ly_do);
    dong_co_bat(false);
    return true;
}

/* ------------------------------------------------------------------------ */
/* Trạng thái ARMED: đứng chờ, học gyro, chờ lệnh chạy hoặc lái tay. */
/* Chỉ chỗ đặt xe (28/11, Hưng: Lượt 2 phải bắt đầu và kết thúc y như Lượt 1). Xe chỉ biết
 * vị trí bằng cách đếm bánh từ chỗ xuất phát, nên đặt lệch bao nhiêu thì về đích lệch bấy
 * nhiêu. Ở SẴN SÀNG có đường dạy: mỗi giây so ToF trung bình với số đo lúc bắt đầu dạy (như
 * lúc đếm ngược xuất phát) và báo cần nhích xe bao nhiêu, tới khi cả hai chiều dưới 5 mm. */
#define XP_KIEM_TRA_TOI_DA_MM  1000U
#define XP_KIEM_TRA_SO_MAU   10U
static uint32_t s_dat_tong[4];
static uint16_t s_dat_dem[4];
static uint32_t s_dat_ms, s_dat_khong_ms;

static const char *const k_ten_tof[SO_TOF] = { "diag-left", "front-left", "front-right", "diag-right" };

/* Chạy theo map: dò chỗ đặt xe so với chỗ xuất phát chuẩn bằng ToF và các khối gần (T1, T2, T3). */
static void chi_cho_dat_xe_map(void)
{
    const uint16_t *ds = cb_tof_khoang_cach();
    for (uint8_t k = 0; k < SO_TOF; k++) {
        if (ds[k] <= XP_KIEM_TRA_TOI_DA_MM) {
            s_dat_tong[k] += ds[k];
            s_dat_dem[k]++;
        }
    }
    uint32_t bay_gio = chip_mili_giay();
    if (bay_gio - s_dat_ms < 1000U) {
        return;
    }
    s_dat_ms = bay_gio;
    uint16_t tb[SO_TOF];
    for (uint8_t k = 0; k < SO_TOF; k++) {
        tb[k] = s_dat_dem[k] >= XP_KIEM_TRA_SO_MAU ? (uint16_t)(s_dat_tong[k] / s_dat_dem[k]) : 0xFFFFU;
        s_dat_tong[k] = 0U;
        s_dat_dem[k] = 0U;
    }
    float dn, dd, dth, loi;
    uint8_t la;
    if (!xp_uoc_luong_map(tb, &dn, &dd, &dth, &loi, &la) || loi > XP_MAP_LOI_TOI_DA_CM) {
        if (bay_gio - s_dat_khong_ms >= 5000U) {
            s_dat_khong_ms = bay_gio;
            bt_in("# PLACE (map): start not recognised from here (the start scan will look again), put the car behind the start line, in the middle of the lane (30 cm from the outer edge of the left tape)"
                  " (DL %u FL %u FR %u DR %u mm)\n", tb[0], tb[1], tb[2], tb[3]);
        }
        return;
    }
    int d_mm = (int)lroundf(dd * 10.0f);
    bool ok = abs(d_mm) <= 10;
    /* dd > 0: xe ở trước chỗ chuẩn (lùi). 29/11: không báo dời ngang / xoay: ở đây ToF không đo được (dn, dth
     * không đáng tin), ngang và góc lấy từ khuôn đặt xe. */
    (void)dn;
    (void)dth;
    bt_in("# PLACE (map): %s %s %d mm (side and angle: the start scan finds them) (fit %d mm)\n", ok ? "OK:" : "move the car",
          d_mm > 0 ? "back" : "forward", abs(d_mm), (int)lroundf(loi * 10.0f));
    for (uint8_t k = 0; k < SO_TOF; k++) {
        if ((la & (1U << k)) != 0U) {
            bt_in("# PLACE (map): %s ToF sees something not on the map at %u mm (floor? object?)\n", k_ten_tof[k], tb[k]);
        }
    }
}

static void chi_cho_dat_xe(void)
{
    if (s_trang_thai_ms > XP_CHI_DAT_XE_MS) {
        return;
    }
    if (CHAY_THEO_MAP) {
        chi_cho_dat_xe_map();
        return;
    }
    if (lai_mau_duong() == NULL) {
        return;
    }
    const uint16_t *ds = cb_tof_khoang_cach();
    const uint8_t ban_do[4] = { TOF_CHEO_TRAI, TOF_CHEO_PHAI, TOF_TRUOC_TRAI, TOF_TRUOC_PHAI };
    for (unsigned k = 0U; k < 4U; k++) {
        if (ds[ban_do[k]] <= XP_KIEM_TRA_TOI_DA_MM) {
            s_dat_tong[k] += ds[ban_do[k]];
            s_dat_dem[k]++;
        }
    }
    uint32_t bay_gio = chip_mili_giay();
    if (bay_gio - s_dat_ms < 1000U) {
        return;
    }
    s_dat_ms = bay_gio;
    uint16_t tb[4];
    for (unsigned k = 0U; k < 4U; k++) {
        tb[k] = s_dat_dem[k] >= XP_KIEM_TRA_SO_MAU ? (uint16_t)(s_dat_tong[k] / s_dat_dem[k]) : 0xFFFFU;
        s_dat_tong[k] = 0U;
        s_dat_dem[k] = 0U;
    }
    float ngang, doc;
    uint8_t da_lay = lai_mau_lech_cho_dat_xe(tb, &ngang, &doc);
    if ((da_lay & (LAI_MAU_LECH_NGANG | LAI_MAU_LECH_DOC)) == 0U) {
        if (bay_gio - s_dat_khong_ms >= 5000U) {   /* xe chưa ở chỗ xuất phát: nhắc thưa thôi */
            s_dat_khong_ms = bay_gio;
            bt_in("# PLACE: lap-1 start not recognised yet, put the car on the tape mark\n");
        }
        return;
    }
    int n_mm = mm(ngang), d_mm = mm(doc);
    bool ok = (da_lay & LAI_MAU_LECH_NGANG) != 0U && (da_lay & LAI_MAU_LECH_DOC) != 0U &&
              abs(n_mm) < XP_CHI_DAT_XE_DUNG_MM && abs(d_mm) < XP_CHI_DAT_XE_DUNG_MM;
    /* doc > 0: xe đứng trước chỗ dạy (phải lùi); ngang > 0: xe lệch trái (phải nhích sang phải). */
    bool co_doc = (da_lay & LAI_MAU_LECH_DOC) != 0U, co_ngang = (da_lay & LAI_MAU_LECH_NGANG) != 0U;
    const char *mot = (co_doc && (da_lay & LAI_MAU_LECH_DOC_CHAC) == 0U) ? " (one front ToF only)" : "";
    if (co_doc && co_ngang) {
        bt_in("# PLACE: %s %s %d mm, %s %d mm%s\n", ok ? "OK, matches lap 1:" : "move the car",
              d_mm > 0 ? "back" : "forward", abs(d_mm), n_mm > 0 ? "right" : "left", abs(n_mm), mot);
    } else if (co_doc) {
        bt_in("# PLACE: move the car %s %d mm; sideways unknown (no landmark at the sides)%s\n",
              d_mm > 0 ? "back" : "forward", abs(d_mm), mot);
    } else {
        bt_in("# PLACE: move the car %s %d mm; forward/back unknown (no landmark ahead)\n", n_mm > 0 ? "right" : "left",
              abs(n_mm));
    }
}

static void buoc_san_sang(void)
{
    mat_vach_hieu_chuan_nap();
    chi_cho_dat_xe();

    /* SW3/PB5 giữ 0,5 s: BẮT ĐẦU CHẠY TỰ ĐỘNG (cứu cánh chỉ cần 1 nút) */
    if (nut_giu_lau(NUT_CHE_DO)) {
        /* Sau khi chip reset (luật 5), vạch chia phần đã chọn bằng các lần bấm vẫn phải được
         * dùng: SW4 đã hỏng, nên lần giữ nút này là cách khởi động duy nhất. */
        (void)bat_dau_chay(s_moc_chon != 0U, s_moc_chon, "SW3");
        return;
    }
    /* Báo lại ngay lần nhấn: người điều khiển thấy trên Hub rằng tín hiệu SW3 đã tới
     * firmware trước khi giữ đủ 0,5 s. */
    if (nut_vua_nhan(NUT_CHE_DO)) {
        bt_in("# SW3 down: hold 0.5 s = run\n");
    }
#if CHE_DO_BAN_THU
    /* Chỉ ở chế độ bàn thử: bấm ngắn SW3/PB5 mở chế độ LÁI TAY. Bỏ qua các lần bấm trong
     * khoảng chuyển trạng thái (< 300 ms) */
    if (s_trang_thai_ms < 300U) {
        (void)nut_bam_ngan(NUT_CHAY);
        (void)nut_bam_ngan(NUT_CHE_DO);
    } else if (nut_bam_ngan(NUT_CHAY) || nut_bam_ngan(NUT_CHE_DO)) {
        vao_lai_tay();
        return;
    }
#else
    /* Bấm nút MODE: chọn vạch chia phần mà lượt sau xuất phát từ đó. Chỉ dùng được ở chế độ thi. */
    if (nut_bam_ngan(NUT_CHE_DO)) {
        s_moc_chon = (uint8_t)((s_moc_chon + 1U) % g_so_moc_duong);
        led_dem_mot_lan((uint8_t)(s_moc_chon + 1U));
        in_dong_phan(s_moc_chon);
        return;
    }
#endif
    if (nut_bam_ngan(NUT_CHAY)) {
        (void)bat_dau_chay(s_moc_chon != 0U, s_moc_chon, "SW4");
        return;
    }

    /* Sáng liên tục khi xe sẵn sàng chạy, nháy chậm khi còn đang học độ lệch gyro. */
    if (cb_gyro_san_sang()) {
        led_kieu_nhay(LED_KIEU_SANG_LIEN);
    } else {
        led_nhay(500U, 500U);
    }
}

/* Trạng thái CALIBRATE: đo lại gyro (2 s) rồi ngưỡng vạch (2 s). */
static void buoc_hieu_chuan(void)
{
    s_hieu_chuan_ms += BUOC_MS;

    switch (s_hieu_chuan) {
    case HC_CHO_NHA_NUT:
        /* Chờ nhả nút: lần giữ lâu đưa ta tới đây không được lọt sang bước sau. */
        if (!nut_dang_bam(NUT_CHAY) && !nut_dang_bam(NUT_CHE_DO)) {
            imu_do_lech_hoc_lai();
            mat_vach_ghi_xoa();
            s_hieu_chuan = HC_GYRO;
            s_hieu_chuan_ms = 0;
        }
        break;

    case HC_GYRO:
        /* Xe phải đứng yên: bộ ước lượng độ lệch ăn các mẫu trong lúc cảm biến ở trạng thái
         * đứng yên. */
        if (s_hieu_chuan_ms >= HIEU_CHUAN_GYRO_MS) {
            uint16_t n = imu_do_lech_so_mau();

            if (n >= HIEU_CHUAN_GYRO_SO_MAU || !cb_imu_ok() ||
                s_hieu_chuan_ms >= HIEU_CHUAN_GYRO_MS + HIEU_CHUAN_GYRO_CHO_MS) {
                bt_in("# gyro bias %d mdps (%u samples, %s)\n",
                            (int)lroundf(imu_do_lech_dps() * 1000.0f), (unsigned)n,
                            cb_gyro_san_sang() ? "ready" : "NOT READY");
                /* Sắp có người cầm xe di chuyển: dừng bộ ước lượng độ lệch, nếu không lúc quét nó sẽ
                 * học tốc độ quay của bàn tay chứ không phải độ lệch của gyro. */
                cb_dat_dung_yen(false);
                s_hieu_chuan = HC_VACH;
                s_hieu_chuan_ms = 0;
            }
        }
        break;

    case HC_VACH:
        /* Trượt xe qua nền trắng và qua băng dính đen: số đo tối nhất và sáng nhất quyết định
         * ngưỡng. */
        mat_vach_ghi_nap();
        if (s_hieu_chuan_ms >= HIEU_CHUAN_VACH_MS) {
            bool ok = mat_vach_ghi_chot();

            bt_in("# line threshold %u (%s)\n", mat_vach_nguong(),
                        ok ? "calibrated" : "FAILED - slide the whole car over white AND black");
            s_hieu_chuan = HC_XONG;
            s_hieu_chuan_ms = 0;
        }
        break;

    case HC_XONG:
        led_kieu_nhay(LED_KIEU_SANG_LIEN);
        if (s_hieu_chuan_ms >= HIEU_CHUAN_XONG_MS) {
            vao_san_sang();
        }
        break;
    }
}

/* Lượt chạy theo đường lái mẫu, xe đang đứng ở vạch xuất phát: so trung bình lúc đếm
 * ngược với số đo của cảm biến ở chỗ bắt đầu lái mẫu, rồi đặt gốc odometry đúng chỗ xe
 * thật sự đứng. Không làm vậy thì việc sửa bằng ToF chéo chỉ bắt đầu sau SUA_KHOANG
 * điểm, và lượt chạy lại thứ 2 đã dừng vì đặt xe lệch 2-3 cm. */
/* Lúc đặt xe: so ToF với điểm đầu lúc lái mẫu, dời vị trí xuất phát cho khớp. */
static void lm_lech_xuat_phat(void)
{
    uint16_t hien_thoi[4];
    float ngang, doc, tran = tham_so_xe()->sua_toi_da_cm;

    for (unsigned k = 0U; k < 4U; k++) {
        hien_thoi[k] = s_bat_dau_dem[k] >= XP_KIEM_TRA_SO_MAU ? (uint16_t)(s_bat_dau_tong[k] / s_bat_dau_dem[k]) : 0xFFFFU;
    }
    uint8_t da_lay = lai_mau_lech_cho_dat_xe(hien_thoi, &ngang, &doc);
    bool dung_ngang = (da_lay & LAI_MAU_LECH_NGANG) != 0U && fabsf(ngang) <= tran;
    /* Hai ToF trước cùng thấy một mặt vật và khớp nhau: độ lệch dọc đáng tin, sửa được tới
     * LM_SUA_DOC_CHAC_CM (xe thật 28/11 đặt lệch 4,4 cm, bị bỏ qua vì quá 4 cm, về đích lệch theo). */
    float tran_doc = (da_lay & LAI_MAU_LECH_DOC_CHAC) != 0U ? fmaxf(tran, LM_SUA_DOC_CHAC_CM) : tran;
    bool dung_doc = (da_lay & LAI_MAU_LECH_DOC) != 0U && fabsf(doc) <= tran_doc;

    bt_in("# START check: lat %dmm %s, fwd %dmm %s (L %u R %u FL %u FR %u mm)\n", mm(ngang),
                dung_ngang ? "used" : (da_lay & LAI_MAU_LECH_NGANG) ? "TOO BIG, re-place the car" : "n/a", mm(doc),
                dung_doc ? "used" : (da_lay & LAI_MAU_LECH_DOC) ? "TOO BIG, re-place the car" : "n/a",
                hien_thoi[0], hien_thoi[1], hien_thoi[2], hien_thoi[3]);
    ngang = dung_ngang ? ngang : 0.0f;
    doc = dung_doc ? doc : 0.0f;
    s_tof_sua_cm = ngang;              /* tính vào cùng hạn mức FIX_MAX như cả lượt chạy */
    s_sua_doc_cm = doc;
    float c = cosf(s_vi_tri_xuat_phat.th), s = sinf(s_vi_tri_xuat_phat.th);
    s_vi_tri_xuat_phat.x += doc * c - ngang * s;
    s_vi_tri_xuat_phat.y += doc * s + ngang * c;
}

/* Chạy theo map: dò chỗ đặt xe bằng ToF + khối gần chỗ xuất phát, dời vị trí xuất phát cho khớp
 * (nhóm khác: đặt xe đại khái sau vạch vẫn chạy được). Lệch quá XP_MAP_SUA_TOI_DA_CM / 4 độ hoặc
 * khớp kém thì không sửa, chỉ báo. */
static void map_lech_xuat_phat(void)
{
    uint16_t tb[SO_TOF];
    float dn, dd, dth, loi;
    uint8_t la;

    for (uint8_t k = 0; k < SO_TOF; k++) {
        tb[k] = s_bat_dau_dem[k] >= XP_KIEM_TRA_SO_MAU ? (uint16_t)(s_bat_dau_tong[k] / s_bat_dau_dem[k]) : 0xFFFFU;
    }
    bool co = xp_uoc_luong_map(tb, &dn, &dd, &dth, &loi, &la);
    bool dung = co && loi <= XP_MAP_LOI_TOI_DA_CM && fabsf(dn) <= XP_MAP_SUA_TOI_DA_CM &&
                fabsf(dd) <= XP_MAP_SUA_TOI_DA_CM && fabsf(dth) <= XP_MAP_XOAY_TOI_DA_RAD;
    bt_in("# START check (map): fwd %d mm, fit %d mm: %s (side %d mm not used: ToF cannot tell it here) (DL %u FL %u FR %u DR %u mm)\n",
          (int)lroundf(dd * 10.0f), (int)lroundf(loi * 10.0f),
          dung ? "used" : (co ? "NOT used (too far off or poor fit)" : "n/a (too few readings)"), (int)lroundf(dn * 10.0f),
          tb[0], tb[1], tb[2], tb[3]);
    if (!dung) {
        return;
    }
    /* 29/11: chỉ sửa dọc. Ở chỗ xuất phát số đo ToF gần như không đổi khi xe dời ngang 1-3 cm (dò kỹ ra 1 cm,
     * bộ dò thô ra 3 cm, cùng một chỗ đặt), nên sửa ngang theo nó làm xe tưởng sai chỗ 2 cm và phanh gấp ở dải
     * trên. Ngang lấy từ khuôn đặt xe, như nhóm Tuấn. Góc vốn không dò (dth = 0). */
    (void)dth;
    float c = cosf(s_vi_tri_xuat_phat.th), s = sinf(s_vi_tri_xuat_phat.th);
    s_vi_tri_xuat_phat.x += dd * c;
    s_vi_tri_xuat_phat.y += dd * s;
}

/* Trạng thái START_DELAY: chờ 1,5 s cho xe đứng yên, kiểm tra chỗ đặt xe. */
static void buoc_cho_xuat_phat(void)
{
    /* Chờ ngón tay rời nút, rồi chờ thêm 1,5 s cho xe yên. */
    if (nut_dang_bam(NUT_CHAY) || nut_dang_bam(NUT_CHE_DO)) {
        s_nha_ms = 0U;
        nut_xoa_su_kien();
    } else {
        s_nha_ms += BUOC_MS;
        if (s_nha_ms > 100U && (nut_vua_nhan(NUT_CHAY) || nut_vua_nhan(NUT_CHE_DO))) {
            vao_san_sang();          /* Bấm nút thì huỷ xuất phát */
            return;
        }
    }
    if (s_nha_ms < XP_CHO_MS) {
        led_kieu_nhay(LED_KIEU_DEM_NGUOC);
        if (!s_chay_lai_mau && !s_chay_tiep && s_nha_ms >= XP_CHO_MS / 2U) {
            const uint16_t *ds_map = cb_tof_khoang_cach();
            for (uint8_t k = 0; k < SO_TOF; k++) {
                if (ds_map[k] <= XP_KIEM_TRA_TOI_DA_MM) {
                    s_bat_dau_tong[k] += ds_map[k];
                    s_bat_dau_dem[k]++;
                }
            }
        }
        if (s_chay_lai_mau && !s_chay_tiep && s_nha_ms >= XP_CHO_MS / 2U) {
            /* Không ai chạm và xe đứng yên: lấy trung bình những gì xe thấy, giống micromouse-hust
             * chờ số đo tường ổn định rồi mới tin. */
            const uint16_t *ds_khoang_cach = cb_tof_khoang_cach();
            const uint8_t ban_do[4] = { TOF_CHEO_TRAI, TOF_CHEO_PHAI, TOF_TRUOC_TRAI, TOF_TRUOC_PHAI };

            for (unsigned k = 0U; k < 4U; k++) {
                if (ds_khoang_cach[ban_do[k]] <= XP_KIEM_TRA_TOI_DA_MM) {   /* không phải 8190 / 0xFFFF (ngoài tầm đo) */
                    s_bat_dau_tong[k] += ds_khoang_cach[ban_do[k]];
                    s_bat_dau_dem[k]++;
                }
            }
        }
        return;
    }
    if (s_chay_lai_mau && !s_chay_tiep) {
        lm_lech_xuat_phat();
    } else if (!s_chay_tiep) {
        map_lech_xuat_phat();
    }
    odo_dat_lai(&s_vi_tri_xuat_phat);
    cb_dat_dung_yen(false);
    an_toan_dat_lai();
    s_v_lenh = 0.0f;
    dk_dat_van_toc(0.0f, 0.0f);
    dk_dat_che_do(DK_VAN_TOC);
    s_quet_pha = (s_quet_bat && CHAY_THEO_MAP && !s_chay_lai_mau && !s_chay_tiep) ? QUET_TRAI : QUET_XONG;
    s_quet_n = 0U;
    s_quet_dau = s_vi_tri_xuat_phat;
    s_quet_t0_ms = chip_mili_giay();
    if (!s_chay_tiep) {
        s_chay_t0_ms = chip_mili_giay();
    }
    led_kieu_nhay(LED_KIEU_NHIP_TIM);
    nut_xoa_su_kien();
    dat_trang_thai(TT_CHAY);
}

/* Trạng thái RUN: chạy tự động mỗi 10 ms (bám đường, né vật, về đích). */
/* Về đích: phanh, tắt an toàn, báo thống kê. */
static void ket_thuc_luot(const vi_tri_t *vt)
{
    s_qua_dich = false;
    bt_in("# heading fixed by ToF this run: %d deg\n", (int)lroundf(s_sua_goc_rad * 57.29578f));
    uint32_t t = chip_mili_giay() - s_chay_t0_ms;
    /* Phanh cứng ngay lập tức dưới vùng tắt ngắt TRƯỚC khi ghi Flash Sector 7 (xoá flash dừng CPU 1-2 s,
     * nếu chỉ đặt DK_PHANH thì ngắt 5 ms chưa kịp chạy và PWM cũ vẫn đẩy xe lao tiếp suốt lúc xoá flash). */
    {
        uint32_t pm = chip_ngat_tam_tat();
        dk_dat_van_toc(0.0f, 0.0f);
        dk_dat_che_do(DK_PHANH);
        dong_co_phanh();
        chip_ngat_khoi_phuc(pm);
    }
    an_toan_bat(false, false);
    led_kieu_nhay(LED_KIEU_SANG_LIEN);
    dat_trang_thai(TT_VE_DICH);
    if (LM_KE_HOACH && chay_duong_lai_mau()) {
        bt_in("# PLAN stats: %lu plans, longest %lu us, %u obstacle cells on the map\n", UL(s_kh_so_lan),
              UL(s_kh_us_max), (unsigned)s_kh.so_o_vat);
    }
    bt_in("# FINISH t=%lu.%lus line_events=%u tof_events=%u xte_max=%dmm end=%d,%dmm tof_fix=%dmm n=%u fwd_fix=%dmm n=%u\n", UL(t / 1000U),
                UL(t % 1000U / 100U), an_toan_so_lan_vach(), an_toan_so_lan_tof(),
                mm(s_lech_ngang_max_cm), mm(vt->x), mm(vt->y), mm(s_tof_sua_cm), (unsigned)s_tof_sua_n, mm(s_sua_doc_cm), (unsigned)s_sua_doc_n);
    if (s_ghi_mau) {
        /* Chỉ chốt mẫu từ lượt đi trọn đường chính (không đi vòng, không thấy khối): lượt có vòng thì mẫu
         * thiếu đoạn và có thể đã ghi cả khối ngẫu nhiên. */
        uint16_t n = mau_tof_so_o(&s_mau_moi), can = (uint16_t)(duong_chieu_dai_cm(&g_duong_chinh) / MTL_O_CM * (float)MTL_DU_PHAN_TRAM / 100.0f);
        if (!s_da_vong && !s_vn.co && n >= can) {
            s_mau = s_mau_moi;
            s_mau.co = true;
            /* 29/11: lưu cả vào flash (xe mất nguồn lúc nhấc về đã làm mất mẫu trong RAM). Xe đã phanh ở trên;
             * ghi flash làm chip đứng ~1-2 s. */
            bool flash_ok = chip_flash_ghi(CHIP_LUU_DUONG_DI, MTL_MA_LUU, (uint32_t)sizeof s_mau.mm, mau_tof_crc(&s_mau),
                                           s_mau.mm, (uint32_t)sizeof s_mau.mm);
            bt_in("# REF: run-1 reference saved (%u bins, flash %s), next runs compare with it ($REF,0 clears)\n", (unsigned)n,
                  flash_ok ? "ok" : "FAILED");
        } else {
            bt_in("# REF: NOT saved (%s, %u of %u bins), run again with no random cube\n",
                  (s_da_vong || s_vn.co) ? "detour" : "too few bins", (unsigned)n, (unsigned)can);
        }
        s_ghi_mau = false;
    }
}

/* 29/11: lượt quét xuất phát. Xoay tại chỗ trái tới +XQ_GOC_RAD rồi phải tới -XQ_GOC_RAD (khi_co_mau_tof ghi số
 * đo ToF kèm góc gyro), đứng yên, tìm chỗ đặt xe khớp map nhất (xp_quet_uoc_luong) rồi đặt lại odometry. Khớp kém
 * thì giữ chỗ chuẩn như trước. Sau đó bộ bám đường tự xoay và đi vào đường chính. */
static void quet_giai(void)
{
    vi_tri_t xp, vt;
    float loi, ox, oy;
    uint16_t khop;
    uint32_t c0 = chip_so_chu_ky(), mhz = chip_chu_ky_moi_us();
    bool ok = xp_quet_uoc_luong(s_quet_mau, s_quet_n, &xp, &loi, &khop);
    uint32_t ms = (chip_so_chu_ky() - c0) / (mhz ? mhz * 1000U : 1U);

    odo_lay(&vt);
    if (ok) {
        /* xp: chỗ thật lúc bắt đầu quét. Dời odometry trong lúc quét (bánh trượt chút ít) xoay theo góc thật. */
        float d = xp.th - s_quet_dau.th, c = cosf(d), s = sinf(d);
        float dx = vt.x - s_quet_dau.x, dy = vt.y - s_quet_dau.y;
        vi_tri_t moi = { xp.x + c * dx - s * dy, xp.y + s * dx + c * dy, vt.th + d };
        odo_dat_lai(&moi);
    }
    goc_san_cm(&ox, &oy);
    bt_in("# SCAN: %s: car was at arena (%d, %d) mm, heading %d deg off the lane, fit %d mm, %u of %u readings match,"
          " solved in %lu ms\n", ok ? "used" : "NOT used, start pose kept", mm(xp.x + ox), mm(xp.y + oy),
          (int)lroundf((xp.th - XP_HUONG_RAD) * 57.29578f), loi < 100.0f ? mm(loi) : -1, (unsigned)khop, (unsigned)s_quet_n,
          UL(ms));
    an_toan_dat_lai();
    s_v_lenh = 0.0f;
    s_quet_pha = QUET_XONG;
}

static void quet_buoc(void)
{
    vi_tri_t vt;
    uint32_t bay_gio = chip_mili_giay();

    odo_lay(&vt);
    float phi = atan2f(sinf(vt.th - s_quet_dau.th), cosf(vt.th - s_quet_dau.th));
    an_toan_bat(false, false);                   /* xoay tại chỗ sau vạch: không phanh vì ToF */
    s_v_lenh = 0.0f;
    if (s_quet_pha != QUET_DUNG && bay_gio - s_quet_t0_ms > XQ_TOI_DA_MS) {
        bt_in("# SCAN: took too long (wheels stuck?), solving with %u readings\n", (unsigned)s_quet_n);
        s_quet_pha = QUET_DUNG;
        s_quet_ms = bay_gio;
    }
    if (s_quet_pha == QUET_TRAI && phi >= XQ_GOC_RAD) {
        s_quet_pha = QUET_PHAI;
    }
    if (s_quet_pha == QUET_PHAI && phi <= -XQ_GOC_RAD) {
        s_quet_pha = QUET_DUNG;
        s_quet_ms = bay_gio;
    }
    if (s_quet_pha == QUET_TRAI) {
        dk_dat_van_toc(0.0f, XQ_OMEGA_RADS);
    } else if (s_quet_pha == QUET_PHAI) {
        dk_dat_van_toc(0.0f, -XQ_OMEGA_RADS);
    } else {
        dk_dat_van_toc(0.0f, 0.0f);
        if (bay_gio - s_quet_ms >= XQ_DUNG_MS) {
            quet_giai();
        }
    }
}

static void buoc_chay(void)
{
    /* Buông tay: nếu bộ bám đường ngừng cập nhật thì dừng bánh. */
    /* Nhịp đầu tiên của lượt chạy chưa có dấu thời gian hợp lệ: cái đang có là của lượt trước. */
    if (s_trang_thai_ms > BUOC_MS && s_bam_duong_cuoi_ms != 0 && chip_mili_giay() - s_bam_duong_cuoi_ms > 200U) {
        dk_dat_van_toc(0.0f, 0.0f);
        dk_dat_che_do(DK_PHANH);
        vao_phuc_hoi("tracker stalled");
        s_bam_duong_cuoi_ms = 0;
        return;
    }
    s_bam_duong_cuoi_ms = chip_mili_giay();

    if (cat_pin()) {
        return;
    }
    const tham_so_t *p = tham_so_xe();
    bam_duong_ra_t ra;
    vi_tri_t vi_tri;

    /* Bấm bất kỳ nút nào là dừng khẩn: phanh gấp ngay lúc nhấn, không đợi lúc nhả ngón
     * tay. */
    if (nut_vua_nhan(NUT_CHAY) || nut_vua_nhan(NUT_CHE_DO)) {
        vao_phuc_hoi("user abort");
        return;
    }
    if (cb_bi_nhac()) {
        vao_phuc_hoi("picked up");
        return;
    }
    if (s_quet_pha != QUET_XONG) {
        quet_buoc();
        /* 29/11: quet_giai chiếm vòng lặp chính lúc tính (xe đứng yên): đó không phải bộ bám đường bị kẹt (xe thật
         * vào RECOVERY "tracker stalled" ngay sau lượt quét). */
        s_bam_duong_cuoi_ms = chip_mili_giay();
        return;
    }
    if (an_toan_tof_bo_cuoc()) {
        /* Bị chặn sau mọi lần thử lại: thử tìm đường vòng ngay trên chip trước khi trả lượt
         * chạy cho người điều khiển. */
        bool khong_thoat = chay_duong_lai_mau() ? (!LM_KE_HOACH && !lm_ne_vat(false)) : !thu_tim_duong_lai();
        s_bam_duong_cuoi_ms = chip_mili_giay();       /* 01/12: thời gian tìm đường không phải treo */
        if (khong_thoat) {
            vao_phuc_hoi("blocked");
            return;
        }
    }
    if (s_ne_som) {
        s_ne_som = false;
        if (chay_duong_lai_mau() && s_bd.duong == lai_mau_duong() && !an_toan_dang_giu_banh() && !lm_ne_vat(true)) {
            s_ne_som_tat = true;      /* bộ an toàn vẫn dừng xe nếu tới quá gần */
        }
    }
    if (s_ne_gan) {
        s_ne_gan = false;
        if (chay_duong_lai_mau() && s_bd.duong == lai_mau_duong() && s_luon.pha == LUON_KHONG && !lm_ne_gan()) {
            vao_phuc_hoi("blocked near");     /* kẹt hai bên / cả 4 ToF thấy vật: dừng, chờ đội */
            return;
        }
    }
    if (lm_dang_luon()) {
        return;                               /* bộ luồn đang lái bánh */
    }
    if (an_toan_vach_bo_cuoc()) {
        vao_phuc_hoi("blocked");
        return;
    }

    odo_lay(&vi_tri);

    /* Hết đường dạy: đi thẳng thêm KH_QUA_DICH_CM theo hướng cuối đường để cả thân xe chắc chắn
     * qua vạch đích (xe thật 28/11 dừng cách đích 15 cm), dừng sớm nếu ToF trước thấy vật gần. */
    if (s_qua_dich) {
        const uint16_t *r_qua = cb_tof_khoang_cach();
        float dx = vi_tri.x - s_qua_x, dy = vi_tri.y - s_qua_y;
        if (dx * dx + dy * dy >= KH_QUA_DICH_CM * KH_QUA_DICH_CM || r_qua[TOF_TRUOC_TRAI] < KH_QUA_DICH_TRUOC_MM ||
            r_qua[TOF_TRUOC_PHAI] < KH_QUA_DICH_TRUOC_MM || an_toan_dang_giu_banh()) {
            ket_thuc_luot(&vi_tri);
            return;
        }
        float e = atan2f(sinf(s_qua_h - vi_tri.th), cosf(s_qua_h - vi_tri.th));
        s_v_lenh = p->toc_do_chay_cms;
        dk_dat_van_toc(s_v_lenh, 2.5f * e);
        return;
    }

#if LM_KE_HOACH
    {
        /* Lớp an toàn vừa phanh gấp (ToF trước < 25 mm / chéo < 15 mm): lối đang đi không lọt,
         * cấm chỗ trước mũi để kế hoạch chọn lối khác (như test_ke_hoach). */
        static bool s_giu_cu;
        bool giu = an_toan_dang_giu_banh();
        if (chay_duong_lai_mau() && giu && !s_giu_cu && s_thoat.pha != THOAT_KHONG) {
            /* 28/11: phanh lúc đang lùi theo vệt: mũi xe có thể đang chĩa ngang, cấm trước mũi là cấm
             * nhầm lối trống. Không cấm, chỉ ghi log. */
            bt_in("# ESCAPE: safety brake while backing at %d cm (not marked closed)\n", (int)lroundf(s_kh_s));
        } else if (chay_duong_lai_mau() && giu && !s_giu_cu) {
            /* 28/11: xe thật phanh gấp ở 8 cm ngay sau xuất phát (không rõ vì sao: log không có số đo),
             * cấm chỗ đó, rồi vướng chính vùng cấm và dừng hẳn. Giờ ghi số đo, và chỉ cấm khi ToF vẫn
             * còn thấy vật sát (không phải một lần đọc nhầm). */
            const uint16_t *rp = cb_tof_khoang_cach();
            bool con_thay = rp[TOF_TRUOC_TRAI] < KH_PHANH_CAM_TRUOC_MM || rp[TOF_TRUOC_PHAI] < KH_PHANH_CAM_TRUOC_MM ||
                            rp[TOF_CHEO_TRAI] < KH_PHANH_CAM_CHEO_MM || rp[TOF_CHEO_PHAI] < KH_PHANH_CAM_CHEO_MM;
            bool cam = con_thay && s_kh_s >= s_kh_mu_den_s && kh_cam_truoc(&s_kh, &vi_tri, s_kh_s);
            bt_in("# PLAN: hard brake at %d cm (DL %u FL %u FR %u DR %u mm), %s\n", (int)lroundf(s_kh_s),
                  rp[TOF_CHEO_TRAI], rp[TOF_TRUOC_TRAI], rp[TOF_TRUOC_PHAI], rp[TOF_CHEO_PHAI],
                  cam ? "marked that spot closed, backing along the trail"
                      : (con_thay ? "closed-spot limit reached" : "no object seen now (ToF blip?), not marked"));
            if (cam) {
                s_kh_giu_den_ms = chip_mili_giay();   /* sắp chạm: bỏ đường đang giữ */
                s_kh_ms = 0U;
                s_kh_co = false;
                s_kh_het_khe = true;                  /* không bò lại vào chỗ vừa suýt chạm */
                kh_thoat_bat_dau(&s_thoat, s_kh_s, rp);   /* xong phanh thì lùi theo vệt ngay */
            }
        }
        s_giu_cu = giu;
    }
    if (chay_duong_lai_mau() && !an_toan_dang_giu_banh() && kh_buoc(&vi_tri)) {
        return;
    }
#endif

    if (VN_BAT && !chay_duong_lai_mau() && s_vn_lui_den_ms != 0U) {
        if ((int32_t)(chip_mili_giay() - s_vn_lui_den_ms) < 0 && vn_lui_duoc(&vi_tri) &&
            (s_lui_ve_duong || vn_qua_gan(&s_vn, &vi_tri, VN_NOI_CM + 1.0f) || vn_tof_sat(cb_tof_khoang_cach()))) {
            an_toan_bat(false, false);                 /* lùi thẳng ra theo đường vừa tới */
            s_v_lenh = 0.0f;
            s_w_xoay = 0.0f;
            s_dang_xoay = false;
            dk_dat_van_toc(-VN_LUI_CMS, 0.0f);
            return;
        }
        s_vn_lui_den_ms = 0U;
        s_w_xoay = 0.0f;
        s_dang_xoay = false;
        dk_dat_van_toc(0.0f, 0.0f);
        if (s_lui_ve_duong) {
            s_lui_ve_duong = false;              /* lượt 1: bám lại đường chính */
            an_toan_dat_lai();
            s_v_lenh = 0.0f;
        } else if (s_lan_di_thang) {
            /* 01/12 07:10: đã sửa x trong làn qua khe: đi thẳng xuống làn từ chỗ này (x đã sửa), không tìm đường A* */
            float ox_l, oy_l, xs[3], ys[3];
            diem_duong_t d2[3];
            s_lan_di_thang = false;
            goc_san_cm(&ox_l, &oy_l);
            odo_lay(&vi_tri);
            uint8_t n2 = cong_lan_thang(vi_tri.x + ox_l, vi_tri.y + oy_l, xs, ys);   /* 07:50: về x làn trước */
            for (uint8_t i = 0; i < n2; i++) {
                d2[i].x_mm = (int16_t)lroundf((xs[i] - ox_l) * 10.0f);
                d2[i].y_mm = (int16_t)lroundf((ys[i] - oy_l) * 10.0f);
            }
            if (lam_muot_dung(&s_tim_lai, d2, n2, 20U, 8.0f, NULL, 0)) {
                s_bd.duong = &s_tim_lai.duong;
                s_bd.s = 0.0f;
            }
            an_toan_dat_lai();
            s_v_lenh = 0.0f;
        } else {
            bool ok_tim = tim_duong_quanh_vat(true);
            s_bam_duong_cuoi_ms = chip_mili_giay();
            if (!ok_tim && s_so_lan_tim_lai >= DD_SO_LAN_TIM_LAI) {
                vao_phuc_hoi("blocked");
                return;
            }
        }
    }
    if (s_kn_cho && !chay_duong_lai_mau()) {
        /* Khối đặt trên Hub: vào gần cột phải mới quyết. Chắn đường chính thì tìm đường quanh nó ngay (như
         * web vẽ), không thì cứ đi đường chính (nhanh nhất). */
        float ox_k, oy_k;
        goc_san_cm(&ox_k, &oy_k);
        if (vi_tri.x + ox_k > VN_X_NHANH_CM) {
            float kc = 1e9f;
            s_kn_cho = false;
            (void)duong_chieu_xe(s_bd.duong, s_vn.x, s_vn.y, s_bd.s, duong_chieu_dai_cm(s_bd.duong), &kc);
            if (kc <= DD_NUA_KHOI_CM + VN_NOI_RONG_CM) {
                s_vn_can_tim = true;
                bt_in("# CUBE: it blocks the route (%d cm from it), planning around it\n", (int)lroundf(kc));
            } else {
                bt_in("# CUBE: route is clear (%d cm from it), staying on the route\n", (int)lroundf(kc));
            }
        }
    }
    if (CONG_BAT && s_cong.pha >= CONG_XOAY && s_cong.pha <= CONG_QUA) {
        s_vn_can_tim = false;                          /* cổng tự lái: không tìm đường vì T16 / T17 lệch map */
    }
    if (CONG_BAT && s_cong.pha >= CONG_XOAY && s_cong.pha < CONG_QUA) {
        float ox_c, oy_c, v_c, w_c;
        bool vao_qua = false;
        uint8_t pha_truoc = s_cong.pha;
        goc_san_cm(&ox_c, &oy_c);
        const uint16_t *r_c = cb_tof_khoang_cach();
        bool tu_lai = cong_buoc(&s_cong, &vi_tri, r_c[TOF_CHEO_TRAI] == TOF_NGOAI_TAM ? 0U : r_c[TOF_CHEO_TRAI], ox_c, oy_c, s_w_xoay,
                               BUOC_DT, &v_c, &w_c, &vao_qua);
        if (pha_truoc == CONG_DO && s_cong.pha != CONG_DO) {
            bt_in("# GATE: T16 left face at x %d mm (ToF %u mm, %u readings), gap centre x %d mm, car x %d mm\n",
                  (int)lroundf(s_cong.x16 * 10.0f), (unsigned)r_c[TOF_CHEO_TRAI], (unsigned)s_cong.so_mm,
                  (int)lroundf(s_cong.xc * 10.0f), (int)lroundf((vi_tri.x + ox_c) * 10.0f));
            if (s_cong.sua_x != 0.0f) {
                /* 01/12 (CONG_SUA_VI_TRI): xe đang nhìn xuống (-90 độ), nên dời ngang -sua_x / sin(hướng) = dời x. */
                float sn = sinf(vi_tri.th);
                odo_dich_ngang(sn < -0.5f ? -s_cong.sua_x / sn : s_cong.sua_x);
                vi_tri.x += s_cong.sua_x;
                bt_in("# GATE: T16 read %d mm off the map: car position corrected by %d mm in x, car x now %d mm\n",
                      (int)lroundf(-s_cong.sua_x * 10.0f), (int)lroundf(s_cong.sua_x * 10.0f), (int)lroundf((vi_tri.x + ox_c) * 10.0f));
            }
        }
        if (vao_qua) {
            diem_duong_t d2[2];
            d2[0].x_mm = (int16_t)lroundf(vi_tri.x * 10.0f);
            d2[0].y_mm = (int16_t)lroundf(vi_tri.y * 10.0f);
            d2[1].x_mm = (int16_t)lroundf((s_cong.xc - ox_c) * 10.0f);
            d2[1].y_mm = (int16_t)lroundf((CONG_RA_Y_CM - oy_c) * 10.0f);
            if (lam_muot_dung(&s_tim_lai, d2, 2U, 20U, 8.0f, NULL, 0)) {
                s_bd.duong = &s_tim_lai.duong;
                s_bd.s = 0.0f;
                bt_in("# GATE: driving straight down through the gap at x %d mm\n", (int)lroundf(s_cong.xc * 10.0f));
            } else {
                s_cong.pha = CONG_XONG;
            }
            s_v_lenh = 0.0f;
        }
        if (tu_lai) {
            s_v_lenh = 0.0f;
            s_w_xoay = w_c;
            dk_dat_van_toc(v_c, w_c);
            return;
        }
    }
    if (!chay_duong_lai_mau() && s_vn_can_tim) {
        s_vn_can_tim = false;
        /* 01/12 07:50 (Hưng: "khe còn lọt thì xe vẫn đi qua, nếu vật cản không che hết đường cũ"): còn trên đường chính
         * và phần đường còn lại vẫn cách mặt khối >= VN_GIU_DUONG_LE_CM: không tìm đường mới. */
        float gx_k, gy_k;
        goc_san_cm(&gx_k, &gy_k);
        if (LUAT_4_O) {
            luat_dat_o(&s_vn, gx_k, gy_k);             /* 08:20: khối về đúng tâm ô luật */
        }
        float kx_k = s_vn.x, ky_k = s_vn.y;
        const int o_k = (LUAT_4_O && s_vn.co) ? luat_o_kh(&s_vn, s_vn.x, s_vn.y, gx_k, gy_k, &kx_k, &ky_k) : 0;
        float khe_cu = (VN_GIU_DUONG_LE_CM > 0.0f && s_vn.co && s_bd.duong == &g_duong_chinh)
                           ? vn_khe_duong(s_bd.duong, s_bd.s, kx_k, ky_k) : -1.0f;
        /* 08:20: khối đúng ô luật thì không cần giới hạn xa đường: chỗ khối đã chắc. 08:55: khối ô 4 thì không bao giờ
         * (theo luật nó chắn đường chính; mô phỏng: ước lượng lệch 7 cm thì "còn chừa lối" rồi đâm khối ô 4). */
        if (o_k != 4 && khe_cu >= VN_GIU_DUONG_LE_CM && (khe_cu <= VN_GIU_DUONG_XA_CM || o_k != 0)) {
            bt_in("# RANDOM cube leaves room: route passes %d mm from it, staying on the route\n",
                  (int)lroundf(khe_cu * 10.0f));
        } else if (s_so_lan_tim_lai < DD_SO_LAN_TIM_LAI) {
            /* Dừng bánh rồi mới tìm: A* (tới 10 lần chạy) chiếm vòng lặp chính vài chục - vài trăm ms,
             * trong lúc đó xe không được lái. Không được thì bộ an toàn lo, rồi thử lại khi bỏ cuộc.
             * Thấy khối khi đã sát (khối nằm sát khối cố định thì thấy muộn): lùi ra trước, như nhóm
             * Tuấn (backRange); tìm đường từ chỗ quá gần thì đường vẫn sát. */
            if ((vn_qua_gan(&s_vn, &vi_tri, VN_NOI_CM) || vn_tof_sat(cb_tof_khoang_cach())) && vn_lui_duoc(&vi_tri)) {
                s_vn_lui_den_ms = chip_mili_giay() + VN_LUI_MS;
                s_so_lan_tim_lai++;
                s_v_lenh = 0.0f;
                s_w_xoay = 0.0f;
                s_dang_xoay = false;
                dk_dat_van_toc(0.0f, 0.0f);
                bt_in("# RANDOM cube seen close: backing off before planning\n");
                return;
            } else {
                /* 29/11: A* chỉ ~35 ms trên xe: đổi đường ngay khi đang chạy, không dừng bánh (né mượt hơn). */
                (void)tim_duong_quanh_vat(!VN_TIM_KHI_CHAY);
                s_bam_duong_cuoi_ms = chip_mili_giay();
            }
        }
    }
    if (!chay_duong_lai_mau() && !(s_cong.pha >= CONG_XOAY && s_cong.pha <= CONG_QUA)) {
        /* Định vị lại bằng tường: khi cả hai tia ToF chéo thấy hai tường bên của hành lang thì
         * đẩy nhẹ vị trí odometry về giữa. Mức đẩy phải được giữ, nên ghi ngược vào trạng thái
         * odometry. */
        tia_tof_t tia;
        float w_trai = 0.0f, w_phai = 0.0f;
        dk_lay_toc_do_banh(&w_trai, &w_phai);
        tia.omega_rads = (w_phai - w_trai) / VET_BANH_CM;
        const uint16_t *ds_khoang_cach = cb_tof_khoang_cach();
        tia.d_trai_mm = ds_khoang_cach[TOF_CHEO_TRAI];
        tia.d_phai_mm = ds_khoang_cach[TOF_CHEO_PHAI];
        /* tia chạm mà bản đồ cố định giải thích được là khối, không phải tường hành lang */
        if (tia_tof_cham_khoi_co_dinh(&vi_tri, TOF_CHEO_TRAI, tia.d_trai_mm)) {
            tia.d_trai_mm = TOF_NGOAI_TAM;
        }
        if (tia_tof_cham_khoi_co_dinh(&vi_tri, TOF_CHEO_PHAI, tia.d_phai_mm)) {
            tia.d_phai_mm = TOF_NGOAI_TAM;
        }
        vi_tri_t vi_tri_truoc = vi_tri;
        if (tof_canh_tuong_buoc(&tia, &vi_tri, BUOC_DT)) {
            odo_dich_ngang(-(vi_tri.x - vi_tri_truoc.x) * sinf(vi_tri.th) +
                           (vi_tri.y - vi_tri_truoc.y) * cosf(vi_tri.th));
        }
    }

    /* Tầm nhìn trước tự co giãn theo tốc độ: ngắn ở khúc cua (7,5 cm) để không cắt góc,
     * dài hơn khi chạy nhanh (tới 12 cm) để ổn định trên đoạn thẳng. */
    float v_hien_tai = fabsf(s_v_lenh);
    float nhin_truoc = p->nhin_truoc_min_cm + p->nhin_truoc_kv_s * v_hien_tai;
    if (nhin_truoc > p->nhin_truoc_max_cm) {
        nhin_truoc = p->nhin_truoc_max_cm;
    } else if (nhin_truoc < p->nhin_truoc_min_cm) {
        nhin_truoc = p->nhin_truoc_min_cm;
    }
    bam_duong_cap_nhat(&s_bd, &vi_tri, nhin_truoc, s_v_lenh, &ra);
    const duong_t *duong = s_bd.duong;
    s_telemetry_s_cm = ra.s;
    s_telemetry_lech_cm = ra.lech_ngang;
    if (ra.lech_ngang > s_lech_ngang_max_cm) {
        s_lech_ngang_max_cm = ra.lech_ngang;
    }
    if (chay_duong_lai_mau()) {
        /* Hàng rào thay cho vạch băng dính: xe không nhìn thấy vạch, nhưng biết mình đã đi
         * lệch bao xa so với đường đã lái. */
        const duong_t *tp = lai_mau_duong();
        float tat = ra.lech_ngang;
        float hang_rao = tham_so_xe()->hang_rao_chay_cm;

        if (s_bd.duong != tp) {
            (void)duong_chieu_xe(tp, vi_tri.x, vi_tri.y, 0.0f, duong_chieu_dai_cm(tp), &tat);
            if (s_ne_nhap_lai_cm >= duong_chieu_dai_cm(tp) - 2.0f && hang_rao < 38.0f) {
                hang_rao = 38.0f; /* ponytail: cú đâm qua lối ngoài ở Ô 5 dịch ~31 cm ngang qua làn đích rộng 60 cm */
            }
        }
        if (tat > hang_rao) {
            vao_phuc_hoi("fence");
            return;
        }
    }

#if LM_KE_HOACH
    if (ra.xong && chay_duong_lai_mau() && s_bd.duong != lai_mau_duong() && !s_kh_toi_dich) {
        s_bd.duong = lai_mau_duong();     /* hết đường kế hoạch trước đích: tìm lại ngay */
        s_bd.s = s_kh_s > 0.0f ? s_kh_s : 0.0f;
        s_kh_ms = 0U;
        s_kh_co = false;
        return;
    }
#endif
    if (!LM_KE_HOACH && ra.xong && chay_duong_lai_mau() && s_bd.duong != lai_mau_duong()) {
        s_bd.duong = lai_mau_duong();
        s_bd.s = s_ne_nhap_lai_cm;
        bt_in("# DETOUR done, back on the taught path at %d cm\n", (int)s_bd.s);
        if (s_bd.s >= duong_chieu_dai_cm(lai_mau_duong()) - 2.0f) {
            ra.xong = true; /* Ô 5 detour punches directly across the finish line */
        } else {
            return;
        }
    }
    if (ra.xong && chay_duong_lai_mau() && KH_QUA_DICH_CM > 0.0f && !s_qua_dich) {
        const duong_t *tp_cuoi = lai_mau_duong();
        s_qua_dich = true;
        s_qua_x = vi_tri.x;
        s_qua_y = vi_tri.y;
        s_qua_h = duong_huong_tai(tp_cuoi, duong_chieu_dai_cm(tp_cuoi));
        bt_in("# END of the taught path, driving %d cm further to clear the finish line\n", (int)KH_QUA_DICH_CM);
        return;
    }
    bool toi_gan_cong = false;
    if (CONG_BAT && s_cong.pha == CONG_TOI && ra.quang_con_lai < CONG_TOI_CON_CM) {
        /* 01/12 (mô phỏng: đặt lệch 4 cm, khối (125, 35)): xe vượt điểm đứng ~7 cm, góc lệch dao động quanh VN_XOAY_RAD,
         * đứng xoay qua lại mãi không tới. Gần điểm đứng và gần cuối đường rồi thì coi như đã tới. */
        float ox_g, oy_g;
        goc_san_cm(&ox_g, &oy_g);
        toi_gan_cong = hypotf(vi_tri.x + ox_g - CONG_X_CM, vi_tri.y + oy_g - CONG_Y_CM) < CONG_TOI_GAN_CM;
    }
    if (CONG_BAT && s_cong.pha == CONG_TOI && (ra.xong || toi_gan_cong)) {
        /* 01/12: tới điểm đứng phía trên khe T17-T16 (không phải về đích): dừng, xoay thẳng xuống */
        cong_bat_dau_xoay(&s_cong);
        s_v_lenh = 0.0f;
        s_w_xoay = 0.0f;
        dk_dat_van_toc(0.0f, 0.0f);
        bt_in("# GATE: at the stand point, turning to face down\n");
        return;
    }
    if (ra.xong) {
        ket_thuc_luot(&vi_tri);
        return;
    }
    if (VN_BAT && !chay_duong_lai_mau()) {
        /* Luật: cả xe qua vạch đích (mép dưới cột phải, y sân = 0) là về đích, dù đường vòng A*
         * chưa hết (mô phỏng 28/11: qua vạch rồi bộ bám còn quặt ở cuối đường). */
        float ox, oy;
        goc_san_cm(&ox, &oy);
        float duoi_y = vi_tri.y + oy - XE_DUOI_CM * sinf(vi_tri.th);
        if (vi_tri.x + ox > 115.0f && duoi_y < -VN_VE_DICH_CM && sinf(vi_tri.th) < -0.5f) {
            ket_thuc_luot(&vi_tri);
            return;
        }
    }

    /* Bảo vệ vạch tắt khi mũi xe được phép đi qua vạch xuất phát và vạch đích; mọi chỗ
     * khác hễ có vạch dưới mắt là chạm biên. Lưu ý đường vòng A* đặt lại ra.s = 0 giữa sân
     * nên chỉ tắt vạch xuất phát trên đường chính hoặc đường dạy. */
#if BAT_BAO_VE_VACH
    {
        float ox_l, oy_l;
        goc_san_cm(&ox_l, &oy_l);
        bool qua_vach_xp = (s_bd.duong == &s_tim_lai.duong) || (ra.s > VACH_TAT_BAT_DAU_CM);
        bool truoc_vach_dich = chay_duong_lai_mau()
                                   ? (ra.quang_con_lai > VACH_TAT_KET_THUC_CM)
                                   : (vi_tri.x + ox_l < 115.0f || vi_tri.y + oy_l > 10.0f);
        /* Chỉ khi mắt vạch đã học được nền thật: ngưỡng mặc định có thể phanh bậy cả lượt. */
        an_toan_bat(mat_vach_da_hieu_chuan() && qua_vach_xp && truoc_vach_dich,
                    chay_duong_lai_mau() || ra.quang_con_lai > 10.0f);
    }
#else
    /* Đường lái mẫu có thể kết thúc ở bất kỳ đâu, kể cả ngay trước một vật: lượt né đầu
     * tiên đã chạy tới sát cái ấm đun nước trong lúc bộ an toàn tắt ở 10 cm cuối. */
    an_toan_bat(false, chay_duong_lai_mau() || ra.quang_con_lai > 10.0f);
#endif

    if (an_toan_dang_giu_banh()) {
        /* Bộ an toàn đang giữ bánh; sau đó tăng tốc lại từ đứng yên. */
        s_v_lenh = 0.0f;
        s_w_xoay = 0.0f;
        s_dang_xoay = false;
        dk_dat_van_toc(0.0f, 0.0f);
        return;
    }

    float v_tran = p->toc_do_chay_cms;
    if (VN_BAT && !chay_duong_lai_mau()) {
        float ox_v, oy_v;
        goc_san_cm(&ox_v, &oy_v);
        /* Lượt 1 (ghi mẫu) sân trống không có khối ngẫu nhiên: giữ tốc độ nhanh trọn cả sân. */
        v_tran = vn_toc_do_vung(v_tran, s_bd.duong == &g_duong_chinh, s_ghi_mau ? 0.0f : (vi_tri.x + ox_v));
        if (s_ghi_mau && s_bd.duong == &g_duong_chinh) {
            v_tran = LUOT1_V_CMS;                      /* 01/12 thi: Lượt 1 nhanh, không theo CRUISE */
        }
        if (LUOT2_NHANH && !s_ghi_mau && s_bd.duong == &g_duong_chinh) {
            /* 03/12: Lượt 2 nhanh như Lượt 1; vào cột phải chậm lại tới khi qua ô 4 (kịp thấy khối và rẽ) */
            v_tran = LUOT1_V_CMS;
            if (s_vn.o4 == 0 && vi_tri.x + ox_v >= VN_X_NHANH_CM && vi_tri.y + oy_v > LUOT2_DO_Y_CM && v_tran > LUOT2_V_DO_CMS) {
                v_tran = LUOT2_V_DO_CMS;
            }
        }
        /* 29/11: xe đặt lệch xa đường (quét xuất phát đã tìm ra): nhập vào đường chính chậm.
         * Dùng góc lệch tiếp tuyến đường thay vì góc điểm nhìn trước ra.sai_huong (nếu không xe đặt
         * chuẩn vẫn bị kéo về 12 cm/s ngay giữa khúc cua đầu s = 26..58 cm). */
        float lech_huong_duong = fabsf(quy_ve_pi(vi_tri.th - duong_huong_tai(duong, ra.s)));
        if (s_bd.duong == &g_duong_chinh && ra.s < SK_DAU_CM &&
            (ra.lech_ngang > XQ_NHAP_LECH_CM || lech_huong_duong > XQ_NHAP_GOC_RAD) &&
            v_tran > XQ_NHAP_V_CMS) {
            v_tran = XQ_NHAP_V_CMS;
        }
        /* 01/12: qua chữ S đầu đường chậm (khe chéo 18 cm, xe thật hay kẹt ở 30 cm/s); bị chặn ở vùng khối cố định
         * thì thử lại chậm qua chỗ đó. */
        if (s_bd.duong == &g_duong_chinh && ra.s < XP_CHAM_S_CM && v_tran > XP_CHAM_V_CMS) {
            v_tran = XP_CHAM_V_CMS;
        }
        if (s_bd.duong == &g_duong_chinh && ra.s < s_khoi_cham_den_s && v_tran > KHOI_CHAM_V_CMS) {
            v_tran = KHOI_CHAM_V_CMS;
        }
    }
    if (LM_KE_HOACH && chay_duong_lai_mau() && s_bd.duong != lai_mau_duong()) {
        float v_ne = s_kh_ra.bo_gia_dinh ? KH_V_NOI_CMS : KH_V_NE_CMS;   /* né vật: chậm lại */
        v_tran = v_tran < v_ne ? v_tran : v_ne;
    }
    if (VN_BAT && !chay_duong_lai_mau() && s_bd.duong == &s_tim_lai.duong) {
        v_tran = LUOT2_NHANH ? LUOT2_V_VONG_CMS : (v_tran < VN_V_CMS ? v_tran : VN_V_CMS);   /* đường vòng A* quanh khối ngẫu nhiên */
    }
    /* 01/12 06:40: né xong khối ngẫu nhiên, đang xuống đích (không phải lúc luồn qua khe): phóng (VN_PHONG_*). */
    if (VN_PHONG_BAT && VN_BAT && !chay_duong_lai_mau() && s_bd.duong == &s_tim_lai.duong && s_vn.co &&
        s_cong.pha != CONG_TOI && s_cong.pha != CONG_QUA && sinf(vi_tri.th) < VN_PHONG_SIN && vi_tri.y < s_vn.y - VN_PHONG_QUA_CM) {
        if (!s_da_phong) {
            s_da_phong = true;
            bt_in("# SPRINT: past the random cube, heading for the finish\n");
        }
        float v_phong = p->toc_do_chay_cms * VN_HE_SO_NHANH;
        v_phong = LUOT2_NHANH ? LUOT2_V_PHONG_CMS : (v_phong < VN_PHONG_V_CMS ? v_phong : VN_PHONG_V_CMS);
        v_tran = v_tran > v_phong ? v_tran : v_phong;
    }
    if (CONG_BAT && s_cong.pha == CONG_QUA) {
        v_tran = v_tran < CONG_V_CMS ? v_tran : CONG_V_CMS;          /* 01/12: qua khe T17-T16 chậm */
    }
    bool trong_lan = false, trong_khe = false;
    if (CONG_BAT && CONG_LIEN && s_cong.pha == CONG_LAN) {
        float ox_l, oy_l;
        goc_san_cm(&ox_l, &oy_l);
        if (hypotf(vi_tri.x + ox_l - CONG_LAN_VAO_X_CM, vi_tri.y + oy_l - CONG_LAN_TREN_Y_CM) < CONG_GOC_GAN_CM &&
            v_tran > (LUOT2_NHANH ? LUOT2_V_LAN_CMS : CONG_GOC_V_CMS)) {
            v_tran = LUOT2_NHANH ? LUOT2_V_LAN_CMS : CONG_GOC_V_CMS;   /* 10:30: góc vào làn sát mép phải */
        }
        trong_lan = cong_trong_lan(&vi_tri, ox_l, oy_l);
        trong_khe = trong_lan && vi_tri.y + oy_l < CONG_LAN_TOF_Y_CM;   /* 07:55: đã vào khe */
        const float v_khe = LUOT2_NHANH ? LUOT2_V_KHE_CMS : CONG_KHE_V_CMS, v_lan = LUOT2_NHANH ? LUOT2_V_LAN_CMS : CONG_LAN_V_CMS;
        if (trong_lan && vi_tri.y + oy_l > CONG_KHE_Y0_CM && vi_tri.y + oy_l < CONG_KHE_Y1_CM && v_tran > v_khe) {
            v_tran = v_khe;                                          /* 10:50: ngay trên khe */
        }
        if (trong_lan && v_tran > v_lan) {
            v_tran = v_lan;                                          /* 01/12 06:50: trong làn qua khe */
        }
        if (trong_lan) {
            /* 01/12 07:10 (ý keepLane của nhóm Tuấn): một ToF chéo thấy mặt khối gần, bên kia không: xe nằm gần phía đó
             * hơn xe tưởng, dời x xe tưởng về phía đó (bám đường sẽ kéo xe ra giữa). */
            const uint16_t *r_l = cb_tof_khoang_cach();
            bool gan_trai = r_l[TOF_CHEO_TRAI] >= TOF_RAC_MM && r_l[TOF_CHEO_TRAI] < CONG_LAN_GIU_MM;
            bool gan_phai = r_l[TOF_CHEO_PHAI] >= TOF_RAC_MM && r_l[TOF_CHEO_PHAI] < CONG_LAN_GIU_MM;
            if (gan_trai != gan_phai) {
                /* xe nhìn xuống: bên trái xe là phía đông (+x), bên phải là phía tây */
                float d = gan_trai ? CONG_LAN_GIU_BUOC_CM : -CONG_LAN_GIU_BUOC_CM;
                if (fabsf(s_lan_giu_tong + d) <= CONG_LAN_GIU_TOI_DA_CM) {
                    s_lan_giu_tong += d;
                    odo_dich_x(d, vi_tri.th);
                }
            }
        }
    }
    float lech_lan = 0.0f;
    bool lan_thay = trong_khe && cong_qua_lech(cb_tof_khoang_cach(), &lech_lan);
    if (LM_KE_HOACH && chay_duong_lai_mau() && (kh_dang_gan_vat(cb_tof_khoang_cach()) || s_kh_s < s_kh_mu_den_s)) {
        v_tran = v_tran < KH_V_GAN_CMS ? v_tran : KH_V_GAN_CMS;   /* gần vật: chậm, kịp thấy và tìm đường */
    }
    const bool luot1 = (s_ghi_mau && s_bd.duong == &g_duong_chinh) || (LUOT2_NHANH && !s_ghi_mau);   /* 01/12 thi: bộ thông số Lượt 1; 03/12: cả Lượt 2 */
    const float a_tang = luot1 ? LUOT1_TANG_CMS2 : p->gia_toc_tang_cms2, a_giam = luot1 ? LUOT1_GIAM_CMS2 : p->gia_toc_giam_cms2;
    const float a_ngang = luot1 ? LUOT1_NGANG_CMS2 : p->gia_toc_ngang_cms2, w_max = luot1 ? LUOT1_OMEGA_RADS : p->omega_toi_da_rads;
    float v_muc_tieu = ho_so_toc_do_gioi_han(duong, ra.s, v_tran, a_giam, a_ngang);
    s_v_lenh = ho_so_toc_do_tang_dan(s_v_lenh, v_muc_tieu, a_tang, a_giam, BUOC_DT);

    float v = s_v_lenh, w;
    float nguong_xoay = (VN_BAT && !chay_duong_lai_mau() && s_bd.duong == &s_tim_lai.duong) ? VN_XOAY_RAD : XOAY_SAI_HUONG_RAD;
    /* Trễ đóng/mở xoay tại chỗ (Thế 30/11): tránh chu kỳ dừng-nhích trên cung A* khi tầm nhìn trước co giãn theo tốc độ. */
    if (!s_dang_xoay && fabsf(ra.sai_huong) > nguong_xoay) {
        s_dang_xoay = true;
    } else if (s_dang_xoay && fabsf(ra.sai_huong) < 0.25f) {
        s_dang_xoay = false;
    }
    if (CONG_BAT && CONG_LUON_BAT && (s_cong.pha == CONG_QUA || lan_thay)) {
        /* 01/12 06:20: qua khe T17-T16: căn giữa bằng hai ToF chéo, không theo x của odometry. 07:10: trong làn chỉ khi
         * ToF thấy mặt khối gần; không thấy thì bám đường theo vị trí (đã sửa bằng CONG_LAN_GIU / CONG_LAN_SUA). */
        w = cong_qua_w(&vi_tri, cb_tof_khoang_cach());
    } else if (s_dang_xoay) {
        /* Mũi xe chĩa lệch xa khỏi đường (ví dụ sau khi chạy tiếp): xoay tại chỗ. */
        v = s_v_lenh = 0.0f;
        w = xoay_em(s_w_xoay, ra.sai_huong, BUOC_DT);   /* 29/11: tăng dần, theo độ lệch (hết rít bánh) */
    } else if (!(ra.do_cong == ra.do_cong) || fabsf(ra.do_cong) < 1e-4f) {
        /* Độ cong không hữu hạn hoặc suy biến: chạy thẳng thay vì chia cho nó. */
        w = 0.0f;
    } else {
        w = v * ra.do_cong;
        if (fabsf(w) > w_max) {
            w = w > 0.0f ? w_max : -w_max;
            /* Không ghi đè bộ tích phân tăng tốc: hồ sơ tốc độ giữ quyền với s_v_lenh. Thay vào đó
             * co tốc độ ra lệnh lại. */
            v = w / ra.do_cong;
        }
    }
    s_w_xoay = w;
    dk_dat_van_toc(v, w);
}

/* Trạng thái RECOVERY: dừng an toàn, chờ đặt lại xe rồi chạy tiếp. */
static void buoc_phuc_hoi(void)
{
    /* Sau 1 s phanh đã xong việc: cho driver ngủ (kéo nSLEEP xuống). */
    if (s_trang_thai_ms == 1000U) {       /* một lần: lệnh $TEST,MOTOR trên bàn có thể đánh thức nó lại */
        dong_co_bat(false);
    }
    if (s_cho_nha) {
        if (!nut_dang_bam(NUT_CHAY) && !nut_dang_bam(NUT_CHE_DO)) {
            s_cho_nha = false;
            nut_xoa_su_kien();
        }
        return;
    }
    if (nut_bam_ngan(NUT_CHE_DO) && !chay_duong_lai_mau()) {
        s_moc = (uint8_t)((s_moc + 1U) % g_so_moc_duong);
        led_dem_mot_lan((uint8_t)(s_moc + 1U));   /* sau đó tiếp tục nháy báo lỗi */
        in_dong_phan(s_moc);
    }
    /* Giữ SW3: chạy tiếp từ vạch chia phần đã chọn (SW4/START đã hỏng). */
    if (nut_bam_ngan(NUT_CHAY) || nut_giu_lau(NUT_CHE_DO)) {
        (void)bat_dau_chay(true, s_moc, "SW3");
    }
}

/* Trạng thái FINISHED: đã về đích, đứng yên. */
static void buoc_ve_dich(void)
{
    if (s_trang_thai_ms >= 1000U) {
        dk_dat_che_do(DK_THA_TROI);
    }
    if (nut_bam_ngan(NUT_CHE_DO)) {
        vao_san_sang();
    }
}

/* Trạng thái MANUAL: lái tay bằng tay cầm (Lượt 1), ghi đường lái mẫu. */
static void buoc_lai_tay(void)
{
    uint32_t bay_gio = chip_mili_giay();

    if (cat_pin()) {
        return;
    }
    if (lai_mau_dang_dung()) {
        vi_tri_t vi_tri;

        const uint16_t *ds_khoang_cach = cb_tof_khoang_cach();

        odo_lay(&vi_tri);
        lai_mau_dat_tof(ds_khoang_cach[TOF_CHEO_TRAI], ds_khoang_cach[TOF_CHEO_PHAI], ds_khoang_cach[TOF_TRUOC_TRAI], ds_khoang_cach[TOF_TRUOC_PHAI]);
        lai_mau_nap_diem(vi_tri.x, vi_tri.y);
    }

    /* Bấm ngắn hay giữ SW3/PB5 đều về SẴN SÀNG: giữ nút không được trông như xe chết, và
     * lượt chạy bắt đầu từ SẴN SÀNG vì độ lệch gyro được học ở đó. Bỏ qua các lần bấm
     * trong khoảng chuyển trạng thái (< 300 ms) */
    if (s_trang_thai_ms < 300U) {
        (void)nut_bam_ngan(NUT_CHAY);
        (void)nut_bam_ngan(NUT_CHE_DO);
    } else if (nut_bam_ngan(NUT_CHAY) || nut_bam_ngan(NUT_CHE_DO) || nut_giu_lau(NUT_CHE_DO)) {
        roi_lai_tay();
        return;
    }
    if (LAI_TAY_HET_GIO_MS != 0U && s_lai_tay_dang_di && bay_gio - s_lai_tay_lenh_ms > LAI_TAY_HET_GIO_MS) {
        dk_dat_van_toc(0.0f, 0.0f);     /* mất kết nối: dừng */
        s_lai_tay_dang_di = false;
    }
}

static void lenh_lai_tay_hub(char c)
{
    const tham_so_t *p = tham_so_xe();
    float toc_do = p->lai_tay_toc_do_cms * (float)s_lai_tay_so / 5.0f;
    float re = p->lai_tay_quay_rads;
    float v = 0.0f, w = 0.0f;

    if (c >= 'a' && c <= 'z') {
        c = (char)(c - 'a' + 'A');
    }
    if (c >= '1' && c <= '9') {
        s_lai_tay_so = (uint8_t)(c - '0');
        return;
    }
    switch (c) {
    case 'W': v = toc_do; break;
    case 'S': v = -toc_do; break;
    case 'A': w = re; break;
    case 'D': w = -re; break;
    case 'Q': v = toc_do; w = re * 0.6f; break;
    case 'E': v = toc_do; w = -re * 0.6f; break;
    case 'Z': v = -toc_do; w = re * 0.6f; break;
    case 'C': v = -toc_do; w = -re * 0.6f; break;
    case ' ': break;                             /* phanh / dừng */
    case 'M': roi_lai_tay(); return;             /* lệnh từ xa về SẴN SÀNG */
    case 'X': {
        uint32_t t = chip_mili_giay() - s_lai_tay_t0_ms;
        bt_in("# MAPPING DONE t=%lu.%lus\n", UL(t / 1000U), UL(t % 1000U / 100U));
        break;
    }
    default:
        return;                                  /* bỏ qua CR/LF và nhiễu */
    }
    s_lai_tay_lenh_ms = chip_mili_giay();
    s_lai_tay_dang_di = (v != 0.0f || w != 0.0f);
    dk_dat_van_toc(v, w);
}

/* In toàn bộ trạng thái xe (lệnh $STAT). */
static void in_trang_thai(void)
{
    const uint16_t *d = cb_tof_khoang_cach();

    bt_in("# state=%d vbat=%dmV imu=%d gyro_ready=%d tof_mask=0x%X d=%u,%u,%u,%u line=%u,%u thr=%u i2c_err=%lu hse=%d "
                "tlm=%lu bench=%d nav=%uB\n",
                (int)s_trang_thai, (int)lroundf(cb_pin() * 1000.0f), cb_imu_ok(), cb_gyro_san_sang(),
                cb_tof_mat_na_co(), d[0], d[1], d[2], d[3], mat_vach_tho(VACH_TRAI), mat_vach_tho(VACH_PHAI),
                mat_vach_nguong(), UL(chip_i2c_so_loi()), chip_dung_thach_anh(),
                UL(s_telemetry_chu_ky_ms ? 1000U / s_telemetry_chu_ky_ms : 0U), CHE_DO_BAN_THU,
                luoi_so_byte_ram());
}

/* Mẫu ToF tới đây từ vòng lặp chính, mỗi lần một cảm biến. */
/* Mỗi số đo ToF mới: kiểm tra vật lạ, báo lớp an toàn, phát hiện khối ngẫu nhiên. */
static void khi_co_mau_tof(uint8_t cam_bien, uint16_t khoang_cach_mm)
{
    vi_tri_t vi_tri;

    if (s_cal_tof_k == (int8_t)cam_bien && khoang_cach_mm < 2000U) {
        const tham_so_t *ts = tham_so_xe();
        const float bu[4] = { ts->tof_bu0, ts->tof_bu1, ts->tof_bu2, ts->tof_bu3 };
        s_cal_tof_tong += (float)khoang_cach_mm - bu[cam_bien];      /* số đo chưa cộng sai số */
        if (++s_cal_tof_dem >= CAL_TOF_SO_MAU) {
            static const char *const k_ten_bu[4] = { "TOF_BU0", "TOF_BU1", "TOF_BU2", "TOF_BU3" };
            float tho = s_cal_tof_tong / (float)s_cal_tof_dem, bu_moi = s_cal_tof_mm - tho;
            if (tham_so_dat(k_ten_bu[cam_bien], bu_moi)) {
                lenh_chu_gui("ACK,CAL,TOF,%u,%d,%d", (unsigned)cam_bien, (int)lroundf(tho), (int)lroundf(bu_moi));
            } else {
                lenh_chu_gui("NAK,CAL,TOF,RANGE,%u,%d", (unsigned)cam_bien, (int)lroundf(bu_moi));
            }
            s_cal_tof_k = -1;
        }
    }

    if (s_trang_thai == TT_CHAY && s_quet_pha != QUET_XONG) {
        /* 29/11: đang quét xuất phát: chỉ ghi số đo kèm góc gyro (quet_buoc). */
        if ((s_quet_pha == QUET_TRAI || s_quet_pha == QUET_PHAI) && s_quet_n < XQ_SO_MAU_TOI_DA && cam_bien < SO_TOF) {
            float wt = 0.0f, wp = 0.0f;
            odo_lay(&vi_tri);
            dk_lay_toc_do_banh(&wt, &wp);
            /* Số đo tới tay trễ chừng XQ_TRE_MS so với lúc đo (xe đang xoay): lấy góc lúc đo. */
            float phi = atan2f(sinf(vi_tri.th - s_quet_dau.th), cosf(vi_tri.th - s_quet_dau.th)) -
                        (wp - wt) / VET_BANH_CM * (0.001f * (float)XQ_TRE_MS);
            s_quet_mau[s_quet_n].goc_mrad = (int16_t)lroundf(phi * 1000.0f);
            s_quet_mau[s_quet_n].cam_bien = cam_bien;
            s_quet_mau[s_quet_n].mm = khoang_cach_mm;
            s_quet_n++;
        }
        return;
    }
    if (s_trang_thai == TT_CHAY) {
        /* Bản đồ đã biết, nên một tia ở gần mà không khối cố định nào giải thích được là khối
         * ngẫu nhiên (hoặc xe đã lạc): để bộ an toàn dừng xe, và nạp điểm chạm đó vào lưới tìm
         * đường để A* đi vòng qua. Khi đang đi theo đường vòng tính sẵn thì đường đó né đúng
         * khối này, nên các tia chạm vào nó là chuyện dự kiến và không được chốt bộ an toàn. */
        odo_lay(&vi_tri);
        bool lai_mau = chay_duong_lai_mau();
        bool tren_duong_chinh = s_bd.duong == &g_duong_chinh;
        if (!lai_mau && s_ghi_mau && tren_duong_chinh) {
            mau_tof_ghi(&s_mau_moi, s_bd.s, cam_bien, khoang_cach_mm);
        }
        /* Có mẫu Lượt 1 ở chỗ này và số đo không ngắn hơn mẫu bao nhiêu: vật cũ, không phải vật lạ. */
        uint16_t r_mau = (!lai_mau && tren_duong_chinh && s_mau.co) ? mau_tof_lay(&s_mau, s_bd.s, cam_bien) : 0U;
        bool giong_mau = r_mau != 0U && khoang_cach_mm + (uint16_t)(VN_MAU_GIONG_CM * 10.0f) >= r_mau;
        /* Lượt 1 (đang ghi mẫu) theo luật chưa có khối ngẫu nhiên: chỉ né 17 khối của map, không tìm khối ngẫu
         * nhiên (khỏi đi vòng vì khối ảo, để lượt này đi trọn đường chính và lưu được mẫu). */
        if (!lai_mau && VN_BAT && !s_ghi_mau) {
            float gx, gy;
            goc_san_cm(&gx, &gy);
            int8_t o4_truoc = s_vn.o4;
            if (LUOT2_NHANH && LUAT_4_O && luat_o4_nap(&s_vn, &vi_tri, cam_bien, khoang_cach_mm, gx, gy)) {
                s_vn_can_tim = true;                   /* 03/12: dò riêng ô 4 */
                bt_in("# CELL 4: cube there (ToF %u, %u mm), the other one is in cell 1 or 2: going around\n", (unsigned)cam_bien,
                      (unsigned)khoang_cach_mm);
            } else if (LUOT2_NHANH && o4_truoc == 0 && s_vn.o4 < 0) {
                bt_in("# CELL 4: empty, full speed\n");
            }
            if (vn_nap(&s_vn, &vi_tri, cam_bien, khoang_cach_mm, gx, gy, s_bd.duong, s_bd.s, tren_duong_chinh ? &s_mau : NULL)) {
                s_vn_can_tim = true;
                bt_in("# RANDOM cube at arena (%d, %d) cm (%u readings): looking for a way around\n",
                      (int)lroundf(s_vn.x + gx), (int)lroundf(s_vn.y + gy), (unsigned)s_vn.n);
            }
        }
        /* Đường dạy (NE_SOM_TU_XA = 0): vật lạ ở 11 cm không làm xe dừng nữa; cú né khi tới
         * gần (lm_phat_hien_gan) lo việc đó, phanh cứng ToF vẫn còn ở LM_TRUOC_DUNG_MM. */
        /* 29/11: vùng chỉ có khối cố định: vật "lạ" ở đây chỉ là khối cố định khi xe đang lệch, không dừng vì nó
         * (xe thật dừng, lùi, tiến lặp lại); phanh cứng khi ToF sát vẫn còn. */
        bool chi_khoi = !lai_mau && VN_BAT && vung_khoi_co_dinh(&vi_tri);
        float gx_s, gy_s;
        goc_san_cm(&gx_s, &gy_s);
        /* 30/11 (xe thật, sân trường): vật ở ngoài vạch đích (người, đồ) làm xe dừng ở 11 cm, chưa qua vạch, rồi
         * RECOVERY: ngoài sân không phải vật lạ (phanh cứng khi sát vẫn còn). */
        bool ngoai_vach = !lai_mau && tia_tof_ngoai_vach(&vi_tri, cam_bien, khoang_cach_mm, gy_s);
        /* 01/12: cổng T17-T16: lúc tự lái qua khe (và lúc sắp tới điểm đứng) T16 / T17 lệch map không phải vật lạ;
         * phanh cứng khi ToF sát (TOF_DUNG_MM) vẫn còn. */
        bool cong_tu = s_cong.pha >= CONG_XOAY && s_cong.pha <= CONG_QUA;
        bool gan_cong = s_cong.pha == CONG_TOI && hypotf(vi_tri.x + gx_s - CONG_X_CM, vi_tri.y + gy_s - CONG_Y_CM) < 12.0f;
        /* 01/12: điểm chạm ngoài vùng các ô đỏ (khối ngẫu nhiên không thể ở đó): không dừng mềm vì vật lạ (phanh cứng còn).
         * Trong vùng thì giữ, cả khi đã chốt khối: chốt sai chỗ thì đây là cái phanh trước khối thật (mô phỏng: bỏ cả
         * trong vùng thì có ca chạm). */
        float hx_v, hy_v;
        tia_tof_cham(&vi_tri, cam_bien, khoang_cach_mm, &hx_v, &hy_v);
        bool ngoai_vn = VN_BAT && !lai_mau && !vn_trong_vung(hx_v + gx_s, hy_v + gy_s);
        bool vat_la = khoang_cach_mm < TOF_VAT_LA_DUNG_MM && !cong_tu && !gan_cong && !ngoai_vn &&
                       (lai_mau ? (NE_SOM_TU_XA && lm_bi_chan(&vi_tri, cam_bien, khoang_cach_mm))
                               : !tia_tof_cham_khoi_co_dinh(&vi_tri, cam_bien, khoang_cach_mm) && !vong_giai_thich(&vi_tri, cam_bien, khoang_cach_mm) &&
                                 !vn_giai_thich(&s_vn, &vi_tri, cam_bien, khoang_cach_mm) && !giong_mau && !s_ghi_mau && !chi_khoi && !ngoai_vach);
        if (!lai_mau && VN_BAT && !s_ghi_mau && !cong_tu && s_bd.duong == &s_tim_lai.duong) {
            float sx, sy;
            if (vn_som_vat_tren_duong(&s_vn, &vi_tri, cam_bien, khoang_cach_mm, s_bd.duong, s_bd.s, gy_s, &sx, &sy)) {
                s_vn_can_tim = true;               /* tìm đường lại ngay khi đang chạy (khối trong s_vn.cu_*) */
                bt_in("# OBSTACLE ahead at arena (%d, %d) cm (ToF %u, %u mm): planning around it while moving\n",
                      (int)lroundf(sx + gx_s), (int)lroundf(sy + gy_s), (unsigned)cam_bien, (unsigned)khoang_cach_mm);
            }
        }
        /* !s_ghi_mau: lượt 1 không có vật lạ theo luật; xe thật 29/11 dừng vì khối cố định (95, 65), (145, 45)
         * hơi lệch map. Còn phanh cứng khi ToF sát (TOF_DUNG_MM) như mọi lượt. */
        an_toan_tof_vat_la(cam_bien, vat_la);
        if (lai_mau && LM_KE_HOACH) {
            static const uint8_t k_anh_lm[SO_TOF] = { 0U, LAI_MAU_TOF_TRUOC_TRAI, LAI_MAU_TOF_TRUOC_PHAI, 1U };
            /* Số đo khớp lúc lái Lượt 1 (cùng chỗ, cùng khoảng cách) là vật cũ: vẫn ghi (28/11) nhưng
             * không đánh dấu mới. Trên vệt Lượt 1 kế hoạch bỏ qua vật cũ (không lấp kín đường như
             * 23/11); đi vòng thì phải tránh cả chúng. */
            /* 28/11: phân loại theo VỊ TRÍ trên bản đồ Lượt 1 (kh_vat_moi): chịu được xe đặt lệch /
             * nghiêng vài cm. So từng số đo với Lượt 1 cùng chỗ (cách cũ) nhận nhầm khối cũ thành vật
             * mới khi xe lệch (xe thật: 48 ô "vật mới" khi không đặt vật nào). */
            /* Vật mới chỉ khi CẢ HAI cách cùng nói mới: theo vị trí trên bản đồ Lượt 1 (chịu được đặt
             * lệch) và số đo khác Lượt 1 cùng chỗ (chịu được nón ToF bắt mép khối cạnh lối, điều làm
             * xe thật 28/11 tưởng có vật mới trên lối ngay từ 3-41 cm rồi đi vòng 12 cm, lẹm khối cũ). */
            bool moi = (lai_mau_vat_la_phia_truoc(k_anh_lm[cam_bien], s_kh_s, khoang_cach_mm) &&
                        (!s_kh.co_lan1 || kh_vat_moi(&s_kh, &vi_tri, cam_bien, khoang_cach_mm, s_kh_s))) ||
                       (kh_tren_lan_than(&s_kh, &vi_tri, cam_bien, khoang_cach_mm, s_kh_s) &&
                        lai_mau_khac_lan1(k_anh_lm[cam_bien], s_kh_s, khoang_cach_mm, KH_LAN_THAN_GIONG_MM)) ||
                       (khoang_cach_mm < KH_SAT_HON_MM &&
                        lai_mau_gan_hon_lan1(k_anh_lm[cam_bien], s_kh_s, khoang_cach_mm, KH_SAT_HON_LAN1_MM));
            /* Chỉ chỉnh vị trí bằng số đo của vật cũ. Số đo của vật mới (khác Lượt 1) mà dùng để chỉnh
             * thì xe tưởng mình lệch: vật mới bên trái làm xe dời sang phải, vào khối cũ bên phải (xe
             * thật 28/11: tof_fix 24 mm, lẹm khối cũ bên phải; fwd_fix -28 mm, dừng sai chỗ). */
            if (!moi) {
                lm_sua_tof(&vi_tri, cam_bien, khoang_cach_mm);
            }
            kh_nap_tof(&s_kh, &vi_tri, cam_bien, khoang_cach_mm, s_kh_s, moi);
        } else if (lai_mau) {
            lm_sua_tof(&vi_tri, cam_bien, khoang_cach_mm);
            if (NE_SOM_TU_XA) {
                lm_phat_hien_som(&vi_tri, cam_bien, khoang_cach_mm);
            } else {
                lm_phat_hien_gan(&vi_tri, cam_bien, khoang_cach_mm);
            }
        }
        if (vat_la && !lai_mau) {
            float hx, hy, ox, oy;

            tia_tof_cham(&vi_tri, cam_bien, khoang_cach_mm, &hx, &hy);
            goc_san_cm(&ox, &oy);
            luoi_danh_dau_tof_cm(hx + ox, hy + oy);
        }
        vong_phat_hien(cam_bien, khoang_cach_mm, &vi_tri);
        /* 28/11: chạy theo map: tự chỉnh vị trí bằng ToF chạm khối cố định đã biết toạ độ (đặt
         * lệch, trượt bánh, gyro trôi). Bỏ số đo quanh 4 vị trí bốc thăm (khối ngẫu nhiên không có
         * trong mô hình, vị trí 4 lại sát một khối cố định). */
        float ox_s, oy_s;                                  /* Thế 30/11: bỏ số đo ToF lúc đang gom / nghi vật lạ ở cột phải */
        goc_san_cm(&ox_s, &oy_s);
        const bool tranh_vn = !s_ghi_mau && (vi_tri.x + ox_s >= VN_VUNG_X0_CM) && (vat_la || s_vn.dang_gom);
        if (!lai_mau && SK_HE_SO > 0.0f && !cong_tu && !tranh_vn && !gan_vi_tri_boc_tham(&vi_tri, cam_bien, khoang_cach_mm) &&
            !vn_giai_thich(&s_vn, &vi_tri, cam_bien, khoang_cach_mm)) {
            float dn, dd;
            /* 29/11: đoạn đầu đường chính (xe tự học chỗ đặt lệch) và vùng chỉ có khối cố định: cổng rộng, bước lớn;
             * đang đứng vì bị chặn thì bước lớn hơn nữa (số đo đứng yên: sửa nhanh rồi đi tiếp, không lùi tiến mãi). */
            bool rong_goc = (s_bd.duong == &g_duong_chinh && s_bd.s < SK_DAU_CM) || chi_khoi;
            /* 01/12 06:35 (xe thật 06:15 / 06:28): sau đường vòng trên T14 xe tưởng sai x 3-5 cm, tới khe T17-T16 bị T17 chặn.
             * Điểm chạm ở làn phải (x sân > VN_VUNG_X1_CM + SK_LAN_PHAI_LE_CM) không thể là khối ngẫu nhiên (luật: chỉ làn
             * trái cột phải): sửa vị trí mạnh như đoạn đầu (không sửa góc), ví dụ ToF chéo phải nhìn mặt phải T15 khi xuống. */
            bool lan_phai = VN_BAT && hx_v + gx_s > VN_VUNG_X1_CM + SK_LAN_PHAI_LE_CM;
            bool rong = rong_goc || lan_phai;
            float buoc = !rong ? SK_BUOC_TOI_DA_CM : (an_toan_dang_giu_banh() ? SK_GIU_BUOC_TOI_DA_CM : SK_DAU_BUOC_TOI_DA_CM);
            if (lan_phai && !rong_goc) {
                buoc = SK_LAN_PHAI_BUOC_CM;
            }
            float dg = 0.0f;
            if (tof_sua_theo_khoi(&vi_tri, cam_bien, khoang_cach_mm, rong ? SK_DAU_LECH_TOI_DA_CM : SK_LECH_TOI_DA_CM, buoc,
                                  &dn, &dd, rong_goc ? &dg : NULL)) {
                odo_dich_ngang(dn);
                odo_dich_doc(dd);
                odo_xoay(dg);
                s_sua_goc_rad += dg;
                s_tof_sua_cm += dn;
                s_tof_sua_n++;
                s_sua_doc_cm += dd;
                s_sua_doc_n++;
            }
        }
    } else if (s_trang_thai == TT_LAI_TAY && khoang_cach_mm <= 600U && s_telemetry_chu_ky_ms != 0U && !hub_dang_noi(chip_mili_giay())) {
        float x, y;

        odo_lay(&vi_tri);
        tia_tof_cham(&vi_tri, cam_bien, khoang_cach_mm, &x, &y);
        lenh_chu_gui("O,%u,%d,%d", cam_bien, mm(x), mm(y));
    }
}

/* ---- gửi xuống máy tính ---------------------------------------------------- $T
 * dòng trạng thái theo nhịp $TLM (mặc định 50 Hz). $L  thời gian vòng lặp, tải I2C và
 * sức khoẻ kết nối, mỗi cửa sổ thống kê một lần. */
/* Gửi trạng thái xe về máy tính. */
static void gui_telemetry(uint32_t bay_gio)
{
    const uint16_t *d = cb_tof_khoang_cach();
    float tl, tr, vl, vr;
    vi_tri_t vi_tri;

    odo_lay(&vi_tri);
    dk_lay_muc_tieu(&tl, &tr);
    dk_lay_toc_do_banh(&vl, &vr);
    lenh_chu_gui("T,%lu,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%u,%u,%u,%u,%u,%u", UL(bay_gio), (int)s_trang_thai, mm(vi_tri.x),
              mm(vi_tri.y), tram_do(vi_tri.th), mm(tl), mm(tr), mm(vl), mm(vr), mm(s_telemetry_s_cm), mm(s_telemetry_lech_cm), d[0],
              d[1], d[2], d[3], mat_vach_tho(VACH_TRAI), mat_vach_tho(VACH_PHAI), an_toan_trang_thai());
}

static void thong_ke_vong_lap(uint32_t bay_gio, bool phat, bool dat_lai)
{
    thong_ke_dk_t cs;
    uint32_t ban = chip_i2c_ban_us(), tof = cb_tof_so_mau();
    uint32_t cua_so = bay_gio - s_cs_ms ? bay_gio - s_cs_ms : 1U;

    dk_thong_ke(&cs, dat_lai);
    if (phat) {
        /* bus_pm: thời gian I2C bận tính theo phần nghìn (us mỗi ms) của cửa sổ. */
        lenh_chu_gui("L,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%lu,%d,%lu,%lu", UL(bay_gio), UL(cs.max_us), UL(cs.trung_binh_us),
                  UL(cs.qua_ngan_sach), UL(cs.so_lan_qua_gio), UL((ban - s_cs_ban_us) / cua_so),
                  UL((tof - s_cs_tof) * 1000U / cua_so), UL(chip_i2c_so_loi()),
                  (int)lroundf(cb_pin() * 1000.0f), UL(chip_uart_so_byte_bo()),
                  UL(s_telemetry_chu_ky_ms ? 1000U / s_telemetry_chu_ky_ms : 0U));
    }
    if (dat_lai) {
        s_cs_ms = bay_gio;
        s_cs_ban_us = ban;
        s_cs_tof = tof;
    }
}

/* ---- lệnh gửi lên -------------------------------------------------------- Mọi lệnh
 * '$' đều cần tổng kiểm đúng, trừ $STOP luôn được chấp nhận dù tới dạng nào: hiểu một
 * dòng lỗi thành "dừng" thì luôn an toàn. */
enum {
    LENH_MOI_TRANG_THAI = 1U << 0,   /* vẫn nhận trong lúc xe đang chạy */
    LENH_BAN_THU     = 1U << 1,   /* chỉ khi bật CHE_DO_BAN_THU (luật 8.2) */
    LENH_KHONG_TONG_KIEM   = 1U << 2,
};

typedef struct {
    const char *ten;
    uint8_t co;
    void (*fn)(const lenh_chu_t *c);
} lenh_t;

static void gui_tham_so(uint8_t i)
{
    char v[16];

    lenh_chu_in_so_thuc(v, sizeof v, tham_so_gia_tri(i));
    lenh_chu_gui("P,%s,%s,%u", tham_so_ten(i), v, (unsigned)i);   /* chỉ số: lệnh $SET,#i của Hub cho dòng dài */
}

static int chi_so_tham_so(const char *ten)
{
    /* "#12": module BLE cắt lần ghi ở 20 byte và làm hỏng gói thứ hai (chèn "TX="), nên
     * Hub rút gọn các dòng $SET dài thành chỉ số. */
    if (ten[0] == '#' && ten[1] >= '0' && ten[1] <= '9') {
        int i = 0;
        const char *p = ten + 1;

        for (; *p >= '0' && *p <= '9' && i < 100; p++) {
            i = 10 * i + (*p - '0');
        }
        return *p == '\0' && i < (int)tham_so_so_luong() ? i : -1;
    }
    for (uint8_t i = 0; i < tham_so_so_luong(); i++) {
        if (lenh_chu_so_chuoi(ten, tham_so_ten(i))) {
            return i;
        }
    }
    return -1;
}

static void lenh_dung(const lenh_chu_t *c)
{
    (void)c;
    if (s_trang_thai == TT_CHAY || s_trang_thai == TT_CHO_XUAT_PHAT) {
        vao_phuc_hoi("remote stop");
    } else if (s_trang_thai == TT_LAI_TAY) {
        dk_dat_van_toc(0.0f, 0.0f);
        s_lai_tay_dang_di = false;
    }
    lenh_chu_gui("ACK,STOP");
}

static void lenh_ping(const lenh_chu_t *c)
{
    (void)c;
    lenh_chu_gui("ACK,PING,%lu", UL(chip_mili_giay()));
}

static void lenh_doc(const lenh_chu_t *c)
{
    if (c->so_tham_so < 2U) {
        for (uint8_t i = 0; i < tham_so_so_luong(); i++) {
            gui_tham_so(i);
        }
        lenh_chu_gui("ACK,GET,%u", tham_so_so_luong());
        return;
    }
    int i = chi_so_tham_so(c->ds_tham_so[1]);
    if (i < 0) {
        lenh_chu_gui("NAK,GET,NAME");
        return;
    }
    gui_tham_so((uint8_t)i);
    lenh_chu_gui("ACK,GET,1");
}

static void lenh_dat(const lenh_chu_t *c)
{
    float v;
    int i = c->so_tham_so >= 3U ? chi_so_tham_so(c->ds_tham_so[1]) : -1;

    if (i < 0) {
        lenh_chu_gui("NAK,SET,NAME");
    } else if (!lenh_chu_doc_so_thuc(c->ds_tham_so[2], &v)) {
        lenh_chu_gui("NAK,SET,VALUE");
    } else if (!tham_so_dat(tham_so_ten((uint8_t)i), v)) {
        lenh_chu_gui("NAK,SET,RANGE");
    } else {
        gui_tham_so((uint8_t)i);
        lenh_chu_gui("ACK,SET");
    }
}

static void lenh_mac_dinh(const lenh_chu_t *c)
{
    (void)c;
    tham_so_mac_dinh();
    lenh_chu_gui("ACK,DEF");
}

/* Giữ các giá trị $SET qua lúc mất điện, trong một sector flash riêng: việc lưu không
 * bao giờ được làm hỏng đường lái mẫu. Ghi flash làm đứng vòng tốc độ, nên chỉ cho
 * phép ở SẴN SÀNG, lúc bánh đã tắt. */
static void lenh_luu(const lenh_chu_t *c)
{
    static float v[48];                       /* 28/11: 32 -> 48, bảng có 34 tham số (thêm TOF_BU0..3, ODO_K) */
    uint32_t n = tham_so_so_luong();

    (void)c;
    if (s_trang_thai != TT_SAN_SANG || n > sizeof v / sizeof v[0]) {
        lenh_chu_gui("NAK,SAVE,STATE");
        return;
    }
    if (pin_yeu()) {
        lenh_chu_gui("NAK,SAVE,VBAT");
        return;
    }
    tham_so_xuat(v);
    const uint32_t *st = chip_flash_doc(CHIP_LUU_THAM_SO);

    /* Hub gửi lặp lệnh chữ: bộ tham số không đổi thì không ghi, để đỡ mòn flash. */
    if ((st[0] == THAM_SO_MA_LUU && st[1] == n && memcmp(&st[3], v, n * sizeof(float)) == 0) ||
        chip_flash_ghi(CHIP_LUU_THAM_SO, THAM_SO_MA_LUU, n, tham_so_crc(v, n), v, n * (uint32_t)sizeof(float))) {
        lenh_chu_gui("ACK,SAVE,%lu", UL(n));
    } else {
        lenh_chu_gui("NAK,SAVE,FLASH");
    }
}

static void lenh_telemetry(const lenh_chu_t *c)
{
    uint32_t hz;

    if (c->so_tham_so >= 2U) {
        if (!lenh_chu_doc_so_nguyen(c->ds_tham_so[1], &hz) || hz > LENH_CHU_TELEMETRY_TOI_DA_HZ) {
            lenh_chu_gui("NAK,TLM,VALUE");
            return;
        }
        s_telemetry_chu_ky_ms = hz ? 1000U / hz : 0U;
    }
    lenh_chu_gui("ACK,TLM,%lu", UL(s_telemetry_chu_ky_ms ? 1000U / s_telemetry_chu_ky_ms : 0U));
}

static void lenh_trang_thai(const lenh_chu_t *c)
{
    (void)c;
    in_trang_thai();
    thong_ke_vong_lap(chip_mili_giay(), true, false);
    lenh_chu_gui("ACK,STAT");
}

/* ---- Bộ thử phần cứng $TEST (TT_SAN_SANG, hoặc trạng thái rảnh bất kỳ ở chế độ bàn
 * thử). Mọi lệnh con chỉ đọc, trừ $TEST,MOTOR chạy PWM thô vòng hở và bị tắt bởi cơ
 * chế buông tay 1500 ms trong thu_dong_co_nhip(). */
static void lenh_thu(const lenh_chu_t *c)
{
    if (s_trang_thai != TT_SAN_SANG && !CHE_DO_BAN_THU) {
        lenh_chu_gui("NAK,TEST,STATE");
        return;
    }
    if (c->so_tham_so >= 4U && lenh_chu_so_chuoi(c->ds_tham_so[1], "MOTOR")) {
        bool trai = lenh_chu_so_chuoi(c->ds_tham_so[2], "L");
        float phan_tram;

        if ((!trai && !lenh_chu_so_chuoi(c->ds_tham_so[2], "R")) || !lenh_chu_doc_so_thuc(c->ds_tham_so[3], &phan_tram) ||
            phan_tram > 100.0f || phan_tram < -100.0f) {
            lenh_chu_gui("NAK,TEST,MOTOR");
            return;
        }
        float do_rong_xung = 0.01f * phan_tram;
        if (trai) {
            dk_thu_dong_co(do_rong_xung, 0.0f);
        } else {
            dk_thu_dong_co(0.0f, do_rong_xung);
        }
        dong_co_bat(true);        /* PHỤC HỒI có thể đã cho driver ngủ */
        s_thu_dong_co_t0_ms = chip_mili_giay();
        s_thu_dong_co_bat = true;
        lenh_chu_gui("ACK,TEST,MOTOR,1500MS");
        return;
    }
    if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "ENC")) {
        int32_t tl = 0, tr = 0;

        dk_lay_tong_encoder(&tl, &tr);
        lenh_chu_gui("ENC,%ld,%ld,%ld,%ld", (long)(tl - s_encoder_cuoi_trai), (long)(tr - s_encoder_cuoi_phai),
                  (long)tl, (long)tr);
        s_encoder_cuoi_trai = tl;
        s_encoder_cuoi_phai = tr;
        return;
    }
    if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "TOF")) {
        const uint16_t *d = cb_tof_khoang_cach();

        lenh_chu_gui("TOF,%u,%u,%u,%u", d[0], d[1], d[2], d[3]);   /* L40, L10, R10, R40 */
        return;
    }
    if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "LINE")) {
        bool trang = !mat_vach_tren_bang_dinh(VACH_TRAI) && !mat_vach_tren_bang_dinh(VACH_PHAI);

        lenh_chu_gui("LINE,%u,%u,%d", mat_vach_tho(VACH_TRAI), mat_vach_tho(VACH_PHAI), trang ? 1 : 0);
        return;
    }
    if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "BTN")) {
        lenh_chu_gui("BTN,%u,%u", chip_nut_chay_dang_bam() ? 1U : 0U, chip_nut_che_do_dang_bam() ? 1U : 0U);
        return;
    }
    if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "IMU")) {
        vi_tri_t vi_tri;
        char gyro[16], goc_quay[16];

        odo_lay(&vi_tri);
        lenh_chu_in_so_thuc(gyro, sizeof gyro, cb_gyro_z());
        lenh_chu_in_so_thuc(goc_quay, sizeof goc_quay, vi_tri.th * 57.29578f);
        lenh_chu_gui("IMU,%s,%s", gyro, goc_quay);
        return;
    }
    lenh_chu_gui("NAK,TEST,ARG");
}

/* Buông tay cho phép thử động cơ trên bàn: bánh dừng 1500 ms sau lệnh $TEST,MOTOR cuối
 * cùng, kể cả khi Bluetooth mất giữa chừng. */
static void thu_dong_co_nhip(void)
{
    if (s_thu_dong_co_bat && chip_mili_giay() - s_thu_dong_co_t0_ms >= 1500U) {
        s_thu_dong_co_bat = false;
        dk_dat_che_do(DK_THA_TROI);
        bt_in("# motor test: dead-man stop\n");
    }
}

static void lenh_lai_tay(const lenh_chu_t *c)
{
    (void)c;
    if (s_trang_thai != TT_SAN_SANG) {
        lenh_chu_gui("NAK,MAN,STATE");
        return;
    }
    vao_lai_tay();
    lenh_chu_gui("ACK,MAN");
}

static void lenh_san_sang(const lenh_chu_t *c)
{
    (void)c;
    vao_san_sang();
    lenh_chu_gui("ACK,ARM");
}

static void lenh_hieu_chuan(const lenh_chu_t *c)
{
    if (s_trang_thai != TT_SAN_SANG) {
        lenh_chu_gui("NAK,CAL,STATE");          /* xe phải nằm yên trên sàn */
    } else if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "LINE")) {
        if (mat_vach_hieu_chuan_chot()) {
            lenh_chu_gui("ACK,CAL,LINE,%u", mat_vach_nguong());
        } else {
            lenh_chu_gui("NAK,CAL,FLOOR");      /* quá tối / quá ít mẫu: giữ nguyên ngưỡng */
        }
    } else if (c->so_tham_so >= 4U && lenh_chu_so_chuoi(c->ds_tham_so[1], "TOF")) {
        /* $CAL,TOF,k,mm: tấm phẳng vuông góc với ToF k (0 chéo trái, 1 trước trái, 2 trước phải, 3 chéo
         * phải), cách MẶT cảm biến đúng mm. Xe lấy trung bình CAL_TOF_SO_MAU số đo rồi đặt TOF_BUk. */
        uint32_t k = 0U;
        float that = 0.0f;
        if (!lenh_chu_doc_so_nguyen(c->ds_tham_so[2], &k) || k >= SO_TOF || !lenh_chu_doc_so_thuc(c->ds_tham_so[3], &that) ||
            that < 30.0f || that > 600.0f) {
            lenh_chu_gui("NAK,CAL,TOF,ARG");
        } else {
            s_cal_tof_k = (int8_t)k;
            s_cal_tof_mm = that;
            s_cal_tof_tong = 0.0f;
            s_cal_tof_dem = 0U;
            lenh_chu_gui("ACK,CAL,TOF,START,%u", (unsigned)k);
        }
    } else if (c->so_tham_so >= 3U && lenh_chu_so_chuoi(c->ds_tham_so[1], "ODO")) {
        /* $CAL,ODO,0: xoá đếm. Đẩy xe THẲNG đúng N cm (thước / băng dính), rồi $CAL,ODO,N: đặt ODO_K. */
        float n_cm = 0.0f;
        int32_t tl = 0, tr = 0;
        dk_lay_tong_encoder(&tl, &tr);
        if (!lenh_chu_doc_so_thuc(c->ds_tham_so[2], &n_cm) || n_cm < 0.0f) {
            lenh_chu_gui("NAK,CAL,ODO,ARG");
        } else if (n_cm < 1.0f) {
            s_cal_odo_trai = tl;
            s_cal_odo_phai = tr;
            lenh_chu_gui("ACK,CAL,ODO,ZERO");
        } else {
            float xung = 0.5f * (float)((tl - s_cal_odo_trai) + (tr - s_cal_odo_phai));
            float k_moi = xung > 10.0f ? n_cm / (fabsf(xung) * CM_MOI_XUNG) : 0.0f;
            if (!tham_so_dat("ODO_K", k_moi)) {
                lenh_chu_gui("NAK,CAL,ODO,RANGE,%d", (int)lroundf(k_moi * 1000.0f));
            } else {
                lenh_chu_gui("ACK,CAL,ODO,%d,%d", (int)lroundf(xung), (int)lroundf(k_moi * 1000.0f));
            }
        }
    } else if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "GYRO")) {
        imu_do_lech_hoc_lai();
        const vi_tri_t vi_tri_goc = { 0.0f, 0.0f, XP_HUONG_RAD };
        odo_dat_lai(&vi_tri_goc);
        lenh_chu_gui("ACK,CAL,GYRO,ZERO_YAW");
    } else {
        lenh_chu_gui("NAK,CAL,ARG");
    }
}

static void lenh_chay(const lenh_chu_t *c)
{
    (void)c;
    if (s_trang_thai != TT_SAN_SANG) {
        lenh_chu_gui("NAK,RUN,STATE");
        return;
    }
    if (bat_dau_chay(false, 0U, "$RUN")) {
        lenh_chu_gui("ACK,RUN");
    } else {
        lenh_chu_gui("NAK,RUN,ESTOP");
    }
}

/* Ghi flash làm đứng vòng tốc độ 1-2 s: phải phanh các ngõ ra trước đó, không để
 * nguyên độ rộng xung cuối. */
static void ghi_dung_banh(void)
{
    uint32_t pm = chip_ngat_tam_tat();

    dk_dat_van_toc(0.0f, 0.0f);
    dk_dat_che_do(DK_PHANH);
    dong_co_phanh();
    chip_ngat_khoi_phuc(pm);
    if (s_trang_thai == TT_LAI_TAY || s_trang_thai == TT_VE_DICH) {
        vao_san_sang();
    }
}

/* Dựng bản ghi và giữ nó qua lúc mất điện: pin trên xe này đã từng bị lỏng, và Lượt 2
 * vẫn phải tìm thấy đường. */
static void ghi_ket_thuc(void)
{
    if (s_ghi_da_luu) {                  /* Hub gửi lặp lệnh chữ */
        lenh_chu_gui("ACK,REC,STOP,%u", (unsigned)lai_mau_duong()->n);
        return;
    }
    lai_mau_dung();
    ghi_dung_banh();

    const char *ly_do = lai_mau_dung_duong();
    if (ly_do != NULL) {
        bt_in("# REC refused: %s (%u points). %s\n", ly_do, (unsigned)lai_mau_so_diem(),
                    lai_mau_duong() != NULL ? "The previous path stays." : "No taught path.");
        lenh_chu_gui("NAK,REC,BUILD");
        return;
    }
    const duong_t *p = lai_mau_duong();
    const anh_lai_mau_t *anh = lai_mau_anh();
    bool da_luu = chip_flash_ghi(CHIP_LUU_DUONG_DI, GHI_MA_LUU, p->n, lai_mau_crc(anh), anh, (uint32_t)sizeof(*anh));

    s_ghi_da_luu = true;
    bt_in("# REC: taught path %u points, %d cm, flash %s. Put the car back on the same spot, $RUN replays it\n",
                (unsigned)p->n, (int)duong_chieu_dai_cm(p), da_luu ? "ok" : "FAILED: lost at power off");
    lenh_chu_gui("ACK,REC,STOP,%u", (unsigned)p->n);
}

/* Đường lái mẫu: $REC,START (xe ở vạch xuất phát, vào LÁI TAY), $REC,STOP (dựng đường,
 * lưu, về SẴN SÀNG), $REC,INFO, $REC,CLEAR (quay về đường chính), $REC,DUMP[,from].
 * Việc xuất dữ liệu được ghi_xuat_phuc_vu() chia nhịp, vì bộ đệm vòng UART bỏ mất phần
 * không vừa. */
/* $REF: báo mẫu ToF Lượt 1 (có chưa, mấy đoạn); $REF,0: xoá mẫu, lượt sau ghi lại (sân chưa có khối
 * ngẫu nhiên). Mẫu được lưu cả vào flash (sector đường đi) và nạp lại khi khởi động; $REF,0 xoá cả bản
 * trong flash. */
static void lenh_mau(const lenh_chu_t *c)
{
    uint32_t v = 1U;

    if (c->so_tham_so >= 2U && lenh_chu_doc_so_nguyen(c->ds_tham_so[1], &v) && v == 0U) {
        mau_tof_xoa(&s_mau);
        if (chip_flash_doc(CHIP_LUU_DUONG_DI)[0] == MTL_MA_LUU) {
            (void)chip_flash_ghi(CHIP_LUU_DUONG_DI, 0U, 0U, 0U, NULL, 0U);   /* xoá cả bản trong flash (~1-2 s) */
        }
        lenh_chu_gui("ACK,REF,CLEARED");
        return;
    }
    lenh_chu_gui("ACK,REF,%u,%u", s_mau.co ? 1U : 0U, (unsigned)mau_tof_so_o(&s_mau));
}

/* $SCAN: hỏi; $SCAN,0: tắt quét xuất phát (đặt xe bằng khuôn, nhanh hơn ~2,5 s); $SCAN,1: bật lại. */
static void lenh_quet(const lenh_chu_t *c)
{
    uint32_t v = 0U;

    if (c->so_tham_so >= 2U && lenh_chu_doc_so_nguyen(c->ds_tham_so[1], &v)) {
        s_quet_bat = v != 0U;
    }
    lenh_chu_gui("ACK,SCAN,%u", s_quet_bat ? 1U : 0U);
}

/* $CUBE,x,y: khối ngẫu nhiên đặt trên bản đồ Hub, toạ độ sân (cm, tâm khối); $CUBE,0: xoá; $CUBE: hỏi.
 * Lượt chạy sau biết trước chỗ khối (và không ghi mẫu lượt 1). */
static void lenh_khoi_hub(const lenh_chu_t *c)
{
    float ox, oy, x = 0.0f, y = 0.0f;

    goc_san_cm(&ox, &oy);
    if (c->so_tham_so >= 3U && lenh_chu_doc_so_thuc(c->ds_tham_so[1], &x) && lenh_chu_doc_so_thuc(c->ds_tham_so[2], &y)) {
        if (x < 115.0f || x > 185.0f || y < -5.0f || y > 125.0f) {
            lenh_chu_gui("NAK,CUBE,RANGE");             /* luật: khối ngẫu nhiên ở cột phải */
            return;
        }
        s_kn_co = true;
        s_kn_x = x - ox;
        s_kn_y = y - oy;
        lenh_chu_gui("ACK,CUBE,%d,%d", (int)lroundf(x), (int)lroundf(y));
        return;
    }
    if (c->so_tham_so >= 2U && lenh_chu_doc_so_thuc(c->ds_tham_so[1], &x) && x == 0.0f) {
        s_kn_co = false;
        lenh_chu_gui("ACK,CUBE,CLEARED");
        return;
    }
    if (s_kn_co) {
        lenh_chu_gui("ACK,CUBE,%d,%d", (int)lroundf(s_kn_x + ox), (int)lroundf(s_kn_y + oy));
    } else {
        lenh_chu_gui("ACK,CUBE,NONE");
    }
}

static void lenh_ghi(const lenh_chu_t *c)
{
    if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "START")) {
        /* Hub gửi lặp lệnh chữ trong ~0,6 s: lệnh lặp không được dời gốc toạ độ khi xe đã chạy
         * đi. */
        if (!lai_mau_dang_dung() || chip_mili_giay() - s_ghi_bat_dau_ms > GHI_BAT_DAU_LAP_MS) {
            vao_lai_tay();
            lai_mau_bat_dau();
            s_ghi_bat_dau_ms = chip_mili_giay();
            s_ghi_da_luu = false;
        }
        lenh_chu_gui("ACK,REC,START");
    } else if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "STOP")) {
        ghi_ket_thuc();
    } else if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "INFO")) {
        const duong_t *p = lai_mau_duong();

        lenh_chu_gui("ACK,REC,INFO,%u,%d,%d", p != NULL ? (unsigned)p->n : 0U, p != NULL ? (int)duong_chieu_dai_cm(p) : 0,
                  chip_flash_doc(CHIP_LUU_DUONG_DI)[0] == GHI_MA_LUU);
    } else if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "CLEAR")) {
        ghi_dung_banh();
        lai_mau_xoa();
        s_ghi_da_luu = false;
        s_bd.duong = &g_duong_chinh;
        s_chay_lai_mau = false;
        if (chip_flash_doc(CHIP_LUU_DUONG_DI)[0] == GHI_MA_LUU) {
            (void)chip_flash_ghi(CHIP_LUU_DUONG_DI, 0U, 0U, 0U, NULL, 0U);
        }
        lenh_chu_gui("ACK,REC,CLEAR");
    } else if (c->so_tham_so >= 2U && lenh_chu_so_chuoi(c->ds_tham_so[1], "DUMP")) {
        uint32_t from = 0U;

        if (c->so_tham_so >= 3U && !lenh_chu_doc_so_nguyen(c->ds_tham_so[2], &from)) {
            lenh_chu_gui("NAK,REC,ARG");
            return;
        }
        lai_mau_dung();
        s_xuat_i = from;
        s_xuat_bat = true;
    } else {
        lenh_chu_gui("NAK,REC,ARG");
    }
}

static void ghi_xuat_phuc_vu(uint32_t bay_gio)
{
    if (!s_xuat_bat || bay_gio - s_xuat_ms < GHI_XUAT_CHU_KY_MS) {
        return;
    }
    s_xuat_ms = bay_gio;
    if (s_trang_thai == TT_CHAY || s_trang_thai == TT_CHO_XUAT_PHAT) {
        s_xuat_bat = false;
        return;
    }
    uint16_t n = lai_mau_so_diem();
    if (s_xuat_i >= n) {
        s_xuat_bat = false;
        lenh_chu_gui("ACK,REC,DUMP,%u", (unsigned)n);
        return;
    }
    const diem_duong_t *p = &lai_mau_diem()[s_xuat_i];
    lenh_chu_gui("RP,%lu,%u,%d,%d", UL(s_xuat_i), (unsigned)n, (int)p->x_mm, (int)p->y_mm);
    s_xuat_i++;
}

static const lenh_t k_bang_lenh[] = {
    { "STOP", LENH_MOI_TRANG_THAI | LENH_KHONG_TONG_KIEM, lenh_dung },
    { "PING", LENH_MOI_TRANG_THAI, lenh_ping },
    { "GET",  LENH_MOI_TRANG_THAI, lenh_doc },
    { "TLM",  LENH_MOI_TRANG_THAI, lenh_telemetry },
    { "STAT", LENH_MOI_TRANG_THAI, lenh_trang_thai },
    { "TEST", LENH_KHONG_TONG_KIEM, lenh_thu },
    { "MAN",  LENH_KHONG_TONG_KIEM, lenh_lai_tay },
    { "ARM",  LENH_KHONG_TONG_KIEM, lenh_san_sang },
    { "REC",  0U, lenh_ghi },
    { "REF",  0U, lenh_mau },
    { "SCAN", 0U, lenh_quet },
    { "CUBE", 0U, lenh_khoi_hub },
    { "SET",  LENH_BAN_THU, lenh_dat },
    { "DEF",  LENH_BAN_THU, lenh_mac_dinh },
    { "SAVE", LENH_BAN_THU, lenh_luu },
    { "CAL",  LENH_BAN_THU | LENH_KHONG_TONG_KIEM, lenh_hieu_chuan },
    { "RUN",  LENH_BAN_THU | LENH_KHONG_TONG_KIEM, lenh_chay },
};

static void khi_co_lenh_chu(const lenh_chu_t *c)
{
    if (c->so_tham_so == 0U) {
        lenh_chu_gui("NAK,?,FORMAT");
        return;
    }
    for (unsigned k = 0; k < sizeof k_bang_lenh / sizeof k_bang_lenh[0]; k++) {
        const lenh_t *lenh = &k_bang_lenh[k];
        if (!lenh_chu_so_chuoi(c->ds_tham_so[0], lenh->ten)) {
            continue;
        }
        bool dang_chay = s_trang_thai == TT_CHAY || s_trang_thai == TT_CHO_XUAT_PHAT;
        if (!(lenh->co & LENH_KHONG_TONG_KIEM) && !(c->co_tong_kiem && c->dung_tong_kiem)) {
            /* Trường cuối và các byte sau '*' đúng như nhận được: cho thấy có byte bị mất hoặc
             * thêm trên đường truyền. */
            const char *cuoi = c->so_tham_so ? c->ds_tham_so[c->so_tham_so - 1U] : "";
            const char *duoi = c->co_tong_kiem ? cuoi + strlen(cuoi) + 1 : "";
            char hex[17] = "";
            for (uint8_t j = 0; duoi[j] != '\0' && j < 8U; j++) {
                hex[2U * j] = "0123456789ABCDEF"[(uint8_t)duoi[j] >> 4];
                hex[2U * j + 1U] = "0123456789ABCDEF"[(uint8_t)duoi[j] & 15U];
            }
            lenh_chu_gui("NAK,%s,CSUM,%s,%s", lenh->ten, cuoi, hex);
        } else if (!(lenh->co & LENH_MOI_TRANG_THAI) && dang_chay) {
            lenh_chu_gui("NAK,%s,STATE", lenh->ten);
        } else if ((lenh->co & LENH_BAN_THU) && !CHE_DO_BAN_THU) {
            lenh_chu_gui("NAK,%s,LOCKED", lenh->ten);
        } else {
            lenh->fn(c);
        }
        return;
    }
    lenh_chu_gui("NAK,%s,UNKNOWN", c->ds_tham_so[0]);
}

/* ---- giao thức nhị phân với Hub (desktop_hub qua module BLE) ------------- Hub gửi
 * các khung LÁI/PHANH/ĐẶT_TỐC_ĐỘ/HIỆU_CHUẨN_IMU/ĐẶT_PID và chờ telemetry 20 byte gửi
 * về; phần giao thức Hub trong bluetooth.c lo đóng khung, CRC8 và cơ chế buông tay 500
 * ms. Khung lái hoạt động như phím chữ W/A/S/D: chỉ lái tay, nằm sau bộ an toàn. */
static void hub_lai(int8_t sl, int8_t sr, uint8_t co)
{
    if (s_trang_thai == TT_CHAY || s_trang_thai == TT_CHO_XUAT_PHAT || s_trang_thai == TT_HIEU_CHUAN) {
        return;                      /* bộ bám đường đang giữ bánh */
    }
    /* PHỤC HỒI và VỀ ĐÍCH: lượt chạy đã xong, đẩy cần lái sẽ đưa xe về LÁI TAY như từ SẴN
     * SÀNG (trước đây bị bỏ qua ở PHỤC HỒI, nên tay cầm trông như chết sau mỗi lượt bị
     * huỷ). */
    if (sl == 0 && sr == 0) {
        /* Nhịp tim lúc rảnh: nuôi cơ chế buông tay khi đang LÁI TAY, không bao giờ kéo xe ra
         * khỏi SẴN SÀNG - người điều khiển phải bấm được SW3. */
        if (s_trang_thai == TT_LAI_TAY) {
            dk_dat_van_toc(0.0f, 0.0f);
            s_lai_tay_lenh_ms = chip_mili_giay();
            s_lai_tay_dang_di = false;
        }
        return;
    }
    if (s_trang_thai != TT_LAI_TAY) {
        if (pin_yeu()) {
            return;                  /* nếu không, giữ cần lái sẽ khởi động lại chiếc xe mà bộ bảo vệ pin vừa dừng */
        }
        vao_lai_tay();
    }
    float v_toi_da = (co & HUB_CO_TANG_TOC) ? HUB_TANG_TOC_CMS : HUB_LAI_TOI_DA_CMS;
    float phan_tram = (float)s_hub_phan_tram_toc_do / 100.0f;
    float vl = (float)sl / 100.0f * v_toi_da * phan_tram;
    float vr = (float)sr / 100.0f * v_toi_da * phan_tram;
    if (lai_mau_dang_dung()) {
        float dinh = fabsf(vl) > fabsf(vr) ? fabsf(vl) : fabsf(vr);

        if (dinh > tham_so_xe()->ghi_toc_do_max_cms) {
            vl *= tham_so_xe()->ghi_toc_do_max_cms / dinh;
            vr *= tham_so_xe()->ghi_toc_do_max_cms / dinh;
        }
    }
    float v = (vl + vr) * 0.5f;
    float w = (vr - vl) / VET_BANH_CM;

    dk_dat_che_do(DK_VAN_TOC);   /* một lệnh PHANH do mất sóng có thể đã cho xe đứng */
    dk_dat_van_toc(v, w);
    s_lai_tay_lenh_ms = chip_mili_giay();
    s_lai_tay_dang_di = (v != 0.0f || w != 0.0f);
}

static void hub_phanh(void)
{
    if (s_trang_thai == TT_CHAY || s_trang_thai == TT_CHO_XUAT_PHAT) {
        vao_phuc_hoi("remote brake");
    } else if (s_trang_thai == TT_LAI_TAY) {
        dk_dat_van_toc(0.0f, 0.0f);
        dk_dat_che_do(DK_PHANH);   /* đoản mạch cuộn dây: kiểu phanh theo thông số */
        s_lai_tay_dang_di = false;
    }
}

static void hub_dat_toc_do(uint8_t phan_tram_dat)
{
    if (phan_tram_dat >= 10U && phan_tram_dat <= 100U) {
        s_hub_phan_tram_toc_do = phan_tram_dat;
    }
}

static void hub_hieu_chuan(void)
{
    if (s_trang_thai == TT_SAN_SANG) {
        vao_hieu_chuan();
    }
}

static void hub_dat_pid(uint8_t kp_tho, uint8_t ki_tho, uint8_t kd_tho)
{
    tham_so_dat("KP", (float)kp_tho * HUB_TI_LE_PID_KP);
    tham_so_dat("KI", (float)ki_tho * HUB_TI_LE_PID_KI);
    tham_so_dat("KD", (float)kd_tho * HUB_TI_LE_PID_KD);
}

/* Khung MODE: kênh tin cậy để đổi trạng thái (Hub gửi lặp yêu cầu tới khi thấy ACK, xe
 * chạy mỗi mã lệnh đúng một lần). */
static bool hub_che_do(uint8_t yeu_cau, uint8_t tham_so)
{
    switch (yeu_cau) {
    case HUB_CHE_DO_CHAY:
        return HUB_DUOC_KHOI_CHAY && s_trang_thai == TT_SAN_SANG && bat_dau_chay(false, 0U, "hub");
    case HUB_CHE_DO_CHAY_TIEP:
        if (!HUB_DUOC_KHOI_CHAY || s_trang_thai != TT_PHUC_HOI) {
            return false;
        }
        if (tham_so < g_so_moc_duong) {
            s_moc = tham_so;
        }
        return bat_dau_chay(true, s_moc, "hub");
    case HUB_CHE_DO_SAN_SANG:
        if (s_trang_thai == TT_CHAY || s_trang_thai == TT_CHO_XUAT_PHAT) {
            return false;            /* dừng lượt chạy bằng PHANH, không bằng đổi chế độ */
        }
        roi_lai_tay();
        return true;
    case HUB_CHE_DO_LAI_TAY:
        if (s_trang_thai != TT_SAN_SANG) {
            return false;
        }
        vao_lai_tay();
        return true;
    case HUB_CHE_DO_HIEU_CHUAN_GYRO:
        if (s_trang_thai != TT_SAN_SANG) {
            return false;
        }
        imu_do_lech_hoc_lai();
        {
            const vi_tri_t vi_tri_goc = { 0.0f, 0.0f, XP_HUONG_RAD };
            odo_dat_lai(&vi_tri_goc);
        }
        bt_in("# gyro bias restart, yaw = 0\n");
        return true;
    default:
        return false;
    }
}

/* Hub im lặng. Chỉ LÁI TAY phụ thuộc Hub: lượt chạy tự động có bộ an toàn riêng và
 * không được chết theo một lần Bluetooth chập chờn. */
static void hub_mat_ket_noi(void)
{
    if (s_trang_thai == TT_LAI_TAY) {
        dk_dat_van_toc(0.0f, 0.0f);
        dk_dat_che_do(DK_PHANH);
        s_lai_tay_dang_di = false;
    }
    bt_in("# hub link lost (%s)\n", s_trang_thai == TT_LAI_TAY ? "MANUAL stopped" : "state kept");
}

static const hub_ham_xu_ly_t s_hub_ham_xu_ly = {
    hub_lai, hub_phanh, hub_dat_toc_do, hub_hieu_chuan, hub_dat_pid, hub_che_do, hub_mat_ket_noi,
};

static void phuc_vu_lenh_chu(uint32_t bay_gio)
{
    lenh_chu_t lenh;
    int ngan_sach = 64;                 /* có giới hạn: bộ bám đường phải chạy tiếp */

    for (int c = bt_doc(); c >= 0 && ngan_sach > 0; c = bt_doc()) {
        ngan_sach--;
        if (hub_nhan_byte((uint8_t)c, bay_gio)) {
            continue;                /* byte đồng bộ / byte khung của giao thức nhị phân */
        }
        lenh_chu_nhan_t r = lenh_chu_nhan_byte((uint8_t)c, bay_gio, &lenh);
        if (r == LENH_CHU_DANG_NHAN) {
            continue;                /* đang gom một dòng lệnh '$' */
        }
        if (r == LENH_CHU_DU_DONG) {
            khi_co_lenh_chu(&lenh);
            continue;
        }
        /* Một khi Hub đã nói chuyện với xe thì nó giữ đường truyền tới lần bật sau. Phím một
         * byte không cần đóng khung, nên nếu phiên bị ngắt quãng thì byte lạc có thể lái xe:
         * lúc BLE vừa kết nối có cả một tràng byte như vậy. */
        if (hub_da_thay()) {
            continue;
        }
        if (c == '?') {
            in_trang_thai();
        } else if (s_trang_thai == TT_LAI_TAY) {
            lenh_lai_tay_hub((char)c);
        } else if (s_trang_thai == TT_SAN_SANG && (c == 'm' || c == 'M')) {
            vao_lai_tay();
        }
    }
}

/* Nháy báo lỗi: pin sắp cạn, hoặc xe dừng vì bất cứ lý do gì, phải nhìn thấy được mà
 * không cần xem màn hình. Lúc hiệu chuẩn có kiểu nháy 5 Hz riêng, nên báo động chờ ở
 * đó. */
static void cap_nhat_bao_dong(void)
{
    bool bao_dong = s_trang_thai == TT_PHUC_HOI;

    if (s_trang_thai != TT_HIEU_CHUAN && cb_co_pin() && cb_pin() < PIN_LOI_V) {
        bao_dong = true;
    }
    led_bao_loi(bao_dong);
}

/* ------------------------------------------------------------------------ */
/* Khởi động phần ứng dụng: cảm biến, nhịp 1 kHz, Bluetooth, nạp tham số và đường lái mẫu, bật watchdog. */
void khoi_dong_ung_dung(void)
{
    tham_so_mac_dinh();
    lenh_chu_dat_lai();
    dong_co_khoi_dong();
    mat_vach_khoi_dong();
    bt_khoi_dong();
    an_toan_khoi_dong();
    led_kieu_nhay(LED_KIEU_SANG_LIEN);
    chip_led_dat(true);
    s_ly_do_reset = chip_lay_ly_do_reset();
    bt_in("\n# Mircomouse firmware (" __DATE__ " " __TIME__ ")\n");
    if (CHE_DO_BAN_THU) {
        bt_in("# BENCH MODE: $SET/$DEF/$CAL/$RUN accepted (LINK_BENCH_MODE 0 for competition)\n");
    }

    cb_khoi_dong();
    cb_khi_co_mau_tof(khi_co_mau_tof);
    dk_khoi_dong();
    {
        const vi_tri_t vi_tri_goc = { 0.0f, 0.0f, XP_HUONG_RAD };
        odo_dat_lai(&vi_tri_goc);      /* góc quay telemetry đọc 0 từ lúc bật */
    }
    hub_khoi_dong();
    hub_dat_ham_xu_ly(&s_hub_ham_xu_ly);
    dong_co_bat(true);
    in_trang_thai();
    {
        const uint32_t *st = chip_flash_doc(CHIP_LUU_THAM_SO);

        if (st[0] == THAM_SO_MA_LUU && tham_so_nhap((const float *)&st[3], st[1], st[2])) {
            bt_in("# saved params loaded\n");
        }
        st = chip_flash_doc(CHIP_LUU_DUONG_DI);
        if (st[0] == GHI_MA_LUU && lai_mau_nap_flash((const anh_lai_mau_t *)&st[3], (uint16_t)st[1], st[2])) {
            bt_in("# taught path loaded: %d cm\n", (int)duong_chieu_dai_cm(lai_mau_duong()));
        }
        if (st[0] == MTL_MA_LUU && st[1] == (uint32_t)sizeof s_mau.mm) {
            memcpy(s_mau.mm, &st[3], sizeof s_mau.mm);
            s_mau.co = mau_tof_crc(&s_mau) == st[2];
            if (s_mau.co) {
                bt_in("# REF: run-1 reference loaded from flash (%u bins). New field? press Xoa mau ($REF,0)\n",
                      (unsigned)mau_tof_so_o(&s_mau));
            } else {
                mau_tof_xoa(&s_mau);
            }
        }
    }
    if (!chip_dung_thach_anh()) {
        bt_in("# WARNING: HSE failed, running on HSI\n");
    }
    if (!cb_imu_ok()) {
        bt_in("# WARNING: MPU-6050 missing, heading from encoders only\n");
    }
    if (cb_tof_mat_na_co() != (1U << SO_TOF) - 1U) {
        bt_in("# WARNING: ToF sensor(s) missing, mask=0x%X\n", cb_tof_mat_na_co());
    }

    s_cuoi_ms = s_buoc_cuoi_ms = s_cham_ms = s_telemetry_ms = chip_mili_giay();
    thong_ke_vong_lap(s_cuoi_ms, false, true);
    vao_san_sang();
    chip_watchdog_bat();            /* Bật watchdog sau khi mọi cảm biến/ToF đã khởi động xong */
}

/* Lý do chip khởi động lại, gửi lặp vài lần khi Hub đã nghe: module BLE bỏ mất mọi thứ
 * gửi trước khi máy trung tâm kết nối. */
static void bao_khoi_dong(uint32_t bay_gio)
{
    if (s_so_lan_bao_khoi_dong == 0U || !hub_dang_noi(bay_gio) || bay_gio - s_bao_khoi_dong_ms < 1000U) {
        return;
    }
    s_bao_khoi_dong_ms = bay_gio;
    s_so_lan_bao_khoi_dong--;
    bt_in("# boot: reset=%s, up %lu s\n", s_ly_do_reset, UL(bay_gio / 1000U));
}

/* Vòng lặp chính: đọc cảm biến, xử lý lệnh Hub, mỗi 10 ms chạy máy trạng thái. */
void vong_lap_chinh(void)
{
    chip_watchdog_cho_an();
    thu_dong_co_nhip();
    cb_doc_luan_phien();

    uint32_t bay_gio = chip_mili_giay();
    uint32_t da_troi = bay_gio - s_cuoi_ms;
    if (da_troi > 50U) {
        da_troi = 50U;
        s_cuoi_ms = bay_gio - da_troi;
    }
    while (da_troi > 0U) {
        s_cuoi_ms++;
        nut_cap_nhat();
        da_troi--;
    }

    phuc_vu_lenh_chu(bay_gio);
    hub_phuc_vu(bay_gio, (uint8_t)s_trang_thai);   /* mất sóng + telemetry nhị phân 10 Hz */
    bao_khoi_dong(bay_gio);
    ghi_xuat_phuc_vu(bay_gio);

    if (s_telemetry_chu_ky_ms != 0U && !hub_dang_noi(bay_gio) && bay_gio - s_telemetry_ms >= s_telemetry_chu_ky_ms) {
        s_telemetry_ms = bay_gio;
        gui_telemetry(bay_gio);
    }
    if (bay_gio - s_cs_ms >= THONG_KE_CUA_SO_MS) {
        thong_ke_vong_lap(bay_gio, s_telemetry_chu_ky_ms != 0U, true);
    }

    if (bay_gio - s_buoc_cuoi_ms < BUOC_MS) {
        return;
    }
    s_buoc_cuoi_ms = bay_gio;
    s_trang_thai_ms += BUOC_MS;

    switch (s_trang_thai) {
    case TT_SAN_SANG:       buoc_san_sang(); break;
    case TT_CHO_XUAT_PHAT: buoc_cho_xuat_phat(); break;
    case TT_CHAY:         buoc_chay(); break;
    case TT_PHUC_HOI:    buoc_phuc_hoi(); break;
    case TT_VE_DICH:    buoc_ve_dich(); break;
    case TT_LAI_TAY:      buoc_lai_tay(); break;
    case TT_HIEU_CHUAN:   buoc_hieu_chuan(); break;
    }
    cap_nhat_bao_dong();

    if (s_trang_thai != TT_CHAY && s_trang_thai != TT_LAI_TAY && bay_gio - s_cham_ms >= 1000U) {
        s_cham_ms = bay_gio;
        if (cb_pin() > 5.0f && cb_pin() < PIN_YEU_V) {
            bt_in("# WARNING: battery low %dmV\n", (int)lroundf(cb_pin() * 1000.0f));
        }
    }
}
