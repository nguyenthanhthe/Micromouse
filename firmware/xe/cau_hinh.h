/******************************************************************************
 * cau_hinh.h - HẰNG SỐ CẤU HÌNH XE (file gốc: app/robot_config.h)
 * Kích thước bánh, chân cắm, ngưỡng ToF, tốc độ, hệ số PI...
 * Đây là file DUY NHẤT cần sửa khi chỉnh thông số xe.
 ******************************************************************************/
/* Hằng số của xe, cảm biến và chiến thuật - muốn chỉnh xe thì sửa đúng file này. ĐO =
 * phải đo trên xe thật trước khi tin kết quả chạy. CHỈNH = điểm xuất phát hợp lý, sẽ
 * còn đổi khi thử trên bàn. Đơn vị: cm, s, rad trừ khi tên ghi khác. */
#ifndef CAU_HINH_H
#define CAU_HINH_H

/* ---- Bánh xe và động cơ (khớp sim/params.py) --------------------------- */
#define BAN_KINH_BANH_CM          1.71f     /* 08/11/2026: đẩy 3 lần qua đoạn 100 cm dán băng dính, trung bình 7803 xung (trước để
                                             * 1,6 nên đọc thiếu 7 %) */
#define VET_BANH_CM           7.2f
/* N20 6 V / 500 vòng/phút = hộp số 1:30 (bảng của người bán trong docs/): 7 xung/vòng
 * x4 x 30. ĐO: quay tay một bánh 10 vòng, bộ đếm phải tăng 8400. */
#define ENCODER_XUNG_MOI_VONG 840.0f
#define CM_MOI_XUNG             (6.2831853f * BAN_KINH_BANH_CM / ENCODER_XUNG_MOI_VONG)

/* ĐO: chọn +1/-1 sao cho lệnh "tiến" làm cả hai bánh tiến và cả hai encoder đếm lên.
 * Kiểm bằng chương trình thử trên bàn (bench/bench.ino). Ghi chú phần cứng: kênh trái
 * AO1/AO2 của DRV8833 bị ngược chiều so với kênh phải; đặt DONG_CO_TRAI_DAU = -1 để
 * hai bánh cùng quay TIẾN. Chữ TRÁI trong bốn hằng số dấu này là kênh mà PCB ghi là
 * trái (MOT_IN1/2, TIM3), nhưng thực tế nó lái bánh PHẢI của xe: trên xe, quay ngược
 * kim đồng hồ làm góc quay tăng trong khi tốc độ "phải trừ trái" theo encoder lại
 * giảm. dong_co_dat() và ngat_dieu_khien_1khz() đã đổi chéo kênh, nên mọi thứ phía
 * trên hai hàm này là trái/phải thật. */
#define DONG_CO_TRAI_DAU          (-1)
#define DONG_CO_PHAI_DAU         (+1)
#define ENCODER_TRAI_DAU            (+1)
#define ENCODER_PHAI_DAU           (-1)
#define IMU_GYRO_Z_DAU          (+1)      /* +1 khi rẽ trái (ngược kim đồng hồ) đọc ra số dương */
/* 08/11/2026: quay tay 5 vòng mỗi chiều đọc được 1726 và 1743 độ trên 1800 (sai thang
 * của chip, cài đặt +-500 độ/s là đúng); với 1,038 thì đọc 1806 và 1812. Lấy trung
 * bình hai lần đo. Đo lại bằng $SET,GYRO_K. */
#define IMU_GYRO_HE_SO           1.035f

/* ---- Vòng tốc độ bánh (200 Hz) ----------------------------------------- Bù thuận
 * chiều tính từ bảng động cơ ở 6 V: dòng kẹt 300 mA -> R = 20 ohm, không tải 30 mA ->
 * mất 0,6 V cho ma sát, 5,4 V còn lại là sức phản điện động ở 500 vòng/phút = 83,8
 * cm/s với bánh 32 mm. Lệnh `python -m sim.params` in ra các số này. */
#define PID_KV_V_MOI_CMS         0.0645f   /* CHỈNH: sức phản điện động, vôn mỗi cm/s */
#define PID_KS_V                 0.60f     /* CHỈNH: ma sát tĩnh, vôn */
#define PID_KP_V_MOI_CMS         0.045f    /* CHỈNH: tỉ lệ theo KV, giữ hệ số vòng như trước */
#define PID_KI_V_MOI_CM          0.50f     /* CHỈNH */
#define PID_KD_V_S2_MOI_CM       0.0f      /* CHỈNH: đạo hàm theo giá trị đo (giảm dao động) */
#define PID_VON_TOI_DA            6.0f      /* định mức động cơ; pin 2S lên tới 8,4 V */
#define DONG_CO_TOC_DO_DOI_XUNG_MAX 0.20f     /* độ rộng xung đổi tối đa mỗi vòng 5 ms để tránh xung điện cảm */
#define PIN_DANH_DINH_V           7.4f
#define PIN_CAU_PHAN_AP             4.03f     /* (100k + 33k) / 33k */
#define PIN_SUT_AP_DIODE_V        0.0f      /* P-MOSFET AO3401A (Q1) chống cắm ngược pin, sụt áp không đáng kể */
#define PIN_YEU_V               6.6f
/* ---- Bảo vệ pin (LiPo 2S, không có mạch BMS). Mọi kiểm tra chỉ chạy khi điện áp pin
 * > 5 V: chỉ cắm USB thì cầu phân áp đọc ~0 V. ---------------- */
#define PIN_TRUOC_CHAY_TOI_THIEU_V     6.6f      /* mức nghỉ tối thiểu để cho chạy (3,3 V/cell) */
#define PIN_CAT_KHI_CHAY_V        6.1f      /* ngưỡng cắt khi đang chạy, phải kéo dài (~3,05 V/cell) */
#define PIN_SUT_NGUY_HIEM_V 5.6f      /* dừng ngay lập tức */
#define PIN_SUT_CHONG_DOI_MS     300U      /* sụt áp khi vào cua kéo dài 100-200 ms */
#define VONG_LAP_NGAN_SACH_US           350U      /* nhịp 1 kHz phải chạy xong trong khoảng này (báo trong $L) */

/* ---- Bám đường ----------------------------------------------------------- */
#define TOC_DO_CHAY_CMS         26.0f     /* 30/11: tối ưu theo thước đo 11 s & ref phucnv1206 (cột phải quét vật 26 cm/s,
                                           * cột trái 38 cm/s); đổi được bằng $SET,CRUISE (nhớ $DEF rồi $SAVE nếu flash còn lưu cũ) */
#define TOC_DO_TOI_THIEU_CMS            6.0f
#define GIA_TOC_TANG_CMS2               60.0f     /* 09:45: 90 -> 60 (xe thật 09:53 đụng khối cố định 2 lần ở đoạn đầu) */
#define GIA_TOC_GIAM_CMS2               80.0f
#define OMEGA_TOI_DA_RADS           3.0f
#define NHIN_TRUOC_CM             10.0f     /* tầm nhìn trước mặc định */
#define NHIN_TRUOC_TOI_THIEU_CM         7.5f      /* tầm nhìn ngắn ở khúc cua để không cắt góc */
#define NHIN_TRUOC_TOI_DA_CM         14.0f     /* ổn định mượt trên đoạn thẳng tốc độ cao */
#define NHIN_TRUOC_KV_S           0.18f     /* tự co giãn: Ld = kẹp(MIN + KV * v, MIN, MAX) */
#define XOAY_SAI_HUONG_RAD    1.05f     /* lệch hướng hơn mức này thì xoay tại chỗ trước */
#define XOAY_OMEGA_RADS         5.0f      /* 29/11: 2 -> 5 rad/s (bánh 18 cm/s), xoay về hướng đường mới nhanh như nhóm Khôi.
                                            * 29/11 chiều: 5 -> 4 và tăng dần (xe thật rít bánh ở khúc quẹo gặp vật / góc 90 độ) */
#define XOAY_OMEGA_MIN_RADS     1.5f      /* ... còn lệch ít thì xoay chậm dần tới chừng này (khỏi lố rồi xoay ngược) */
#define XOAY_KP                 4.0f      /* ... tốc độ xoay = chừng này x độ lệch (rad), kẹp trong [MIN, XOAY_OMEGA_RADS] */
#define XOAY_GIA_TOC_RADS2      25.0f     /* ... tốc độ xoay đổi tối đa chừng này mỗi giây (0 -> 4 rad/s trong 0,16 s) */
#define DD_GOP_GOC_CM           5.0f      /* góc đường A* cách nhau dưới chừng này thì gộp làm một trước khi làm tròn: hai góc
                                            * 2,8 cm thì vòng làm tròn chỉ ~1,4 cm, góc 90 độ gần như vuông, xe phải đứng xoay */
/* Giới hạn gia tốc ngang (hướng tâm) khi vào cua: a_lat = v^2 / R <= 3,5 m/s^2 -> góc
 * bo R = 8,0 cm chạy tối đa 52,9 cm/s. Ở tốc độ chạy hiện tại nó không tác dụng; tự có
 * hiệu lực khi tăng CRUISE. */
#define GIA_TOC_NGANG_TOI_DA_CMS2           350.0f    /* 3.5 m/s^2 */
#define BD_HE_SO_LECH_NGANG              0.6f      /* tỉ lệ kéo về đường theo lệch ngang (0 = Pure Pursuit thuần) */

/* ---- Mắt dò vạch (ITR1502SR40A trên ADC1 IN8/IN9) ---------------------- Cảm biến
 * quang phản xạ dán bề mặt Everlight ITR1502SR40A/TR8 (SENS1, SENS2). Khoảng cách tới
 * sàn tốt nhất: 4,0 mm (dùng được 1,0..6,0 mm). Nối vào ADC1_IN8 (PB0, trái) và
 * ADC1_IN9 (PB1, phải). LED hồng ngoại bật qua PA8 (LINE_LED_EN -> MOSFET Q2). 1: mạch
 * lấy ra ở chân emitter với điện trở 22k xuống GND: nền trắng đọc CAO, băng dính đen
 * đọc THẤP. Vị trí so với tâm trục bánh: x = +4,87 cm, y = +/-3,27 cm (cách nhau 6,54
 * cm). */
#define BAT_BAO_VE_VACH        1         /* 0: tắt, 1: bật (22/11/2026: đã hàn ITR) */
/* 22/11/2026: chỉ mắt TRÁI (SENS1, PB0, ADC1_IN8) chạy được; mắt PHẢI (SENS2, PB1)
 * hỏng. 0 = bỏ hẳn mắt phải: không đọc, không hiệu chuẩn, canh gác ADC chỉ trông kênh
 * IN8 (mắt hỏng không làm xe phanh bậy). Xe chạy chữ U theo chiều kim đồng hồ nên vạch
 * biên ngoài luôn nằm bên TRÁI xe: mắt trái canh đúng phía dễ văng ra nhất ở khúc cua.
 * Thay mắt phải xong thì đặt lại 1. */
#define MAT_VACH_PHAI_DUNG_DUOC  1   /* 28/11/2026: đã thay SENS2 mới, bật lại cả hai mắt */
/* 02/11: $TEST,BTN cho thấy PA15/SW4 bị giữ ở mức THẤP với CẢ HAI kiểu điện trở kéo -
 * đường SW4 chập GND (nút kẹt hoặc sai đường mạch). SW3/PB5 đọc đúng, nên chức năng
 * nút chuyển hết sang SW3: bấm ngắn = đổi SẴN SÀNG <-> LÁI TAY (chế độ bàn thử), giữ =
 * chạy, đang chạy thì bấm = dừng khẩn. Sửa xong dây SW4 thì bật lại ở đây. */
#define BAT_NUT_BAM           1
#define VACH_BANG_DINH_LA_THAP         1
#define VACH_NGUONG_MAC_DINH   1800      /* dùng tạm cho tới khi hiệu chuẩn nền */
#define VACH_SO_MAU_XAC_NHAN     3         /* số mẫu 1 kHz liên tiếp */
#define VACH_TAT_BAT_DAU_CM  25.0f     /* tắt bảo vệ khi đi qua vạch xuất phát */
#define VACH_TAT_KET_THUC_CM    32.0f     /* ... và vạch đích */
#define VACH_GAN_X_CM          4.87f
#define VACH_GAN_Y_KHOANG_CM     6.54f

