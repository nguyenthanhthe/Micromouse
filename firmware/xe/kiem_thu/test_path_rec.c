/* Host unit test for the taught path recorder (xe/lai_mau.c).
 *
 * Build và chạy: python firmware/xe/kiem_thu/chay_test.py test_path_rec
 */
#include <math.h>
#include <stdio.h>

#include "xe.h"

static int s_fail, s_pass;
#define CHECK(c) do { if (c) { s_pass++; } else { s_fail++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

/* A straight 2 m path with a box on the left between y = 60 and y = 110: the
 * left diagonal reads 12 cm there while it is taught. */
static uint16_t taught_range(float y) { return (y > 60.0f && y < 110.0f) ? 120U : 65535U; }

static void teach_straight(void)
{
    lai_mau_bat_dau();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;

        lai_mau_dat_tof(taught_range(y), 65535U, 65535U, 65535U);
        lai_mau_nap_diem(0.0f, y);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);
}

/* Closed loop: the tracker steers the belief back onto the path, so the true
 * offset follows the shift. mm_per_cm is how much range one cm of offset costs:
 * 6.4 for a surface square to the ray, 15.6 for a wall along the path. Returns
 * the true offset left when the car leaves the box. */
static float replay(float do_lech_cm, float mm_per_cm, float *worst)
{
    const float v = 10.0f, dt = 0.02f, track_gain = 1.5f;   /* one sensor at the 20 ms ToF budget */
    float truth = do_lech_cm, belief = 0.0f;

    *worst = fabsf(do_lech_cm);
    for (float s = 0.0f; s < 110.0f; s += v * dt) {
        uint16_t r = taught_range(s);

        if (r < 1000U) {
            r = (uint16_t)lroundf((float)r - truth * mm_per_cm);
        }
        float fix = lai_mau_sua_ngang_tof(0U, s, r);
        /* Odometry saw nothing, so the shift moves the belief by itself. */
        belief += fix;
        float steer = -track_gain * belief * dt;
        truth += steer;
        belief += steer;
        if (s > 60.0f && fabsf(truth) > *worst) {
            *worst = fabsf(truth);
        }
    }
    return truth;
}

static void test_tof_fix(void)
{
    float worst;

    teach_straight();

    /* Same reading as when taught: nothing to fix. */
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 120U) == 0.0f);
    /* Short on the left: the car is left, so the belief moves left. */
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 100U) > 0.0f);
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 140U) < 0.0f);
    /* Nothing was taught here, or the reading is too far off to be an offset. */
    CHECK(lai_mau_sua_ngang_tof(0U, 20.0f, 100U) == 0.0f);
    CHECK(lai_mau_sua_ngang_tof(1U, 80.0f, 100U) == 0.0f);
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 40U) == 0.0f);
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 65535U) == 0.0f);
    /* The box edge: a small error along the path would look like a big offset. */
    CHECK(lai_mau_sua_ngang_tof(0U, 60.0f, 100U) == 0.0f);
    CHECK(lai_mau_sua_ngang_tof(0U, 110.0f, 100U) == 0.0f);

    /* Further from the object than when taught, past the taught window: still corrected. */
    lai_mau_bat_dau();
    for (int i = 0; i <= 2000; i++) {
        lai_mau_dat_tof(270U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(0.0f, 0.1f * (float)i);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 330U) < 0.0f);     /* reads long on the left: the car is right of the path */
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 400U) == 0.0f);    /* too far off to be an offset */
    /* Nothing near when taught stays unusable, whatever is read now. */
    lai_mau_bat_dau();
    for (int i = 0; i <= 2000; i++) {
        lai_mau_dat_tof(600U, 65535U, 65535U, 65535U);
        lai_mau_nap_diem(0.0f, 0.1f * (float)i);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);
    CHECK(lai_mau_sua_ngang_tof(0U, 80.0f, 450U) == 0.0f);

    teach_straight();
    /* A 3 cm start error shrinks while the car passes the box, either way, and
     * the loop does not ring on the steeper wall geometry. */
    for (float k = 6.4f; k < 20.0f; k += 9.2f) {
        float end = replay(3.0f, k, &worst);
        CHECK(fabsf(end) < 1.0f);
        CHECK(worst <= 3.0f);
        end = replay(-3.0f, k, &worst);
        CHECK(fabsf(end) < 1.0f);
        CHECK(worst <= 3.0f);
    }
}

