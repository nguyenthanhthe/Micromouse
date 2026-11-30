/******************************************************************************
 * dieu_khien_banh_xe.c - ĐIỀU KHIỂN BÁNH XE: nhịp 1 kHz, vị trí xe, PI tốc độ, tham số
 * Ngắt 1 kHz đọc encoder -> tính vị trí xe -> 200 lần/giây chạy PI giữ tốc độ từng bánh -> ghi PWM.
 * Gộp từ các file gốc: app/control_task.c, control/motor_pid.c, control/odometry.c, control/params.c
 ******************************************************************************/

#include <math.h>
#include <stddef.h>

#include "xe.h"

/* ===================================================================== */
/* Nhịp điều khiển 1 kHz (chạy trong ngắt TIM10)  (file gốc: app/control_task.c) */
/* ===================================================================== */

#define VONG_TOC_DO_CHIA 5                 /* 1 kHz / 5 = 200 Hz */
#define VONG_TOC_DO_DT  (0.001f * VONG_TOC_DO_CHIA)
#define TOC_DO_LOC      0.5f

static volatile che_do_dk_t s_che_do;
static volatile float s_muc_tieu_trai, s_muc_tieu_phai;
static volatile float s_toc_do_trai, s_toc_do_phai;
static volatile float s_pin = PIN_DANH_DINH_V;
static pid_banh_t s_pid_trai, s_pid_phai;
static int32_t s_tich_luy_trai, s_tich_luy_phai;
static uint8_t s_chia;
static bool s_pid_dang_chay;
static uint32_t s_toc_do_cuoi_us;

/* Thử động cơ trên bàn: độ rộng xung thô vòng hở, đè lên chế độ hiện tại cho tới khi
 * dk_dat_che_do() được gọi lại (cơ chế buông tay của $TEST làm việc đó). */
static volatile bool s_tho;
static volatile float s_tho_trai, s_tho_phai;

/* Tổng xung encoder từ lúc bật, dùng cho phép thử chiều $TEST,ENC. */
static volatile int32_t s_encoder_tong_trai, s_encoder_tong_phai;

/* Thống kê thời gian của ngắt, chỉ ngắt 1 kHz được ghi. */
static uint32_t s_ngan_sach_chu_ky;
static volatile uint32_t s_cs_tong, s_cs_n, s_cs_max;
static volatile uint32_t s_chu_ky_cuoi, s_qua_ngan_sach, s_so_lan_qua_gio, s_so_nhip;

/* Khởi tạo nhịp điều khiển 1 kHz (encoder, odometry, PI, an toàn) và bật ngắt. */
void dk_khoi_dong(void)
{
    s_che_do = DK_THA_TROI;
    s_muc_tieu_trai = s_muc_tieu_phai = 0.0f;
    pid_banh_dat_lai(&s_pid_trai);
    pid_banh_dat_lai(&s_pid_phai);
    s_ngan_sach_chu_ky = VONG_LAP_NGAN_SACH_US * chip_chu_ky_moi_us();
    s_toc_do_cuoi_us = chip_micro_giay();
    chip_ngat_1khz_bat();
}

/* Chọn chế độ bánh: chạy theo tốc độ / phanh / thả trôi. */
void dk_dat_che_do(che_do_dk_t che_do)
{
    uint32_t pm = chip_ngat_tam_tat();
    s_tho = false;               /* rời chế độ đang chạy thì kết thúc phép thử thô */
    s_che_do = che_do;
    chip_ngat_khoi_phuc(pm);
}

/* Chạy thử 1 động cơ ở duty cố định trong 1,5 s (lệnh $TEST,MOTOR). */
void dk_thu_dong_co(float do_rong_xung_trai, float do_rong_xung_phai)
{
    uint32_t pm = chip_ngat_tam_tat();
    s_tho_trai = do_rong_xung_trai;
    s_tho_phai = do_rong_xung_phai;
    s_tho = true;
    s_che_do = DK_VAN_TOC;   /* mọi chế độ trừ thả trôi/phanh; chế độ thử thô ghi đè bên dưới */
    chip_ngat_khoi_phuc(pm);
}

/* Tổng số xung encoder 2 bánh từ lúc bật. */
void dk_lay_tong_encoder(int32_t *trai, int32_t *phai)
{
    uint32_t pm = chip_ngat_tam_tat();
    *trai = s_encoder_tong_trai;
    *phai = s_encoder_tong_phai;
    chip_ngat_khoi_phuc(pm);
}

