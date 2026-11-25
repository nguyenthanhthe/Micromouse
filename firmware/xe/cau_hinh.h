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
#define TOC_DO_CHAY_CMS         10.0f     /* tốc độ chạy an toàn: chạy sạch quan trọng hơn chạy nhanh (đã thử ổn định) */
#define TOC_DO_TOI_THIEU_CMS            6.0f
#define GIA_TOC_TANG_CMS2               60.0f
#define GIA_TOC_GIAM_CMS2               80.0f
#define OMEGA_TOI_DA_RADS           3.0f
#define NHIN_TRUOC_CM             10.0f     /* tầm nhìn trước mặc định */
#define NHIN_TRUOC_TOI_THIEU_CM         7.5f      /* tầm nhìn ngắn ở khúc cua để không cắt góc */
#define NHIN_TRUOC_TOI_DA_CM         12.0f     /* ổn định mượt trên đoạn thẳng */
#define NHIN_TRUOC_KV_S           0.18f     /* tự co giãn: Ld = kẹp(MIN + KV * v, MIN, MAX) */
#define XOAY_SAI_HUONG_RAD    1.05f     /* lệch hướng hơn mức này thì xoay tại chỗ trước */
#define XOAY_OMEGA_RADS         2.0f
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
#define MAT_VACH_PHAI_DUNG_DUOC  0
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
#define TOF_GAN_X_CM           { 4.95f,  5.56f,  5.78f,  5.84f }
#define TOF_GAN_Y_CM           { 3.86f,  1.98f, -0.65f, -3.00f }
#define TOF_GOC_GAN_RAD      { 0.6981f, 0.1745f, -0.1745f, -0.6981f }
#define TOF_NUA_GOC_NHIN_RAD         0.218f    /* nón đo của VL53L0X: góc mở 25 độ */
/* Trên xe thật (Hưng, 23/11/2026) mỗi ToF cắm vào header cái, nhô ra như mái hiên và NGỬA
 * LÊN ~25 độ, không nằm ngang như hình PCB. Số đo là đường xiên: khoảng cách ngang = số đo
 * x cos(25 độ). Khối 10 cm chỉ còn nằm trong nón tới khoảng 30 cm ngang; xa hơn ToF thấy đồ
 * cao (bàn, ghế, người). Đặt TOF_HE_SO_NGANG = 1 nếu đã chỉnh ToF nằm ngang. */
#define TOF_NGUA_RAD                 0.436f    /* 25 độ */
#define TOF_HE_SO_NGANG              0.906f    /* cos(TOF_NGUA_RAD) */
#define TOF_DOI_NGANG_TOI_DA_MM      2000U     /* chỉ đổi số đo thật, không đổi mã "không thấy" */
#define TOF_GAN_TIA_GIUA_MM          150U      /* ngang tới chừng này tia giữa còn chạm mặt khối 10 cm */
#define TOF_HE_SO_NGANG_XA           0.976f    /* xa hơn: mép dưới nón chạm, cos(25 - 12,5 độ) */
#define TOF_NGAN_SACH_THOI_GIAN_US     20000U
#define TOF_HOP_LE_TOI_DA_MM         2000U
/* Hai khoảng dừng. Xe biết bản đồ, nên tia chạm vào khối cố định là chuyện bình thường
 * - dọc đường chính chúng có thể gần tới 82 mm, và dưới 40 mm khi xe lệch hướng vài độ
 * (đặt xe lệch, gyro trôi). Chia theo hình học: hai ToF chéo +-40 độ chỉ phanh khi sắp
 * quẹt sườn (28 mm), hai ToF trước +-10 độ giữ 40 mm để không đâm thẳng. Tia chạm mà
 * bản đồ không giải thích được là khối ngẫu nhiên: dừng đủ sớm để kịp phanh
 * (tools/test_matrix.c kiểm cả hai). */
#define TOF_DUNG_MM              { 28U, 40U, 40U, 28U }   /* chéo trái, trước trái, trước phải, chéo phải */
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
#define AT_TOF_CHAN_MS       1500U     /* bị chặn lâu như vậy -> lùi và thử lại */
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
#define LM_GHI_TOC_DO_TOI_DA_CMS       15.0f     /* tốc độ tối đa khi lái mẫu: gần tốc độ chạy lại, cùng mức trượt và độ trễ ToF */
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
#define KH_K_TOI_DA           22    /* tâm xe lệch đường dạy tối đa 22 cột x 2 cm = 44 cm: làn rộng 60 cm, đường dạy sát một mép thì lối còn lại có thể ở mép kia (hàng rào thật nhỏ hơn: kh_dat_rao) */
/* Hàng rào (24/11/2026): mép làn sa bàn thay cho 16 cm quanh đường dạy, để Lượt 2 dùng được
 * mọi khe còn lại trong làn khi khe Lượt 1 bị bịt. Xe không thấy băng dính: vị trí làn suy
 * ra từ chỗ đặt xe (g_goc_duong_tren_san), kiểm lại bằng đường dạy (Lượt 1 đi trong làn). */
