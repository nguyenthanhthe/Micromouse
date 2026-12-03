# 100 câu vấn đáp: code `firmware/xe` hoạt động thế nào

Ôn thi 01/12/2026. Mọi con số lấy từ code hiện tại (bản 26/11, cấu hình A). Đọc câu hỏi, tự trả lời rồi mới xem đáp án. Tên file và hằng số để thầy hỏi tới đâu mở code ra chỉ được tới đó.

---

## A. Khung chương trình (1-10)

**1. Chương trình bắt đầu từ đâu?**
Hàm `main()` trong `main.c`: `chip_khoi_dong()` -> `khoi_dong_ung_dung()` -> lặp mãi `vong_lap_chinh()`.

**2. `chip_khoi_dong()` làm gì?**
Dựng phần cứng ở tầng thanh ghi (`phan_cung.c`): clock 100 MHz, GPIO, timer PWM, timer encoder, ADC, I2C, UART, ngắt 1 kHz.

**3. `khoi_dong_ung_dung()` làm gì?**
Bật cảm biến (4 ToF, IMU), đọc tham số và đường Lượt 1 đã lưu trong flash, đặt lại lớp an toàn, đưa máy trạng thái về ARMED.

**4. Vì sao `main` có `for (;;)` mà không bao giờ thoát?**
Vi điều khiển không có hệ điều hành để quay về; chương trình phải chạy mãi tới khi tắt nguồn.

**5. Code chạy theo mấy "luồng"?**
Hai: vòng lặp chính (đọc cảm biến, Bluetooth, mỗi 10 ms một bước máy trạng thái) và ngắt 1 kHz (encoder, vị trí, PI tốc độ, lớp an toàn).

**6. Ngắt 1 kHz do timer nào tạo?**
TIM10, ARR = 1000 - 1 (`phan_cung.c`).

**7. Vì sao phần giữ tốc độ bánh và an toàn nằm trong ngắt?**
Để luôn chạy đúng nhịp, kể cả khi vòng lặp chính đang bận tính đường. Phanh khẩn không phải chờ.

**8. Máy trạng thái có những trạng thái nào?**
ARMED (sẵn sàng), CALIBRATE, START_DELAY, RUN, RECOVERY, FINISHED, MANUAL (`may_trang_thai.c`).

**9. Mỗi bước của trạng thái RUN cách nhau bao lâu?**
10 ms (`BUOC_MS = 10`, `BUOC_DT = 0.01 s`).

**10. Tất cả hằng số chỉnh được nằm ở đâu?**
`cau_hinh.h`. Một phần còn chỉnh được lúc chạy qua Bluetooth bằng lệnh `$SET,TÊN,giá_trị` (bảng `P(...)` trong `dieu_khien_banh_xe.c`).

---

## B. Tốc độ xe (11-22)

**11. Xe chạy nhanh bao nhiêu khi bám đường dạy?**
10 cm/s: `TOC_DO_CHAY_CMS` (tham số `CRUISE`).

**12. Muốn tăng tốc độ xe thì sửa ở đâu?**
Sửa `TOC_DO_CHAY_CMS` trong `cau_hinh.h` rồi nạp lại. Hoặc không cần nạp: gửi `$SET,CRUISE,15` qua Hub (giới hạn 0 đến 80 cm/s).

**13. Khi đi đường vòng né vật, xe chạy bao nhiêu?**
Chậm lại còn 8 cm/s (`KH_V_NE_CMS`); nếu đường vòng chỉ có được khi bỏ bề dày giả định sau mặt vật thì 5 cm/s (`KH_V_NOI_CMS`).

**14. Lách khe hẹp chạy bao nhiêu?**
3 cm/s (`KH_V_KHE_CMS`). Đường "vừa đủ thân xe" chạy 4 cm/s (`KH_V_HEP_CMS`).

**15. Lùi thẳng tìm khe chạy bao nhiêu?**
5 cm/s (`KH_LUI_TIM_CMS`), tối đa 20 cm (`KH_LUI_TIM_CM`).

**16. Xe tăng tốc đột ngột hay từ từ?**
Từ từ: tăng tối đa 60 cm/s² (`GIA_TOC_TANG_CMS2`), giảm tối đa 80 cm/s² (`GIA_TOC_GIAM_CMS2`), qua hàm `ho_so_toc_do_tang_dan`.