/* Đặt lệnh chuyển động: tốc độ tiến v (cm/s) và tốc độ quay w (rad/s). */
void dk_dat_van_toc(float v_cms, float omega_rads)
{
    float nua = 0.5f * VET_BANH_CM * omega_rads;

    uint32_t pm = chip_ngat_tam_tat();
    s_muc_tieu_trai = v_cms - nua;
    s_muc_tieu_phai = v_cms + nua;
    chip_ngat_khoi_phuc(pm);
}

/* Cập nhật điện áp pin cho bộ PI bù sụt áp. */
void dk_dat_dien_ap_pin(float von) { s_pin = von < 3.0f ? 3.0f : von; }

/* Hai bánh lấy từ cùng một nhịp: ngắt cập nhật chúng thành một cặp. */
/* Đọc tốc độ đo được của 2 bánh (cm/s). */
void dk_lay_toc_do_banh(float *trai_cms, float *phai_cms)
{
    uint32_t pm = chip_ngat_tam_tat();
    *trai_cms = s_toc_do_trai;
    *phai_cms = s_toc_do_phai;
    chip_ngat_khoi_phuc(pm);
}

/* Đọc tốc độ đặt của 2 bánh. */
void dk_lay_muc_tieu(float *trai_cms, float *phai_cms)
{
    uint32_t pm = chip_ngat_tam_tat();
    *trai_cms = s_muc_tieu_trai;
    *phai_cms = s_muc_tieu_phai;
    chip_ngat_khoi_phuc(pm);
}

/* Thống kê thời gian chạy của ngắt 1 kHz (để kiểm tra ngân sách 350 µs). */
void dk_thong_ke(thong_ke_dk_t *ra, bool dat_lai_cua_so)
{
    uint32_t pm = chip_ngat_tam_tat();
    uint32_t cpu = chip_chu_ky_moi_us();
    ra->us_cuoi = s_chu_ky_cuoi / cpu;
    ra->max_us = s_cs_max / cpu;
    ra->trung_binh_us = s_cs_n ? (s_cs_tong / s_cs_n) / cpu : 0U;
    ra->qua_ngan_sach = s_qua_ngan_sach;
    ra->so_lan_qua_gio = s_so_lan_qua_gio;
    ra->so_nhip = s_so_nhip;
    if (dat_lai_cua_so) {
        s_cs_tong = s_cs_n = s_cs_max = 0;
    }
    chip_ngat_khoi_phuc(pm);
}

static void pid_dung(void)
{
    if (s_pid_dang_chay) {
        pid_banh_dat_lai(&s_pid_trai);
        pid_banh_dat_lai(&s_pid_phai);
        s_pid_dang_chay = false;
    }
}