/* Straight 2 m with a face straight ahead at y = 150 cm: both fronts read
 * (150 - y) cm on the approach. At the start the left diagonal reads 120 mm,
 * the right 200, the fronts 300 (something stands ahead of the start). */
static uint16_t front_range(float y)
{
    if (y < 4.0f) {
        return 300U;
    }
    float d = (150.0f - y) * 10.0f;
    return (d >= 30.0f && d <= 500.0f) ? (uint16_t)lroundf(d) : 65535U;
}

static void teach_face(void)
{
    lai_mau_bat_dau();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;
        uint16_t f = front_range(y);

        lai_mau_dat_tof(y < 4.0f ? 120U : 65535U, y < 4.0f ? 200U : 65535U, f, f);
        lai_mau_nap_diem(0.0f, y);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);
}

static void test_front_fix(void)
{
    teach_face();
    /* As taught: nothing to do. Short: the car is further along. Long: behind. */
    CHECK(lai_mau_sua_doc(LAI_MAU_TOF_TRUOC_TRAI, 120.0f, 300U) == 0.0f);
    CHECK(lai_mau_sua_doc(LAI_MAU_TOF_TRUOC_TRAI, 120.0f, 280U) > 0.0f);
    CHECK(lai_mau_sua_doc(LAI_MAU_TOF_TRUOC_PHAI, 120.0f, 320U) < 0.0f);
    /* Diagonals, far off readings, and stretches with no face ahead are not used. */
    CHECK(lai_mau_sua_doc(0U, 120.0f, 280U) == 0.0f);
    CHECK(lai_mau_sua_doc(LAI_MAU_TOF_TRUOC_TRAI, 120.0f, 400U) == 0.0f);
    CHECK(lai_mau_sua_doc(LAI_MAU_TOF_TRUOC_TRAI, 60.0f, 280U) == 0.0f);
    /* A diagonal box beside the path (teach_straight) never looks like a face. */
    teach_straight();
    CHECK(lai_mau_sua_doc(LAI_MAU_TOF_TRUOC_TRAI, 80.0f, 100U) == 0.0f);

    /* Closed loop: odometry 3 cm short or long of the truth, the face pulls it in. */
    teach_face();
    for (float e0 = -3.0f; e0 <= 3.0f; e0 += 6.0f) {
        float belief = 60.0f, truth = 60.0f + e0;
        const float buoc = 10.0f * 0.02f;           /* 10 cm/s, one front sample per 20 ms */

        while (belief < 140.0f) {
            belief += buoc;
            truth += buoc;
            float d = (150.0f - truth) * 10.0f;
            uint16_t r = (d >= 30.0f && d <= 500.0f) ? (uint16_t)lroundf(d) : 65535U;

            belief += lai_mau_sua_doc(LAI_MAU_TOF_TRUOC_TRAI, belief, r);
        }
        printf("front fix: start error %.0f cm -> %.2f cm at the face\n", (double)e0, (double)(truth - belief));
        CHECK(fabsf(truth - belief) < 0.5f);
    }
}