/* ---- Dãy cảm biến ToF ---------------------------------------------------- Thứ tự
 * theo XSHUT_1..4 (J3: chéo trái +40 độ, J4: trước trái +10 độ, J5: trước phải -10 độ,
 * J6: chéo phải -40 độ). Vị trí gắn tính so với tâm trục bánh (X=130,78 mm, Y=99,19
 * mm): x tiến, y trái, góc ngược kim đồng hồ tính từ hướng thẳng (+X). */
#define SO_TOF                4
/* 28/11/2026 (lấy từ bản 26/11 đã đo theo hardware/Mircomouse.kicad_pcb): vị trí gắn = TÂM hàng
 * chân header J3-J6 (trước đây lấy nhầm chân 1 của footprint: lệch ~0,5 cm, hai bên không đối
 * xứng), hai ToF chéo xoay +-45 độ trên PCB (trước đây code dùng +-40 độ: ở 20 cm điểm chạm lệch
 * ngang ~1,7 cm, xe tưởng vật xa hơn thật nên quệt). */
#define TOF_GAN_X_CM           { 5.40f,  5.67f,  5.67f,  5.40f }
#define TOF_GAN_Y_CM           { 3.41f,  1.35f, -1.28f, -3.45f }
#define TOF_GOC_GAN_RAD      { 0.7854f, 0.1745f, -0.1745f, -0.7854f }
#define TOF_NUA_GOC_NHIN_RAD         0.218f    /* nón đo của VL53L0X: góc mở 25 độ */
/* 23/11/2026: ToF cắm header ngửa lên ~25 độ (số đo x cos 25, khối 10 cm chỉ thấy trong ~30 cm).
 * 28/11/2026 (Hưng): đã bẻ 4 ToF NHÌN NGANG: số đo là khoảng cách ngang, khối thấy được từ xa (nhóm
 * khác dùng ToF ngang thấy khối 50-80 cm). Nếu bẻ lại nghiêng a độ: TOF_HE_SO_NGANG = cos(a),
 * TOF_HE_SO_NGANG_XA = cos(a - 12,5 độ), và VN_TAM_MM về ~300. */
#define TOF_NGUA_RAD                 0.0f      /* 28/11: nhìn ngang (trước: 0,436 = 25 độ) */
#define TOF_HE_SO_NGANG              1.0f      /* cos(TOF_NGUA_RAD) (trước: 0,906) */
#define TOF_DOI_NGANG_TOI_DA_MM      2000U     /* chỉ đổi số đo thật, không đổi mã "không thấy" */
#define TOF_GAN_TIA_GIUA_MM          150U      /* ngang tới chừng này tia giữa còn chạm mặt khối 10 cm */
#define TOF_HE_SO_NGANG_XA           1.0f      /* xa hơn (trước: 0,976 = cos 12,5 độ khi ngửa 25 độ) */
#define TOF_NGAN_SACH_THOI_GIAN_US     20000U
#define TOF_HOP_LE_TOI_DA_MM         2000U
/* Hai khoảng dừng. Xe biết bản đồ, nên tia chạm vào khối cố định là chuyện bình thường
 * - dọc đường chính chúng có thể gần tới 82 mm, và dưới 40 mm khi xe lệch hướng vài độ
 * (đặt xe lệch, gyro trôi). Chia theo hình học: hai ToF chéo +-40 độ chỉ phanh khi sắp
 * quẹt sườn (28 mm), hai ToF trước +-10 độ giữ 40 mm để không đâm thẳng. Tia chạm mà
 * bản đồ không giải thích được là khối ngẫu nhiên: dừng đủ sớm để kịp phanh
 * (tools/test_matrix.c kiểm cả hai). */
#define TOF_DUNG_MM              { 25U, 40U, 40U, 25U }   /* chéo trái, trước trái, trước phải, chéo phải; chéo 25 mm x sin 45 - 0,65 = sườn còn ~1,1 cm */
#define TOF_VAT_LA_DUNG_MM      110U      /* tia chạm không khối cố định nào giải thích được */
#define TOF_SAI_SO_KHOI_CM        10.0f     /* CHỈNH: sai số odometry cho phép khi so với khối cố định */
#define TOF_DUNG_THONG_THEM_MM  30U
#define TOF_DUNG_SO_MAU         2
#define TOF_KHOANG_HO_SUON_CM   8.5f      /* giữ khoảng hở tới khi trục bánh (sau 6,5 cm) đã qua vật */

/* ---- Định vị lại bằng tường (cặp ToF chéo, XSHUT_1 + XSHUT_4) ----------- Khi xe
 * chạy thẳng giữa hai tường, hai ToF chéo +-40 độ đo khoảng hở mỗi bên. Vị trí theo
 * odometry được đẩy nhẹ về giữa hành lang với tốc độ TOF_CANH_LAI_HE_SO mỗi giây: tác
 * động tích phân theo độ lệch đo được, nên sai số bám ổn định giảm về cỡ sai số lắp
 * cảm biến chứ không còn mãi. Cửa sổ là khoảng hở VUÔNG GÓC (tia x sin 40 độ): trong ô
 * 16,8 cm, xe ở giữa đọc 45/54 mm và một bên ra khỏi cửa sổ khi lệch tâm quá ~2 cm,
 * lúc đó tắt việc sửa (Pure Pursuit lo các sai lệch lớn). ĐO giá trị y lúc lắp - độ
 * lệch tâm được bù bằng (TOF_GAN_Y_CM[0] + TOF_GAN_Y_CM[3]) / 2. */
#define TOF_CANH_LAI_HE_SO         1.5f      /* 1/s: hằng số thời gian sửa vị trí ~0,7 s */
#define TOF_CANH_LAI_OMEGA_TOI_DA    0.4f      /* rad/s: tạm dừng đẩy khi đang quay */
#define TOF_CANH_LAI_BUOC_TOI_DA_CM  0.1f      /* mức đẩy tối đa mỗi lần gọi */
#define TOF_TUONG_TOI_THIEU_MM          25        /* cửa sổ khoảng hở vuông góc */
#define TOF_TUONG_TOI_DA_MM          65

/* ---- Bộ an toàn ----------------------------------------------------------- */
#define AT_PHANH_MS           80U       /* dừng dứt khoát trong 80 ms */
#define AT_LUI_MS         150U      /* lùi ngắn có kiểm soát ~2 cm thay vì lùi mù 350 ms */
#define AT_XOAY_MS           120U      /* xoay nhẹ 15 độ vào trong */
#define AT_LUI_CMS        7.0f      /* tốc độ lùi có kiểm soát */
#define AT_XOAY_CMS          6.0f      /* tốc độ bánh khi xoay vào trong */
#define AT_TOF_CHAN_MS       500U      /* bị chặn lâu như vậy -> lùi và thử lại (29/11: 1500 -> 500, bỏ cuộc sau ~2,5 s thay vì 6,5 s) */
#define AT_TOF_THONG_MS      300U      /* thông liên tục chừng này mới đếm lại 1,5 s từ đầu (29/11: số đo dao động quanh
                                          ngưỡng 110 mm bật tắt cờ chặn liên tục, xe đứng im 6 phút trong RUN) */
#define AT_TOF_SO_LAN_THU    3         /* rồi chờ đội (phục hồi) */
#define AT_VACH_SO_LAN_THU   3U        /* số lần chạm vạch trước khi trả xe cho người điều khiển */
#define NHAC_XE_NGHIENG_G            0.57f     /* ~35 độ; 0 = tắt phát hiện nhấc xe */
#define NHAC_XE_NGHIENG_MS           150U

/* ---- Lái tay ghi bản đồ (Lượt 1) ----------------------------------------- */
#define LAI_TAY_TOC_DO_CMS         20.0f
#define LAI_TAY_QUAY_RADS         2.0f
#define LAI_TAY_HET_GIO_MS    1000U     /* buông tay là dừng; 0 = tắt */

/* ---- Liên lạc với máy tính (docs/TELEMETRY_PROTOCOL.md) ------------------ Luật 8.2
 * chỉ cho dùng Bluetooth để quét bản đồ và gửi telemetry. Chế độ bàn thử nhận thêm
 * $SET/$DEF/$CAL/$RUN; chế độ nào thì khi xe đang chạy cũng chỉ nhận
 * $STOP/$PING/$GET/$TLM/$STAT. Đặt CHE_DO_BAN_THU = 0 khi thi. Giao thức nhị phân với
 * Hub (bluetooth.c, desktop_hub/): khung lái 30 Hz, telemetry 10 Hz, và cơ chế buông
 * tay 500 ms dừng LÁI TAY khi laptop im lặng (chạy tự động vẫn tiếp tục). Lệnh LÁI
 * được phép như phím chữ W/A/S/D: chỉ lái tay, bộ an toàn vẫn giữ quyền phanh theo
 * ToF/độ nghiêng. */
#ifndef CHE_DO_BAN_THU
#define CHE_DO_BAN_THU          1
#endif

/* Mặc định khi chạy lại đường lái mẫu: đổi được hết từ Hub ($SET, $SAVE). */
/* Qua vạch đích (28/11, xe thật dừng cách đích 15 cm sau khi đi vòng dài: đếm bánh trôi, và Lượt 1
 * dừng sát vạch). Hết đường dạy thì đi thẳng thêm chừng này theo hướng cuối đường rồi mới dừng;
 * ToF trước thấy vật gần hơn KH_QUA_DICH_TRUOC_MM thì dừng ngay. Luật chỉ đòi cả thân xe qua vạch. */
#define KH_QUA_DICH_CM          20.0f
#define KH_QUA_DICH_TRUOC_MM    80U
#define LM_GHI_TOC_DO_TOI_DA_CMS       10.0f     /* tốc độ tối đa khi lái mẫu = tốc độ chạy lại (CRUISE): cùng mức trượt và độ trễ ToF. 28/11: 15 -> 10 (Hưng) */
/* Nửa hành lang mà tia ToF trước chạm vào thì coi là bị chặn. 22/11/2026: 3,5 -> 6,0 cm.
 * Xe rộng 8,2 cm (nửa 4,1 cm): với 3,5 cm, vật lệch đường 4-6 cm vẫn quẹt thân xe mà
 * không bị coi là cản đường, xe không phanh không né mà đâm thẳng vào. Vật lúc lái mẫu
 * đã thấy vẫn bị lọc bỏ như cũ, nên hành lang rộng hơn không làm báo nhầm vật cũ. */
#define LM_HANH_LANG_CM       6.0f
#define LM_CHEO_DUNG_MM      15.0f     /* dừng theo ToF chéo: 28 mm vẫn còn cách thân xe 1,7 cm */
#define LM_HANG_RAO_CM          15.0f     /* đường vòng không được đi xa đường lái mẫu hơn mức này */
#define LM_HANG_RAO_CHAY_CM      18.0f     /* xe đi lệch xa hơn mức này thì dừng: hàng rào phần mềm thay cho vạch băng dính */
#define LM_NE_SANG_BEN_CM    12.0f     /* nửa khối 10 cm, nửa xe và thêm lề */
#define LM_SO_LAN_NE_TOI_DA        2.0f      /* mỗi lượt né tối đa 2 lần (thi chỉ có 1 vật ngẫu nhiên, dư 1 lần phòng né hụt) */
/* 22/11/2026: 1 = dùng lại hai nhánh né của Thế gắn toạ độ sân thi chính thức (Ô 4 khi
 * x > 85 cm, Ô 5 lách ra x = 140 cm) và chỉ phát hiện sớm khi x > 85 cm. Chỉ đúng khi
 * sa bàn đúng toạ độ luật và xe đặt đúng chỗ xuất phát chuẩn. 0 = né theo khoảng trống
 * đo được, ở mọi đoạn đường, trên sa bàn bất kỳ. */
#define NE_THEO_TOA_DO_SAN_THI   0
/* 22/11/2026, né khi tới gần (theo ý Hưng): không phản ứng với vật ở xa (chân người, vật
 * cạnh đường lọt vào nón 25 độ của ToF), chỉ khi vật mới đã ở sát mũi xe mới né, và né
 * ngay: dừng, xoay tại chỗ, đi ngang, chạy qua vật, nhập lại đường dạy. Hướng né theo
 * việc cảm biến nào thấy vật (lai_mau_chon_ben_gan() trong lai_mau.c). */