/* THÂN NGẮT 1 kHz: encoder -> vị trí xe -> an toàn -> (mỗi 5 ms) PI -> PWM. */
static void ngat_dieu_khien_1khz(void)
{
    int32_t dl = ENCODER_PHAI_DAU * (int32_t)chip_encoder_phai_tang();   /* hai kênh bị nối chéo, xem cau_hinh.h */
    int32_t dr = ENCODER_TRAI_DAU * (int32_t)chip_encoder_trai_tang();

    const float cm_moi_xung = CM_MOI_XUNG * tham_so_xe()->odo_k;   /* ODO_K: chỉnh bằng $CAL,ODO */
    odo_cap_nhat_banh((float)dl * cm_moi_xung, (float)dr * cm_moi_xung);
    s_tich_luy_trai += dl;
    s_tich_luy_phai += dr;
    s_encoder_tong_trai += dl;
    s_encoder_tong_phai += dr;

    an_toan_nhip_1khz(mat_vach_tren_bang_dinh(VACH_TRAI), mat_vach_tren_bang_dinh(VACH_PHAI));

    che_do_dk_t che_do = s_che_do;
    if (che_do == DK_VAN_TOC && an_toan_cho_phanh()) {
        dong_co_phanh();                 /* giữ phanh phản xạ giữa hai lần chạy vòng tốc độ */
    }

    /* Thử động cơ trên bàn: độ rộng xung thô ở đủ nhịp 1 kHz, phanh phản xạ vẫn thắng.
     * Vòng tốc độ tắt nên trạng thái PID không bị xáo trộn. */
    if (s_tho) {
        if (an_toan_cho_phanh()) {
            dong_co_phanh();
        } else {
            dong_co_dat(s_tho_trai, s_tho_phai);
        }
        return;
    }

    if (++s_chia < VONG_TOC_DO_CHIA) {
        return;
    }
    s_chia = 0;

    /* Đo khoảng thời gian thật: ngắt có thể lỡ nhịp, nếu chia số xung cộng dồn cho cố định
     * 5 ms thì tốc độ bị báo cao hơn thật. */
    uint32_t bay_gio_us = chip_micro_giay();
    float dt = (float)(bay_gio_us - s_toc_do_cuoi_us) * 1e-6f;
    s_toc_do_cuoi_us = bay_gio_us;
    if (dt < 0.0005f) {
        dt = VONG_TOC_DO_DT;
    } else if (dt > 0.050f) {
        dt = 0.050f;
    }

    float vl = (float)s_tich_luy_trai * CM_MOI_XUNG * tham_so_xe()->odo_k / dt;
    float vr = (float)s_tich_luy_phai * CM_MOI_XUNG * tham_so_xe()->odo_k / dt;
    s_tich_luy_trai = s_tich_luy_phai = 0;
    s_toc_do_trai += TOC_DO_LOC * (vl - s_toc_do_trai);
    s_toc_do_phai += TOC_DO_LOC * (vr - s_toc_do_phai);

    if (che_do == DK_THA_TROI) {
        dong_co_tha_troi();
        pid_dung();
        return;
    }
    if (che_do == DK_PHANH) {
        dong_co_phanh();
        pid_dung();
        return;
    }

    float tl = s_muc_tieu_trai, tr = s_muc_tieu_phai;
    lenh_an_toan_t lenh = an_toan_lenh(&tl, &tr);
    if (lenh == AT_LENH_PHANH) {
        dong_co_phanh();
        pid_dung();
        return;
    }
    s_pid_dang_chay = true;
    float dien_ap_pin = s_pin;
    float do_rong_xung_trai = pid_banh_buoc(&s_pid_trai, tl, s_toc_do_trai, dien_ap_pin, dt);
    float do_rong_xung_phai = pid_banh_buoc(&s_pid_phai, tr, s_toc_do_phai, dien_ap_pin, dt);

    /* Ngắt ADC dò vạch có thể phanh bất cứ lúc nào: quyết định và ghi PWM trong lúc tắt
     * ngắt đó, để lệnh phanh không bao giờ bị độ rộng xung cũ ghi đè. */
    uint32_t pm = chip_ngat_tam_tat();
    if (an_toan_cho_phanh()) {
        dong_co_phanh();
    } else {
        dong_co_dat(do_rong_xung_trai, do_rong_xung_phai);
    }
    chip_ngat_khoi_phuc(pm);
}

/* Ngắt TIM10, 1 kHz. */
/* Hàm được gọi trong mỗi ngắt 1 kHz (phần thân nằm ở dieu_khien.c). */
void chip_ngat_1khz_goi_lai(void)
{
    uint32_t t0 = chip_so_chu_ky();
    ngat_dieu_khien_1khz();
    uint32_t dt = chip_so_chu_ky() - t0;

    s_chu_ky_cuoi = dt;
    s_cs_tong += dt;
    s_cs_n++;
    if (dt > s_cs_max) {
        s_cs_max = dt;
    }
    if (dt > s_ngan_sach_chu_ky) {
        s_qua_ngan_sach++;
    }
    if (chip_ngat_1khz_qua_gio()) {
        s_so_lan_qua_gio++;
    }
    s_so_nhip++;
}

/* Ngắt canh gác analog của ADC: một mắt dò vạch vừa vượt ngưỡng vạch. */
/* Hàm được gọi ngay trong ngắt khi mắt dò chạm vạch. */
void chip_adc_canh_gac_goi_lai(void)
{
    if (s_che_do == DK_VAN_TOC) {
        an_toan_ngat_vach();
    }
}

/* ===================================================================== */
/* Bộ PI tốc độ từng bánh  (file gốc: control/motor_pid.c) */
/* ===================================================================== */

/* Xoá trạng thái bộ PI của 1 bánh. */
void pid_banh_dat_lai(pid_banh_t *pid)
{
    pid->integral = 0.0f;
    pid->do_rong_xung_cuoi = 0.0f;
    pid->muc_tieu_cuoi = 0.0f;
    pid->do_duoc_cuoi = 0.0f;
}

