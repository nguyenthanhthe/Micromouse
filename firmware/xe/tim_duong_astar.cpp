/******************************************************************************
 * tim_duong_astar.cpp - TÌM ĐƯỜNG A* TRÊN CHIP (C++17)
 * Dùng khi xe bị chặn ngoài dự tính: lưới 100 x 70 ô, mỗi ô 2 cm, tìm đường ngắn nhất tới đích.
 * Không cấp phát động (không new/malloc): toàn bộ lưới là mảng tĩnh ~36 KB.
 * Gộp từ các file gốc: navigation/a_star_grid.hpp, a_star_grid.cpp, nav_bridge.cpp
 ******************************************************************************/

#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "cau_hinh.h"   /* VN_DAN_CM, VN_DAN_GOC_TOI_DA_RAD */


/* ===================================================================== */
/* Giao diện C cho phần còn lại của firmware  (file gốc: navigation/nav_bridge.h) */
/* ===================================================================== */

/* Cầu nối C sang bộ tìm đường A* viết bằng C++17 (ranh giới extern "C" của bản build
 * trộn C/C++). Ứng dụng chỉ gọi từ vòng lặp chính - không bao giờ từ ngắt điều khiển 1
 * kHz. Hệ toạ độ: cm của SÂN, x 0..180, y 0..120. Đổi từ hệ toạ độ xuất phát: sân =
 * xuất phát + g_goc_duong_tren_san (0.1f * mm). */
#ifndef CAU_NOI_ASTAR_H
#define CAU_NOI_ASTAR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DD_SAN_RONG_CM   180.0f
#define DD_SAN_CAO_CM   120.0f
#define DD_NOI_RONG_CM   4.0f       /* lề nửa bề rộng xe quanh vật cản */
#define DD_NUA_KHOI_CM 5.0f       /* các khối cố định cỡ 10 x 10 cm */
#define DD_DANH_DAU_TOF_CM  7.0f       /* hình tròn đánh dấu cho một điểm ToF lạ */
#define DD_DICH_TRONG_Y_CM 10.0f  /* một hàng trống phía trên mép nam đã nới rộng (DD_LE_BIEN_CM + 2) */
#define DD_LE_BIEN_CM   8.0f       /* 29/11: tâm xe cách biên sân và ô giữa chữ U: nửa thân 4,6 + băng dính 1,7 + 1,7
                                    * (4 cm cũ cho đường vòng chạy dọc y = 114, thân xe đè lên vạch biên trên) */
#define DD_SO_DIEM_TOI_DA       128        /* == astar::kSoDiemToiDa (kiểm tra trong phần cầu nối) */

typedef struct {
    uint8_t n;
    float   x_cm[DD_SO_DIEM_TOI_DA];
    float   y_cm[DD_SO_DIEM_TOI_DA];
} ds_diem_den_t;

/* Xoá bản đồ chiếm chỗ: viền sân và phần giữa chữ U (nới rộng DD_NOI_RONG_CM), rồi vẽ
 * lại 17 khối cố định đã công bố. Gọi ở mỗi lần bat_dau_chay mới; các điểm ToF đánh
 * dấu thêm sẽ cộng dồn lên cho tới lần xoá sau. */
void luoi_dat_lai(void);

/* Chặn một vật vuông (khối cố định), phần nới rộng cộng ở đây. */
void luoi_chan_khoi_cm(float tam_x_cm, float tam_y_cm);

/* Đánh dấu vật cản động từ một điểm ToF không giải thích được (hình tròn, phần nới
 * rộng đã tính sẵn trong DD_DANH_DAU_TOF_CM). */
void luoi_danh_dau_tof_cm(float cham_x_cm, float cham_y_cm);

/* A* từ điểm đầu tới đích (cm của sân). Thành công thì ra nhận đường gấp khúc đã kéo
 * thẳng (đúng điểm đầu, tâm các ô góc, đúng điểm đích). false = không có đường hoặc
 * vượt một ngân sách nào đó - bên gọi giữ cách xử lý cũ (phục hồi). Điểm đầu hoặc đích
 * nằm dưới hàng trống đầu tiên được nối vào đường qua điểm ở DD_DICH_TRONG_Y_CM cùng
 * x. Chỉ gọi từ vòng lặp chính. */
bool luoi_tim_duong_cm(float dau_x_cm, float dau_y_cm, float dich_x_cm, float dich_y_cm,
                      ds_diem_den_t *ra);

/* RAM mà bộ tìm đường dùng (bản đồ chiếm chỗ + vùng nháp), để báo trong $STAT. */
uint16_t luoi_so_byte_ram(void);

/* Chặn một khối vuông 10 cm với lề nới noi_cm (tâm xe phải cách mặt khối chừng này). */
void luoi_chan_khoi_noi_cm(float tam_x_cm, float tam_y_cm, float noi_cm);
void luoi_bo_goc(bool bat);
void cong_lan_cam_vt(bool cam);
void cong_lan_vt_tam(bool cam);

/* A* tới từng đích trong danh sách, giữ đường ngắn nhất. false: không đích nào tới được. */
bool luoi_tim_duong_nhieu_dich_cm(float dau_x_cm, float dau_y_cm, const float *dich_x_cm, const float *dich_y_cm,
                                  uint8_t so_dich, ds_diem_den_t *ra);
bool luoi_tim_duong_theo_huong_cm(float dau_x_cm, float dau_y_cm, float huong_rad, const float *dich_x_cm,
                                  const float *dich_y_cm, uint8_t so_dich, ds_diem_den_t *ra);
bool cong_lan_tao(float x_cm, float y_cm, float huong_rad, ds_diem_den_t *ra);
float cong_do_dai_cm(const ds_diem_den_t *d);

#ifdef __cplusplus
}
#endif

#endif /* CAU_NOI_ASTAR_H */

/* ===================================================================== */
/* Lớp lưới A* (khai báo)  (file gốc: navigation/a_star_grid.hpp) */
/* ===================================================================== */