**17. Vào cua xe có tự chậm lại không?**
Có: `ho_so_toc_do_gioi_han` giới hạn gia tốc hướng tâm v²/R <= 350 cm/s² (`GIA_TOC_NGANG_TOI_DA_CMS2`). Ở 10 cm/s gần như không tác dụng; tăng tốc thì mới có hiệu lực.

**18. Tốc độ quay tối đa là bao nhiêu?**
3 rad/s (`OMEGA_TOI_DA_RADS`). Nếu cua cần quay nhanh hơn thì code giảm v cho khớp (`v = w / do_cong`).

**19. Lái tay (Lượt 1) chạy bao nhiêu?**
Tối đa 20 cm/s và 2 rad/s (`LAI_TAY_TOC_DO_CMS`, `LAI_TAY_QUAY_RADS`). Khi đang ghi đường thì giới hạn 15 cm/s (`LM_GHI_TOC_DO_TOI_DA_CMS`) để giống lúc chạy lại.

**20. Buông tay cầm thì sao?**
Sau 1 s không có lệnh xe tự dừng (`LAI_TAY_HET_GIO_MS`).

**21. Vì sao không chạy nhanh hơn để lấy điểm tốc độ?**
Theo luật, 1 lần ra vạch (-5) bằng mất 30 s, xô 1 khối mất 15-25 điểm. Chạy chậm thì ToF kịp thấy, bánh không trượt, odometry chuẩn.

**22. Vì sao 10 cm/s mà không phải 6?**
6 cm/s là tốc độ tối thiểu (`TOC_DO_TOI_THIEU_CMS`). 10 cm/s đã thử ổn định, hết đường khoảng 30 s, vẫn còn điểm tốc độ.

---

## C. Trái, phải và quay (23-35)

**23. Trong code, "trái" là dấu gì?**
Dương. Lệch ngang d > 0 là bên trái đường; góc quay ω > 0 là ngược chiều kim đồng hồ, tức rẽ trái.

**24. Từ (v, ω) ra tốc độ hai bánh thế nào?**
`dk_dat_van_toc`: trái = v - ω·W/2, phải = v + ω·W/2, với W = vết bánh 7,2 cm (`VET_BANH_CM`).

**25. Muốn xe rẽ trái thì bánh nào nhanh hơn?**
Bánh phải. Ví dụ v = 10 cm/s, ω = 1 rad/s: trái 6,4 cm/s, phải 13,6 cm/s.

**26. Xoay tại chỗ sang trái thì hai bánh quay thế nào?**
v = 0, ω = +2 rad/s: trái -7,2 cm/s (lùi), phải +7,2 cm/s (tiến).

**27. Khi nào xe xoay tại chỗ thay vì vừa đi vừa rẽ?**
Khi mũi xe lệch hướng đường quá 1,05 rad (khoảng 60°, `XOAY_SAI_HUONG_RAD`). Xe đứng lại, xoay ±2 rad/s (`XOAY_OMEGA_RADS`) tới khi đủ thẳng.

**28. Xoay trái hay phải quyết định thế nào?**
Theo dấu sai hướng `ra.sai_huong`: dương thì xoay trái (+2 rad/s), âm thì xoay phải (-2 rad/s).

**29. Khi đang chạy bình thường, rẽ trái/phải do đâu?**
Pure Pursuit tính độ cong tới điểm phía trước; ω = v × độ cong. Điểm phía trước nằm bên trái thì độ cong dương, xe rẽ trái.

**30. Trên PCB ghi kênh động cơ "trái", có đúng là bánh trái không?**
Không. Kênh PCB ghi trái thực tế lái bánh PHẢI; `dong_co_dat()` và ngắt 1 kHz đã đổi chéo, nên từ đó trở lên mọi chữ trái/phải trong code là trái/phải thật.

**31. `DONG_CO_TRAI_DAU = -1` để làm gì?**
Kênh AO1/AO2 của DRV8833 bị đấu ngược chiều; đặt -1 để lệnh "tiến" làm cả hai bánh tiến và cả hai encoder đếm lên.

**32. Thứ tự 4 ToF trong code?**
0 = chéo trái (+40°), 1 = trước trái (+10°), 2 = trước phải (-10°), 3 = chéo phải (-40°).

**33. Gặp vật, xe vòng bên trái hay bên phải?**
Không cố định. Bộ tìm đường `kh_tim` thử mọi độ lệch -32 tới +32 cm và chọn đường rẻ nhất: ngắn, ít lệch, không sát vật, ít đổi hướng, giống đường lần trước. Bên nào thông và rẻ hơn thì đi bên đó.