/* Bộ PI 1 bánh: từ tốc độ đặt và tốc độ đo ra duty PWM (có bù pin, chống bão hoà). */
float pid_banh_buoc(pid_banh_t *pid, float muc_tieu, float do_duoc, float dien_ap_pin, float dt)
{
    /* NaN/Inf không bao giờ được tới thanh ghi PWM: mọi phép so sánh với NaN đều sai nên
     * nó sẽ lọt thẳng qua các bước kẹp bên dưới. */
    if (!(muc_tieu == muc_tieu) || !(do_duoc == do_duoc) || !(dien_ap_pin == dien_ap_pin) || !(dt == dt) ||
        muc_tieu > 1.0e6f || muc_tieu < -1.0e6f || do_duoc > 1.0e6f || do_duoc < -1.0e6f) {
        pid->integral = 0.0f;
        pid->do_rong_xung_cuoi = 0.0f;
        pid->do_duoc_cuoi = 0.0f;
        return 0.0f;
    }

    /* Vùng chết: khi được lệnh đứng yên thì xoá tích phân để không bị tích luỹ quá mức */
    if (fabsf(muc_tieu) < 0.5f) {
        pid->integral = 0.0f;
        pid->do_rong_xung_cuoi = 0.0f;
        pid->muc_tieu_cuoi = 0.0f;
        pid->do_duoc_cuoi = do_duoc;
        return 0.0f;
    }

    /* Đổi chiều: tích phân đang lưu thuộc về chiều cũ, không được chống lại lệnh mới (ví
     * dụ bộ an toàn lùi ngay sau khi xe bị kẹt). */
    if (pid->muc_tieu_cuoi != 0.0f && ((pid->muc_tieu_cuoi > 0.0f) != (muc_tieu > 0.0f))) {
        pid->integral = 0.0f;
    }
    pid->muc_tieu_cuoi = muc_tieu;

    /* Hệ số có thể chỉnh qua Bluetooth; đọc chúng như một bản chụp thống nhất để một lệnh
     * $SET tới giữa chừng không trộn KI mới với KP cũ. */
    tham_so_t ps;
    tham_so_chup(&ps);
    float kv = ps.pid_kv, ks = ps.pid_ks, kp = ps.pid_kp, ki = ps.pid_ki, kd = ps.pid_kd,
          doi_dan = ps.doi_dan_xung;

    float loi = muc_tieu - do_duoc;
    float ff = kv * muc_tieu;

    if (muc_tieu > 0.5f) {
        ff += ks;
    } else if (muc_tieu < -0.5f) {
        ff -= ks;
    }

    /* Đạo hàm theo giá trị đo (không theo sai số): làm dịu rung tốc độ bánh; khi mục tiêu
     * nhảy bậc thì khâu D không đá đầu ra. */
    float d = kd * (do_duoc - pid->do_duoc_cuoi) / dt;
    pid->do_duoc_cuoi = do_duoc;

    /* Kẹp điện áp pin trước, để giới hạn và số chia độ rộng xung khớp nhau. */
    if (dien_ap_pin < 3.0f) {
        dien_ap_pin = 3.0f;
    }
    float gioi_han = dien_ap_pin < PID_VON_TOI_DA ? dien_ap_pin : PID_VON_TOI_DA;

    /* Chống bão hoà tích phân kiểu tính ngược: giới hạn tích phân bằng phần dư còn lại sau
     * thuận chiều, P và D, chứ không bằng giới hạn thô của cơ cấu chấp hành. */
    float co_so = ff + kp * loi - d;
    float du_dia = gioi_han - fabsf(co_so);
    float chi_so_max = (du_dia > 0.0f) ? du_dia : 0.0f;

    float von = co_so + pid->integral;
    if (von > gioi_han) {
        von = gioi_han;
    } else if (von < -gioi_han) {
        von = -gioi_han;
    }

    /* Chỉ cộng tích phân khi sai số không đẩy đầu ra sâu thêm vào bão hoà; bước kẹp giữ
     * phần tích luỹ nằm trong phần dư. */
    float chi_so_tiep = pid->integral + ki * loi * dt;
    if (chi_so_tiep > chi_so_max) {
        chi_so_tiep = chi_so_max;
    } else if (chi_so_tiep < -chi_so_max) {
        chi_so_tiep = -chi_so_max;
    }
    if (!((von >= gioi_han && loi > 0.0f) || (von <= -gioi_han && loi < 0.0f))) {
        pid->integral = chi_so_tiep;
    }

    float xung_muc_tieu = von / dien_ap_pin;
    /* Giới hạn tốc độ đổi xung: tránh nhảy tức thì từ -100% lên +100% gây xung điện cảm
     * trên chân VM của DRV8833 */
    float chenh = xung_muc_tieu - pid->do_rong_xung_cuoi;
    if (chenh > doi_dan) {
        xung_muc_tieu = pid->do_rong_xung_cuoi + doi_dan;
    } else if (chenh < -doi_dan) {
        xung_muc_tieu = pid->do_rong_xung_cuoi - doi_dan;
    }
    pid->do_rong_xung_cuoi = xung_muc_tieu;
    return xung_muc_tieu;
}