#define NE_GAN_KICH_MM        50U   /* ToF trước đọc <= chừng này: mũi xe cách vật ~4,4 cm (cảm biến lùi sau mũi ~0,6 cm); phanh xong còn ~2-3 cm */
#define NE_GAN_CHEO_KICH_MM   70U   /* ToF chéo (nghiêng 40 độ) đọc <= chừng này: mặt vật cách mũi ~4 cm */
#define NE_GAN_CHEO_THEM_CM   3.0f  /* tia chéo chạm mặt vật xa hơn mép vật: nới hành lang chừng này */
#define NE_GAN_SO_MAU         2U   /* số mẫu liên tiếp của cùng một ToF trước (~70 ms) */
#define NE_GAN_TRUOC_THAY_MM  90U   /* lúc quyết định hướng: ToF trước còn lại <= chừng này thì coi là cũng thấy vật */
#define NE_GAN_CHEO_THAY_MM   100U  /* ToF chéo <= chừng này: phía đó cũng có vật, không né về phía đó */
#define NE_GAN_KET_MM         45U   /* cả hai ToF chéo < chừng này: kẹt thật hai bên, dừng */
#define LM_TRUOC_DUNG_MM      25U   /* phanh cứng ToF trước khi chạy đường dạy (thay 40 mm) để không tranh với cú né ở 50 mm */
#define NE_SOM_TU_XA          0     /* 1: dùng lại cách cũ: né sớm khi thấy vật 15-25 cm và dừng khi vật lạ <= 11 cm */
/* Bộ "luồn" qua vật (lai_mau_luon_buoc() trong lai_mau.c), thay cho đường né vẽ sẵn: lùi -
 * xoay - đi ngang - xoay về - chạy qua vật giữ khoảng cách bằng ToF chéo - nhập lại đường. */
#define XE_MUI_CM             6.3f  /* mũi xe trước trục bánh (sim/params.py) */
#define XE_NUA_RONG_CM        4.1f  /* nửa bề rộng thân xe */
#define XE_DUOI_CM            3.0f  /* đuôi xe sau trục bánh */

/* ---- Kế hoạch Lượt 2 (ke_hoach.c): bản đồ ToF + tìm đường ngắn nhất -------------------
 * LM_KE_HOACH = 1: Lượt 2 dùng bản đồ + tìm đường, thay cho cú né từng bước (lm_ne_gan /
 * bộ luồn). Đặt 0 để quay về bản 22/11. */
#define LM_KE_HOACH           1
#define KH_LUON_CU            0     /* 1: khi bế tắc thử bài luồn bản 22/11 (lùi, xoay, đi ngang, không dùng bản đồ) */
#define KH_K_TOI_DA           8     /* tâm xe lệch đường dạy tối đa 8 cột x 2 cm = 16 cm (hàng rào 18) */
#define KH_DOC_TOI_DA         4     /* lệch tối đa 4 cột (8 cm) mỗi hàng 4 cm: chéo tới 63 độ. 28/11: 5 (68 độ) làm mô phỏng chạm vật khi ngoặt gắt, 3 (56 độ) không kịp né vật hiện ra gần */
#define KH_HANG_CM            4.0f  /* khoảng cách hàng khi tìm đường: 1 cột / hàng = đi chéo 27 độ */
#define KH_NHIN_CM            150.0f /* tìm đường trong chừng này phía trước */
#define KH_TAM_MM             300U  /* ToF ngửa 25 độ: xa hơn chừng này (ngang) khối 10 cm đã ra khỏi nón, chỉ còn đồ cao: không ghi */
#define KH_XOA_TOI_DA_CM      35.0f /* xoá ô trống dọc tia tới chừng này */
#define KH_XOA_CACH_CHAM_CM   4.0f  /* không xoá sát điểm chạm */
#define KH_SAU_CM             10.0f /* coi vật dày chừng này sau mặt ToF thấy (khối thi 10 cm): không quặt về sớm */
#define KH_SAU_CHAC_CM        6.0f  /* ... trong đó chừng này đầu coi như chắc có vật; phần sau là giả định, bỏ được khi kẹt */
#define KH_KE_CHUA_XEM        2     /* ô chưa xem trong chừng này ô (8 cm) cạnh ngang một vật: coi như có thể có vật */
#define KH_SAU_COS            0.82f /* ... chỉ với tia lệch đường dạy dưới ~35 độ (cos) */
#define KH_NGUONG_VAT         3     /* độ tin >= chừng này là vật */
#define KH_NGUONG_TRONG       1     /* ô đang là vật chỉ thành trống khi độ tin tụt về chừng này */
#define KH_NON_SO_TIA         5     /* số tia trải trong nón ToF khi ghi bản đồ (lẻ: tia giữa ở giữa) */
#define KH_NON_NUA_RAD        0.2182f /* nửa góc nón ToF (12,5 độ) */
#define KH_CHAM_CONG_CUNG     0     /* mỗi tia phụ của cung chạm cộng chừng này (tia giữa KH_CHAM_CONG) */
#define KH_CHAM_CONG          2     /* mỗi lần chạm cộng chừng này (2 lần chạm = vật) */
#define KH_CHAM_TOI_DA        7     /* trần độ tin: một vật bị nhấc đi thì vài tia trống là xoá được */
/* Thân xe (mũi 6,3, đuôi 3,0, nửa rộng 4,1) bọc bằng 3 hình tròn tâm trên trục dọc xe. */
#define KH_TRON_U0_CM         (-1.45f)
#define KH_TRON_U1_CM         1.65f
#define KH_TRON_U2_CM         4.75f
#define KH_TRON_R_CM          4.39f /* sqrt(1,55^2 + 4,1^2): phủ kín góc thân */
/* 4 tấm ToF đứng trên header, ngả ra trước 25 độ, chìa ra ngoài thân (module VL53L0X 25 x 10,7
 * mm): hai tấm chéo tới y = +-4,64 cm (thân 4,1), mép trước tới x = 6,6 cm (mũi 6,3). Bọc thêm
 * một hình tròn ở x = 3,8 cm, bán kính 5,0 cm (phủ mọi góc tấm, dư >= 0,27 cm). */
#define KH_TRON_U3_CM         3.8f
#define KH_TRON_R3_CM         5.0f
#define XE_NUA_RONG_TOF_CM    4.75f /* nửa bề rộng gồm tấm ToF chìa ra (thoát, cấm khe, lùi). 30/11 Hưng đo: ToF cắm
                                     * trên header cao 4 mm, chìa ra ngoài header 6 mm (trước giả định 4,5 mm): 4,7 -> 4,75 */
#define XE_MUI_TOF_CM         6.7f  /* mép trước tấm ToF (30/11: chìa 6 mm, 6,6 -> 6,7) */
#define KH_VET_CU_CM          2.0f  /* 28/11: dải quanh vệt Lượt 1 (sai số bám đường) mà kế hoạch bỏ qua vật cũ khi đi theo hướng đường */
#define KH_HANH_LANG_CM       7.0f  /* 28/11: chỉ rời đường dạy khi có vật MỚI trong chừng này quanh vệt Lượt 1 phía trước
                                     * (nửa rộng gồm tấm ToF 4,7 + hở 2 + làm tròn). Vật "mới" bên ngoài (thường là vật cũ
                                     * bị nhận nhầm khi xe đặt lệch / nghiêng) không làm xe đi lệch nữa */
#define KH_HO_CUNG_CM         2.0f  /* thân xe (cả tấm ToF) cách vật dưới chừng này: cấm. 28/11: 1 -> 2 cm, xe thật quệt vật ở mép */
#define KH_HO_CUNG_HEP_CM     0.0f  /* lớp cuối: hở tính được >= 0 (thật >= ~0,3 cm do đã trừ nửa ô và bọc tròn) */
#define KH_HO_MEM_CM          4.0f  /* dưới chừng này: phạt, càng sát càng phạt */
#define KH_CP_SAT             1.5f  /* phạt sát vật, mỗi cm thiếu mỗi cm đường */
#define KH_CP_LECH            0.12f /* phạt lệch khỏi đường dạy, mỗi cm lệch mỗi cm đường */
#define KH_CP_RE              3.0f  /* phạt mỗi nấc đổi hướng: đường mượt, ít lắc */
#define KH_CP_DOC             4.0f  /* phạt đi dốc: (số cột mỗi hàng)^2 mỗi hàng; nên né sớm, chéo nhẹ */
#define KH_CP_GIU             0.10f /* phạt khác đường lần trước, mỗi cm khác mỗi cm đường: không đổi ý */
#define KH_CP_CUOI            1.0f  /* hàng cuối (chưa tới đích): mỗi cm lệch */
#define KH_CP_DICH            60.0f /* hàng cuối là đích: phải về đúng điểm cuối */
#define KH_LAN_THAN_CM        4.7f  /* điểm chạm ToF (tia giữa) lệch vệt Lượt 1 dưới chừng này, phía trước xe: nằm trên lối
                                     * thân xe Lượt 1 đã đi qua, nên dù cũ hay mới cũng phải né (vật mới, hoặc xe đặt lệch).
                                     * 28/11: xe thật quẹt khối cũ khi đặt lệch 3-4 cm, tông vật mới đặt sát khối cũ */
#define KH_LAN_THAN_GIONG_MM  25    /* ... và số đo khác Lượt 1 cùng chỗ hơn chừng này (khối cũ đúng chỗ thì không tính) */
#define CHAY_THEO_MAP         1     /* 1 (28/11): $RUN luôn chạy đường chính theo map chính thức (17 khối + 4 đường
                                     * vòng), bỏ qua đường lái mẫu. 0: có đường lái mẫu thì chạy đường đó */
#define VN_BAT                1     /* 1 (28/11): khối ngẫu nhiên ở BẤT KỲ đâu trong cột phải: nhận ra từ xa, ghi hình
                                     * khối 10 cm lên lưới A*, tìm đường quanh nó ngay khi đang chạy. Thay 4 đường vòng
                                     * tính sẵn (chỉ đúng 4 điểm đoán, mô phỏng: 45/223 vị trí xe dừng hẳn) */
#define VN_TAM_MM             500U  /* ... nhận số đo ToF tới chừng này. 28/11: ToF nhìn ngang thấy xa hơn, nhưng số đo xa nón rộng, ước
                                     * lượng sai: mô phỏng 600 mm chạm 1-2 lần, 350 mm 0 lần (trước 300 khi ngửa 25 độ).
                                     * 29/11: nhận vật chặt (ngắn hơn hẳn số đo dự kiến, sát đường) nên 500 mm: thấy sớm, cùng
                                     * VN_V_CMS 16 né nhanh hơn ~1,2 s, khe nhỏ nhất 0,7 -> 1,0 cm, 0 chạm (5 bộ mô phỏng) */
#define VN_VUNG_X0_CM         117.0f /* ... chỉ trong cột phải trên sân (x >= chừng này, luật: ô 4 và ô 5) */
#define VN_XAC_NHAN           3U    /* ... chốt khi đã có chừng này số đo chạm vật lạ ... */
#define VN_NGAN_HON_CM        4.0f  /* 29/11, như nhóm Tuấn (map: 40 mm + 8%): số đo phải ngắn hơn số đo dự kiến tới 17 */
#define VN_NGAN_HON_TL        0.08f /* ... khối chừng này cm + chừng này phần mới là vật lạ (xe lệch 2-3 cm không còn đủ) */
#define VN_DU_KIEN_XA_CM      80.0f /* ... số đo dự kiến tính tới chừng này (không khối nào: coi như xa hơn) */
#define VN_GAN_DUONG_CM       12.0f /* ... và điểm chạm cách đường xe sắp đi tối đa chừng này (nửa khối 5 + nửa xe 4,6 + 2,4) */
#define VN_SAU_XE_CM          10.0f /* ... tính từ chừng này sau chỗ xe trên đường */
#define VN_MAU_NGAN_HON_CM    10.0f /* có mẫu Lượt 1 (mau_tof_t): vật lạ khi ngắn hơn mẫu chừng này (nhóm Tuấn: 100 mm) */
#define VN_MAU_GIONG_CM       5.0f  /* ... và số đo không ngắn hơn mẫu quá chừng này là vật cũ: không giữ bánh */
#define MTL_CUA_SO            2     /* so với mẫu trong +- chừng này đoạn 3 cm (hai lượt lệch nhau vài cm dọc đường) */
#define MTL_DU_PHAN_TRAM      80U   /* chỉ chốt mẫu khi đã ghi chừng này % số đoạn của đường chính */
#define VN_CHAN_LAI_MM        200U  /* bị chặn: vật gần hơn chừng này mà khối đã chốt không giải thích ... */
#define VN_CHAN_LAI_XA_CM     16.0f /* ... và cách khối đã chốt quá chừng này: chốt lại khối ở vật đó (29/11: 12 -> 16, tia chạm
                                     * góc xa của CHÍNH khối đã chốt cho tâm lệch tới ~14 cm; dời đi thì A* đi sát khối thật) */