**34. Vì sao có phạt "khác đường lần trước"?**
Để xe không đổi ý trái/phải mỗi lần tìm lại (`KH_CP_GIU`), tránh lắc qua lắc lại.

**35. Lớp an toàn chạm vạch thì xoay về phía nào?**
Sau phanh và lùi, xoay nhẹ khoảng 15° "vào trong", ra xa phía mắt vừa thấy vạch (`AT_XOAY_MS` 120 ms, `AT_XOAY_CMS` 6 cm/s).

---

## D. Bánh xe, encoder, PI (36-46)

**36. Xe biết mình đi được bao xa bằng gì?**
Encoder 2 bánh: 840 xung mỗi vòng bánh (`ENCODER_XUNG_MOI_VONG`, 7 xung × 4 × hộp số 30).

**37. Một xung bằng bao nhiêu cm?**
2π × 1,71 / 840, khoảng 0,0128 cm (`CM_MOI_XUNG`, bán kính bánh 1,71 cm).

**38. Bán kính bánh 1,71 cm đo bằng cách nào?**
Đẩy xe 3 lần qua đoạn 100 cm, trung bình 7803 xung (ghi chú 08/11 trong `cau_hinh.h`).

**39. Góc quay của xe lấy từ đâu?**
Từ gyro IMU (khi IMU tốt), có hệ số chỉnh `IMU_GYRO_HE_SO` = 1,035. IMU hỏng thì `odo_dung_gyro(false)` và dùng chênh lệch hai bánh.

**40. Vì sao phải đứng yên lúc CALIBRATE?**
Để đo độ lệch (bias) của gyro: đứng yên 2 s, cần đủ 500 mẫu (`HIEU_CHUAN_GYRO_*`). Log `# START: gyro bias ...`.

**41. Bộ giữ tốc độ bánh là gì, chạy bao nhiêu lần/giây?**
PI có bù thuận chiều, 200 lần/giây (mỗi 5 ms), riêng từng bánh.

**42. "Bù thuận chiều" là gì?**
Tính sẵn điện áp cần cho tốc độ mong muốn: KV = 0,0645 V mỗi cm/s (sức phản điện động) cộng KS = 0,6 V (ma sát). PI chỉ phải sửa phần sai.

**43. Hệ số PI bao nhiêu?**
KP = 0,045, KI = 0,5 (`PID_KP_V_MOI_CMS`, `PID_KI_V_MOI_CM`), KD = 0. Chỉnh được qua `$SET,KP` / `$SET,KI`.

**44. Điện áp tối đa đặt cho động cơ?**
6 V (`PID_VON_TOI_DA`), dù pin 2S lên tới 8,4 V. Code bù theo điện áp pin đo được.

**45. PWM chạy tần số bao nhiêu?**
20 kHz: 100 MHz / 5000 (ARR = 5000, TIM2).

**46. Vì sao giới hạn độ rộng xung đổi tối đa mỗi 5 ms?**
Tránh xung điện cảm khi đảo chiều đột ngột (`DONG_CO_TOC_DO_DOI_XUNG_MAX` = 0,20).

---

## E. Bám đường: Pure Pursuit (47-54)

**47. Pure Pursuit là gì?**
Mỗi 10 ms tìm chỗ xe trên đường, lấy một điểm phía trước cách một khoảng "tầm nhìn", lái theo cung tròn đi qua điểm đó.

**48. Tầm nhìn trước bao nhiêu?**
Tự co giãn: Ld = kẹp(7,5 + 0,18 × v, 7,5, 12) cm. Chậm hoặc ở cua thì ngắn để không cắt góc; nhanh thì dài để mượt.

**49. Hàm nào làm việc này?**
`bam_duong_cap_nhat` trong `bam_duong.c`.

**50. `BD_HE_SO_LECH_NGANG = 0,6` để làm gì?**
Kéo thêm về đường theo độ lệch ngang (0 là Pure Pursuit thuần). Tham số `XTEK`.

**51. Xe bám đường nào khi né?**
Đường kế hoạch do `kh_tim` tìm, làm mượt bằng `lam_muot_dung`, rồi Pure Pursuit bám đường đó. Hết vật thì quay lại bám đường dạy.