/* ===================================================================== */
/* Vị trí xe x, y, góc (odometry)  (file gốc: control/odometry.c) */
/* ===================================================================== */

static volatile vi_tri_t s_vi_tri;
static volatile bool s_dung_gyro;
static volatile float s_gyro_w;       /* rad/s, tốc độ quay đo được gần nhất */

#define TRUOT_TOC_DO_RADS 1.5f           /* ngưỡng chênh lệch rad/s (~85 độ/s) */

/* Đưa góc về khoảng -π..+π. */
float quy_ve_pi(float a)
{
    /* Có giới hạn ngay từ cách viết (Luật 4): vòng lặp không bao giờ làm treo ngắt 1 kHz. */
    if (!(a == a)) {
        return 0.0f;                 /* vào NaN thì ra 0: không bao giờ lan NaN */
    }
    for (uint8_t i = 0; i < 4U; i++) {
        if (a > 3.14159265f) {
            a -= 6.2831853f;
        } else if (a < -3.14159265f) {
            a += 6.2831853f;
        } else {
            break;
        }
    }
    if (a > 3.14159265f || a < -3.14159265f) {
        return 0.0f;                 /* vẫn ngoài phạm vi (Inf): từ chối */
    }
    return a;
}

/* Đặt lại vị trí xe (x, y, góc) - gọi lúc bắt đầu chạy. */
void odo_dat_lai(const vi_tri_t *vi_tri)
{
    uint32_t pm = chip_ngat_tam_tat();
    s_vi_tri = *vi_tri;
    s_gyro_w = 0.0f;
    chip_ngat_khoi_phuc(pm);
}

/* Bật/tắt dùng gyro cho góc (tắt khi IMU hỏng). */
void odo_dung_gyro(bool on)
{
    s_dung_gyro = on;
    if (!on) {
        s_gyro_w = 0.0f;
    }
}

/* Cập nhật vị trí xe từ quãng đường 2 bánh trong 1 ms (trộn với gyro). */
void odo_cap_nhat_banh(float d_trai_cm, float d_phai_cm)
{
    float ds = 0.5f * (d_trai_cm + d_phai_cm);
    float th = s_vi_tri.th;

    if (!s_dung_gyro) {
        float d_goc = (d_phai_cm - d_trai_cm) / VET_BANH_CM;
        s_vi_tri.th = quy_ve_pi(th + d_goc);
        th += 0.5f * d_goc; /* góc ở giữa bước */
    } else {
        /* Tích phân góc theo điểm giữa, có phát hiện trượt: ở 1 kHz, dt là 0,001 s. So tốc độ
         * quay theo encoder với tốc độ quay của gyro. */
        float w = s_gyro_w;
        float d_goc_encoder = (d_phai_cm - d_trai_cm) / VET_BANH_CM;
        float w_encoder = d_goc_encoder * 1000.0f;
        float d_goc;
        if (fabsf(w_encoder - w) > TRUOT_TOC_DO_RADS) {
            /* Phát hiện bánh trượt: bỏ hướng theo encoder, chỉ tích phân bằng gyro */
            d_goc = w * 0.001f;
        } else {
            /* Khớp nhau: trộn gyro và góc giữa theo bánh */
            d_goc = 0.85f * w * 0.001f + 0.15f * d_goc_encoder;
        }
        s_vi_tri.th = quy_ve_pi(th + d_goc);
        th += 0.5f * d_goc; /* góc ở giữa bước */
    }
    s_vi_tri.x += ds * cosf(th);
    s_vi_tri.y += ds * sinf(th);
}

/* Cộng thêm một góc quay đo bằng gyro. */
void odo_cong_gyro(float d_goc_rad)
{
    if (!s_dung_gyro) {
        return;
    }
    uint32_t pm = chip_ngat_tam_tat();
    s_vi_tri.th = quy_ve_pi(s_vi_tri.th + d_goc_rad);
    chip_ngat_khoi_phuc(pm);
}