#define VN_SO_DO_TOI_THIEU    8U    /* ... và chừng này số đo (mọi ToF, kể cả "không thấy gì") để chọn chỗ khối */
#define VN_UV_N               11    /* ước lượng tâm khối: lưới VN_UV_N x VN_UV_N vị trí thử ... */
#define VN_UV_BUOC_CM         2.0f  /* ... cách nhau chừng này, quanh lần thấy đầu (nón ToF ở 30 cm rộng +-6 cm) */
#define VN_GOM_CM             70.0f /* ... chỉ dùng số đo khi cảm biến cách vùng thử dưới chừng này (28/11: 45 -> 70, thấy xa hơn) */
#define VN_DOI_CM             5.0f  /* ước lượng dời quá chừng này so với lúc tìm đường: tìm lại. 30/11: 3 -> 5: ước lượng nhảy 4 cm
                                     * qua lại làm đường vòng lật bắc / nam, xe đứng xoay sát T14 rồi chạm (mô phỏng khối
                                     * (145, 75), đặt lệch -2 cm -1,5 độ); 5 cm: về đích, 3 133 lượt 0 chạm */
#define VN_GIAI_THICH_CM      5.0f  /* số đo khớp số đo dự kiến của khối đã chốt trong chừng này: chính khối đó */
#define VN_NOI_CM             7.0f  /* lề quanh mọi khối trên lưới A* (tâm xe cách mặt khối): tấm ToF 4,75 (30/11 đo) + 2,25 */
#define VN_NOI_XA_CM          13.0f /* 29/11: lần tìm đầu chừa chừng này quanh mọi khối (còn chỗ thì đi giữa làn, xa khối) ... */
#define VN_TRON_XA_CM         12.0f /* ... và làm tròn góc bán kính chừng này (lề thường: 8 cm) */
#define VN_TRON_CM            10.0f /* ... lề thường (góc đã dạt ra giữa làn): bán kính chừng này; lề hẹp: 8 cm */
#define VN_NOI_RONG_CM        9.0f  /* A* thử lề này trước (đường giữa khe, bám lệch vẫn còn chỗ), không có đường thì VN_NOI_CM */
#define VN_DOI_LOI            1.5f  /* ước lượng khối chỉ đổi khi sai số chỗ cũ lớn hơn chỗ mới chừng này lần (không nhảy qua lại) */
#ifndef VN_VE_DICH_CM
#define VN_VE_DICH_CM         6.0f  /* chạy theo map: đuôi xe qua vạch đích (y sân < 0) chừng này là về đích. 01/12 thi (Hưng:
                                     * "lúc về đích cố đi thêm chút nữa mới qua vạch"): 1 -> 6, odometry lệch vài cm vẫn qua hẳn vạch */
#endif
/* 01/12 thi (Hưng: "Lượt 1 đi 5 giây, sân chưa có vật cản"): bộ thông số riêng của Lượt 1 (ghi mẫu, đường chính), không
 * theo tham số đã lưu ($SET/$SAVE). Khúc cua giới hạn theo gia tốc ngang và tốc độ bánh ngoài (LUOT1_V_BANH_CMS: bánh N20
 * 500 vòng/phút, bán kính 1,71 cm, trần ~89 cm/s không tải). */
#ifndef LUOT1_TANG_CMS2
#define LUOT1_TANG_CMS2       150.0f
#endif
#ifndef LUOT1_GIAM_CMS2
#define LUOT1_GIAM_CMS2       200.0f
#endif
#ifndef LUOT1_NGANG_CMS2
#define LUOT1_NGANG_CMS2      500.0f
#endif
#ifndef LUOT1_OMEGA_RADS
#define LUOT1_OMEGA_RADS      8.0f
#endif
#ifndef LUOT1_V_BANH_CMS
#define LUOT1_V_BANH_CMS      75.0f
#endif
#ifndef LUOT1_V_CMS
#define LUOT1_V_CMS           80.0f /* 01/12 thi (Hưng: "điểm Lượt 1 cũng tính, đi nhanh nhất mà vẫn mượt"): Lượt 1 (ghi mẫu, sân trống)
                                     * trần tốc độ trên đường chính, không theo CRUISE đã lưu; khúc cua vẫn giới hạn theo bảng
                                     * tốc độ đường và gia tốc ngang */
#endif
/* 03/12 (Hưng: "cả 2 lượt chạy nhanh nhất có thể, dưới 5 giây; Lượt 1 đã 5 s, dựa vào đó cho Lượt 2"): Lượt 2 dùng bộ thông
 * số Lượt 1 (LUOT1_*: trần, gia tốc, gia tốc ngang, quay, tốc độ bánh, bảng tốc độ đường nhanh) trên đường chính và đường
 * vòng. Khối ngẫu nhiên chỉ ở cột phải (luật 01/12: ô 1-4), nên chỉ đoạn vào cột phải trước khi qua ô 4 (khối ô 4 chắn
 * đường chính) là chậm lại để kịp thấy khối và rẽ. LUOT2_NHANH 0: như bản thi (bảng Lượt 2 chậm, CRUISE, VN_V_CMS...). */
#ifndef LUOT2_NHANH
#define LUOT2_NHANH           1
#endif
#ifndef LUOT2_V_DO_CMS
#define LUOT2_V_DO_CMS        45.0f  /* đường chính, sân x >= VN_X_NHANH_CM và y > LUOT2_DO_Y_CM: tốc độ dò khối ô 4 */
#endif
#ifndef LUOT2_DO_Y_CM
#define LUOT2_DO_Y_CM         45.0f
#endif
#ifndef LUOT2_V_VONG_CMS
#define LUOT2_V_VONG_CMS      65.0f  /* đường vòng A* (bản thi: CRUISE 26 / VN_V_CMS 30). Mô phỏng ô 4: 45 / 55 / 65 / 75 -> 7,6 / 6,9 / 6,4 / 6,4 s */
#endif
#ifndef LUOT2_V_PHONG_CMS
#define LUOT2_V_PHONG_CMS     75.0f  /* phóng sau khi né (bản thi: VN_PHONG_V_CMS 40) */
#endif
#ifndef LUOT2_V_LAN_CMS
#define LUOT2_V_LAN_CMS       55.0f  /* làn qua khe T17-T16 và góc vào làn (bản thi: CONG_LAN_V_CMS / CONG_GOC_V_CMS 20) */
#endif
/* Dò riêng ô 4 (luat_o4_nap): tia giữa của một ToF đi qua lõi ô 4 (cách tâm ô dưới LUOT2_O4_LOI_CM) mà chạm mặt khối ở đó
 * (lệch dưới LUOT2_O4_KHOP_CM, khối cố định không giải thích được) LUOT2_O4_CO lần: ô 4 có khối (luật: khối kia ở ô 1 hoặc
 * ô 2, chặn cả hai khi tìm đường); đo xa quá mặt sau ô 4 LUOT2_O4_DU_CM, LUOT2_O4_TRONG lần: ô 4 trống, hết chậm. */
#ifndef LUOT2_O4_TAM_CM
#define LUOT2_O4_TAM_CM       30.0f  /* xa hơn: nón ToF rộng ~20 cm ở 46 cm, khối ô 2 đặt lệch bị tưởng là khối ô 4 (mô phỏng) */
#endif
#define LUOT2_O4_LOI_CM       2.5f
#define LUOT2_O4_KHOP_CM      3.0f
#define LUOT2_O4_DU_CM        12.0f
#define LUOT2_O4_SAT_CM       1.0f   /* điểm chạm cách hộp ô 4 dưới chừng này ... */
#define LUOT2_O4_XA_O2_CM     4.0f   /* ... và cách hộp ô 2 trên chừng này (khối ô 2 đặt lệch 5 cm về ô 4 làm tưởng ô 4 có khối) */
#define LUOT2_O4_CO           2U
#define LUOT2_O4_TRONG        3U
#ifndef LUOT2_V_KHE_CMS
#define LUOT2_V_KHE_CMS       35.0f  /* ngay trên khe (bản thi: CONG_KHE_V_CMS 12) */
#endif
/* 30/11: đổi đường khi đang chạy, A* bắt đầu bằng một đoạn thẳng theo hướng xe (nếu trống) rồi mới quẹo:
 * trước đó đường mới chĩa thẳng tới góc đầu tiên, lệch hướng xe tới 85 độ, xe phải đứng xoay tại chỗ
 * (xe thật trường 30/11 15:23, giật ở khúc cua). */
#define VN_DAN_CM             0.0f  /* dài đoạn thẳng đầu (0: tắt). 30/11 tắt: lúc đổi đường xe gần như luôn đứng trong
                                     * vùng nới 13 cm nên đoạn này không bao giờ trống (mô phỏng: 448 lần gọi, 0 lần dùng;
                                     * số lần đứng xoay 99 vị trí không đổi); dùng được thì lại khoét 3x3 ô quanh điểm đầu */
#define VN_DAN_GOC_TOI_DA_RAD 1.9f  /* đường từ cuối đoạn đó mà quay ngược quá chừng này (~110 độ) thì bỏ, tìm từ chỗ xe */
#define VN_CU_TOI_DA          3     /* 30/11: nhớ tối đa chừng này khối lạ đã chốt trước (chốt lại không xoá khối cũ) */
#define VN_LOI_PHAI_X_CM      160.0f /* 30/11: lối ra đáy làn phải giữa T17 (145, 15) và T16 (175, 25), toạ độ sân: tâm ... */
#define VN_LOI_PHAI_Y_CM      8.0f   /* ... (160, 8) ... */
#define VN_LOI_PHAI_NUA_CM    10.0f  /* ... nửa cạnh ô chặn (x 150..170, y -2..18); chặn ở lần tìm lề rộng / thường */
/* 01/12: "cổng" T17-T16 (học ý tưởng gate của nhóm Tuấn, viết lại): xe thật 30/11 kẹt ở khe này (khe thật hẹp hơn map,
 * A* tìm lại 10 lần cùng một đường rồi RECOVERY). Khi đường vòng phải đi qua khe: tới điểm đứng phía trên khe, dừng,
 * xoay thẳng xuống, đứng đo mặt trái T16 bằng ToF chéo trái, rồi đi thẳng xuống giữa khe đo được (toạ độ sân, cm). */
#define CONG_BAT              1
#define CONG_X_CM             160.0f /* điểm đứng: giữa khe theo map ... */
#define CONG_Y_CM             38.5f  /* ... mũi tấm ToF còn cách mặt trên T16 (y 30) ~1,8 cm */
#define CONG_HOP_X0_CM        151.0f /* đường đi vào hộp này (khe giữa T17 và T16) là đi qua cổng */
#define CONG_HOP_X1_CM        169.0f
#define CONG_HOP_Y0_CM        8.0f
#define CONG_HOP_Y1_CM        30.0f
#define CONG_T17_PHAI_CM      150.0f /* mặt phải T17 theo map */
#define CONG_T16_TRAI_CM      170.0f /* mặt trái T16 theo map (dùng khi ToF không thấy) */
#define CONG_THAY_MM          200U   /* số đo ToF chéo trái xa hơn: không thấy T16 */
#define CONG_DO_Y_CM          37.3f  /* xoay xong thì nhích xuống tới y này rồi mới đo: mũi tấm ToF ~0,6 cm trên mặt T16, tia chéo trái
                                      * chạm mặt trái T16 (đứng cao hơn thì nón ToF chạm mặt trên, đo không ra x) */