**52. Khi nào coi là về đích?**
Pure Pursuit báo `ra.xong` ở cuối đường. Xe phanh, chuyển FINISHED, gửi `# FINISH t=...`.

**53. Điểm cuối đường dạy nên đặt ở đâu?**
Ở chỗ bạn dừng xe Lượt 1. Luật đòi cả thân xe qua vạch, nên khi dạy hãy lái quá vạch đích khoảng 20 cm rồi mới dừng.

**54. Độ cong không hợp lệ (NaN, quá nhỏ) thì sao?**
Xe chạy thẳng (ω = 0) thay vì chia cho số đó.

---

## F. Lượt 1: dạy đường (55-62)

**55. Lượt 1 xe ghi gì?**
Đường đi (điểm mỗi 2 cm, `DUNG_BUOC_MM`) và số đo 4 ToF tại từng điểm (`lai_mau.c`).

**56. Đường ghi xong có dùng nguyên không?**
Không. Làm mượt bằng trung bình trượt ±8 cm, 2 lượt (`LAM_MUOT_NUA`, `LAM_MUOT_SO_LUOT`), để Pure Pursuit không bị giật.

**57. Đường dạy ngắn hơn 10 cm thì sao?**
Coi là bấm nhầm, bỏ (`DUNG_SO_DIEM_TOI_THIEU` = 5 điểm).

**58. Lượt 1 lỡ lùi lại thì sao?**
Code nhận ra đoạn quay gắt hơn 120° (`LUI_COS` = -0,5) là đoạn lùi và xử lý riêng, không để đường dạy có chỗ gập ngược.

**59. Đường dạy lưu ở đâu, mất điện có mất không?**
Lưu flash, có mã kiểm tra (`GHI_MA_LUU`). Tắt nguồn hay nạp lại code không mất, trừ khi nạp với `-Xoa`.

**60. Vì sao dạy bằng tay mà không dùng toạ độ sơ đồ của thầy?**
Sân thật dán lệch tới 10 cm và to nhỏ khác. Đường lái trên sân thật luôn đúng với sân thật.

**61. Số đo ToF lúc dạy dùng để làm gì ở Lượt 2?**
Hai việc: phân loại vật cũ/mới (`lai_mau_vat_la_phia_truoc`) và sửa vị trí xe (`lm_sua_tof`).

**62. Vì sao phải đặt xe Lượt 2 đúng chỗ như Lượt 1?**
Vì cả việc bám đường lẫn so ToF đều so với Lượt 1. Đặt lệch nhiều thì xe có thể nhận khối cũ thành vật mới, đi vòng không cần thiết.

---

## G. ToF và cảm biến (63-72)

**63. ToF đo được gì?**
Khoảng cách tới vật gần nhất trong nón 25° (VL53L0X), đơn vị mm.

**64. ToF lắp thế nào và vì sao?**
Ngửa lên 25° (`TOF_NGUA_RAD`), mặt chip quay lên. Để tia không đập xuống sàn, chỉ thấy khối 10 cm khi đủ gần.

**65. Vì ngửa 25°, code đổi số đo thế nào?**
Nhân cos 25° = 0,906 để ra khoảng cách ngang (`TOF_HE_SO_NGANG`). Xa hơn 15 cm dùng 0,976 vì lúc đó mép dưới nón mới chạm khối (`TOF_HE_SO_NGANG_XA`).

**66. Bản đồ ghi vật trong tầm bao xa?**
300 mm ngang (`KH_TAM_MM`). Xa hơn thì khối 10 cm đã ra khỏi nón, số đo là đồ vật cao khác.

**67. Đọc ToF ở đâu, trong ngắt hay vòng lặp?**
Vòng lặp chính, đọc luân phiên. Không đọc trong ngắt vì I2C chậm.

**68. Mắt dò vạch còn mắt nào chạy?**
Chỉ SENS1 (trái, PB0). SENS2 (phải) hỏng, đã tắt bằng `MAT_VACH_PHAI_DUNG_DUOC 0`.

**69. Mắt vạch nhận băng dính đen thế nào?**
Nền trắng đọc ADC cao, băng đen đọc thấp. So với ngưỡng (mặc định 1800, học lại lúc hiệu chuẩn), cần 3 mẫu liên tiếp ở 1 kHz (`VACH_SO_MAU_XAC_NHAN`).

**70. Mắt vạch nằm ở đâu trên xe?**
Trước trục bánh 4,87 cm, lệch trái 3,27 cm (`VACH_GAN_X_CM`, nửa `VACH_GAN_Y_KHOANG_CM`).