/* Đưa tốc độ quay mới nhất từ gyro vào odometry. */
void odo_dat_toc_do_gyro(float gyro_z_rads)
{
    s_gyro_w = gyro_z_rads;
}

/* Đọc vị trí hiện tại của xe (x, y, góc) an toàn khi đang có ngắt. */
void odo_lay(vi_tri_t *ra)
{
    uint32_t pm = chip_ngat_tam_tat();
    *ra = s_vi_tri;
    chip_ngat_khoi_phuc(pm);
}

/* Định vị lại bằng tường: dịch vị trí ước lượng một đoạn d_ngang_cm theo trục ngang
 * của xe (+ = sang trái). Giữ luôn: mọi lần odo_lay() sau đều thấy. */
/* Dời vị trí xe sang ngang (sửa lệch bằng ToF). */
void odo_dich_ngang(float d_ngang_cm)
{
    uint32_t pm = chip_ngat_tam_tat();
    float c = cosf(s_vi_tri.th), s = sinf(s_vi_tri.th);
    s_vi_tri.x -= d_ngang_cm * s;
    s_vi_tri.y += d_ngang_cm * c;
    chip_ngat_khoi_phuc(pm);
}

/* Dời vị trí xe theo chiều dọc (sửa lệch bằng ToF trước). */
void odo_dich_doc(float d_doc_cm)
{
    uint32_t pm = chip_ngat_tam_tat();
    s_vi_tri.x += d_doc_cm * cosf(s_vi_tri.th);
    s_vi_tri.y += d_doc_cm * sinf(s_vi_tri.th);
    chip_ngat_khoi_phuc(pm);
}

/* 29/11: xoay góc xe (sửa góc bằng ToF chạm khối cố định). */
void odo_xoay(float d_goc_rad)
{
    uint32_t pm = chip_ngat_tam_tat();
    s_vi_tri.th = quy_ve_pi(s_vi_tri.th + d_goc_rad);
    chip_ngat_khoi_phuc(pm);
}

/* ===================================================================== */
/* 29 tham số chỉnh qua Bluetooth  (file gốc: control/params.c) */
/* ===================================================================== */

typedef struct {
    const char *ten;
    size_t do_lech;
    float mac_dinh, lo, hi;
} dinh_nghia_tham_so_t;

#define P(ten, truong, mac_dinh, lo, hi) { ten, offsetof(tham_so_t, truong), mac_dinh, lo, hi }