static void test_start_offset(void)
{
    float ngang, doc;

    lai_mau_xoa();
    {
        const uint16_t hien_thoi[4] = { 120U, 200U, 300U, 300U };
        CHECK(lai_mau_lech_cho_dat_xe(hien_thoi, &ngang, &doc) == 0U);
    }
    teach_face();
    {
        const uint16_t hien_thoi[4] = { 120U, 200U, 300U, 300U };    /* placed as taught */
        CHECK(lai_mau_lech_cho_dat_xe(hien_thoi, &ngang, &doc) == (LAI_MAU_LECH_NGANG | LAI_MAU_LECH_DOC | LAI_MAU_LECH_DOC_CHAC));
        CHECK(fabsf(ngang) < 0.05f && fabsf(doc) < 0.05f);
    }
    {
        /* Left and 2 cm forward. Lateral uses the smallest offset that fits (x sin 40),
         * as lai_mau_sua_ngang_tof does: 20 mm of range is 1.28 cm, the run fix does the rest. */
        const uint16_t hien_thoi[4] = { 100U, 220U, 280U, 280U };
        CHECK(lai_mau_lech_cho_dat_xe(hien_thoi, &ngang, &doc) == (LAI_MAU_LECH_NGANG | LAI_MAU_LECH_DOC | LAI_MAU_LECH_DOC_CHAC));
        CHECK(fabsf(ngang - 1.414f) < 0.05f && fabsf(doc - 2.0f) < 0.1f);   /* 20 mm x sin 45 (ToF chéo theo PCB) */
    }
    {
        const uint16_t hien_thoi[4] = { 133U, 65535U, 65535U, 320U }; /* right by 0.8 cm, back 2 cm, one sensor each */
        CHECK(lai_mau_lech_cho_dat_xe(hien_thoi, &ngang, &doc) == (LAI_MAU_LECH_NGANG | LAI_MAU_LECH_DOC));
        CHECK(ngang < -0.7f && ngang > -0.95f && fabsf(doc + 2.0f) < 0.1f);
    }
    {
        const uint16_t hien_thoi[4] = { 100U, 160U, 450U, 65535U };  /* diagonals disagree, front too far off */
        CHECK(lai_mau_lech_cho_dat_xe(hien_thoi, &ngang, &doc) == 0U);
    }
}

static void test_params_image(void)
{
    static float v[48];
    uint32_t n = tham_so_so_luong();
    float da_lay = 0.0f;

    CHECK(n <= 48U);                                  /* lenh_luu has room for the whole table (48 since 28/11) */
    tham_so_mac_dinh();
    CHECK(tham_so_dat("FENCE", 22.0f));
    tham_so_xuat(v);
    uint32_t crc = tham_so_crc(v, n);
    tham_so_mac_dinh();
    CHECK(tham_so_doc("FENCE", &da_lay) && da_lay == 15.0f);
    CHECK(tham_so_nhap(v, n, crc) && tham_so_doc("FENCE", &da_lay) && da_lay == 22.0f);

    /* A damaged image, another firmware's table or a wild value leave the defaults. */
    tham_so_mac_dinh();
    CHECK(!tham_so_nhap(v, n, crc + 1U));
    CHECK(!tham_so_nhap(v, n - 1U, tham_so_crc(v, n - 1U)));
    v[0] = 1e9f;
    CHECK(!tham_so_nhap(v, n, tham_so_crc(v, n)));
    CHECK(tham_so_doc("FENCE", &da_lay) && da_lay == 15.0f);

    /* The side offset really comes from the table. */
    CHECK(tham_so_dat("DET_SIDE", 20.0f));
    tham_so_mac_dinh();
}

/* Taught along x = 0, with something 15 cm to the left and 15 cm to the right
 * around y = 50, as beside a bottle and a box. */