**71. Khi nào bảo vệ vạch bị tắt?**
25 cm đầu (qua vạch xuất phát) và 32 cm cuối (qua vạch đích), và khi mắt chưa được hiệu chuẩn (để không phanh bậy).

**72. Pin yếu thì sao?**
Dưới một ngưỡng thì LED chuyển nháy báo lỗi. PI bù điện áp pin để tốc độ không tụt.

---

## H. Lượt 2: bản đồ và tìm đường (73-88)

**73. Bản đồ Lượt 2 dùng toạ độ gì?**
(s, d) theo đường dạy: s là quãng dọc đường, d là độ lệch ngang (+ là trái). Ô 2 × 2 cm, rộng ±38 cm, dài tới 10 m (512 hàng × 39 cột).

**74. Vì sao không dùng toạ độ sân (x, y)?**
Đường dạy đã là "trục chính". Theo (s, d) thì câu hỏi chỉ còn "lệch trái hay phải bao nhiêu", bản đồ nhỏ và tìm đường nhanh.

**75. Một số đo ToF được ghi lên bản đồ thế nào?**
`kh_nap_tof`: xoá trống các ô trên 5 tia trải trong nón tới chỗ đo (tối đa 35 cm), và cộng điểm "có vật" cho cung ô tại chỗ đo.

**76. Bao nhiêu lần chạm thì ô thành vật?**
Độ tin >= 3 (`KH_NGUONG_VAT`), mỗi lần chạm cộng 2. Thành trống lại chỉ khi tụt về 1 (có trễ để ô không bật tắt liên tục).

**77. Vật cũ và vật mới khác gì?**
Vật cũ = số đo khớp Lượt 1 ở cùng chỗ (khối cố định). Vật mới = Lượt 1 không thấy (khối ngẫu nhiên). Ô vật mới có bit `KH_MOI`.

**78. Vật cũ có bị tránh không?**
Đi đúng vệt Lượt 1 (±2 cm, `KH_VET_CU_CM`, theo hướng đường) thì bỏ qua vì Lượt 1 đã đi qua an toàn. Lệch ra khỏi vệt thì phải tránh cả vật cũ, ví dụ khi vòng xa ở Ô 5 phải tránh T16, T17.

**79. Không có vật mới thì sao?**
Bám thẳng đường dạy, không tính đường vòng.

**80. Bộ tìm đường là thuật toán gì?**
Quy hoạch động trên lưới bám đường dạy (`kh_tim`), không phải A*. Xét 150 cm phía trước, hàng cách 4 cm, mỗi hàng tâm xe lệch -32 tới +32 cm, tính ngược từ hàng xa nhất về chỗ xe.

**81. Chi phí của một đường gồm những gì?**
Độ dài; lệch khỏi đường dạy (0,12 mỗi cm lệch mỗi cm đường); sát vật (dưới 4 cm thì phạt); đổi hướng; đi dốc; khác đường lần trước; hàng cuối phải về gần đường dạy.

**82. Thân xe được kiểm tra va chạm thế nào?**
Bọc bằng 3 hình tròn dọc thân (bán kính 4,39 cm). Hở dưới 1 cm tới ô vật thì cấm (`KH_HO_CUNG_CM`).

**83. Bao lâu tìm đường một lần?**
Ít nhất mỗi 150 ms; khi bản đồ đổi hoặc đang không có đường thì nhanh hơn, nhưng không dày hơn 50 ms (`KH_CHU_KY_MS`, `KH_CHU_KY_MIN_MS`).

**84. Tìm đường mất bao lâu?**
Trên máy tính trung bình khoảng 0,25 ms, lâu nhất khoảng 2,5 ms. Trên chip đo bằng log `# PLAN stats ... longest N us`.

**85. Xe được lệch khỏi đường dạy tối đa bao nhiêu?**
32 cm (`KH_K_TOI_DA` = 16 cột × 2 cm). Lệch quá 34 cm thì `RECOVERY (fence)` (`LM_HANG_RAO_CHAY_CM`).

**86. Vì sao cần lệch tới 32 cm?**
Khối ngẫu nhiên ở Ô 5 nằm ngay trên đường dạy thì lối rộng là vòng ngoài T17, lệch khoảng 31 cm. Khe phía trong chỉ khoảng 10 cm.