/* Khoảng giới hạn để chặn gõ nhầm, không chặn chỉnh dở: nó giới hạn những gì phần cứng chịu được. */
static const dinh_nghia_tham_so_t k_bang_tham_so[] = {
    P("KV",        pid_kv,           PID_KV_V_MOI_CMS,         0.0f,  0.5f),
    P("KS",        pid_ks,           PID_KS_V,                 0.0f,  3.0f),
    P("KP",        pid_kp,           PID_KP_V_MOI_CMS,         0.0f,  1.0f),
    P("KI",        pid_ki,           PID_KI_V_MOI_CM,          0.0f,  10.0f),
    P("KD",        pid_kd,           PID_KD_V_S2_MOI_CM,       0.0f,  1.275f),
    P("SLEW",      doi_dan_xung,        DONG_CO_TOC_DO_DOI_XUNG_MAX, 0.01f, 2.0f),
    P("CRUISE",    toc_do_chay_cms,       TOC_DO_CHAY_CMS,         0.0f,  80.0f),
    P("ACCEL",     gia_toc_tang_cms2,       GIA_TOC_TANG_CMS2,               1.0f,  500.0f),
    P("DECEL",     gia_toc_giam_cms2,       GIA_TOC_GIAM_CMS2,               1.0f,  500.0f),
    P("LA_MIN",    nhin_truoc_min_cm,        NHIN_TRUOC_TOI_THIEU_CM,         2.0f,  30.0f),
    P("LA_MAX",    nhin_truoc_max_cm,        NHIN_TRUOC_TOI_DA_CM,         2.0f,  30.0f),
    P("LA_KV",     nhin_truoc_kv_s,          NHIN_TRUOC_KV_S,           0.0f,  2.0f),
    P("OMEGA_MAX", omega_toi_da_rads,   OMEGA_TOI_DA_RADS,           0.1f,  10.0f),
    P("ALAT",      gia_toc_ngang_cms2,       GIA_TOC_NGANG_TOI_DA_CMS2,           50.0f, 1000.0f),
    P("XTEK",      lech_ngang_k,            BD_HE_SO_LECH_NGANG,              0.0f,  1.5f),
    P("MAN_V",     lai_tay_toc_do_cms, LAI_TAY_TOC_DO_CMS,         0.0f,  80.0f),
    P("MAN_W",     lai_tay_quay_rads, LAI_TAY_QUAY_RADS,         0.0f,  10.0f),
    P("REC_V",     ghi_toc_do_max_cms,      LM_GHI_TOC_DO_TOI_DA_CMS,       3.0f,  80.0f),
    P("CORRIDOR",  hanh_lang_cm,      LM_HANH_LANG_CM,       0.0f,  20.0f),
    P("DIAG_HALT", cheo_dung_mm,     LM_CHEO_DUNG_MM,      10.0f, 100.0f),
    P("FENCE",     hang_rao_cm,         LM_HANG_RAO_CM,          5.0f,  60.0f),
    P("FENCE_RUN", hang_rao_chay_cm,     LM_HANG_RAO_CHAY_CM,      5.0f,  100.0f),
    P("DET_SIDE",  ne_sang_ben_cm,   LM_NE_SANG_BEN_CM,    6.0f,  30.0f),
    P("DET_MAX",   ne_toi_da,       LM_SO_LAN_NE_TOI_DA,        0.0f,  5.0f),
    P("EARLY_MIN", som_toi_thieu_mm,     LM_SOM_TOI_THIEU_MM,      110.0f, 500.0f),
    P("EARLY_MAX", som_toi_da_mm,     LM_SOM_TOI_DA_MM,      110.0f, 500.0f),
    P("FIX_GAIN",  he_so_sua,         LM_HE_SO_SUA,          0.0f,  0.2f),
    P("FIX_MAX",   sua_toi_da_cm,       LM_SUA_TOI_DA_CM,        0.0f,  15.0f),
    P("GYRO_K",    gyro_he_so,       IMU_GYRO_HE_SO,           0.9f,  1.1f),
    P("TOF_BU0",   tof_bu0,          0.0f,                    -80.0f, 80.0f),
    P("TOF_BU1",   tof_bu1,          0.0f,                    -80.0f, 80.0f),
    P("TOF_BU2",   tof_bu2,          0.0f,                    -80.0f, 80.0f),
    P("TOF_BU3",   tof_bu3,          0.0f,                    -80.0f, 80.0f),
    P("ODO_K",     odo_k,            1.0f,                     0.9f,  1.1f),
};

#define SO_THAM_SO ((uint8_t)(sizeof k_bang_tham_so / sizeof k_bang_tham_so[0]))

static tham_so_t s_bo_dem[2];
static volatile uint8_t s_dang_dung;   /* 0 hoặc 1: bộ đệm nào đang được công bố */
static bool s_da_nap;

static bool so_chuoi_khong_hoa(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        char ca = (*a >= 'a' && *a <= 'z') ? (char)(*a - 'a' + 'A') : *a;
        char cb = (*b >= 'a' && *b <= 'z') ? (char)(*b - 'a' + 'A') : *b;
        if (ca != cb) {
            return false;
        }
    }
    return *a == *b;
}

static int tim(const char *ten)
{
    for (uint8_t i = 0; i < SO_THAM_SO; i++) {
        if (so_chuoi_khong_hoa(ten, k_bang_tham_so[i].ten)) {
            return i;
        }
    }
    return -1;
}

/* Con trỏ tới bộ tham số đang dùng. */
const tham_so_t *tham_so_xe(void)
{
    if (!s_da_nap) {
        tham_so_mac_dinh();
    }
    return &s_bo_dem[s_dang_dung];
}

/* Chép bộ đang dùng sang bộ đệm phụ, đổi một trường ở đó, rồi công bố bằng một lần ghi
 * một byte. Ngắt chỉ đọc bộ đã công bố nên không bao giờ thấy giá trị ghi dở và không
 * bao giờ phải chờ. */
/* Chép nguyên bộ tham số (đọc an toàn từ trong ngắt). */
void tham_so_chup(tham_so_t *ra)
{
    if (!s_da_nap) {
        tham_so_mac_dinh();
    }
    uint8_t i = s_dang_dung;            /* đọc một byte, không thể bị cắt ngang */
    *ra = s_bo_dem[i];                 /* bên ghi chỉ đụng tới bộ đệm còn lại */
}

