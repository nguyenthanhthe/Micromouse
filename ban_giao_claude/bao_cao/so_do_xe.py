"""Đổi tên hàm/trạng thái trong sơ đồ đen trắng sang tên của firmware/xe và Việt hóa nhãn tiếng Anh."""
from pathlib import Path
s = Path("so_do_bw/diagrams_bw.typ").read_text(encoding="utf-8")
DOI = [
 ("STM32F411CEU6 Clock Tree (`clock_init()` @ `bsp_system.c`)", "Cây xung nhịp STM32F411CEU6 (`clock_khoi_dong()` trong `phan_cung.c`)"),
 ("`bsp_btn_start_down() = false`", "bỏ qua `chip_nut_chay_dang_bam()`"),
 ("`drv8833_set/brake()`", "`dong_co_dat/phanh()`"),
 ("`volatile s_imu_int = true`", "`volatile s_imu_ngat = true`"),
 ("`s_imu_int=true`", "`s_imu_ngat=true`"),
 ("`s_hse_ok==false`", "`s_thach_anh_ok==false`"),
 ("`MOTOR_LEFT=-1, RIGHT=+1`", "`DONG_CO_TRAI_DAU=-1, PHAI=+1`"),
 ("`ENC_RIGHT=-1, ENC_LEFT=+1`", "`ENCODER_PHAI_DAU=-1, TRAI=+1`"),
 ("`params.c` (`s_buf[2]`, 29 tham số)", "`dieu_khien_banh_xe.c` (`s_bo_dem[2]`, 34 tham số)"),
 ("*Double Buffer & Ring*", "*Đệm kép và vòng đệm*"),
 ("*Critical Section*", "*Vùng tắt ngắt*"),
 ("*Thread Mode (Superloop nền)*", "*Vòng lặp nền*"),
 ("(I2C bottom-half)", "(đọc I2C)"),
 ("[Fault Core]", "[Lỗi lõi]"),
 ("[Prio 0 (Cao nhất)]", "[Ưu tiên 0 (cao nhất)]"),
 ("[Prio 15 (Thấp nhất)]", "[Ưu tiên 15 (thấp nhất)]"),
 ("[Superloop (Nền)]", "[Vòng lặp nền]"),
 ("1 kHz Odom + Guard; 200 Hz PID (/5 tick)", "1 kHz odometry + an toàn; PID 200 Hz (mỗi 5 nhịp)"),
 ("ở Main vì ISR không gọi delay", "ở vòng lặp nền vì ngắt không gọi hàm chờ"),
 ("Ngoại lệ Blocking Flash", "Ngoại lệ: ghi Flash chặn CPU"),
 ("`clock_init()`", "`clock_khoi_dong()`"),
 ("`bsp_system.c`", "`phan_cung.c`"),
 ("`bsp_clock_is_hse()`", "`chip_dung_thach_anh()`"),
 ("`bsp_micros()`", "`chip_micro_giay()`"),
 ("`app_init()`", "`khoi_dong_ung_dung()`"),
 ("`app_loop()`", "`vong_lap_chinh()`"),
 ("`iwdg_stretch()`", "`watchdog_keo_dai()`"),
 ("`iwdg_feed()`", "`chip_watchdog_cho_an()`"),
 ("`fault_stop()`", "`dung_khan_khi_loi()`"),
 ("`drv8833_brake()`", "`dong_co_phanh()`"),
 ("`bsp_irq_save()`", "`chip_ngat_tam_tat()`"),
 ("`sensor_hub_poll()`", "`cb_doc_luan_phien()`"),
 ("`ui_update()`", "`nut_cap_nhat()`"),
 ("`service_link()`", "`phuc_vu_lenh_chu()`"),
 ("`control_tick()`", "`ngat_dieu_khien_1khz()`"),
 ("`app_fsm`", "`may_trang_thai`"),
 ("`bsp_store_write()`", "`chip_flash_ghi()`"),
 ("`tof_service()`", "`phuc_vu_tof()`"),
 ("`imu_service()`", "`phuc_vu_imu()`"),
 ("`leave_manual()`", "`roi_lai_tay()`"),
 ("`leave_manual`", "`roi_lai_tay`"),
 ("`s_ckpt`", "`s_moc`"),
 ("`battery_cut`", "`cat_pin`"),
 ("`path_rec`", "`lai_mau`"),
 ("`VBAT_PREFLIGHT_MIN_V`", "`PIN_TRUOC_CHAY_TOI_THIEU_V`"),
 ("`LINK_BENCH_MODE=1`", "`CHE_DO_BAN_THU=1`"),
 ("`CAL_DONE`", "`HC_XONG`"), ("`CAL_WAIT_RELEASE`", "`HC_CHO_NHA_NUT`"), ("`CAL_LINE`", "`HC_VACH`"), ("`CAL_GYRO`", "`HC_GYRO`"),
 ("`detour`", "`đường vòng`"),
 ("`ST_START_DELAY`", "`TT_CHO_XUAT_PHAT`"), ("`ST_CALIBRATE`", "`TT_HIEU_CHUAN`"), ("`ST_RECOVERY`", "`TT_PHUC_HOI`"),
 ("`ST_FINISHED`", "`TT_VE_DICH`"), ("`ST_MANUAL`", "`TT_LAI_TAY`"), ("`ST_ARMED`", "`TT_SAN_SANG`"), ("`ST_RUN`", "`TT_CHAY`"),
 ("Quay về `ST_ARMED`", "Quay về `TT_SAN_SANG`"),
]
for cu, moi in DOI:
    n = s.count(cu)
    if n == 0:
        print("không thấy:", cu)
    s = s.replace(cu, moi)
import re
s = re.sub(r"\[Prio (\d+)\]", r"[Ưu tiên \1]", s)
s = re.sub(r"\[Prio (\d+): ", r"[Ưu tiên \1: ", s)
s = s.replace("(Prio 4)", "(ưu tiên 4)").replace("Prio 0 `JAWDEN`", "ưu tiên 0, `JAWDEN`").replace("ghi đè phanh Prio 0", "ghi đè lệnh phanh ở mức 0")
con = [l for l in s.split("\n") if not l.strip().startswith("//") and re.search(r"Prio|ST_[A-Z]|bsp_|control_tick|drv8833|safety_guard|app_loop", l)]
print("còn sót:", len(con))
for l in con:
    print("  ", l.strip()[:150])
Path("so_do_xe/diagrams_bw.typ").write_text(s, encoding="utf-8")
for ten in ("fig_clock_tree", "fig_hw_block_diagram", "fig_interrupt_timeline", "fig_fsm_states"):
    Path("so_do_xe/%s.typ" % ten).write_text(Path("so_do_bw/%s.typ" % ten).read_text(encoding="utf-8"), encoding="utf-8")