**87. Không thấy đường thì bộ tìm đường làm gì trước khi bỏ?**
Nới dần giả định: bỏ bề dày giả định sau mặt vật, rồi chấp nhận khe vừa đủ thân xe (`dang_thu`: đứng yên một nhịp, tìm lại ngay).

**88. Phanh gấp vì ToF thì bản đồ có thay đổi không?**
Có: `kh_cam_truoc` đánh dấu chỗ trước mũi là cấm (`KH_CAM`), để lần tìm sau chọn lối khác. Log `# PLAN: hard brake at N cm, marked that spot closed`.

---

## I. Khi bị chặn (89-95)

**89. Thứ tự xử lý khi bị chặn?**
(1) Có đường vòng thì đi. (2) Không có nhưng ngay trước mũi trống thì lách khe 3 cm/s. (3) Khe không lọt thì cấm chỗ đó, tìm lối khác. (4) Vẫn kín thì lùi thẳng tối đa 20 cm, vừa lùi vừa tìm. (5) Lùi hết vẫn kín thì chờ ToF 1,5 s rồi RECOVERY.

**90. Vì sao lùi thẳng mà không lùi theo vệt cũ?**
Bản cũ lùi theo vệt rồi men vật, chạy lung tung trên xe thật. Lùi thẳng một chút đủ để ToF nhìn rộng hơn và bộ tìm đường có chỗ vòng sang bên.

**91. Khi nào ngừng lùi sớm?**
Đã lùi đủ 20 cm, hoặc đã lệch đường dạy quá 22 cm (`KH_LUI_RAO_CM`), hoặc phía sau đuôi trên bản đồ có vật (`kh_lui_duoc`).

**92. Lách khe làm thế nào?**
`kh_lach_khe`: bò chậm theo hướng đường dạy, dùng hai ToF chéo căn giữa khe. Chỉ khi cả hai ToF trước đọc xa hơn 60 mm và ToF chéo không dưới 28 mm (khe hẹp hơn khoảng 11,5 cm thì không chui).

**93. Bao lâu không tiến thì bỏ cuộc?**
15 s không tiến thêm được 3 cm trên đường dạy (`KH_KHONG_TIEN_MS`, `KH_TIEN_CM`): `RECOVERY (no way through)`.

**94. Log nào cho biết xe đang lùi tìm khe?**
`# PLAN: blocked at N cm, backing up straight to look for a gap`, rồi `# PLAN: found a way after backing N cm` hoặc `# PLAN: backed N cm, still no way, waiting for the ToF`.

**95. RECOVERY nghĩa là gì, luật tính thế nào?**
Xe dừng an toàn, gửi lý do, chờ người. Theo luật, nhấc xe đặt lại sau vạch chia phần là -10 điểm.

---

## J. Lớp an toàn (96-100)

**96. Lớp an toàn chạy ở đâu, quyền gì?**
`an_toan.c`, trong ngắt 1 kHz, được giành quyền lái bánh khỏi thuật toán bám đường.

**97. ToF gần bao nhiêu thì phanh khẩn?**
Khi chạy đường dạy: ToF trước dưới 25 mm (`LM_TRUOC_DUNG_MM`), ToF chéo dưới khoảng 15 mm. Sau đó lùi ngắn và thử lại.

**98. Chuỗi phản ứng khi chạm vạch?**
Phanh 80 ms -> lùi 150 ms ở 7 cm/s (khoảng 2 cm) -> xoay nhẹ 120 ms vào trong -> đi tiếp. Thử tối đa 3 lần (`AT_VACH_SO_LAN_THU`), quá thì bỏ cuộc, RECOVERY.

**99. Vì sao an toàn cần "xác nhận 3 mẫu"?**
Để một mẫu nhiễu không làm xe phanh bậy. Ngắt ADC chốt trước, nhịp 1 kHz xác nhận đủ 3 mẫu liên tiếp mới phanh; không đủ thì thả ra.

**100. Nếu thầy hỏi "xe có biết biên băng dính không?"**
ToF không thấy băng dính. Xe giữ trong biên nhờ: (1) đi theo đường dạy lái trên sân thật; (2) hàng rào phần mềm 34 cm quanh đường dạy; (3) mắt SENS1 phanh khi chạm vạch. Có sẵn code rào theo làn khớp vào đường dạy và SENS1 thu rào, nhưng đang tắt vì đo trên sân lệch thấy làm xe về đích ít hơn.