#define CONG_GOC_RAD          0.05f  /* xoay xong khi lệch hướng dưới chừng này 2 nhịp liền */
#define CONG_DO_MS            300U   /* đứng đo */
#define CONG_V_CMS            12.0f  /* tốc độ đi qua khe */
#define CONG_RA_Y_CM          (-16.0f) /* đi thẳng tới đây (qua vạch đích) */
#define CONG_LECH_CM          0.8f   /* tâm khe đo được lệch hơn chừng này so với xe: dời ngang trước khi xuống */
#define CONG_LUI_CM           3.0f   /* dời ngang: lùi chừng này (mũi xe khỏi tầm T16 khi xoay) ... */
#define CONG_TIEN_DOC_CM      4.0f   /* ... rồi đi chéo xuống chừng này theo y tới đúng x tâm khe, xoay thẳng lại */
#define CONG_CHAM_CMS         8.0f   /* tốc độ lùi / đi chéo khi dời ngang */
/* 01/12 (xe thật 04:43 / 04:44, cùng sân): đo mặt trái T16 ra 169,4 rồi 165,4 cm (map 170). Khối không ai dời: lượt sau
 * là XE lệch vị trí ~4-5 cm (sau đường vòng trên T14), không phải khối lệch; cổng cũ lấy tâm khe theo số đo nên xe vẫn đi
 * lệch về phía T16, bị chặn ở khe. 1: thấy T16 thì coi chênh map - đo là sai số vị trí xe, dời odometry theo x, đi
 * giữa khe theo map. 0: như cũ (coi T16 đặt lệch). */
#define CONG_SUA_VI_TRI       1
#define CONG_SUA_TOI_DA_CM    6.0f   /* chênh hơn chừng này thì không tin số đo: giữ cách cũ */
#define CONG_TOI_CON_CM       4.0f   /* đường tới điểm đứng còn dưới chừng này ... */
#define CONG_TOI_GAN_CM       8.0f   /* ... và xe cách điểm đứng dưới chừng này: coi như đã tới (không bò xoay mãi) */
/* 01/12 06:20 (xe thật 06:15, Hưng: sân đặt đúng map): sau đường vòng trên T14 xe tưởng sai x vài cm, đứng ở cổng không
 * thấy T16, đi thẳng xuống theo x tưởng rồi bị T17 chặn. Luồn: lúc qua khe (CONG_QUA) xe giữ hướng thẳng xuống và căn
 * giữa bằng hai ToF chéo (mặt trong T16 / T17), không dựa vào x của odometry; bỏ bước lùi - dời ngang ở cổng. */
#define CONG_LUON_BAT         1
/* 01/12 06:50 (học ý "straight finish lane" của nhóm Tuấn, viết lại): đường qua khe T17-T16 không dừng ở điểm đứng nữa mà
 * là một làn thẳng ở x = CONG_X_CM từ y = CONG_LAN_TREN_Y_CM xuống quá vạch đích; trong làn lái bằng cong_qua_w (căn
 * giữa bằng ToF chéo) ở CONG_LAN_V_CMS. 0: dừng - xoay - đo như trước. */
#ifndef CONG_LIEN
#define CONG_LIEN             1      /* mô phỏng 11 vị trí x sai số đi vòng -5..+5 cm: bằng hoặc hơn dừng ở cổng, nhanh hơn ~0,6 s */
#endif
#define CONG_LAN_TREN_Y_CM    62.0f  /* đầu làn: trên mặt trên T15 (y 50) 12 cm */
#ifndef CONG_LAN_VAO_X_CM
#define CONG_LAN_VAO_X_CM     172.0f /* quẹo sâu: đi ngang tới x này rồi mới chéo về làn ... 07:00: 166; 07:10 (xe thật 07:05
                                      * vẫn vào làn lệch trái ~5 cm, Hưng: "rẽ sâu sang phải nhất có thể"): 172 (biên phải
                                      * 180 - lề 8) */
#endif
#define CONG_LAN_THANG_CM     8.0f   /* ... về làn ở y đầu làn - chừng này (54 cm, trên mặt trên T15) rồi thẳng xuống */
#define CONG_LAN_X0_CM        150.0f /* trong làn khi x sân lớn hơn chừng này (mặt phải T15 / T17) */
#define CONG_GOC_V_CMS        20.0f  /* 10:30: trong CONG_GOC_GAN_CM quanh góc vào làn (CONG_LAN_VAO_X_CM, CONG_LAN_TREN_Y_CM, cách
                                      * mép phải 8 cm, quay ~146 độ) chạy không quá chừng này (Hưng: xe ra khỏi mép phải) */
#define CONG_GOC_GAN_CM       18.0f
#ifndef CONG_KHE_V_CMS
#define CONG_KHE_V_CMS        12.0f  /* 10:50 (Hưng: đi theo line xanh, rẽ thẳng xuống làn): trong làn, trục xe ở y CONG_KHE_Y0..Y1
                                      * (ngay trên khe T16-T17) chạy không quá chừng này: ToF chéo chỉ thấy góc khối bên phải
                                      * khe khi còn ~10 cm, chậm thì kịp giữ làn (mô phỏng xe lệch phải 9 cm) */
#endif
#define CONG_KHE_Y0_CM        30.0f
#define CONG_KHE_Y1_CM        46.0f
#ifndef CONG_LAN_V_CMS
#define CONG_LAN_V_CMS        20.0f
#endif
/* 07:10 thích nghi trong làn (xe thật 06:54 / 07:05: bị góc T17 chặn, xe tưởng mình ở giữa làn): bị chặn trong làn thì
 * từ ToF gần nhất suy ra xe tưởng lệch bao nhiêu (cong_lan_sua_x), sửa x, lùi rồi đi thẳng xuống lại, không chặn khe. */
#define CONG_LAN_SUA_TAM_MM   200U   /* chỉ dùng số đo dưới chừng này */
#define CONG_LAN_SUA_TOI_DA_CM 8.0f  /* mỗi lần sửa tối đa chừng này */
#define CONG_LAN_THU_TOI_DA   3U     /* thử lại tối đa chừng này lần, rồi như cũ */
/* 07:10 (ý keepLane của nhóm Tuấn, viết lại): trong làn, không ToF nào thấy mặt khối gần thì bám đường theo vị trí;
 * một ToF chéo thấy mặt khối dưới CONG_LAN_GIU_MM mà bên kia không: dời x xe tưởng về phía đó chừng này mỗi nhịp 10 ms. */
#define CONG_LAN_GIU_MM       90U
#define CONG_LAN_GIU_BUOC_CM  0.15f
#define CONG_LAN_GIU_TOI_DA_CM 6.0f
/* 07:40 (Hưng: "xe phải thông minh, chọn đường ngắn nhất"; xe thật 07:05 ở (130, 48) hướng xuống lại quay đầu vòng lên
 * trên T15 rồi mới vào làn, 118 cm): xe thấp hơn CONG_HL_TU_Y_CM thì cong_lan_tao thử thêm lối hành lang T15-T17: đi
 * ngang tới (CONG_HL_X_CM, CONG_HL_Y_CM) rồi thẳng xuống khe; lấy đường ngắn hơn. CONG_LAN_SO_SANH: đường A* không qua
 * khe (A* né khe, lề hẹp) thì vẫn thử làn qua khe, làn ngắn hơn thì đi làn. */
#ifndef CONG_HL_BAT
#define CONG_HL_BAT           1
#endif
#define CONG_HL_TU_Y_CM       50.0f  /* mặt trên T15 */
/* 10:15 (Hưng, xe thật 1&4: đi ngang ở y 70 tới góc quẹo sâu (172, 62) rồi phải quay ~146 độ về làn, lố ra ngoài mép phải
 * sân cạnh T16): xe ở trên mặt trên T15 thì thử thêm lối vào thẳng làn: A* tới (CONG_VT_X_CM, CONG_VT_Y_CM) (góc ~90 độ,
 * cách mép phải 17 cm) rồi thẳng xuống khe; cong_lan_tao lấy đường ngắn nhất trong các lối. */
#ifndef CONG_VT_BAT
#define CONG_VT_BAT           1      /* 10:50 (Hưng gửi line xanh 1&4): bật, vào làn ở (160, 64) */
#endif
#ifndef CONG_VT_X_CM
#define CONG_VT_X_CM          160.0f
#endif
#ifndef CONG_VT_Y_CM
#define CONG_VT_Y_CM          64.0f
#endif
#define CONG_HL_X_CM          163.0f /* quẹo sâu quá làn 3 cm (mặt trái T16 x 170, mặt trên T16 y 30) */
#define CONG_HL_Y_CM          34.0f  /* giữa mặt dưới T15 (y 40) và mặt trên T16 (y 30) */
#ifndef CONG_LAN_SO_SANH
#define CONG_LAN_SO_SANH      1
#endif
/* 07:50 (xe thật 07:40: sửa x xong xe ở (172, 45) trên T16, đường thẳng chéo về (160, -16) cắt góc T16, bị chặn 7 lần
 * rồi RECOVERY): đi thẳng xuống làn từ chỗ lệch thì về x làn trước, ở y <= CONG_LAN_CAN_Y_CM, rồi mới xuống. */
#define CONG_T16_TREN_Y_CM    30.0f  /* mặt trên T16 theo map */
#define CONG_LAN_CAN_Y_CM     44.0f  /* về x làn trước khi xuống tới đây: mũi xe (~6 cm trước trục) còn cách mặt trên
                                      * T16 ~8 cm (38: ToF chéo trái thấy T16 < 25 mm, phanh cứng, lặp; mô phỏng) */
#define CONG_LAN_TOF_Y_CM     34.0f  /* căn giữa bằng ToF (cong_qua_w) chỉ khi trục xe dưới y này (đã vào khe): phía trên,
                                      * ToF chéo trái thấy mặt trên T16, lái thẳng xuống đâm T16 (mô phỏng 07:55) */
#define CONG_LAN_CAN_LECH_CM  2.0f   /* lệch x làn quá chừng này mới về làn trước */
#define CONG_LAN_CAN_DOAN_CM  6.0f   /* đoạn về làn ngắn hơn chừng này thì đi thẳng luôn */
/* 07:50 (Hưng: "có những khe mà xe vẫn đi qua được thì xe vẫn đi qua, nếu vật cản không che hết đường cũ"):
 * VN_GIU_DUONG_LE_CM: khối ngẫu nhiên chốt xong mà phần đường chính còn lại vẫn cách mặt khối từ chừng này trở lên
 * (tâm xe; thân xe chừa ~2,25 cm như lề A* hẹp) thì không tìm đường mới, đi tiếp đường cũ. 0: tắt.
 * VN_LE_THUONG_HON_CM: A* lề rộng (VN_NOI_XA_CM) ra đường dài hơn đường lề thường (VN_NOI_RONG_CM) từ chừng này trở lên
 * thì đi đường lề thường (khe ngắn còn lọt thay vì vòng xa). 0: tắt. */
#ifndef VN_GIU_DUONG_LE_CM
#define VN_GIU_DUONG_LE_CM    7.0f
#endif
#define VN_GIU_DUONG_XA_CM    VN_GAN_DUONG_CM /* ... khối chỉ chốt từ điểm chạm cách đường <= VN_GAN_DUONG_CM: ước
                                      * lượng xa đường hơn chừng này là ước lượng sai (mô phỏng chốt đầu sai 25 cm: đi tiếp
                                      * thì chạm khối thật; +2 cm vẫn chạm 1 ca), tìm đường như cũ */
/* 08:20 luật thi chính thức (thầy; Hưng gửi ảnh sân 01/12): hai khối ngẫu nhiên, một trong các cặp 1&3, 2&3, 1&4, 2&4, 1&2.
 * Tâm các ô (toạ độ sân, cm, đo từ ảnh): ô trên (155, 95), ô dưới (145, 65), ô 3 (155, 35) ngay trên khe T17-T16, ô 4
 * (135, 55) chắn đường chính. Ô 3 và ô 4 không bao giờ cùng có: đã chốt khối ở một ô mà chưa có khối ở ô 4 thì coi như ô 3
 * có khối (A* chặn ô 3, không đi làn qua khe T17-T16). Khối chốt gần tâm một ô thì dời về đúng tâm ô; khối ở ô trên / ô
 * dưới / ô 3 (cách tâm ô <= LUAT_O_THUOC_CM) mà đường chính còn chừa >= VN_GIU_DUONG_LE_CM thì đi tiếp đường chính. 0: như
 * trước (chỉ các ô đỏ cũ). */
