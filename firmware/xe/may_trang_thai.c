/******************************************************************************
 * may_trang_thai.c - MÁY TRẠNG THÁI ĐIỀU KHIỂN LƯỢT THI (file lớn nhất)
 * 7 trạng thái: ARMED, CALIBRATE, START_DELAY, RUN, RECOVERY, FINISHED, MANUAL.
 * buoc_chay(): mỗi 10 ms gọi bám đường, đổi đường vòng, A*, hàng rào ảo, về đích.
 * Ngoài ra: lái tay, hiệu chuẩn, bảo vệ pin, xử lý mọi lệnh từ Bluetooth, telemetry.
 * Gộp từ các file gốc: app/app_fsm.c
 ******************************************************************************/

#include <math.h>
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
static vi_tri_t s_vi_tri_xuat_phat;
static bool s_chay_tiep;
static uint8_t s_moc;               /* vạch chia phần mà lần phục hồi sẽ chạy tiếp từ đó */
static uint8_t s_moc_chon;           /* vạch chia phần mà lượt chạy sau xuất phát từ đó */
static bool s_cho_nha;

/* Tìm đường lại ngay trên chip (A*, chỉ trong vòng lặp chính): khi bộ an toàn ToF bỏ
 * cuộc ở một đoạn bị chặn, tìm đường vòng qua những gì cảm biến đã đánh dấu rồi chạy
 * tiếp. Bảng đường trong RAM nằm ở đây; còn lưới nằm trong tim_duong_astar.cpp. */
#define DD_SO_LAN_TIM_LAI 3U
static lam_muot_t s_tim_lai;
static uint8_t s_so_lan_tim_lai;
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
static bool s_kh_co, s_kh_tren_day, s_kh_toi_dich;
static bool s_kh_da_lui_hep;          /* đã lùi tìm đường rộng ở chỗ này (s_kh_hep_s) */
static float s_kh_tien_that_s;        /* chỗ xa nhất thật sự đã tới, lúc tới (trần KH_BE_TAC_TOI_DA_MS) */
static uint32_t s_kh_tien_that_ms;
static float s_kh_hep_s;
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
#if LM_KE_HOACH
        /* Xe thật 24/11: cú luồn gặp vật khác giữa chừng thì dừng hẳn, phần thoát (lùi theo
         * vệt, men vật, thử phía kia) chưa chạy lần nào. Giờ trả về kế hoạch: tìm lại ngay,
         * vẫn bế tắc thì sang thoát. */
        if (chay_duong_lai_mau()) {
            const duong_t *tp = lai_mau_duong();
            s_bd.duong = tp;
            s_bd.s = duong_chieu_xe(tp, vi_tri.x, vi_tri.y, 0.0f, duong_chieu_dai_cm(tp), NULL);
            s_kh_co = false;
            s_kh_tren_day = true;
            s_kh_ms = 0U;
            s_v_lenh = 0.0f;
            dk_dat_van_toc(0.0f, 0.0f);
            bt_in("# DETOUR blocked while passing at %d cm, looking for another way\n", (int)lroundf(s_bd.s));
            return false;
        }