#define KH_RAO_THEO_SAN       1     /* 0: luôn dùng hàng rào đều hai bên */
#define KH_NAP_KHOI_CO_DINH   1     /* khớp được làn thì ghi sẵn 17 khối cố định lên bản đồ (0: chỉ dựa vào ToF) */
#define KH_KHOI_NAP_DEM       4     /* độ tin ghi sẵn: vừa đủ là vật, vài tia bay qua là xoá (khối bị dời) */
#define KH_KHOI_NAP_NOI_CM    1.5f  /* khối ghi sẵn to thêm chừng này mỗi phía: xe Lượt 2 đặt lệch, khối đặt lệch vài cm */
#define KH_LAN_LE_CM          3.0f  /* lề giữa thân xe và mép làn: bù đặt xe xê dịch, odometry trôi */
#define KH_LAN_DUOI_CM        40.0f /* hai chân chữ U kéo dài dưới vạch xuất phát / đích chừng này */
#define KH_KHOP_XE_CM         4.0f  /* khi khớp: thử dời gốc sa bàn tới chừng này mỗi chiều ... */
#define KH_KHOP_GOC_RAD       0.0524f /* ... và xoay tới 3 độ (đặt xe lệch, gyro trôi lúc dạy) */
#define KH_KHOP_MIN_CM        1.0f  /* tâm xe Lượt 1 phải ở trong làn ít nhất chừng này, không thì coi là sàn khác */
#define KH_RAO_MAC_DINH_CM    24.0f /* hàng rào đều hai bên khi không khớp được sa bàn */
#define KH_RAO_DUNG_CM        2.0f  /* không có làn: tâm xe ra ngoài hàng rào quá chừng này thì RECOVERY (fence) */
#define KH_LAN_DUNG_CM        0.5f  /* có làn: góc thân xe đè lên băng dính quá chừng này thì RECOVERY (fence) */
#define KH_DOC_TOI_DA         5     /* lệch tối đa 5 cột (10 cm) mỗi hàng 4 cm: chéo tới 68 độ, gần như xoay ngang */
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
#define KH_GHI_LEN_VAT_CU     1     /* tia giữa rơi vào ô đã thấy trống: ghi điểm chạm lên vật đã có trong nón (kh_nap_tof) */
#define KH_VET_CU_CM          2.0f  /* dải quanh vệt Lượt 1 (sai số bám đường) mà kế hoạch bỏ qua vật cũ khi đi theo hướng đường */
/* Thân xe (mũi 6,3, đuôi 3,0, nửa rộng 4,1) bọc bằng 3 hình tròn tâm trên trục dọc xe. */
#define KH_TRON_U0_CM         (-1.45f)
#define KH_TRON_U1_CM         1.65f
#define KH_TRON_U2_CM         4.75f
#define KH_TRON_R_CM          4.39f /* sqrt(1,55^2 + 4,1^2): phủ kín góc thân */
#define KH_HO_CUNG_CM         1.0f  /* thân xe cách vật dưới chừng này: cấm */
#define KH_HO_CUNG_HEP_CM     0.0f  /* lớp cuối: hở tính được >= 0 (thật >= ~0,3 cm do đã trừ nửa ô và bọc tròn) */
#define KH_HO_MEM_CM          4.0f  /* dưới chừng này: phạt, càng sát càng phạt */
#define KH_CP_SAT             3.0f  /* phạt sát vật, mỗi cm thiếu mỗi cm đường */
#define KH_CP_LECH            0.12f /* phạt lệch khỏi đường dạy, mỗi cm lệch mỗi cm đường */
#define KH_CP_RE              3.0f  /* phạt mỗi nấc đổi hướng: đường mượt, ít lắc */
#define KH_CP_DOC             4.0f  /* phạt đi dốc: (số cột mỗi hàng)^2 mỗi hàng; nên né sớm, chéo nhẹ */
#define KH_CP_GIU             0.10f /* phạt khác đường lần trước, mỗi cm khác mỗi cm đường: không đổi ý */
#define KH_CP_CUOI            1.0f  /* hàng cuối (chưa tới đích): mỗi cm lệch */
#define KH_CP_DICH            60.0f /* hàng cuối là đích: phải về đúng điểm cuối */
#define KH_V_NE_CMS           8.0f  /* tốc độ khi đi đường kế hoạch (né vật) */
#define KH_V_KHE_CMS          3.0f  /* lách khe khi bản đồ bế tắc */
#define KH_KHE_TRUOC_MM       60U   /* lách khe chỉ khi cả hai ToF trước đều xa hơn chừng này */
#define KH_KHE_CHEO_MIN_MM    28U   /* ToF chéo dưới chừng này: khe hẹp hơn ~11,5 cm (dư < 1,5 cm mỗi bên), không chui */
#define KH_KHE_RAO_CM         2.0f  /* còn cách hàng rào dưới chừng này: không lách tiếp */
#define KH_GIU_HEP_LAN        120   /* giữ đường "vừa đủ" cũ tối đa chừng này lần tìm hỏng liền ... */
#define KH_GIU_HEP_QUA_CM     6.0f  /* ... tới khi xe qua chỗ hẹp nhất chừng này */
#define KH_CAM_DAI_CM         8.0f  /* khe không lọt: cấm vùng dài chừng này trước mũi xe */
#define KH_CAM_GAN_CM         20.0f /* chỉ cấm chỗ hẹp của đường "vừa đủ" khi nó ở trong chừng này trước xe ... */
#define KH_CAM_GAN_NGANG_CM   6.0f  /* ... và lệch ngang với xe dưới chừng này */
#define KH_CAM_TOI_DA         3U    /* mỗi lượt cấm tối đa chừng này lần */
#define KH_KHE_BEN_MM         250U  /* số đo ToF xa hơn chừng này coi như trống khi căn giữa khe */
#define KH_KHE_K_HUONG        1.5f  /* rad/s mỗi rad lệch hướng đường dạy */
#define KH_KHE_K_BEN          0.006f /* rad/s mỗi mm chênh hai ToF chéo */
#define KH_KHE_K_TRUOC        0.004f /* rad/s mỗi mm chênh hai ToF trước */
#define KH_KHE_W_TOI_DA       1.0f
#define KH_V_HEP_CMS          4.0f  /* ... khi chỉ có khe vừa đủ thân xe */
#define KH_V_NOI_CMS          5.0f  /* ... khi chỉ có đường lúc bỏ bề dày giả định: chậm để kịp thấy mặt bên */
#define KH_THU_LOP_THAP_LAN   1     /* đang đi ở lớp nới: cứ chừng này lần tìm thì thử lớp thận trọng hơn */
#define KH_DOAN_S             0.45f /* men vật: thử trước mỗi lệnh trên bản đồ trong chừng này giây */
#define KH_DOAN_LE_CM         0.5f  /* ... với thân xe nới thêm chừng này */
#define KH_THOAT_LUI_CM       30.0f /* thoát: lùi theo vệt tối đa chừng này */
#define KH_LUI_TRUOC_CM       30.0f /* chỉ có đường "vừa đủ": lùi theo vệt tối đa chừng này tìm đường rộng hơn */
#define KH_LUI_TRUOC_QUA_CM   20.0f /* đã lùi một lần ở chỗ này: qua thêm chừng này mới được lùi lại */
#define KH_THOAT_V_CMS        4.0f  /* tốc độ lùi theo vệt và men vật */
#define KH_THOAT_CACH_MM      60U   /* men vật: giữ ToF chéo phía vật đọc chừng này (thân xe cách mép ~3-4 cm) */
#define KH_THOAT_MAT_MM       200U  /* ToF chéo phía vật xa hơn chừng này: mất mép vật, vòng vào */
#define KH_THOAT_TRUOC_MM     80U   /* ToF trước dưới chừng này: vật ngay trước mặt, xoay ra */
#define KH_THOAT_K            0.012f /* rad/s mỗi mm lệch khỏi KH_THOAT_CACH_MM */
#define KH_THOAT_NHAP_CM      2.0f  /* Bug2: cách đường dạy dưới chừng này ... */
#define KH_THOAT_QUA_CM       5.0f  /* ... và đã qua chỗ bị chặn chừng này thì nhập lại */
#define KH_THOAT_MEN_MS       25000U /* men một phía tối đa chừng này rồi thử phía kia */
#define KH_THOAT_MEN_BAT      0     /* 1: lùi hết vệt mà chưa có đường thì men theo vật (Bug2). 0 (24/11): dừng
                                     * an toàn. Mô phỏng sân thi: men vật chưa cứu được lần nào mà có lần
                                     * quay vòng ra khỏi làn */