#ifndef LUAT_4_O
#define LUAT_4_O              1
#endif
#define LUAT_O3_X_CM          155.0f
#define LUAT_O3_Y_CM          35.0f
#define LUAT_O_GAN_CM         8.0f   /* khối chốt cách tâm ô chừng này thì dời về đúng tâm ô (ô 4: LUAT_O4_*). 09:10: 8 (mô phỏng
                                      * 2&3, khối ô dưới chốt lệch 6,6 cm thì tưởng chắn đường chính, mở khe, đâm ô 3). 08:45 (xe thật 08:42 chốt ô 4 ở
                                      * (140, 58), lệch 5,8 cm, A* bỏ lối y 70): 6. Khối đặt lệch ô 5 cm (không có trong luật)
                                      * thì có thể bị dời sai */
#define LUAT_O4_GAN_CM        9.0f   /* 08:55 (xe thật 08:58 chốt ô 4 ở (141, 57), lệch 6,3 cm): ô 4 nhận tới chừng này khi
                                      * gần ô 4 hơn ô dưới; đã biết có khối ở ô 4 thì nhận tới LUAT_O4_BIET_CM */
#define LUAT_O4_BIET_CM       10.0f
#ifndef LUAT_DOI_UOC_LUONG
#define LUAT_DOI_UOC_LUONG    0      /* 1: dời luôn ước lượng khối về tâm ô (như bản 08:52); 0: giữ ước lượng, lập đường chặn cả
                                      * ước lượng lẫn tâm ô. 09:20 (xe thật 08:56 / 09:07: dời về tâm ô thì số đo vào khối ô 4
                                      * thật thành "vật lạ" ở (148, 65) / (149, 69), xe bỏ lối hẹp): 0 */
#endif
#define LUAT_O_DANH_DAU_CM    8.0f   /* 08:45: khối chốt (hoặc điểm chạm ToF lúc bị chặn) cách tâm ô chừng này: nhớ ô đó có khối
                                      * suốt lượt (A* luôn chặn ô đó; xe thật 08:42 chốt lại khối ô 4 sang chỗ khác rồi đâm ô 4) */
#define LUAT_O_THUOC_CM       15.0f  /* khối chốt cách tâm ô chừng này là khối của ô đó (biết có khối ở ô 4 chưa) */
#define LUAT_O_VUNG_CM        7.0f   /* điểm chạm ToF cách tâm ô trên / ô 3 chừng này cũng là vùng khối ngẫu nhiên */
#ifndef VN_LE_HEP_HON_CM
#define VN_LE_HEP_HON_CM      30.0f  /* 08:45 (Hưng: "xe phải luồn qua khe hẹp được"): đường lề hẹp (VN_NOI_CM, thân xe chừa
                                      * ~2,25 cm) ngắn hơn đường đang chọn từ chừng này trở lên thì đi lề hẹp. 0: tắt */
#endif
#ifndef VN_NOI_SAT_CM
#define VN_NOI_SAT_CM         6.0f   /* 10:50 (Hưng: 1&4 theo line xanh, luồn khe chéo T14 - khối ô dưới ~14 cm): mức lề cuối,
                                      * thân xe chừa ~1,25 cm; chỉ đi khi ngắn hơn đường đang chọn từ VN_LE_SAT_HON_CM */
#endif
#define VN_LE_SAT_HON_CM      40.0f
#ifndef VN_LE_THUONG_HON_CM
#define VN_LE_THUONG_HON_CM   20.0f
#endif
#define SK_LAN_PHAI_LE_CM     3.0f   /* điểm chạm ToF ở x sân > VN_VUNG_X1_CM + chừng này (làn phải): tự sửa vị trí mạnh */
#define SK_LAN_PHAI_BUOC_CM   0.5f   /* ... mỗi số đo sửa tối đa chừng này (hệ số vẫn SK_HE_SO: 10 % độ lệch mỗi số đo) */
/* 01/12 06:40 (Hưng: "đoạn phóng thẳng được thì tăng tốc thật nhanh"): né xong khối ngẫu nhiên (đường vòng A*, khối đã chốt,
 * mũi xe hướng xuống đích, xe đã xuống dưới tâm khối VN_PHONG_QUA_CM) thì trần tốc độ VN_PHONG_V_CMS; không áp lúc luồn
 * qua khe T17-T16 (CONG_QUA giữ CONG_V_CMS để căn giữa bằng ToF). */
#define VN_PHONG_BAT          1
#define VN_PHONG_QUA_CM       13.0f
#define VN_PHONG_SIN          (-0.7f)
#define VN_PHONG_V_CMS        40.0f
#define CONG_LUON_D0_MM       93.0f  /* ToF chéo đọc chừng này khi xe ở giữa khe 20 cm (6,6 cm vuông góc / sin 45 độ) */
#define CONG_LUON_THAY_MM     140U   /* chỉ dùng số đo dưới chừng này (xa hơn: tia chạm mặt trên khối, không cho biết ngang) */
#define CONG_LUON_TRUOC_MM    100U   /* ToF trước dưới chừng này và gần hơn ToF trước kia 30 mm: vật ở phía đó, tránh ra */
#define CONG_LUON_K           0.006f /* rad mỗi mm lệch: hướng đích = thẳng xuống + chừng này x lệch ... */
#define CONG_LUON_GOC_TOI_DA  0.35f  /* ... kẹp trong +-20 độ */
#define CONG_LUON_KW          3.0f   /* rad/s mỗi rad sai hướng */
#define CONG_LUON_W_TOI_DA    1.5f
/* 01/12 (xe thật 01:23, Hưng: vật ngẫu nhiên chỉ ở làn trái cột phải, các ô xe chắc chắn đi qua): luật chỉ có MỘT khối
 * ngẫu nhiên, ở các ô đỏ (VN_VUNG_*, toạ độ sân của điểm chạm / tâm khối). Số đo lạ ngoài vùng (ToF đọc nhầm, khối cố
 * định lệch, đồ ngoài sân) không dừng mềm (110 mm), không làm tìm đường lại khi đang chạy (vn_som_vat_tren_duong), không
 * chốt khối; chỉ còn phanh cứng khi ToF sát (TOF_DUNG_MM), vật chặn hẳn ngoài vùng thì tránh nó. Trong vùng giữ nguyên:
 * khối chốt lệch vài cm thì đó là cái thấy được khối thật (mô phỏng: tắt hẳn thì chạm). VN_SOM_BAT 0 tắt hẳn. */
#define VN_SOM_BAT            1
#define VN_VUNG_X1_CM         145.0f
#define VN_VUNG_Y0_CM         (-2.0f)
#define VN_VUNG_Y1_CM         90.0f
#define VN_SOM_MIN_MM         100U  /* 30/11: đường vòng: vật lạ thấy sớm cách ToF từ chừng này ... */
#define VN_SOM_MAX_MM         300U  /* ... tới chừng này ... */
#define VN_SOM_TRUOC_CM       45.0f /* ... nằm trên đoạn đường vòng chừng này phía trước xe ... */
#define VN_SOM_LE_CM          7.0f  /* ... điểm chạm cách đường dưới chừng này (xe đi qua sẽ sát quá) ... */
#define VN_SOM_XAC_NHAN       3U    /* ... và chừng này mẫu liên tiếp cùng chỗ (4 cm): tìm đường lại ngay khi đang chạy */
#define VN_LECH_MAP_CM        18.0f /* 30/11: khối ngẫu nhiên đã chốt mà vật chặn có tâm cách một khối cố định của map dưới
                                     * chừng này: coi là khối cố định đặt lệch, giữ khối đã chốt, chỉ tránh thêm vật này (xe
                                     * thật sân trường: vật chặn ở (158-166; 20-26), cách T16 / T17 9-18 cm) */
#define VN_XOAY_RAD           0.70f /* trên đường vòng A*: lệch hướng hơn chừng này thì xoay tại chỗ (vừa chạy vừa quay thì góc xe quét vào khối; mô phỏng 28/11). 29/11: 0,35 -> 0,55 (đổi đường khi đang chạy, A* đã thoát được vùng cấm): ít đứng xoay, né mượt hơn, mô phỏng 0 chạm. 30/11: 0,55 -> 0,70 (Hưng: né mượt, không giật): 99 vị trí khối đứng xoay 104 -> 26 lần, 0 chạm; 3 133 lượt: các cấu hình đặt xe như lúc thi 0 chạm, đặt lệch xa +15 cm -25 độ có quét 3 -> 5 chạm; 0,85 thì thêm 1 chạm khi chốt khối sai */
#define VN_SAT_TRUOC_MM       80U   /* ToF trước dưới chừng này ... */
#define VN_SAT_CHEO_MM        50U   /* ... hoặc ToF chéo dưới chừng này: xe đang sát vật, lùi ra trước khi tìm đường */
#define CAL_TOF_SO_MAU        30U   /* $CAL,TOF,k,mm: lấy trung bình chừng này số đo của ToF k rồi đặt sai số TOF_BUk */
#define XP_MAP_TAM_CM         60.0f /* dò chỗ đặt xe theo map: dùng số đo ToF tới chừng này */
#define XP_MAP_LOI_TOI_DA_CM  2.5f  /* ... sai số trung bình sau khi khớp dưới chừng này mới tin */
#define XP_MAP_SUA_TOI_DA_CM  4.0f  /* ... sửa vị trí xuất phát tối đa chừng này (ngang và dọc) ... */
#define XP_MAP_XOAY_TOI_DA_RAD 0.07f /* ... và góc tối đa chừng này (4 độ) */
#define XP_MAP_LA_CM          8.0f  /* ... ToF đọc ngắn hơn dự kiến quá chừng này: thấy vật không có trong map (sàn?) */
#define VN_LUI_MS             500U  /* bị chặn sát khối ngẫu nhiên: lùi thẳng tối đa chừng này ms (29/11: 1200 -> 500) ... */
#define VN_LUI_CMS            15.0f /* ... ở tốc độ này (~7 cm), rồi mới tìm đường (29/11: 6 -> 15, lùi nhanh như nhóm Khôi) */
#define VN_LUI_DUOI_CM        9.0f  /* ... dừng lùi khi điểm sau tâm chừng này ... */
#define VN_LUI_KHOI_CM        7.5f  /* ... cách khối cố định dưới chừng này (không lùi vào khối sau lưng) */
#define VN_X_NHANH_CM         105.0f /* tốc độ theo vùng (học nhóm Tuấn): trên đường chính, sân x dưới chừng này (ô 1-3,
                                     * không thể có khối ngẫu nhiên) chạy nhanh ... */
#define VN_HE_SO_NHANH        2.0f  /* ... CRUISE x chừng này (20 -> 30 cm/s; đặt CRUISE 10 để thử thì 15) ... */
#define VN_V_NHANH_TOI_DA_CMS 40.0f /* ... nhưng không quá chừng này (29/11: thử 36: nhanh hơn 0,5 s nhưng bài chốt khối sai 25 cm chạm 1 lần; 40
                                     * trong mô phỏng nhưng xe thật lệch đường 3,5 cm ở 30 cm/s nên chưa dám). Mô phỏng 28/11: thời gian giữa 13 -> 8,6 s, 0 chạm
                                     * (669 lượt); bộ lỗi phần cứng 24/24. 35 cm/s: đặt lệch 2,5 cm + 2 độ thì lệch đường
                                     * 3,6 cm (quá giới hạn 3,5) */
#define VN_TIM_KHI_CHAY       1     /* 29/11: thấy khối ngẫu nhiên thì đổi sang đường vòng ngay khi đang chạy (A* ~35 ms),
                                     * không dừng bánh rồi mới đi (giật, chậm) */
#define VN_V_CMS              30.0f /* 09:30 (Hưng: "max speed nhưng vẫn đến đích"): 20 -> 30, làn 16 -> 25, phóng 30 -> 40, xoay 4 -> 6 rad/s, tăng tốc 60 -> 90 cm/s2 (mô phỏng 5 cặp luật: về đích bằng, nhanh hơn ~0,8 s). tốc độ trên đường vòng tìm bằng A* (29/11: 12 -> 16 -> 20: sau khi A* thoát được vùng cấm thì 20
                                     * không còn chạm; mô phỏng 4 cấu hình khó: 0 chạm, lượt 2 trung bình 12,5 -> 11,3 s) */