static void test_detour(void)
{
    static lam_muot_t ra;
    diem_duong_t dong[LAI_MAU_NE_SO_DIEM];
    float nhap_lai;

    lai_mau_bat_dau();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;
        uint16_t gan = (y > 40.0f && y < 60.0f) ? 150U : 65535U;

        lai_mau_dat_tof(gan, gan, 65535U, 65535U);
        lai_mau_nap_diem(0.0f, y);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);

    /* As taught, with room on the left only or the right only. */
    CHECK(lai_mau_ben_ne(50.0f, 160U, 140U) == 1);
    CHECK(lai_mau_ben_ne(50.0f, 140U, 160U) == -1);
    /* Replay 2: lost the left object, sees nothing on the right. It reads further
     * from the left than taught, so it is right of the path: back to the left,
     * though the right looks just as open. */
    CHECK(lai_mau_ben_ne(50.0f, 550U, 150U) == 1);
    CHECK(lai_mau_ben_ne(50.0f, 150U, 550U) == -1);
    /* Nothing was taught here: a new cube, take the side with more room. */
    CHECK(lai_mau_ben_ne(120.0f, 500U, 200U) == 1);
    CHECK(lai_mau_ben_ne(120.0f, 200U, 500U) == -1);
    /* The side it has to take is too tight. */
    CHECK(lai_mau_ben_ne(120.0f, 100U, 90U) == 0);
    CHECK(lai_mau_ben_ne(50.0f, 100U, 90U) == 0);

    /* Around a cube on the path: stays clear of it, ends on the taught path. */
    for (int ben = -1; ben <= 1; ben += 2) {
        const float hx = 0.0f, hy = 100.0f;      /* near face of a cube 5 cm either side, 10 deep */

        CHECK(lai_mau_duong_ne(0.0f, 88.0f, 1.5707963f, hx, hy, ben, dong, &nhap_lai));
        CHECK(lam_muot_dung(&ra, dong, LAI_MAU_NE_SO_DIEM, 20U, 8.0f, NULL, 0));
        float thong = 1e9f;
        for (uint16_t i = 0U; i < ra.duong.n; i++) {
            float x = 0.1f * (float)ra.duong.diem[i].x_mm, y = 0.1f * (float)ra.duong.diem[i].y_mm;
            float dx = fabsf(x) - 5.0f, dy = y < 100.0f ? 100.0f - y : (y > 110.0f ? y - 110.0f : 0.0f);
            float d = hypotf(dx > 0.0f ? dx : 0.0f, dy);

            CHECK(-(float)ben * x > -0.5f);   /* heading +Y, so left is -X: never swings to the other side */
            if (d < thong) {
                thong = d;
            }
        }
        printf("detour side %d: clearance to the cube %.1f cm, %u points, rejoin %.0f cm\n", ben, (double)thong, (unsigned)ra.duong.n, (double)nhap_lai);
        CHECK(thong >= 5.0f);                    /* half the car 4.1 + a margin */
        const diem_duong_t *end = &ra.duong.diem[ra.duong.n - 1U];
        float ex, ey;
        duong_diem_tai(lai_mau_duong(), nhap_lai, &ex, &ey);
        CHECK(hypotf(0.1f * (float)end->x_mm - ex, 0.1f * (float)end->y_mm - ey) < 2.5f);
        CHECK(nhap_lai > 110.0f);
    }
    /* On a bend with the car pointing 40 deg off the path, as in the first detour
     * on the car: it must not rejoin 70 cm further on. */
    lai_mau_bat_dau();
    for (int i = 0; i <= 3000; i++) {
        float y = 0.1f * (float)i;

        lai_mau_nap_diem(15.0f * sinf(y * 0.05f), y);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);
    float s_at = duong_chieu_xe(lai_mau_duong(), 8.0f, 60.0f, 0.0f, duong_chieu_dai_cm(lai_mau_duong()), NULL);
    CHECK(lai_mau_duong_ne(4.0f, 50.0f, 1.5707963f + 0.7f, 8.0f, 60.0f, 1, dong, &nhap_lai));
    CHECK(nhap_lai - s_at >= 20.0f && nhap_lai - s_at <= 35.0f);
    teach_straight();
    /* The fence: a car swung well off the path may not detour further out. */
    CHECK(!lai_mau_duong_ne(0.0f, 88.0f, 1.5707963f, 8.0f, 100.0f, -1, dong, &nhap_lai));
    /* Heading +Y: side -1 is right, +X. From a hit 8 cm right, right goes to x = 20. */
    CHECK(lai_mau_duong_ne(0.0f, 88.0f, 1.5707963f, 8.0f, 100.0f, 1, dong, &nhap_lai));

    /* Something new ahead, or what the taught run saw at this spot too. */
    lai_mau_bat_dau();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;

        lai_mau_dat_tof(65535U, 65535U, (y > 50.0f && y < 70.0f) ? 200U : 65535U, 65535U);
        lai_mau_nap_diem(0.0f, y);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);
    CHECK(!lai_mau_vat_la_phia_truoc(LAI_MAU_TOF_TRUOC_TRAI, 60.0f, 220U));
    CHECK(lai_mau_vat_la_phia_truoc(LAI_MAU_TOF_TRUOC_PHAI, 60.0f, 220U));
    CHECK(lai_mau_vat_la_phia_truoc(LAI_MAU_TOF_TRUOC_TRAI, 60.0f, 120U));   /* much nearer than taught */
    CHECK(lai_mau_vat_la_phia_truoc(LAI_MAU_TOF_TRUOC_TRAI, 120.0f, 220U));  /* nothing taught here */
    CHECK(!lai_mau_vat_la_phia_truoc(4U, 60.0f, 220U));                    /* no such sensor (0-1 diag, 2-3 front) */
    teach_straight();

    /* Too near the end of the path to come back. */
    CHECK(!lai_mau_duong_ne(0.0f, 180.0f, 1.5707963f, 0.0f, 192.0f, 1, dong, &nhap_lai));
    CHECK(!lai_mau_duong_ne(0.0f, 88.0f, 1.5707963f, 0.0f, 100.0f, 0, dong, &nhap_lai));
}