/* Bộ tìm đường A* động trên lưới - C++17, không heap, không RTTI, không exception,
 * không hàm ảo. Lưới: cả sân 180 x 120 cm cộng viền 10 cm, mỗi ô 2 cm (100 x 70 = 7000
 * ô). Mọi trạng thái tìm kiếm nằm trong một union tĩnh Scratch (~35 KB, mẫu học từ
 * planner.h của justmangoou/micromouse: mảng chi phí A* và các bộ đệm hậu xử lý không
 * bao giờ cần cùng lúc). Danh sách mở là hàng đợi xô Dial: chi phí cạnh là 10 (thẳng)
 * / 14 (chéo) và heuristic tám hướng giữ mọi giá trị f trong cửa sổ 64 xô quanh con
 * trỏ quét, nên hàng đợi không cần heap và không bao giờ tràn - khác với cách dùng
 * heap nhị phân rồi bỏ bớt của bản tham khảo, việc tìm kiếm ở đây luôn đầy đủ.
 * Luồng/ngắt: tim_duong() chỉ gọi từ vòng lặp chính (máy trạng thái gọi khi xe đang
 * đứng trước vật cản). Không bao giờ gọi từ nhịp điều khiển 1 kHz. */
#ifndef TIM_DUONG_ASTAR_HPP
#define TIM_DUONG_ASTAR_HPP
namespace astar {

constexpr int   kLuoiNX    = 100;      /* x = -10 .. 190 cm */
constexpr int   kLuoiNY    = 70;       /* y = -10 .. 130 cm */
constexpr int   kSoO     = kLuoiNX * kLuoiNY;
constexpr float kOCm    = 2.0f;
constexpr float kX0Cm      = -10.0f;   /* hệ toạ độ sân: 0 .. 180 cm */
constexpr float kY0Cm      = -10.0f;   /* hệ toạ độ sân: 0 .. 120 cm */
constexpr float kSanRongCm  = 180.0f;
constexpr float kSanCaoCm  = 120.0f;
constexpr int   kSoDiemToiDa = 128;   /* đường gấp khúc trả ra, gồm cả hai điểm đầu cuối */

struct DsDiemDen {
    uint8_t n;
    float   x_cm[kSoDiemToiDa];
    float   y_cm[kSoDiemToiDa];
};

class BoTimDuong {
public:
    BoTimDuong() = default;

    /* Xoá bản đồ chiếm chỗ và chặn mọi thứ nằm ngoài hình chữ nhật sân (không nới rộng:
     * bên gọi tự cộng lề). */
    void dat_lai(void);

    /* Chặn mọi ô có tâm nằm trong hình chữ nhật song song trục (tâm cx/cy, nửa kích
     * thước). */
    void chanHinhChuNhatCm(float cx, float cy, float nua_rong_cm, float nua_cao_cm);
    /* 01/12 10:55: chặn ô có tâm cách hộp vuông (tâm cx, cy, nửa cạnh nua_cm) không quá noi_cm (nới bo góc). */
    void chanHopBoGocCm(float cx, float cy, float nua_cm, float noi_cm);

    /* Chặn mọi ô có tâm nằm cách (cx, cy) không quá ban_kinh_cm. */
    void chanHinhTronCm(float cx, float cy, float ban_kinh_cm);

    /* Chặn một dải ô có tâm cách mép sân không quá noi_rong_cm - đó là lề nửa bề rộng xe. */
    void chanVienSanCm(float noi_rong_cm);

    /* A* từ (sx, sy) tới (gx, gy), cm, hệ toạ độ sân. Thành công thì ra nhận đường gấp
     * khúc đã kéo thẳng: đúng điểm đầu, tâm các ô góc, đúng điểm đích. Có giới hạn: ngân
     * sách mở rộng, ngân sách nhìn thẳng và số điểm tối đa, vượt cái nào cũng báo thất bại
     * chứ không lặp mãi. */
    bool tim_duong(float dau_x_cm, float dau_y_cm, float dich_x_cm, float dich_y_cm, DsDiemDen &ra);

    /* Chỉ đọc trạng thái chiếm chỗ của một ô (test trên máy tính, telemetry). */
    bool oBiChanCongKhai(int ix, int iy) const { return bi_chan(ix, iy); }
    /* Đoạn thẳng (cm của sân) không qua ô bị chặn nào (30/11: đoạn đầu theo hướng xe). */
    bool doanTrongCm(float x0, float y0, float x1, float y1) const { int ns = 600; return nhinThangCm(x0, y0, x1, y1, ns); }
    void luuChiem(uint8_t *dst) const { std::memcpy(dst, chiem_, sizeof(chiem_)); }
    void khoiPhucChiem(const uint8_t *src) { std::memcpy(chiem_, src, sizeof(chiem_)); }
    static constexpr int kSoByteChiem = (kSoO + 7) / 8;

private:
    struct TimKiem {
        uint16_t g[kSoO];      /* chi phí tới giờ, 0xFFFF = chưa thăm */
        uint16_t lien_ket[kSoO];    /* liên kết hàng đợi xô, 0xFFFF = không có */
        uint8_t  trang_thai[kSoO];  /* 0 mới, 1 đang mở, 2 đã đóng */
        uint16_t dau_xo[64];      /* các xô Dial, f & 63 */
    };

    /* Bộ đệm tìm kiếm phải nằm trong ngân sách RAM ~36 KB đã thống nhất cho bộ tìm đường
     * (không cấp phát động). Bước trích đường dùng lại s.lien_ket[] khi danh sách mở đã
     * xong, nên Search::g[] không bao giờ bị ghi đè. */
    static_assert(sizeof(TimKiem) <= 36u * 1024u,
                  "A* search state exceeds the 36 KB RAM budget");
    static_assert(kSoO >= kLuoiNX + kLuoiNY,
                  "nxt[] must hold the worst-case extracted cell path");

    bool bi_chan(int ix, int iy) const;
    void datBiChan(int ix, int iy);
    int  chiSoO(int ix, int iy) const { return iy * kLuoiNX + ix; }
    bool nhinThang(int ax, int ay, int bx, int by, int &ngan_sach);
    bool nhinThangCm(float x0, float y0, float x1, float y1, int &ngan_sach) const;
    float khoangTrongCm(float x, float y) const;
    void dayGiuaLan(DsDiemDen &ra) const;

    uint8_t  chiem_[(kSoO + 7) / 8];     /* bản đồ chiếm chỗ lưu lâu dài, 875 B */
    TimKiem   nhap_;
};

}  // namespace astar

#endif /* TIM_DUONG_ASTAR_HPP */

/* ===================================================================== */
/* Lớp lưới A* (cài đặt)  (file gốc: navigation/a_star_grid.cpp) */
/* ===================================================================== */

/* Bộ tìm đường A* động trên lưới - phần cài đặt. Kỷ luật tìm kiếm (ràng buộc firmware
 * số 3): chỗ nào cũng có giới hạn. Vòng mở rộng A* bị chặn trên, ngân sách nhìn thẳng
 * khi kéo thẳng đường bị chặn trên, và vượt giới hạn nào cũng báo thất bại chứ không
 * lặp - bên gọi khi đó quay về trạng thái phục hồi, đúng như lúc chưa có bộ tìm đường. */