#define SK_TOI_DA_MM          150U  /* tự chỉnh vị trí theo khối cố định: chỉ dùng số đo ToF dưới chừng này (nón hẹp) */
#define SK_LECH_TOI_DA_CM     3.0f  /* ... số đo lệch dự kiến quá chừng này là vật khác: bỏ */
#define SK_HE_SO              0.10f /* ... mỗi số đo sửa chừng này phần sai lệch */
#define SK_BUOC_TOI_DA_CM     0.05f  /* ... mỗi số đo sửa tối đa chừng này */
#define SK_DAU_CM             80.0f /* 29/11: chừng này cm đầu đường chính: xe tự học chỗ đặt lệch ngang (đặt sau vạch là
                                     * được, không cần đúng từng mm), nên ... */
#define SK_DAU_LECH_TOI_DA_CM 6.0f  /* ... nhận số đo lệch dự kiến tới chừng này (đặt lệch 4 cm vẫn nhận ra khối) ... */
#define SK_DAU_BUOC_TOI_DA_CM 0.15f /* ... và mỗi số đo sửa tối đa chừng này. Cổng rộng / bước lớn này dùng cả ở vùng chỉ
                                     * có khối cố định (x sân < VN_X_NHANH_CM: luật chỉ cho khối ngẫu nhiên ở cột phải) */
#define XQ_BAT                1     /* 29/11: chạy theo map: lúc xuất phát xe xoay tại chỗ qua lại để tự tìm chỗ mình
                                     * được đặt (lệch ngang tới XQ_NGANG_CM, nghiêng tới XQ_GOC_TOI_DA_RAD): đội chỉ cần
                                     * đặt xe sau vạch, không cần khuôn. 0: tắt (dùng chỗ chuẩn, như trước) ... */
#define XQ_MAC_DINH           0     /* ... lúc khởi động: 0 = tắt ($SCAN,1 để bật). 29/11 xe thật: khớp 2,4-2,5 cm (mô phỏng 1 cm),
                                     * góc dò được nhảy -8..+4 độ dù đặt cùng chỗ: chưa dùng được, mà tốn ~5 s mỗi lượt */
#define XQ_GOC_RAD            1.31f /* ... xoay trái tới +75 độ rồi phải tới -75 độ so với hướng lúc đặt ... */
#define XQ_OMEGA_RADS         2.5f  /* ... tốc độ xoay ... */
#define XQ_DUNG_MS            150U  /* ... đứng yên chừng này rồi mới tính ... */
#define XQ_TRE_MS             15U   /* ... số đo ToF tới tay trễ chừng này so với lúc đo (xoay 2,5 rad/s: 2 độ) ... */
#define XQ_TOI_DA_MS          4000U /* ... quét quá chừng này (bánh kẹt): thôi, tính với số mẫu đã có ... */
#define XQ_SO_MAU_TOI_DA      448U  /* ... giữ tối đa chừng này số đo ToF ... */
#define XQ_TAM_CM             80.0f /* ... dùng số đo tới chừng này ... */
#define XQ_NGANG_CM           20.0f /* ... tìm chỗ đặt sang phải tới chừng này (một gang tay) ... */
#define XQ_NGANG_TRAI_CM      13.0f /* ... sang trái tới chừng này: xa hơn thì thân xe đè vạch mép trái (tâm xe cách mép
                                     * trái 19,5 cm lúc chuẩn cũ; 30/11 chỗ chuẩn ra giữa làn 30 cm, chưa nới vì quét đang
                                     * tắt); tìm cả ở đó thì có lúc ra chỗ đối xứng sai 25 độ */
#define XQ_DOC_TRUOC_CM       6.0f  /* ... dọc: tới chừng này trước chỗ chuẩn ... */
#define XQ_DOC_SAU_CM         10.0f /* ... và chừng này sau ... */
#define XQ_GOC_TOI_DA_RAD     0.611f /* ... góc +-35 độ ... */
#define XQ_KHOP_TOI_THIEU     20U   /* ... cần ít nhất chừng này số đo khớp map (sai dưới 2 cm) ... */
#define XQ_LOI_TOI_DA_CM      2.2f  /* ... và sai số trung bình dưới chừng này, không thì dùng chỗ chuẩn */
#define XQ_NHAP_LECH_CM       3.0f  /* xe còn lệch đường chính quá chừng này ở đoạn đầu (đặt lệch xa) ... */
#define XQ_NHAP_GOC_RAD       0.26f /* ... hoặc còn lệch hướng quá chừng này (15 độ, đang quẹo về đường) ... */
#define XQ_NHAP_V_CMS         12.0f /* ... thì nhập vào đường chậm thế này */
/* 01/12 (Hưng: "xe phải thông minh hơn"): ~40 lượt hôm nay, khoảng nửa số lượt kẹt ở khe chéo đầu tiên (giữa khối 1 và 3,
 * s 20-35 cm), xe chạy tới 30 cm/s ở đó (vùng nhanh). Mô phỏng đặt xe lệch phải 2-4 cm, nghiêng 2-5 độ: 4/6 ca chạm hoặc
 * sát < 1 cm; đi 12 cm/s qua 40 cm đầu: 5/6 ca còn khe 2,8-3,2 cm, mất thêm ~1,8 s. */
#define XP_CHAM_S_CM          0.0f  /* đường chính: chừng này cm đầu (qua chữ S) ... 01/12 06:20 (Hưng): 40 -> 0, tắt: lỗi
                                     * chữ S là do pin cọ bánh trái, đã sửa trên xe */
#define XP_CHAM_V_CMS         12.0f /* ... chạy không quá chừng này */
#define KHOI_CHAM_QUA_CM      25.0f /* bị chặn ở vùng khối cố định: thử lại chậm tới chừng này cm sau chỗ bị chặn ... */
#define KHOI_CHAM_V_CMS       8.0f  /* ... ở tốc độ này (trước: lao lại ở tốc độ cũ, 10 lần cùng một chỗ rồi RECOVERY) */
#define SK_GOC_TAY_CM         20.0f /* 29/11: vùng chỉ có khối cố định: sửa cả góc xe; 1 cm sửa ngang tương đương
                                     * 1/chừng này rad góc (quét xuất phát lệch góc 2-4 độ khi khối đặt lệch map 2 cm) */
#define SK_GOC_H_RAD          0.01f /* ... bước xoay thử để đo độ nhạy theo góc */
#define SK_GIU_BUOC_TOI_DA_CM 0.30f /* ... đang đứng vì bị chặn ở vùng đó: số đo đứng yên, sửa nhanh hơn nữa */
#define VN_DAY_CM             1.0f  /* vùng chỉ có khối cố định, bị chặn: dời đường chừng này về phía thoáng mỗi lần ... */
#define VN_DAY_TOI_DA_CM      3.0f  /* ... cộng dồn tối đa chừng này */
#define VN_SO_LAN_LUI_KHOI    10U   /* ... thử lại tối đa chừng này lần trước khi vào RECOVERY (trước: 6, rồi A* không lọt khe) */
#define VN_AT_SO_LAN_THU      1U    /* chạy theo map: bộ an toàn lùi thử lại chừng này lần rồi giao cho máy trạng thái (trước 3,
                                     * xe lùi 2 cm rồi tiến vào đúng chỗ cũ, mất ~2,5 s) */
#define TOF_RAC_MM            12U   /* ToF đọc dưới chừng này là số rác (tấm ToF không đo được vật gần thế): coi như không
                                     * thấy gì. 28/11: ToF chéo trái đọc 3 và 5 mm giữa chỗ trống, xe phanh gấp, cấm, dừng */
#define KH_LOG_BAN_DO_TU_CM   (-4.0f) /* không thấy lối: ghi bản đồ từ chừng này (so với xe) ... */
#define KH_LOG_BAN_DO_DONG    10    /* ... chừng này dòng, mỗi dòng 4 cm */
#define KH_MU_CM              30.0f /* thoát hết cách: không dừng, bám lại đường dạy chậm chừng này cm (an toàn vẫn bật) */
#define KH_PHANH_CAM_TRUOC_MM 60U   /* phanh gấp: chỉ cấm chỗ trước mũi khi ToF trước còn đọc dưới chừng này ... */
#define KH_PHANH_CAM_CHEO_MM  40U   /* ... hoặc ToF chéo dưới chừng này (không thì là một lần đọc nhầm) */
#define KH_SAT_HON_MM         100U  /* ToF đọc dưới chừng này ... */
#define KH_SAT_HON_LAN1_MM    15    /* ... và gần hơn Lượt 1 cùng chỗ chừng này: xe đang sát vật hơn lúc dạy (đặt lệch,
                                     * hoặc vật mới dính khối cũ), coi là vật phải né. 28/11: xe thật quẹt khối cũ */
#define KH_LAN_THAN_XA_CM     30.0f /* ... chỉ xét điểm chạm trong chừng này phía trước */
#define KH_GAN_TRUOC_MM       150U  /* ToF trước dưới chừng này ... */
#define KH_GAN_CHEO_MM        100U  /* ... hoặc ToF chéo dưới chừng này: đang ở gần vật, chạy chậm */
#define KH_V_GAN_CMS          5.0f  /* ... còn chừng này, để kịp ghi vật lên bản đồ và tìm đường trước khi tới sát */
#define KH_V_NE_CMS           8.0f  /* tốc độ khi đi đường kế hoạch (né vật). 28/11 thử 10 và 9 cm/s: mô phỏng chạm vật 1 lần mỗi mức, giữ 8 */
#define KH_V_KHE_CMS          3.0f  /* lách khe khi bản đồ bế tắc */
#define KH_KHE_TRUOC_MM       60U   /* lách khe chỉ khi cả hai ToF trước đều xa hơn chừng này. 28/11 thử 150: khe hẹp 13-14 cm không qua được nữa (hai mép khe luôn trong tầm), giữ 60; xe thật bò
                                     * tới sát khối chắn ngang (ToF 57 mm) mới biết bị chặn */
#define KH_MOI_CHAN_CM         0.0f  /* > 0: vật mới (bản đồ) trong chừng này phía trước giữa lối thì không bò vào khe. 28/11
                                      * thử 25: khe hẹp 13-14 cm thật cũng bị coi là bịt (nón ToF vẽ mép khe vào giữa lối
                                      * khi nhìn từ xa), nên tắt; bò vào vẫn dừng ở 6 cm (KH_KHE_TRUOC_MM) */
#define KH_MOI_CHAN_RONG_CM    2.5f  /* ... chỉ xét dải giữa lối rộng chừng này mỗi bên */
#define KH_GIU_CHAN_CM         20.0f /* đang giữ đường sau khi lùi: vật mới trên đường đó trong chừng này thì thôi giữ */
#define KH_GIU_TRUOC_MM        150U  /* ... hoặc ToF trước đọc dưới chừng này */
#define KH_GIU_SAU_LUI_MS      2000U /* lùi rồi tìm được đường: giữ đường đó chừng này dù vài lần tìm sau không ra
                                      * (xe thật 28/11: lùi - thấy đường - mất đường - lùi lặp 6 lần rồi dừng) */
#define KH_LAN1_NOI_CM        4.0f  /* bản đồ Lượt 1: điểm chạm Lượt 2 cách vật Lượt 1 dưới chừng này là vật cũ */
#define KH_LAN1_LOI_CM        4.0f  /* ... trừ trong chừng này quanh vệt Lượt 1: thân xe đã đi qua đó, không thể là vật cũ */
#define KH_LAN1_GHI_BAN_DO    0     /* 1: ghi luôn vật Lượt 1 lên bản đồ tìm đường lúc đầu lượt (0: chỉ dùng để phân loại cũ / mới) */
#define KH_KHE_CHEO_MIN_MM    33U   /* ToF chéo dưới chừng này (mép nón ~57 độ: mép tấm ToF còn dưới ~1,4 cm tới vật): không chui.
                                     * 28/11: 28 -> 33 (xe thật lách khe ở 1,7-2,2 m dính vật); 45 thì khe 13-14 cm thật
                                     * cũng không chui được (khe 13 cm đã đọc ~37 mm) */
#define TOF_GAN_X_CHEO_CM     5.4f  /* chỗ gắn ToF chéo (x, cm trước tâm): sau chỗ này sườn xe không ToF nào thấy */
#define KH_KHE_LE_CM          0.0f  /* lách khe: hai sườn sau ToF chéo và đuôi (cả tấm ToF) không được đè vật trên bản đồ trong
                                     * KH_DOAN_S giây tới, không thì không chui. Lề 0,5 / 1: khe 13 cm thật không chui được
                                     * (nón ToF vẽ vật phình ~3 cm, nên lề 0 trên bản đồ đã dư thật) */