int main(void)
{
    /* Nothing is kept before the start. */
    lai_mau_nap_diem(1.0f, 1.0f);
    CHECK(lai_mau_so_diem() == 0U && !lai_mau_dang_dung());

    /* The first point is always kept, millimetres, signs intact. */
    lai_mau_bat_dau();
    lai_mau_nap_diem(-1.25f, 3.5f);
    CHECK(lai_mau_dang_dung() && lai_mau_so_diem() == 1U);
    CHECK(lai_mau_diem()[0].x_mm == -13 && lai_mau_diem()[0].y_mm == 35);

    /* A car standing still or turning in place adds nothing. */
    for (int i = 0; i < 1000; i++) {
        lai_mau_nap_diem(-1.25f + 0.001f * (float)(i % 3), 3.5f);
    }
    CHECK(lai_mau_so_diem() == 1U);

    /* One point per 2 cm of travel. */
    for (int i = 1; i <= 2000; i++) {
        lai_mau_nap_diem(-1.25f, 3.5f + 0.01f * (float)i);
    }
    CHECK(lai_mau_so_diem() == 11U);
    CHECK(lai_mau_diem()[10].y_mm == 235);

    /* Stop freezes the table, and it can still be read. */
    lai_mau_dung();
    lai_mau_nap_diem(50.0f, 50.0f);
    CHECK(lai_mau_so_diem() == 11U && !lai_mau_dang_dung());

    /* A full table stops growing instead of overrunning. */
    lai_mau_bat_dau();
    CHECK(lai_mau_so_diem() == 0U);
    for (int i = 0; i < 2 * (int)LAI_MAU_SO_DIEM_TOI_DA; i++) {
        lai_mau_nap_diem(0.0f, 3.0f * (float)i);
    }
    CHECK(lai_mau_so_diem() == LAI_MAU_SO_DIEM_TOI_DA);

    /* ---- build ---- */
    lai_mau_xoa();
    CHECK(lai_mau_duong() == NULL);

    lai_mau_bat_dau();
    lai_mau_nap_diem(0.0f, 0.0f);
    lai_mau_nap_diem(0.0f, 3.0f);
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() != NULL && lai_mau_duong() == NULL);   /* too short */

    /* A U with +-3 mm of hand jitter: up 100 cm, a 30 cm radius half circle, down 100 cm. */
    lai_mau_bat_dau();
    for (int i = 0; i <= 2942; i++) {
        float s = 0.1f * (float)i, x, y;
        float j = 0.3f * sinf(s * 1.7f);

        if (s <= 100.0f) {
            x = j;
            y = s;
        } else if (s <= 100.0f + 94.25f) {
            float a = (s - 100.0f) / 30.0f;

            x = 30.0f - 30.0f * cosf(a);
            y = 100.0f + 30.0f * sinf(a);
        } else {
            x = 60.0f + j;
            y = 100.0f - (s - 194.25f);
        }
        lai_mau_nap_diem(x, y);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);

    const duong_t *p = lai_mau_duong();
    CHECK(p != NULL && p->buoc_mm == 20U && p->n > 100U && p->n <= lai_mau_so_diem());
    CHECK(p->diem[0].x_mm == lai_mau_diem()[0].x_mm && p->diem[0].y_mm == lai_mau_diem()[0].y_mm);
    int bad_step = 0;
    float kmax = 0.0f;
    for (uint16_t i = 1U; p != NULL && i < p->n; i++) {
        float d = hypotf((float)(p->diem[i].x_mm - p->diem[i - 1U].x_mm),
                         (float)(p->diem[i].y_mm - p->diem[i - 1U].y_mm));
        /* the tracker takes arc = index * step, a corner chord reads a bit short */
        if (fabsf(d - 20.0f) > 1.5f) {
            bad_step++;
        }
        float k = fabsf(duong_do_cong_tai(p, i));
        if (k > kmax) {
            kmax = k;
        }
    }
    CHECK(bad_step == 0);
    CHECK(kmax < 0.2f);                       /* jitter gone: no radius under 5 cm */
    CHECK(fabsf(duong_chieu_dai_cm(p) - 294.0f) < 8.0f);
    CHECK(p->toc_do_max_cms[0] > 0U && p->moc_s_mm[0] == 0U);

    /* The flash image round-trips, a damaged one is refused. */
    uint16_t n = p->n;
    static anh_lai_mau_t copy;
    copy = *lai_mau_anh();
    uint32_t crc = lai_mau_crc(&copy);
    lai_mau_xoa();
    CHECK(lai_mau_nap_flash(&copy, n, crc) && lai_mau_duong() != NULL && lai_mau_duong()->n == n);
    copy.diem[7].x_mm++;
    lai_mau_xoa();
    CHECK(!lai_mau_nap_flash(&copy, n, crc) && lai_mau_duong() == NULL);
    copy.diem[7].x_mm--;
    copy.tof[1][7]++;
    CHECK(!lai_mau_nap_flash(&copy, n, crc));
    copy.tof[1][7]--;
    CHECK(lai_mau_nap_flash(&copy, n, crc));

    /* Backing up is refused, and the good path survives the refusal. */
    lai_mau_bat_dau();
    for (int i = 0; i <= 500; i++) {
        lai_mau_nap_diem(0.0f, 0.1f * (float)i);
    }
    for (int i = 500; i >= 300; i--) {
        lai_mau_nap_diem(0.0f, 0.1f * (float)i);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() != NULL);
    CHECK(lai_mau_duong() != NULL && lai_mau_duong()->n == n);

    /* A pivot on the spot does not count as backing up. */
    lai_mau_bat_dau();
    for (int i = 0; i <= 500; i++) {
        lai_mau_nap_diem(0.0f, 0.1f * (float)i);
    }
    for (int i = 0; i <= 500; i++) {
        lai_mau_nap_diem(0.1f * (float)i, 50.0f);
    }
    lai_mau_dung();
    CHECK(lai_mau_dung_duong() == NULL);

    test_params_image();
    test_tof_fix();
    test_front_fix();
    test_start_offset();
    test_detour();

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