extern "C" void chip_watchdog_cho_an(void);
static inline void chip_watchdog_cho_an_astar(void) { chip_watchdog_cho_an(); }

namespace astar {
namespace {

constexpr uint16_t kRong        = 0xFFFFu;
constexpr uint16_t kGChuaTham = 0xFFFFu;
constexpr uint8_t  kDangMo       = 1u;
constexpr uint8_t  kDaDong     = 2u;

constexpr int kChiPhiThang = 10;    /* 2 cm, theo đơn vị cố định "phần mười ô" */
constexpr int kChiPhiCheo = 14;
constexpr int kSoXo  = 64;    /* cửa sổ Dial, luỹ thừa của 2 */
constexpr int kMatNaXo   = kSoXo - 1;
/* f tăng tối đa sau một lần mở rộng: tính nhất quán của h giới hạn mức tăng heuristic
 * bằng chi phí cạnh, nên một bước chéo đi thẳng ra xa đích tăng 2 x 14. Chỉ là giới
 * hạn phòng thủ - vi phạm nghĩa là trạng thái đã hỏng. */
constexpr int kFTangToiDa = 2 * kChiPhiCheo;
/* Trần quét: g <= 14 * (NX + NY) và h cũng vậy, nên f luôn dưới hai lần số đó. Mỗi xô
 * rỗng chỉ tốn một phép so sánh. */
constexpr int kFToiDa        = 2 * kChiPhiCheo * (kLuoiNX + kLuoiNY);
constexpr int kNganSachMoRong = 20000;   /* số lần mở rộng mỗi lần tìm, ~3 lần số nút */
constexpr int kNganSachNhinThang     = 60000;  /* số mẫu ô mỗi lần tìm */
constexpr int kTranTrichDuong    = kLuoiNX + kLuoiNY;
constexpr float kBuocNhinThangCm   = 0.5f;   /* luật bước tối thiểu: >= 0,1 cm */

int kep_nguyen(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Heuristic tám hướng trong không gian chi phí 10/14. Nhất quán với lưới 8 hướng đều
 * nhau, nên ô đã đóng không bao giờ mở lại và việc quét Dial luôn đơn điệu. */
int heuristicTamHuong(int ix, int iy, int gx, int gy)
{
    int dx = ix > gx ? ix - gx : gx - ix;
    int dy = iy > gy ? iy - gy : gy - iy;
    int mn = dx < dy ? dx : dy;
    return kChiPhiThang * (dx + dy) - (2 * kChiPhiThang - kChiPhiCheo) * mn;
}

}  // namespace

void BoTimDuong::dat_lai(void)
{
    std::memset(chiem_, 0, sizeof(chiem_));

    /* Mọi thứ ngoài hình chữ nhật sân: các tâm ô có x < 0 hoặc x > 180 hoặc y < 0 hoặc y >
     * 120 (cm). */
    for (int iy = 0; iy < kLuoiNY; iy++) {
        for (int ix = 0; ix < kLuoiNX; ix++) {
            float x = kX0Cm + kOCm * (float)ix;
            float y = kY0Cm + kOCm * (float)iy;
            if (x < 0.0f || x > kSanRongCm || y < 0.0f || y > kSanCaoCm) {
                datBiChan(ix, iy);
            }
        }
    }
}

void BoTimDuong::datBiChan(int ix, int iy)
{
    if (ix < 0 || ix >= kLuoiNX || iy < 0 || iy >= kLuoiNY) {
        return;
    }
    int i = chiSoO(ix, iy);
    chiem_[i >> 3] |= (uint8_t)(1u << (i & 7));
}

bool BoTimDuong::bi_chan(int ix, int iy) const
{
    if (ix < 0 || ix >= kLuoiNX || iy < 0 || iy >= kLuoiNY) {
        return true;                         /* ngoài lưới coi như tường */
    }
    int i = chiSoO(ix, iy);
    return (chiem_[i >> 3] & (uint8_t)(1u << (i & 7))) != 0u;
}

void BoTimDuong::chanHopBoGocCm(float cx, float cy, float nua_cm, float noi_cm)
{
    if (!(nua_cm >= 0.0f) || !(noi_cm >= 0.0f)) {
        return;
    }
    const float r = nua_cm + noi_cm;
    int x0 = kep_nguyen((int)(((cx - r) - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int x1 = kep_nguyen((int)(((cx + r) - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int y0 = kep_nguyen((int)(((cy - r) - kY0Cm) / kOCm), 0, kLuoiNY - 1);
    int y1 = kep_nguyen((int)(((cy + r) - kY0Cm) / kOCm), 0, kLuoiNY - 1);
    for (int iy = y0; iy <= y1; iy++) {
        for (int ix = x0; ix <= x1; ix++) {
            float dx = std::fabs(kX0Cm + kOCm * (float)ix - cx) - nua_cm;
            float dy = std::fabs(kY0Cm + kOCm * (float)iy - cy) - nua_cm;
            dx = dx > 0.0f ? dx : 0.0f;
            dy = dy > 0.0f ? dy : 0.0f;
            if (dx * dx + dy * dy <= noi_cm * noi_cm) {
                datBiChan(ix, iy);
            }
        }
    }
}

void BoTimDuong::chanHinhChuNhatCm(float cx, float cy, float nua_rong_cm, float nua_cao_cm)
{
    if (!(nua_rong_cm >= 0.0f) || !(nua_cao_cm >= 0.0f)) {
        return;
    }
    int x0 = kep_nguyen((int)(((cx - nua_rong_cm) - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int x1 = kep_nguyen((int)(((cx + nua_rong_cm) - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int y0 = kep_nguyen((int)(((cy - nua_cao_cm) - kY0Cm) / kOCm), 0, kLuoiNY - 1);
    int y1 = kep_nguyen((int)(((cy + nua_cao_cm) - kY0Cm) / kOCm), 0, kLuoiNY - 1);
    for (int iy = y0; iy <= y1; iy++) {
        for (int ix = x0; ix <= x1; ix++) {
            float x = kX0Cm + kOCm * (float)ix;
            float y = kY0Cm + kOCm * (float)iy;
            if (x >= cx - nua_rong_cm && x <= cx + nua_rong_cm &&
                y >= cy - nua_cao_cm && y <= cy + nua_cao_cm) {
                datBiChan(ix, iy);
            }
        }
    }
}

void BoTimDuong::chanHinhTronCm(float cx, float cy, float ban_kinh_cm)
{
    if (!(ban_kinh_cm >= 0.0f)) {
        return;
    }
    int x0 = kep_nguyen((int)(((cx - ban_kinh_cm) - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int x1 = kep_nguyen((int)(((cx + ban_kinh_cm) - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int y0 = kep_nguyen((int)(((cy - ban_kinh_cm) - kY0Cm) / kOCm), 0, kLuoiNY - 1);
    int y1 = kep_nguyen((int)(((cy + ban_kinh_cm) - kY0Cm) / kOCm), 0, kLuoiNY - 1);
    float r2 = ban_kinh_cm * ban_kinh_cm;
    for (int iy = y0; iy <= y1; iy++) {
        for (int ix = x0; ix <= x1; ix++) {
            float dx = kX0Cm + kOCm * (float)ix - cx;
            float dy = kY0Cm + kOCm * (float)iy - cy;
            if (dx * dx + dy * dy <= r2) {
                datBiChan(ix, iy);
            }
        }
    }
}

void BoTimDuong::chanVienSanCm(float noi_rong_cm)
{
    /* Một dải dày noi_rong_cm nằm ngay bên trong mỗi mép sân. Các ô ngoài sân đã bị
     * dat_lai() chặn rồi, nên ở đây chỉ thêm dải bên trong. */
    const float t = noi_rong_cm;
    const float hw = kSanRongCm * 0.5f;   /* 90 cm: phủ x = 0 .. 180 */
    const float hh = kSanCaoCm * 0.5f;   /* 60 cm: phủ y = 0 .. 120 */

    chanHinhChuNhatCm(hw, 0.0f, hw, t);                /* mép nam, y = 0 */
    chanHinhChuNhatCm(hw, kSanCaoCm, hw, t);           /* mép bắc, y = 120 */
    chanHinhChuNhatCm(0.0f, hh, t, hh);                /* mép tây, x = 0 */
    chanHinhChuNhatCm(kSanRongCm, hh, t, hh);           /* mép đông, x = 180 */
}

/* Đi dọc đoạn thẳng mỗi kBuocNhinThangCm và loại bỏ nếu có mẫu nào rơi vào ô bị chặn.
 * Bản đồ đã được nới rộng theo lề xe của bên gọi, lề này lớn hơn sai số nửa ô do lấy
 * mẫu điểm. Ngân sách: số mẫu dùng chung cho cả lần tìm. */
bool BoTimDuong::nhinThang(int ax, int ay, int bx, int by, int &ngan_sach)
{
    float x0 = kX0Cm + kOCm * (float)ax;
    float y0 = kY0Cm + kOCm * (float)ay;
    float x1 = kX0Cm + kOCm * (float)bx;
    float y1 = kY0Cm + kOCm * (float)by;
    float dx = x1 - x0, dy = y1 - y0;
    float kc = sqrtf(dx * dx + dy * dy);
    int n = (int)(kc / kBuocNhinThangCm) + 1;
    if (n > 800) {
        n = 800;                             /* đoạn dài nhất có thể ~ 200 cm */
    }
    float buoc_x = kc > 0.0f ? dx / kc * kBuocNhinThangCm : 0.0f;
    float buoc_y = kc > 0.0f ? dy / kc * kBuocNhinThangCm : 0.0f;
    float x = x0, y = y0;
    for (int k = 0; k <= n; k++) {
        if (ngan_sach <= 0) {
            return false;
        }
        ngan_sach--;
        int ix = (int)((x - kX0Cm) / kOCm);
        int iy = (int)((y - kY0Cm) / kOCm);
        if (bi_chan(ix, iy)) {
            return false;
        }
        x += buoc_x;
        y += buoc_y;
    }
    return true;
}

bool BoTimDuong::tim_duong(float dau_x_cm, float dau_y_cm, float dich_x_cm, float dich_y_cm, DsDiemDen &ra)
{
    if (!(dau_x_cm == dau_x_cm) || !(dau_y_cm == dau_y_cm) || !(dich_x_cm == dich_x_cm) || !(dich_y_cm == dich_y_cm)) {
        return false;                        /* đầu vào NaN: không tìm */
    }

    int sx = kep_nguyen((int)((dau_x_cm - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int sy = kep_nguyen((int)((dau_y_cm - kY0Cm) / kOCm), 0, kLuoiNY - 1);
    int gx = kep_nguyen((int)((dich_x_cm - kX0Cm) / kOCm), 0, kLuoiNX - 1);
    int gy = kep_nguyen((int)((dich_y_cm - kY0Cm) / kOCm), 0, kLuoiNY - 1);

    /* 29/11: xe đứng trong lề xe (vùng nới rộng) quanh khối / ô giữa chữ U thì 3x3 ô bên dưới vẫn bị bọc
     * kín và A* không ra đường (xe thật: "no route" liên tục ở khe hẹp; mô phỏng: góc chữ U, xe đâm vào
     * khối ngẫu nhiên). Xe đang đứng đó thật, chỉ lề xe bọc nó: mở một lối rộng 3 ô, thẳng từ ô xe tới ô
     * trống gần nhất (tối đa kThoatO ô). */
    if (bi_chan(sx, sy)) {
        const int kThoatO = 6;               /* 12 cm */
        int bx = -1, by = -1, bd = 1 << 30;
        for (int dy = -kThoatO; dy <= kThoatO; dy++) {
            for (int dx = -kThoatO; dx <= kThoatO; dx++) {
                int d = dx * dx + dy * dy;
                if (d > 0 && d < bd && !bi_chan(sx + dx, sy + dy)) {
                    bd = d;
                    bx = sx + dx;
                    by = sy + dy;
                }
            }
        }
        /* Nếu ô trống ở ngay lân cận 3x3 (bd <= 2) thì bước giải phóng 3x3 bên dưới đã nối tới nó rồi. */
        if (bx >= 0 && bd > 2) {
            int n = std::abs(bx - sx) > std::abs(by - sy) ? std::abs(bx - sx) : std::abs(by - sy);
            for (int k = 0; k <= n; k++) {
                int cx = sx + ((bx - sx) * k * 2 + (bx > sx ? n : -n)) / (2 * n);
                int cy = sy + ((by - sy) * k * 2 + (by > sy ? n : -n)) / (2 * n);
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        int i = chiSoO(kep_nguyen(cx + dx, 0, kLuoiNX - 1), kep_nguyen(cy + dy, 0, kLuoiNY - 1));
                        chiem_[i >> 3] &= (uint8_t)~(1u << (i & 7));
                    }
                }
            }
        }
    }
    /* Xe đang đứng trên ô xuất phát và vạch đích chắc chắn là sàn trống: giải phóng 3x3 ô
     * quanh cả hai, bất kể ToF đã đánh dấu gì. */
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            int i = chiSoO(kep_nguyen(sx + dx, 0, kLuoiNX - 1), kep_nguyen(sy + dy, 0, kLuoiNY - 1));
            chiem_[i >> 3] &= (uint8_t)~(1u << (i & 7));
            i = chiSoO(kep_nguyen(gx + dx, 0, kLuoiNX - 1), kep_nguyen(gy + dy, 0, kLuoiNY - 1));
            chiem_[i >> 3] &= (uint8_t)~(1u << (i & 7));
        }
    }

    TimKiem &s = nhap_;
    std::memset(s.trang_thai, 0, sizeof(s.trang_thai));
    std::memset(s.g, 0xFF, sizeof(s.g));
    std::memset(s.dau_xo, 0xFF, sizeof(s.dau_xo));
    std::memset(s.lien_ket, 0xFF, sizeof(s.lien_ket));

    const int bat_dau = chiSoO(sx, sy);
    const int dich = chiSoO(gx, gy);

    /* Độ dời tới ô kề, thứ tự cố định: B, ĐB, Đ, ĐN, N, TN, T, TB. kChiPhi[k] là chi phí
     * bước từ hien_tai sang ô kề k. */
    static const int kLech[8][2] = {
        { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 },
    };
    static const int kChiPhi[8] = {
        kChiPhiThang, kChiPhiCheo, kChiPhiThang, kChiPhiCheo,
        kChiPhiThang, kChiPhiCheo, kChiPhiThang, kChiPhiCheo,
    };

    s.g[bat_dau] = 0u;
    s.trang_thai[bat_dau] = kDangMo;
    const int f0 = heuristicTamHuong(sx, sy, gx, gy);
    s.lien_ket[bat_dau] = s.dau_xo[f0 & kMatNaXo];
    s.dau_xo[f0 & kMatNaXo] = (uint16_t)bat_dau;

    /* Quy tắc hàng đợi xô: mỗi nút chỉ được nối vào đúng một lần, khi được phát hiện lần
     * đầu (mới -> đang mở). Nếu sau đó tìm được g tốt hơn thì chỉ ghi đè s.g tại chỗ -
     * liên kết không bao giờ viết lại, nên không chuỗi nào bị hỏng và mỗi nút được lấy ra
     * đúng một lần. Một nút có thể được lấy ra "muộn" (sau khi phần việc f nhỏ hơn đã bị
     * bỏ qua); đánh đổi một chút kém tối ưu hiếm gặp, có giới hạn, lấy sự an toàn về cấu
     * trúc. */
    bool tim_thay = false;
    int ngan_sach = kNganSachMoRong;
    for (int f = f0; f <= kFToiDa && !tim_thay; f++) {
        uint16_t &du_dia = s.dau_xo[f & kMatNaXo];
        while (du_dia != kRong) {
            int hien_tai = du_dia;
            du_dia = s.lien_ket[hien_tai];              /* đã dùng: lấy ra hẳn */
            if (s.trang_thai[hien_tai] == kDaDong) {
                continue;                    /* phòng thủ: không bao giờ lấy ra lần hai */
            }
            s.trang_thai[hien_tai] = kDaDong;
            if (hien_tai == dich) {
                tim_thay = true;
                break;
            }
            if (--ngan_sach < 0) {
                return false;                /* bản đồ quái lạ: thất bại có giới hạn */
            }
            if ((ngan_sach & 1023) == 0) {
                chip_watchdog_cho_an_astar();   /* 28/11: một lần tìm dài không được để watchdog 200 ms reset */
            }
            const int cx = hien_tai % kLuoiNX, cy = hien_tai / kLuoiNX;
            for (int k = 0; k < 8; k++) {
                const int nx = cx + kLech[k][0], ny = cy + kLech[k][1];
                if (bi_chan(nx, ny)) {
                    continue;
                }
                const int n = chiSoO(nx, ny);
                if (s.trang_thai[n] == kDaDong) {
                    continue;                /* đã lấy ra một lần: chốt */
                }
                const uint32_t ng = (uint32_t)s.g[hien_tai] + (uint32_t)kChiPhi[k];
                if (s.trang_thai[n] == kDangMo) {
                    if (ng < (uint32_t)s.g[n]) {
                        s.g[n] = (uint16_t)ng;   /* cải thiện tại chỗ, không nối lại */
                    }
                    continue;
                }
                s.g[n] = (uint16_t)ng;
                s.trang_thai[n] = kDangMo;
                int nf = (int)ng + heuristicTamHuong(nx, ny, gx, gy);
                if (nf < f) {
                    nf = f;                  /* tránh tràn vòng 64 xô khi nút cha từng giảm g tại chỗ */
                }
                if (nf > f + kFTangToiDa) {
                    return false;            /* phòng thủ: trạng thái hỏng */
                }
                uint16_t &xo = s.dau_xo[nf & kMatNaXo];
                s.lien_ket[n] = xo;
                xo = (uint16_t)n;
            }
        }
    }
    if (!tim_thay) {
        return false;
    }

    /* Trích đường bằng cách đi xuống dốc theo g: không cần mảng cha. cac_o[0] = đích ..
     * cac_o[so_o-1] = điểm đầu. ponytail: dùng lại s.lien_ket[] (liên kết xô đã vô dụng
     * sau khi tìm xong) nên s.g[] còn nguyên mà không có hành vi không xác định. */
    uint16_t *cac_o = s.lien_ket;
    int so_o = 0;
    int hien_tai = dich;
    while (hien_tai != bat_dau) {
        if (so_o >= kTranTrichDuong) {
            return false;
        }
        cac_o[so_o++] = (uint16_t)hien_tai;
        const int cx = hien_tai % kLuoiNX, cy = hien_tai / kLuoiNX;
        int tiep = -1;
        for (int k = 0; k < 8 && tiep < 0; k++) {
            const int nx = cx + kLech[k][0], ny = cy + kLech[k][1];
            if (nx < 0 || nx >= kLuoiNX || ny < 0 || ny >= kLuoiNY) {
                continue;
            }
            const int n = chiSoO(nx, ny);
            if (s.g[n] == kGChuaTham) {
                continue;
            }
            const int phia_sau = k < 4 ? k + 4 : k - 4;   /* bước từ n sang hien_tai */
            if ((int)s.g[hien_tai] - (int)s.g[n] == kChiPhi[phia_sau]) {
                tiep = n;
            }
        }
        if (tiep < 0) {
            return false;                    /* g hỏng: báo thất bại, không đi lang thang */
        }
        hien_tai = tiep;
    }
    cac_o[so_o++] = (uint16_t)bat_dau;

    /* Kéo thẳng đường kiểu tham lam từ ô xuất phát về phía đích: chọn ô xa nhất mà đoạn
     * thẳng còn thông, đi tới đó, lặp lại. */
    int ngan_sach_nhin_thang = kNganSachNhinThang;
    ra.n = 0;
    ra.x_cm[0] = dau_x_cm;
    ra.y_cm[0] = dau_y_cm;
    ra.n = 1;
    int i = so_o - 1;                     /* ô xuất phát */
    while (i > 0) {
        int j = 0;
        while (j < i - 1 &&
               !nhinThang(cac_o[i] % kLuoiNX, cac_o[i] / kLuoiNX,
                            cac_o[j] % kLuoiNX, cac_o[j] / kLuoiNX, ngan_sach_nhin_thang)) {
            j++;                             /* còn gần i hơn: tìm tiếp */
        }
        if (j == 0) {
            break;                           /* ô đầu nhìn thấy thẳng ô đích: không cần điểm góc */
        }
        if (ra.n >= kSoDiemToiDa - 1) {
            return false;                    /* giới hạn số điểm đường: thất bại có giới hạn */
        }
        ra.x_cm[ra.n] = kX0Cm + kOCm * (float)(cac_o[j] % kLuoiNX);
        ra.y_cm[ra.n] = kY0Cm + kOCm * (float)(cac_o[j] / kLuoiNX);
        ra.n++;
        i = j;
    }
    ra.x_cm[ra.n] = dich_x_cm;
    ra.y_cm[ra.n] = dich_y_cm;
    ra.n++;
    dayGiuaLan(ra);
    return true;
}

/* 29/11: đoạn thẳng giữa hai điểm (cm) có thông không, mỗi 1 cm một mẫu (dùng cho dayGiuaLan). */
bool BoTimDuong::nhinThangCm(float x0, float y0, float x1, float y1, int &ngan_sach) const
{
    float dx = x1 - x0, dy = y1 - y0;
    float kc = std::sqrt(dx * dx + dy * dy);
    int n = (int)(kc / 1.0f) + 1;            /* mỗi 1 cm (ô lưới 2 cm) */
    for (int k = 0; k <= n; k++) {
        if (--ngan_sach <= 0) {
            return false;
        }
        float t = (float)k / (float)n;
        float x = x0 + dx * t, y = y0 + dy * t;
        if (bi_chan((int)((x - kX0Cm) / kOCm), (int)((y - kY0Cm) / kOCm))) {
            return false;
        }
    }
    return true;
}

/* Khoảng cách (cm) từ điểm tới ô bị chặn gần nhất, tối đa 10 cm. */
float BoTimDuong::khoangTrongCm(float x, float y) const
{
    const int cx = (int)((x - kX0Cm) / kOCm), cy = (int)((y - kY0Cm) / kOCm);
    int tot = 26;
    for (int dy = -5; dy <= 5; dy++) {
        for (int dx = -5; dx <= 5; dx++) {
            int d = dx * dx + dy * dy;
            if (d < tot && bi_chan(cx + dx, cy + dy)) {
                tot = d;
            }
        }
    }
    return kOCm * std::sqrt((float)tot);
}

/* 29/11: dời mỗi góc (trong +-6 cm) tới chỗ xa vùng cấm nhất, trừ phần đường dài thêm: đường kéo căng ôm sát mép
 * vùng cấm (xe thật quẹo góc 90 độ sát khối (145, 45) dù làn bên phải còn rộng). Góc dạt ra giữa làn thì vòng làm
 * tròn rộng hơn mà vẫn xa khối. */
void BoTimDuong::dayGiuaLan(DsDiemDen &ra) const
{
    int ngan_sach = 60000;
    for (int vong = 0; vong < 2; vong++) {
        for (int k = 1; k + 1 < (int)ra.n; k++) {
            chip_watchdog_cho_an_astar();    /* tránh watchdog 200 ms khi đường có nhiều góc */
            const float ax = ra.x_cm[k - 1], ay = ra.y_cm[k - 1], cx = ra.x_cm[k + 1], cy = ra.y_cm[k + 1];
            const float bx = ra.x_cm[k], by = ra.y_cm[k];
            const float dai0 = std::sqrt((bx - ax) * (bx - ax) + (by - ay) * (by - ay)) +
                               std::sqrt((cx - bx) * (cx - bx) + (cy - by) * (cy - by));
            float tot = khoangTrongCm(bx, by), tx = bx, ty = by;
            for (int dy = -3; dy <= 3; dy++) {
                for (int dx = -3; dx <= 3; dx++) {
                    const float nx = bx + kOCm * (float)dx, ny = by + kOCm * (float)dy;
                    const float dai = std::sqrt((nx - ax) * (nx - ax) + (ny - ay) * (ny - ay)) +
                                      std::sqrt((cx - nx) * (cx - nx) + (cy - ny) * (cy - ny));
                    const float diem = khoangTrongCm(nx, ny) - 0.5f * (dai - dai0);
                    if (diem > tot + 0.5f && nhinThangCm(ax, ay, nx, ny, ngan_sach) && nhinThangCm(nx, ny, cx, cy, ngan_sach)) {
                        tot = diem;
                        tx = nx;
                        ty = ny;
                    }
                }
            }
            ra.x_cm[k] = tx;
            ra.y_cm[k] = ty;
        }
    }
}

}  // namespace astar

/* ===================================================================== */
/* Cầu nối C <-> C++  (file gốc: navigation/nav_bridge.cpp) */
/* ===================================================================== */

/* Cầu nối extern "C" giữa tầng ứng dụng viết C và bộ tìm đường A* viết C++17. Ở đây
 * không cấp phát, không ném exception, không đụng thư viện HAL. */
static_assert(DD_SO_DIEM_TOI_DA == (int)astar::kSoDiemToiDa,
              "nav_bridge.h and a_star_grid.hpp disagree on the waypoint cap");
static_assert(sizeof(ds_diem_den_t) == sizeof(astar::DsDiemDen),
              "nav_bridge.h and a_star_grid.hpp disagree on the waypoint layout");

static astar::BoTimDuong g_luoi;

extern "C" {

/* Xoá lưới tìm đường, đánh dấu lại tường và 17 khối. */
void luoi_dat_lai(void)
{
    g_luoi.dat_lai();
    g_luoi.chanVienSanCm(DD_LE_BIEN_CM);
    /* Phần giữa chữ U: đi tắt qua đó không được điểm (luật 4). */
    g_luoi.chanHinhChuNhatCm(90.0f, 30.0f, 30.0f + DD_LE_BIEN_CM, 30.0f + DD_LE_BIEN_CM);
}

/* Đánh dấu một khối vào lưới (nới thêm nửa bề rộng xe). */
void luoi_chan_khoi_cm(float tam_x_cm, float tam_y_cm)
{
    g_luoi.chanHinhChuNhatCm(tam_x_cm, tam_y_cm, DD_NUA_KHOI_CM + DD_NOI_RONG_CM,
                       DD_NUA_KHOI_CM + DD_NOI_RONG_CM);
}

/* Đánh dấu điểm ToF vừa thấy vật lạ vào lưới. */
void luoi_danh_dau_tof_cm(float cham_x_cm, float cham_y_cm)
{
    g_luoi.chanHinhTronCm(cham_x_cm, cham_y_cm, DD_DANH_DAU_TOF_CM);
}

/* Chạy A* tìm đường từ vị trí xe tới đích, trả danh sách góc. */
bool luoi_tim_duong_cm(float dau_x_cm, float dau_y_cm, float dich_x_cm, float dich_y_cm,
                      ds_diem_den_t *ra)
{
    if (ra == nullptr) {
        return false;
    }
    /* Hai kiểu dữ liệu giống hệt nhau (static_assert ở trên), nhưng vẫn đi qua kiểu của
     * astar để trình biên dịch chỉ thấy một kiểu. */
    astar::DsDiemDen &wp = reinterpret_cast<astar::DsDiemDen &>(*ra);
    /* Vạch xuất phát và vạch đích là sàn trống, nhưng lưới chặn vùng y < 0 và mép nam đã
     * nới rộng. Điểm nằm phía đó được nối bằng một đoạn thẳng từ hàng trống đầu tiên cùng
     * x. */
    const float in = DD_DICH_TRONG_Y_CM;
    const bool s_ra = dau_y_cm < in, g_ket_qua = dich_y_cm < in;

    if (s_ra && g_ket_qua && dau_x_cm >= 120.0f) {
        wp.x_cm[0] = dau_x_cm;                  /* đã qua hàng đó rồi: đi thẳng ra */
        wp.y_cm[0] = dau_y_cm;
        wp.x_cm[1] = dich_x_cm;
        wp.y_cm[1] = dich_y_cm;
        wp.n = 2U;
        return true;
    }
    if (!g_luoi.tim_duong(dau_x_cm, s_ra ? in : dau_y_cm, dich_x_cm, g_ket_qua ? in : dich_y_cm, wp) || wp.n + 2 > DD_SO_DIEM_TOI_DA) {
        return false;
    }
    if (s_ra) {
        for (int i = wp.n; i > 0; i--) {
            wp.x_cm[i] = wp.x_cm[i - 1];
            wp.y_cm[i] = wp.y_cm[i - 1];
        }
        wp.x_cm[0] = dau_x_cm;
        wp.y_cm[0] = dau_y_cm;
        wp.n++;
    }
    if (g_ket_qua) {
        wp.x_cm[wp.n] = dich_x_cm;
        wp.y_cm[wp.n] = dich_y_cm;
        wp.n++;
    }
    return true;
}

/* Số byte RAM lưới A* đang chiếm. */
uint16_t luoi_so_byte_ram(void)
{
    return (uint16_t)sizeof(g_luoi);
}

static bool g_bo_goc = false;                   /* 10:55: nới khối bo góc (mức lề hẹp / sát) */

void luoi_bo_goc(bool bat)
{
    g_bo_goc = bat;
}

void luoi_chan_khoi_noi_cm(float tam_x_cm, float tam_y_cm, float noi_cm)
{
    if (g_bo_goc) {
        g_luoi.chanHopBoGocCm(tam_x_cm, tam_y_cm, DD_NUA_KHOI_CM, noi_cm);
        return;
    }
    g_luoi.chanHinhChuNhatCm(tam_x_cm, tam_y_cm, DD_NUA_KHOI_CM + noi_cm, DD_NUA_KHOI_CM + noi_cm);
}

static float do_dai_duong(const ds_diem_den_t *d)
{
    float l = 0.0f;
    for (int i = 1; i < (int)d->n; i++) {
        float dx = d->x_cm[i] - d->x_cm[i - 1], dy = d->y_cm[i] - d->y_cm[i - 1];
        l += std::sqrt(dx * dx + dy * dy);
    }
    return l;
}

bool luoi_tim_duong_nhieu_dich_cm(float dau_x_cm, float dau_y_cm, const float *dich_x_cm, const float *dich_y_cm,
                                  uint8_t so_dich, ds_diem_den_t *ra)
{
    static ds_diem_den_t thu;                  /* tĩnh: không cấp phát, ~1 KB */
    static uint8_t chiem_goc[astar::BoTimDuong::kSoByteChiem];   /* 875 B: giữ lưới nguyên giữa các lần thử đích */
    bool co = false;
    float tot = 1e9f;

    g_luoi.luuChiem(chiem_goc);
    for (uint8_t k = 0; k < so_dich; k++) {
        chip_watchdog_cho_an();                /* nhiều lần A* liền nhau: không để watchdog 200 ms reset xe */
        g_luoi.khoiPhucChiem(chiem_goc);
        /* Bỏ đích nằm ngay trong vùng cấm đã nới của khối (ví dụ x=145, y=10 sát T16) trừ khi là đích chính k=0. */
        if (k > 0U) {
            float gy_in = dich_y_cm[k] < DD_DICH_TRONG_Y_CM ? DD_DICH_TRONG_Y_CM : dich_y_cm[k];
            int gx_i = (int)((dich_x_cm[k] - astar::kX0Cm) / astar::kOCm);
            int gy_i = (int)((gy_in - astar::kY0Cm) / astar::kOCm);
            if (g_luoi.oBiChanCongKhai(gx_i, gy_i)) {
                continue;
            }
        }
        if (!luoi_tim_duong_cm(dau_x_cm, dau_y_cm, dich_x_cm[k], dich_y_cm[k], &thu)) {
            continue;
        }
        float l = do_dai_duong(&thu);
        if (l < tot) {
            tot = l;
            *ra = thu;
            co = true;
        }
    }
    g_luoi.khoiPhucChiem(chiem_goc);
    return co;
}

bool luoi_tim_duong_theo_huong_cm(float dau_x_cm, float dau_y_cm, float huong_rad, const float *dich_x_cm,
                                  const float *dich_y_cm, uint8_t so_dich, ds_diem_den_t *ra)
{
    static ds_diem_den_t thu;                  /* tĩnh: không cấp phát */
    const float lx = dau_x_cm + VN_DAN_CM * std::cos(huong_rad), ly = dau_y_cm + VN_DAN_CM * std::sin(huong_rad);

    if (VN_DAN_CM > 0.0f && g_luoi.doanTrongCm(dau_x_cm, dau_y_cm, lx, ly) &&
        luoi_tim_duong_nhieu_dich_cm(lx, ly, dich_x_cm, dich_y_cm, so_dich, &thu) && thu.n >= 2U &&
        (int)thu.n + 1 <= DD_SO_DIEM_TOI_DA) {
        float g = std::atan2(thu.y_cm[1] - thu.y_cm[0], thu.x_cm[1] - thu.x_cm[0]) - huong_rad;
        g = std::atan2(std::sin(g), std::cos(g));
        if (std::fabs(g) <= VN_DAN_GOC_TOI_DA_RAD) {
            for (int i = (int)thu.n; i > 0; i--) {   /* thêm chỗ xe vào đầu: xe -> đoạn thẳng -> đường A* */
                thu.x_cm[i] = thu.x_cm[i - 1];
                thu.y_cm[i] = thu.y_cm[i - 1];
            }
            thu.x_cm[0] = dau_x_cm;
            thu.y_cm[0] = dau_y_cm;
            thu.n++;
            *ra = thu;
            return true;
        }
    }
    return luoi_tim_duong_nhieu_dich_cm(dau_x_cm, dau_y_cm, dich_x_cm, dich_y_cm, so_dich, ra);
}

/* 01/12 06:50 (CONG_LIEN): A* tới đầu làn qua khe T17-T16, nối thêm điểm cuối làn thẳng xuống. Ở đây (không phải
 * bam_duong.c) vì cần bộ tìm đường; các bài test không link A* vẫn build được. */
static bool g_cam_vt = false;                  /* 11:05: đã bị chặn trên lối vào thẳng làn: chỉ dùng góc ngoài */

static bool g_cam_vt_tam = false;              /* 11:10: lần tìm đường này không dùng lối vào thẳng làn */

void cong_lan_cam_vt(bool cam)
{
    g_cam_vt = cam;
}

void cong_lan_vt_tam(bool cam)
{
    g_cam_vt_tam = cam;
}

bool cong_lan_tao(float x_cm, float y_cm, float huong_rad, ds_diem_den_t *ra)
{
    /* 01/12 07:00 (xe thật 06:54, Hưng: "khúc cua giữa 15 và 16 nên sâu hơn"): quẹo ở đúng đầu làn thì xe cắt góc, vào
     * làn lệch về phía T15 / T17 rồi bị T17 chặn. Đi ngang quá làn tới CONG_LAN_VAO_X_CM rồi mới chéo về làn ở
     * CONG_LAN_TREN_Y_CM - CONG_LAN_THANG_CM (trên mặt trên T15), thẳng làn trước khi xuống. */
    /* 01/12 07:40 (Hưng: "chọn đường ngắn nhất"; xe thật 07:05 đang ở (130, 48) hướng xuống lại quay đầu vòng lên
     * trên T15, 118 cm): xe thấp hơn mặt trên T15 thì thử cả lối hành lang giữa T15 và T17: đi ngang tới x
     * CONG_HL_X_CM (quẹo sâu, quá làn) rồi xuống khe. Lấy đường ngắn hơn. */
    static ds_diem_den_t hl;                           /* tĩnh: không cấp phát */
    bool co_hl = false;
    if (CONG_HL_BAT && y_cm < CONG_HL_TU_Y_CM) {
        float hx = CONG_HL_X_CM, hy = CONG_HL_Y_CM;
        co_hl = luoi_tim_duong_theo_huong_cm(x_cm, y_cm, huong_rad, &hx, &hy, 1U, &hl) && hl.n + 1 <= DD_SO_DIEM_TOI_DA;
        if (co_hl) {
            hl.x_cm[hl.n] = CONG_X_CM;
            hl.y_cm[hl.n] = CONG_RA_Y_CM;
            hl.n++;
        }
    }
    float cx = CONG_LAN_VAO_X_CM, cy = CONG_LAN_TREN_Y_CM;
    bool co_tren = luoi_tim_duong_theo_huong_cm(x_cm, y_cm, huong_rad, &cx, &cy, 1U, ra) && ra->n + 2 <= DD_SO_DIEM_TOI_DA;
    if (co_tren) {
        ra->x_cm[ra->n] = CONG_X_CM;
        ra->y_cm[ra->n] = CONG_LAN_TREN_Y_CM - CONG_LAN_THANG_CM;
        ra->n++;
        ra->x_cm[ra->n] = CONG_X_CM;                   /* làn thẳng xuống qua giữa khe tới quá vạch đích */
        ra->y_cm[ra->n] = CONG_RA_Y_CM;
        ra->n++;
    }
    /* 10:15 (CONG_VT_BAT): lối vào thẳng làn, không quặt ra mép phải */
    static ds_diem_den_t vt;
    bool co_vt = false;
    if (CONG_VT_BAT && !g_cam_vt && !g_cam_vt_tam && y_cm >= CONG_HL_TU_Y_CM) {
        float vx = CONG_VT_X_CM, vy = CONG_VT_Y_CM;
        co_vt = luoi_tim_duong_theo_huong_cm(x_cm, y_cm, huong_rad, &vx, &vy, 1U, &vt) && vt.n + 1 <= DD_SO_DIEM_TOI_DA;
        if (co_vt) {
            vt.x_cm[vt.n] = CONG_X_CM;
            vt.y_cm[vt.n] = CONG_RA_Y_CM;
            vt.n++;
        }
    }
    float l_tot = co_tren ? do_dai_duong(ra) : 1e9f;
    if (co_vt && do_dai_duong(&vt) < l_tot) {
        *ra = vt;
        l_tot = do_dai_duong(&vt);
    }
    if (co_hl && do_dai_duong(&hl) < l_tot) {
        *ra = hl;
    }
    return co_hl || co_tren || co_vt;
}

float cong_do_dai_cm(const ds_diem_den_t *d)
{
    return do_dai_duong(d);
}

}  // extern "C"