#define KH_KHE_RAO_CM         14.0f /* đã lệch đường dạy quá chừng này: không lách tiếp */
#define KH_CAM_DAI_CM         8.0f  /* khe không lọt: cấm vùng dài chừng này trước mũi xe */
#define KH_CAM_GAN_CM         20.0f /* chỉ cấm chỗ hẹp của đường "vừa đủ" khi nó ở trong chừng này trước xe ... */
#define KH_CAM_GAN_NGANG_CM   6.0f  /* ... và lệch ngang với xe dưới chừng này */
#define KH_CAM_TOI_DA         3U    /* mỗi lượt cấm tối đa chừng này lần */
#define KH_KHE_BEN_MM         250U  /* số đo ToF xa hơn chừng này coi như trống khi căn giữa khe */
#define KH_KHE_K_HUONG        1.5f  /* rad/s mỗi rad lệch hướng đường dạy */
#define KH_KHE_K_BEN          0.006f /* rad/s mỗi mm chênh hai ToF chéo */
#define KH_KHE_K_TRUOC        0.004f /* rad/s mỗi mm chênh hai ToF trước */
#define KH_KHE_W_TOI_DA       1.0f  /* 28/11 thử 0,4 và 0,7: xe quay không kịp theo khe, mô phỏng quẹt khối (so le), giữ 1,0 */
#define KH_V_HEP_CMS          4.0f  /* ... khi chỉ có khe vừa đủ thân xe */
#define KH_V_NOI_CMS          5.0f  /* ... khi chỉ có đường lúc bỏ bề dày giả định: chậm để kịp thấy mặt bên */
#define KH_THU_LOP_THAP_LAN   1     /* đang đi ở lớp nới: cứ chừng này lần tìm thì thử lớp thận trọng hơn */
#define KH_DOAN_S             0.45f /* men vật: thử trước mỗi lệnh trên bản đồ trong chừng này giây */
#define KH_DOAN_LE_CM         0.5f  /* ... với thân xe nới thêm chừng này */
#define KH_THOAT_LUI_CM       30.0f /* thoát: lùi theo vệt tối đa chừng này */
#define KH_THOAT_V_CMS        4.0f  /* tốc độ lùi theo vệt và men vật */
#define KH_LUI_NHIN_CM        6.0f  /* lùi theo vệt: nhắm điểm vệt cách sau chừng này. 28/11: nhắm điểm 2 cm sau, xe lệch
                                     * 1 cm là sai góc 30-90 độ, đứng yên xoay, sát vật thì phanh, lặp 33 s */
#define KH_LUI_W_TOI_DA       0.8f  /* lùi theo vệt: quay tối đa chừng này (rad/s), vừa lùi vừa lái */
#define KH_LUI_XOAY_RAD       0.6f  /* lệch hướng hơn chừng này: đứng yên xoay cho thẳng (bản đồ cho phép) rồi mới lùi */
#define KH_LUI_BAO_CM         5.0f  /* lùi theo vệt: cứ chừng này cm ghi một dòng log */
#define KH_THOAT_CACH_MM      60U   /* men vật: giữ ToF chéo phía vật đọc chừng này (thân xe cách mép ~3-4 cm) */
#define KH_THOAT_MAT_MM       200U  /* ToF chéo phía vật xa hơn chừng này: mất mép vật, vòng vào */
#define KH_THOAT_TRUOC_MM     80U   /* ToF trước dưới chừng này: vật ngay trước mặt, xoay ra */
#define KH_THOAT_K            0.012f /* rad/s mỗi mm lệch khỏi KH_THOAT_CACH_MM */
#define KH_THOAT_NHAP_CM      2.0f  /* Bug2: cách đường dạy dưới chừng này ... */
#define KH_THOAT_QUA_CM       5.0f  /* ... và đã qua chỗ bị chặn chừng này thì nhập lại */
#define KH_THOAT_MEN_MS       25000U /* men một phía tối đa chừng này rồi thử phía kia */
#define KH_THOAT_MEN_BAT      0     /* 1: lùi hết vệt mà chưa có đường thì men theo vật (Bug2). 0 (28/11): dừng an
                                     * toàn; mô phỏng: men vật / quay đầu là lúc xe chạm vật giữa nhiều vật mới */
#define KH_CHU_KY_MS          150U  /* tìm lại đường ít nhất mỗi chừng này, ... */
#define KH_CHU_KY_MIN_MS      50U   /* ... và khi bản đồ đổi, nhưng không dày hơn chừng này */
#define KH_LUI_TIM_CM         25.0f /* không có đường: lùi chậm tối đa chừng này cho rộng chỗ rồi tìm lại */
#define KH_LUI_RAO_CM         14.0f /* ... nhưng thôi lùi khi đã lệch đường dạy chừng này (lùi xiên đẩy xe ra ngoài) */
#define KH_LUI_SAU_CM         3.0f  /* lùi: vùng sau đuôi phải trống chừng này ... */
#define KH_LUI_LE_CM          1.0f  /* ... và hai bên đuôi rộng thêm chừng này */
#define KH_LUI_TIM_CMS        5.0f
#define KH_KHONG_TIEN_MS      15000U /* quá chừng này không tiến thêm được trên đường dạy: dừng hẳn */
#define KH_BE_TAC_TOI_DA_MS   40000U /* trần tuyệt đối: bộ thoát đặt lại đồng hồ trên mỗi lần bắt đầu, nên
                                      * lùi - thấy đường - mất đường lặp mãi thì xe không bao giờ dừng */
#define KH_TIEN_CM            3.0f  /* tiến thêm chừng này mới tính là có tiến */
#define KH_CHO_MS             3000U /* không có đường qua: đứng chờ (vật có thể được nhấc đi) rồi mới dừng hẳn */
#define LUON_V_CMS            8.0f  /* tốc độ đi ngang và chạy qua vật */
#define LUON_LUI_CMS          6.0f  /* tốc độ lùi */
#define LUON_LUI_DU_MM        110U  /* lùi tới khi ToF trước đọc >= chừng này ... */
#define LUON_LUI_TOI_DA_CM    8.0f  /* ... hoặc đã lùi chừng này */
#define LUON_LUI_TOI_THIEU_CM 3.0f  /* luôn lùi ít nhất chừng này */
#define LUON_LUI_CHEO_DU_MM   90U   /* và ToF chéo phía vật đã thấy đủ chỗ */
#define LUON_GOC_RAD          1.40f /* xoay ra 80 độ so với hướng đường rồi đi ngang (gần vuông góc: ít tiến về phía vật) */
#define LUON_XOAY_RADS        2.0f  /* tốc độ xoay tại chỗ tối đa */
#define LUON_NGANG_CM         11.0f /* đi ngang tới lệch đường dạy chừng này: nửa xe 4,1 + nửa khối 5 + lề
                                       (15 cm làm xe về đích còn lệch 13 cm, xe thật 22/11) */
#define LUON_NGANG_HAI_TRUOC_CM 14.0f /* cả hai ToF trước thấy: vật chắn giữa, có thể lấn sang bên né */
#define LUON_VAT_MOI_MM       60U   /* đang luồn mà ToF trước thấy vật mới <= chừng này: đổi hướng */
#define LUON_VAT_MOI_BUOC     3U    /* ... đủ chừng này bước 10 ms liền */
#define LUON_DOI_TOI_DA       2U    /* đổi hướng tối đa mấy lần trong một cú luồn */
#define LUON_RAO_CM           16.0f /* không đi ngang xa đường dạy hơn chừng này (hàng rào 18) */
#define LUON_CHAN_TRUOC_CM    5.0f  /* đang luồn: điểm chạm tia ToF nằm trong làn xe và cách mũi <= chừng này = vật chắn làn */
#define LUON_CHAN_LE_CM       1.0f  /* làn xe = nửa xe 4,1 + chừng này mỗi bên */
#define LUON_BEN_DUONG_MM     150U  /* chéo về: ToF phía đường dạy thấy vật <= chừng này thì chạy thẳng tiếp */
#define LUON_LUI_XA_CM        12.0f /* đi ngang bị chặn: lùi thêm chừng này rồi thử lại */
#define LUON_VE_HE_SO         0.20f /* chéo về đường: góc (rad) = hệ số x độ lệch (cm), ... */
#define LUON_VE_GOC_RAD       0.70f /* ... tối đa 40 độ */
#define LUON_VE_XONG_CM       1.5f  /* còn lệch dưới chừng này thì trả cho bộ bám đường */
#define LUON_GIU_CHEO_MM      70U   /* lúc chạy qua: ToF chéo phía vật < chừng này thì bẻ ra xa */
#define LUON_GIU_TRUOC_MM     60U   /* ... hoặc ToF trước phía vật < chừng này */
#define LUON_HET_THAY_MM      250U  /* ToF chéo phía vật đọc xa hơn chừng này: không còn thấy vật */
#define LUON_QUA_THEM_CM      8.0f  /* hết thấy vật rồi chạy thêm chừng này (đuôi xe qua hẳn mặt sau vật) */
#define LUON_QUA_TOI_THIEU_CM 20.0f /* chạy qua ít nhất chừng này (khối 10 cm + thân xe 9,3 cm) */
#define LUON_QUA_TOI_DA_CM    45.0f /* chạy qua tối đa chừng này rồi nhập lại dù vẫn thấy gì đó bên cạnh */
#define LM_SOM_TOI_THIEU_MM      150.0f    /* tia ToF trước thấy kịp để bẻ lái mà không phải dừng */
#define LM_SOM_TOI_DA_MM      250.0f
#define LM_HE_SO_SUA          0.03f     /* mức sửa ToF mỗi mẫu, khoảng 50 mẫu/s mỗi cảm biến */
#define LM_SUA_TOI_DA_CM        4.0f      /* sai số đặt xe lớn nhất có thể; hơn nữa là số đo hỏng */
#define LM_SUA_DOC_CHAC_CM      6.0f      /* 28/11: lệch dọc lúc xuất phát được tự sửa tới chừng này khi hai ToF trước khớp nhau */
#define XP_CHI_DAT_XE_MS        120000U   /* ở SẴN SÀNG: chừng này đầu tiên, mỗi giây báo xe lệch chỗ đặt Lượt 1 bao nhiêu */
#define XP_CHI_DAT_XE_DUNG_MM   5         /* lệch dưới chừng này cả hai chiều: báo OK */
/* Lệnh MODE RUN/RESUME nhị phân từ Hub (cách khởi động tin cậy, có xác nhận). Không
 * phụ thuộc CHE_DO_BAN_THU để bản build thi vẫn khởi động được từ Hub nếu ban giám
 * khảo cho phép; 0 = chỉ khởi động bằng SW3. */
#ifndef HUB_DUOC_KHOI_CHAY
#define HUB_DUOC_KHOI_CHAY         1
#endif
#define LENH_CHU_TELEMETRY_MAC_DINH_HZ      0U        /* 0: chỉ dùng giao thức nhị phân sạch. Cần thì đặt >0 bằng lệnh $TLM */
#define LENH_CHU_TELEMETRY_TOI_DA_HZ          100U

/* ---- Giao thức nhị phân với Hub (bluetooth.c) ---------------------------- */
#define HUB_MAT_SONG_MS      1200U     /* không có khung hợp lệ -> hub_mat_ket_noi() (nới từ 500 ms để chịu được nhiễu sóng
                                        * BLE) */
#define HUB_LAI_TOI_DA_CMS    75.0f     /* 100% lệnh bánh ở đầu vào vòng 200 Hz (tốc độ tối đa của động cơ 6 V) */
#define HUB_TANG_TOC_CMS        90.0f     /* 100% khi bật cờ tăng tốc */
#define HUB_QUAY_TOI_DA_RADS    3.0f      /* lái vi sai hết cỡ */

/* ---- Thủ tục xuất phát ---------------------------------------------------- Lượt
 * chạy bắt đầu ở vị trí (0, 0, XP_HUONG_RAD): gốc toạ độ là chính chiếc xe lúc nhả nút
 * START, +Y hướng thẳng phía trước. */
#define XP_CHO_MS           1000U     /* chờ 1,0 s cho xe đứng yên sau khi nhả nút (500 ms cuối gom ~25 mẫu ToF/cảm biến) */
#define XP_HUONG_RAD        1.5707963f

#endif