#endif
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
    }
    if (s_thoat.pha != THOAT_KHONG) {
        s_kh_tien_ms = bay_gio;                        /* bộ thoát có giới hạn thời gian riêng */
    }
    /* Trần tuyệt đối: bộ thoát đặt lại đồng hồ trên mỗi lần bắt đầu, nên lùi - thấy đường - mất
     * đường lặp mãi thì xe không bao giờ dừng (mô phỏng 24/11). Đồng hồ này chỉ đặt lại khi xe
     * thật sự tiến trên đường dạy. */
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
    /* Đang nới lớp (s_kh_ra.dang_thu): tìm lại ngay nhịp sau. Hết đường hẳn: chỉ thử lại mỗi
     * KH_CHU_KY_MIN_MS (trước đây mỗi 10 ms, chip bị kín việc đúng lúc cần phản ứng). */
    bool dang_men = s_thoat.pha == THOAT_MEN || s_thoat.pha == THOAT_QUAY;
    if (!dang_men && (s_kh_ra.dang_thu || bay_gio - s_kh_ms >= KH_CHU_KY_MS ||
                      ((!s_kh_co || s_kh.da_doi) && bay_gio - s_kh_ms >= KH_CHU_KY_MIN_MS))) {
        s_kh.da_doi = false;
        s_kh_ms = bay_gio;
        uint32_t c0 = chip_so_chu_ky();
        const uint16_t *r_giu = cb_tof_khoang_cach();
        s_kh.cho_giu_hep = r_giu[TOF_TRUOC_TRAI] > KH_KHE_TRUOC_MM && r_giu[TOF_TRUOC_PHAI] > KH_KHE_TRUOC_MM &&
                           r_giu[TOF_CHEO_TRAI] >= KH_KHE_CHEO_MIN_MM && r_giu[TOF_CHEO_PHAI] >= KH_KHE_CHEO_MIN_MM;
        bool co = kh_tim(&s_kh, vi_tri, s_kh_s, &s_kh_ra);
        uint32_t mhz = chip_chu_ky_moi_us();
        uint32_t us = mhz != 0U ? (chip_so_chu_ky() - c0) / mhz : 0U;
        s_kh_us_max = us > s_kh_us_max ? us : s_kh_us_max;
        s_kh_so_lan++;
        if (!co) {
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
    /* Chỉ có đường "vừa đủ" sát vật (thường là vật mới chắn giữa các vật cũ): lùi theo đúng
     * vệt vừa đi để có chỗ và nhìn rộng hơn, vừa lùi vừa tìm; có đường rộng hơn thì đi đường
     * đó, lùi hết mà vẫn chỉ có đường hẹp thì mới đi chậm đường hẹp (Hưng 24/11; mô phỏng sân
     * thi: đi thẳng đường hẹp từ chỗ phát hiện là lúc xe quẹt vật). */
    if (s_kh_s > s_kh_hep_s + KH_LUI_TRUOC_QUA_CM) {
        s_kh_da_lui_hep = false;
    }
    if (s_kh_co && s_kh_ra.hep && !s_kh_tren_day && !s_kh_da_lui_hep && s_thoat.pha == THOAT_KHONG &&
        s_thoat.vet_n >= 2) {
        kh_lui_truoc_bat_dau(&s_thoat, s_kh_s);
        s_kh_hep_s = s_kh_s;
        s_kh_da_lui_hep = true;                       /* mỗi chỗ chỉ lùi một lần (không lùi tới lùi lui) */
        bt_in("# PLAN: only a tight way at %d cm, backing along the trail to look for a wider one\n", (int)lroundf(s_kh_s));
    }
    if (s_thoat.pha == THOAT_LUI_VET && s_thoat.chi_lui) {
        if (s_kh_co && !s_kh_ra.hep) {
            s_thoat.pha = THOAT_KHONG;
            bt_in("# PLAN: wider way found after backing %d cm, at %d cm\n", (int)lroundf(s_thoat.da_lui), (int)lroundf(s_kh_s));
        } else {
            const uint16_t *r = cb_tof_khoang_cach();
            float v = 0.0f, w = 0.0f;
            if (kh_thoat_buoc(&s_thoat, &s_kh, vi_tri, s_kh_s, d, r, BUOC_DT, &v, &w) == THOAT_XONG) {
                s_thoat.pha = THOAT_KHONG;
                s_kh_da_lui_hep = true;
                s_kh_ms = 0U;                         /* tìm lại ngay, nhận cả đường hẹp */
                bt_in("# PLAN: backed %d cm, taking the tight way slowly\n", (int)lroundf(s_thoat.da_lui));
            }
            s_v_lenh = 0.0f;
            dk_dat_van_toc(v, w);
            return true;
        }
    }
    if (s_kh_co) {
        if (s_thoat.pha == THOAT_LUI_VET) {
            s_thoat.pha = THOAT_KHONG;
            bt_in("# ESCAPE: found a way while backing up, at %d cm\n", (int)lroundf(s_kh_s));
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
        if (!s_kh_het_khe && kh_lach_khe(r, e, kh_gan_bien(&s_kh, vi_tri, s_kh_s, d, KH_KHE_RAO_CM), &v_khe, &w_khe)) {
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
    if (!s_kh_da_luon && s_luon.pha == LUON_KHONG && (float)s_so_lan_ne < tham_so_xe()->ne_toi_da) {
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
        pha_thoat_t cu = s_thoat.pha;
        if (cu == THOAT_KHONG) {
            kh_thoat_bat_dau(&s_thoat, s_kh_s, r);
        }
        pha_thoat_t ph = kh_thoat_buoc(&s_thoat, &s_kh, vi_tri, s_kh_s, d, r, BUOC_DT, &v, &w);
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
        if (ph == THOAT_HET) {
            vao_phuc_hoi(KH_THOAT_MEN_BAT ? "no way out (both sides tried)" : "no way out (backed along the trail, still blocked)");
            return true;
        }
        s_v_lenh = 0.0f;
        dk_dat_van_toc(v, w);
        return true;
    }
}
#endif

/* Vẽ 17 khối cố định đã công bố vào lưới A*. */
static void luoi_dung_khoi_co_dinh(void)
{
    float ox, oy;

    goc_san_cm(&ox, &oy);
    luoi_dat_lai();
    for (uint8_t i = 0; i < g_so_khoi_co_dinh; i++) {
        luoi_chan_khoi_cm(0.1f * (float)g_khoi_co_dinh[i].x_mm + ox,
                               0.1f * (float)g_khoi_co_dinh[i].y_mm + oy);
    }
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

    if (s_so_lan_tim_lai >= DD_SO_LAN_TIM_LAI || chay_duong_lai_mau()) {
        return false;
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
    if (!lam_muot_dung(&s_tim_lai, dong, wp.n, 20U, 8.0f, NULL, 0)) {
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

/* Nạp một mẫu ToF phía trước; tới lần thứ ba liên tiếp có tia không giải thích được
 * trong dải 15-25 cm rơi vào một vị trí bốc thăm, thì giao cho bộ bám đường đường vòng
 * của vị trí đó. Xe không bao giờ dừng: s_v_lenh giữ nguyên và Pure Pursuit tự chiếu
 * lại lên đoạn đầu trùng nhau của nhánh vòng. */
/* Thấy khối ngẫu nhiên ở 15-25 cm, đúng vị trí bốc thăm: đổi sang đường vòng tính sẵn. */
static void vong_phat_hien(uint8_t cam_bien, uint16_t khoang_cach_mm, const vi_tri_t *vi_tri)
{
    bool trong_dai;

    if (s_vong_xong || s_bd.duong != &g_duong_chinh ||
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
    const duong_t *duong = lai_mau_duong() != NULL ? lai_mau_duong() : &g_duong_chinh;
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
    if (lai_mau && chay_tiep) {
        /* Chạy tiếp từ PHỤC HỒI (luật 5): giữ bản đồ và hàng rào của lượt bị ngắt, bỏ các ô
         * cấm (đội vừa dọn đường), và tìm chỗ xe đứng quanh chỗ lượt bị ngắt đã tới. Trước đây s về 0 nên
         * kh_lech chỉ tìm trong 0..60 cm: xe dừng ở 180 cm thì tưởng mình ở đầu đường. */
        vi_tri_t vt;
        odo_lay(&vt);
        kh_chay_tiep(&s_kh);
        float s_cu = s_kh_s, dai = duong_chieu_dai_cm(duong);   /* chỗ lượt bị ngắt đã tới */
        s_kh_s = duong_chieu_xe(duong, vt.x, vt.y, s_cu > 40.0f ? s_cu - 40.0f : 0.0f, s_cu + 60.0f < dai ? s_cu + 60.0f : dai, NULL);
        bt_in("# PLAN resume at %d cm on the taught path, map kept\n", (int)lroundf(s_kh_s));
    } else if (lai_mau) {
        float gx, gy;
        kh_bat_dau(&s_kh, duong);
        goc_san_cm(&gx, &gy);
        if (kh_dat_rao(&s_kh, gx, gy)) {
            bt_in("# FENCE: arena lane (start at x=%d y=%d cm, moved %d,%d cm, turned %d/10 deg, taught path %d cm from the tape)\n",
                  (int)lroundf(gx + s_kh.khop_dx_cm), (int)lroundf(gy + s_kh.khop_dy_cm), (int)lroundf(s_kh.khop_dx_cm),
                  (int)lroundf(s_kh.khop_dy_cm), (int)lroundf(s_kh.khop_goc_rad * 573.0f), (int)lroundf(s_kh.khop_ho_cm));
            bt_in("# MAP: %d published fixed blocks loaded as known objects\n", kh_nap_khoi_co_dinh(&s_kh));
        } else {
            bt_in("# FENCE: taught path does not fit the arena lane (closest %d cm from the tape), fixed %d cm each side\n",
                  s_kh.khop_ho_cm > -1e8f ? (int)lroundf(s_kh.khop_ho_cm) : 0, (int)KH_RAO_MAC_DINH_CM);
        }
        s_kh_s = 0.0f;
    }
    if (lai_mau) {
        s_kh_tien_s = s_kh_s;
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
        s_kh_da_lui_hep = false;
        s_kh_hep_s = -1e9f;
        s_kh_tien_that_s = s_kh_s;
        s_kh_tien_that_ms = chip_mili_giay();
        kh_thoat_dat_lai(&s_thoat);
        memset(&s_kh_ra, 0, sizeof s_kh_ra);
        s_kh_so_lan = 0U;
        s_kh_us_max = 0U;
    }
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
static void buoc_san_sang(void)
{
    mat_vach_hieu_chuan_nap();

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
#define XP_KIEM_TRA_TOI_DA_MM  1000U
#define XP_KIEM_TRA_SO_MAU   10U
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
    bool dung_doc = (da_lay & LAI_MAU_LECH_DOC) != 0U && fabsf(doc) <= tran;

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
    }
    odo_dat_lai(&s_vi_tri_xuat_phat);
    cb_dat_dung_yen(false);
    an_toan_dat_lai();
    s_v_lenh = 0.0f;
    dk_dat_van_toc(0.0f, 0.0f);
    dk_dat_che_do(DK_VAN_TOC);
    if (!s_chay_tiep) {
        s_chay_t0_ms = chip_mili_giay();
    }
    led_kieu_nhay(LED_KIEU_NHIP_TIM);
    nut_xoa_su_kien();
    dat_trang_thai(TT_CHAY);
}

/* Trạng thái RUN: chạy tự động mỗi 10 ms (bám đường, né vật, về đích). */
static void buoc_chay(void)
{
    /* Buông tay: nếu bộ bám đường ngừng cập nhật thì dừng bánh. */
    static uint32_t s_bam_duong_cuoi_ms;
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
    if (an_toan_tof_bo_cuoc()) {
        /* Bị chặn sau mọi lần thử lại: thử tìm đường vòng ngay trên chip trước khi trả lượt
         * chạy cho người điều khiển. */
        if (chay_duong_lai_mau() ? (!LM_KE_HOACH && !lm_ne_vat(false)) : !thu_tim_duong_lai()) {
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

#if LM_KE_HOACH
    {
        /* Lớp an toàn vừa phanh gấp (ToF trước < 25 mm / chéo < 15 mm): lối đang đi không lọt,
         * cấm chỗ trước mũi để kế hoạch chọn lối khác (như test_ke_hoach). */
        static bool s_giu_cu;
        bool giu = an_toan_dang_giu_banh();
        if (chay_duong_lai_mau() && giu && !s_giu_cu && kh_cam_truoc(&s_kh, &vi_tri, s_kh_s)) {
            bt_in("# PLAN: hard brake at %d cm, marked that spot closed\n", (int)lroundf(s_kh_s));
            s_kh_ms = 0U;
        }
        s_giu_cu = giu;
    }
    if (chay_duong_lai_mau() && !an_toan_dang_giu_banh() && kh_buoc(&vi_tri)) {
        return;
    }
#endif

    if (!chay_duong_lai_mau()) {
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
#if LM_KE_HOACH
        /* Kế hoạch Lượt 2: hàng rào theo làn sa bàn (kh_dat_rao), không phải 18 cm quanh đường dạy. */
        (void)hang_rao;
        tat = kh_lech(&s_kh, vi_tri.x, vi_tri.y, s_kh_s, NULL);
        if (kh_ra_bien(&s_kh, &vi_tri, s_kh_s, tat)) {
#else
        if (tat > hang_rao) {
#endif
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
    if (ra.xong) {
        uint32_t t = chip_mili_giay() - s_chay_t0_ms;
        dk_dat_che_do(DK_PHANH);
        an_toan_bat(false, false);
        led_kieu_nhay(LED_KIEU_SANG_LIEN);
        dat_trang_thai(TT_VE_DICH);
        if (LM_KE_HOACH && chay_duong_lai_mau()) {
            bt_in("# PLAN stats: %lu plans, longest %lu us, %u obstacle cells on the map\n", UL(s_kh_so_lan),
                  UL(s_kh_us_max), (unsigned)s_kh.so_o_vat);
        }
        bt_in("# FINISH t=%lu.%lus line_events=%u tof_events=%u xte_max=%dmm end=%d,%dmm tof_fix=%dmm n=%u fwd_fix=%dmm n=%u\n", UL(t / 1000U),
                    UL(t % 1000U / 100U), an_toan_so_lan_vach(), an_toan_so_lan_tof(),
                    mm(s_lech_ngang_max_cm), mm(vi_tri.x), mm(vi_tri.y), mm(s_tof_sua_cm), (unsigned)s_tof_sua_n, mm(s_sua_doc_cm), (unsigned)s_sua_doc_n);
        return;
    }

    /* Bảo vệ vạch tắt khi mũi xe được phép đi qua vạch xuất phát và vạch đích; mọi chỗ
     * khác hễ có vạch dưới mắt là chạm biên. */
#if BAT_BAO_VE_VACH
    /* Chỉ khi mắt vạch đã học được nền thật: ngưỡng mặc định có thể phanh bậy cả lượt. */
    an_toan_bat(mat_vach_da_hieu_chuan() && ra.s > VACH_TAT_BAT_DAU_CM && ra.quang_con_lai > VACH_TAT_KET_THUC_CM,
                     chay_duong_lai_mau() || ra.quang_con_lai > 10.0f);
#else
    /* Đường lái mẫu có thể kết thúc ở bất kỳ đâu, kể cả ngay trước một vật: lượt né đầu
     * tiên đã chạy tới sát cái ấm đun nước trong lúc bộ an toàn tắt ở 10 cm cuối. */
    an_toan_bat(false, chay_duong_lai_mau() || ra.quang_con_lai > 10.0f);
#endif

    if (an_toan_dang_giu_banh()) {
        /* Bộ an toàn đang giữ bánh; sau đó tăng tốc lại từ đứng yên. */
        s_v_lenh = 0.0f;
        dk_dat_van_toc(0.0f, 0.0f);
        return;
    }

    float v_tran = p->toc_do_chay_cms;
    if (LM_KE_HOACH && chay_duong_lai_mau() && s_bd.duong != lai_mau_duong()) {
        float v_ne = s_kh_ra.bo_gia_dinh ? KH_V_NOI_CMS : KH_V_NE_CMS;   /* né vật: chậm lại */
        v_tran = v_tran < v_ne ? v_tran : v_ne;
    }
    float v_muc_tieu = ho_so_toc_do_gioi_han(duong, ra.s, v_tran, p->gia_toc_giam_cms2, p->gia_toc_ngang_cms2);
    s_v_lenh = ho_so_toc_do_tang_dan(s_v_lenh, v_muc_tieu, p->gia_toc_tang_cms2, p->gia_toc_giam_cms2, BUOC_DT);

    float v = s_v_lenh, w;
    if (fabsf(ra.sai_huong) > XOAY_SAI_HUONG_RAD) {
        /* Mũi xe chĩa lệch xa khỏi đường (ví dụ sau khi chạy tiếp): xoay tại chỗ. */
        v = s_v_lenh = 0.0f;
        w = ra.sai_huong > 0.0f ? XOAY_OMEGA_RADS : -XOAY_OMEGA_RADS;
    } else if (!(ra.do_cong == ra.do_cong) || fabsf(ra.do_cong) < 1e-4f) {
        /* Độ cong không hữu hạn hoặc suy biến: chạy thẳng thay vì chia cho nó. */
        w = 0.0f;
    } else {
        w = v * ra.do_cong;
        if (fabsf(w) > p->omega_toi_da_rads) {
            w = w > 0.0f ? p->omega_toi_da_rads : -p->omega_toi_da_rads;
            /* Không ghi đè bộ tích phân tăng tốc: hồ sơ tốc độ giữ quyền với s_v_lenh. Thay vào đó
             * co tốc độ ra lệnh lại. */
            v = w / ra.do_cong;
        }
    }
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

    if (s_trang_thai == TT_CHAY) {
        /* Bản đồ đã biết, nên một tia ở gần mà không khối cố định nào giải thích được là khối
         * ngẫu nhiên (hoặc xe đã lạc): để bộ an toàn dừng xe, và nạp điểm chạm đó vào lưới tìm
         * đường để A* đi vòng qua. Khi đang đi theo đường vòng tính sẵn thì đường đó né đúng
         * khối này, nên các tia chạm vào nó là chuyện dự kiến và không được chốt bộ an toàn. */
        odo_lay(&vi_tri);
        bool lai_mau = chay_duong_lai_mau();
        /* Đường dạy (NE_SOM_TU_XA = 0): vật lạ ở 11 cm không làm xe dừng nữa; cú né khi tới
         * gần (lm_phat_hien_gan) lo việc đó, phanh cứng ToF vẫn còn ở LM_TRUOC_DUNG_MM. */
        bool vat_la = khoang_cach_mm < TOF_VAT_LA_DUNG_MM &&
                       (lai_mau ? (NE_SOM_TU_XA && lm_bi_chan(&vi_tri, cam_bien, khoang_cach_mm))
                               : !tia_tof_cham_khoi_co_dinh(&vi_tri, cam_bien, khoang_cach_mm) && !vong_giai_thich(&vi_tri, cam_bien, khoang_cach_mm));
        an_toan_tof_vat_la(cam_bien, vat_la);
        if (lai_mau && LM_KE_HOACH) {
            lm_sua_tof(&vi_tri, cam_bien, khoang_cach_mm);
            /* Chỉ ghi vật MỚI: số đo khớp lúc lái Lượt 1 (cùng chỗ, cùng khoảng cách) là đồ
             * vật vốn có, đường dạy đã đi qua an toàn. Ghi cả chúng thì nón 25 độ của ToF bắt
             * mép đồ hai bên đường và lấp kín bản đồ (xe thật 23/11: 100 ô, "no way through"). */
            static const uint8_t k_anh[SO_TOF] = { 0U, LAI_MAU_TOF_TRUOC_TRAI, LAI_MAU_TOF_TRUOC_PHAI, 1U };
            bool moi = lai_mau_vat_la_phia_truoc(k_anh[cam_bien], s_kh_s, khoang_cach_mm);
            /* 24/11: vật cũ cũng ghi (bit KH_MOI tắt). Đúng vệt Lượt 1 thì kế hoạch bỏ qua vật cũ
             * (xe đã đi qua an toàn), nên chúng không lấp kín đường như 23/11; nhưng đi lệch ra
             * thì phải tránh chúng (xe thật 24/11 quẹt khối cũ khi đi vòng). */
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
    static float v[32];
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