#define KH_THOAT_MAT_S        2.0f  /* men vật mà mất mép vật lâu hơn chừng này (chỗ trống): thôi vòng tròn, */
#define KH_THOAT_DICH_CM      15.0f /* ... nhắm điểm trên đường dạy qua chỗ bị chặn chừng này */
#define KH_CHU_KY_MS          150U  /* tìm lại đường ít nhất mỗi chừng này, ... */
#define KH_CHU_KY_MIN_MS      50U   /* ... và khi bản đồ đổi, nhưng không dày hơn chừng này */
#define KH_LUI_TIM_CM         25.0f /* không có đường: lùi chậm tối đa chừng này cho rộng chỗ rồi tìm lại */
#define KH_LUI_RAO_CM         14.0f /* ... nhưng thôi lùi khi đã lệch đường dạy chừng này (lùi xiên đẩy xe ra ngoài) */
#define KH_LUI_SAU_CM         3.0f  /* lùi: vùng sau đuôi phải trống chừng này ... */
#define KH_LUI_LE_CM          1.0f  /* ... và hai bên đuôi rộng thêm chừng này */
#define KH_LUI_TIM_CMS        5.0f
#define KH_KHONG_TIEN_MS      15000U /* quá chừng này không tiến thêm được trên đường dạy: dừng hẳn */
#define KH_BE_TAC_TOI_DA_MS   40000U /* trần tuyệt đối: chừng này không tiến được trên đường dạy thì dừng (RECOVERY) */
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
#define XP_CHO_MS           1500U     /* chờ 1,5 s cho xe đứng yên sau khi nhả nút */
#define XP_HUONG_RAD        1.5707963f

#endif