/* Đưa mọi tham số về giá trị mặc định. */
void tham_so_mac_dinh(void)
{
    uint8_t khong_dung = (uint8_t)(s_dang_dung ^ 1U);
    for (uint8_t i = 0; i < SO_THAM_SO; i++) {
        *((float *)((char *)&s_bo_dem[khong_dung] + k_bang_tham_so[i].do_lech)) = k_bang_tham_so[i].mac_dinh;
    }
    s_dang_dung = khong_dung;
    /* Nạp luôn bộ đệm còn lại để lúc đầu hai bộ giống nhau */
    uint8_t ben_kia = (uint8_t)(khong_dung ^ 1U);
    s_bo_dem[ben_kia] = s_bo_dem[khong_dung];
    s_da_nap = true;
}

/* Đổi một tham số theo tên (lệnh $SET); kiểm tra nằm trong khoảng cho phép. */
bool tham_so_dat(const char *ten, float gia_tri)
{
    int i = tim(ten);

    (void)tham_so_xe();
    /* NaN trượt cả hai phép so sánh nên cũng bị từ chối. */
    if (i < 0 || !(gia_tri >= k_bang_tham_so[i].lo && gia_tri <= k_bang_tham_so[i].hi)) {
        return false;
    }
    uint8_t khong_dung = (uint8_t)(s_dang_dung ^ 1U);
    s_bo_dem[khong_dung] = s_bo_dem[s_dang_dung];
    *((float *)((char *)&s_bo_dem[khong_dung] + k_bang_tham_so[i].do_lech)) = gia_tri;
    s_dang_dung = khong_dung;                /* công bố */
    return true;
}

/* Đọc giá trị một tham số theo tên. */
bool tham_so_doc(const char *ten, float *ra)
{
    int i = tim(ten);
    if (i < 0) {
        return false;
    }
    (void)tham_so_xe();
    *ra = *(float *)((char *)&s_bo_dem[s_dang_dung] + k_bang_tham_so[i].do_lech);
    return true;
}

/* Khoảng cho phép của tham số thứ i. */
bool tham_so_khoang(const char *ten, float *lo, float *hi)
{
    int i = tim(ten);

    if (i < 0) {
        return false;
    }
    *lo = k_bang_tham_so[i].lo;
    *hi = k_bang_tham_so[i].hi;
    return true;
}

/* Xuất bộ tham số để lưu flash. */
void tham_so_xuat(float *ra)
{
    for (uint8_t i = 0; i < SO_THAM_SO; i++) {
        ra[i] = tham_so_gia_tri(i);
    }
}

/* Mã kiểm tra của bộ tham số (phát hiện dữ liệu flash hỏng). */
uint32_t tham_so_crc(const float *in, uint32_t dem)
{
    uint32_t h = 2166136261U;            /* băm FNV-1a */
    const uint8_t *b = (const uint8_t *)in;

    for (uint32_t i = 0U; i < dem * (uint32_t)sizeof(float); i++) {
        h = (h ^ b[i]) * 16777619U;
    }
    return h;
}

/* Nạp bộ tham số đọc từ flash. */
bool tham_so_nhap(const float *in, uint32_t dem, uint32_t crc)
{
    /* Số lượng khác nhau tức là firmware có bảng khác: lúc đó thứ tự không còn ý nghĩa. */
    if (dem != SO_THAM_SO || tham_so_crc(in, dem) != crc) {
        return false;
    }
    for (uint8_t i = 0; i < SO_THAM_SO; i++) {
        if (!(in[i] >= k_bang_tham_so[i].lo && in[i] <= k_bang_tham_so[i].hi)) {
            return false;
        }
    }
    for (uint8_t i = 0; i < SO_THAM_SO; i++) {
        (void)tham_so_dat(k_bang_tham_so[i].ten, in[i]);
    }
    return true;
}

/* Số lượng tham số chỉnh được (29). */
uint8_t tham_so_so_luong(void) { return SO_THAM_SO; }
/* Tên của tham số thứ i. */
const char *tham_so_ten(uint8_t chi_so) { return chi_so < SO_THAM_SO ? k_bang_tham_so[chi_so].ten : ""; }
/* Giá trị của tham số thứ i. */
float tham_so_gia_tri(uint8_t chi_so)
{
    (void)tham_so_xe();
    return chi_so < SO_THAM_SO ? *(float *)((char *)&s_bo_dem[s_dang_dung] + k_bang_tham_so[chi_so].do_lech) : 0.0f;
}
