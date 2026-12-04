"""Mô tả tham số xe cho bảng chỉnh trên dashboard, và hồ sơ giá trị lưu trên máy tính.

Tên phải khớp bảng k_bang_tham_so trong firmware/xe/dieu_khien_banh_xe.c (có test kiểm tra). Khoảng
min/max ở đây chỉ để gợi ý; xe vẫn tự từ chối giá trị ngoài khoảng của nó.
"""
from __future__ import annotations

import json
from pathlib import Path

PROFILE_FILE = "param_profiles.json"


def _p(name, label, unit="", step="any", lo=None, hi=None, help_=""):
    out = {"name": name, "label": label, "unit": unit, "step": step, "help": help_}
    if lo is not None:
        out["min"] = lo
    if hi is not None:
        out["max"] = hi
    return out


GROUPS = [
    {"title": "TỐC ĐỘ", "params": [
        _p("CRUISE", "Tốc độ tự chạy", "cm/s", 1, 0, 80),
        _p("ACCEL", "Gia tốc", "cm/s²", 5, 1, 500),
        _p("DECEL", "Giảm tốc", "cm/s²", 5, 1, 500),
        _p("REC_V", "Tốc độ tối đa khi lái mẫu", "cm/s", 1, 3, 80,
           "Gần với tốc độ tự chạy thì trượt bánh và độ trễ ToF giống nhau hơn"),
        _p("MAN_V", "Tốc độ phím lái", "cm/s", 1, 0, 80),
        _p("MAN_W", "Tốc độ quay phím lái", "rad/s", 0.1, 0, 10),
    ]},
    {"title": "CHẶN VẬT KHI CHẠY ĐƯỜNG ĐÃ LÁI", "params": [
        _p("CORRIDOR", "Nửa dải chặn phía trước", "cm", 0.5, 0, 20,
           "Vật trong dải này tính từ đường là bị chặn. Nửa thân xe là 4,1 cm"),
        _p("DIAG_HALT", "Ngưỡng dừng cảm biến chéo", "mm", 1, 10, 100,
           "Nhỏ quá thì dễ quệt, lớn quá thì dừng oan khi đi sát vật"),
    ]},
    {"title": "ĐƯỜNG VÒNG", "params": [
        _p("DET_SIDE", "Lệch ngang khi vòng", "cm", 1, 6, 30),
        _p("DET_MAX", "Số lần vòng tối đa mỗi lượt", "lần", 1, 0, 5, "0 = không vòng"),
        _p("EARLY_MIN", "Thấy vật sớm: gần nhất", "mm", 10, 110, 500),
        _p("EARLY_MAX", "Thấy vật sớm: xa nhất", "mm", 10, 110, 500,
           "Đặt bằng gần nhất để gần như tắt vòng sớm"),
    ]},
    {"title": "HÀNG RÀO ẢO", "params": [
        _p("FENCE", "Đường vòng cách đường đã lái tối đa", "cm", 1, 5, 60),
        _p("FENCE_RUN", "Lệch tối đa khi đang chạy", "cm", 1, 5, 100, "Quá thì vào RECOVERY (fence)"),
    ]},
    {"title": "SỬA VỊ TRÍ THEO TOF", "params": [
        _p("FIX_GAIN", "Hệ số sửa mỗi mẫu", "", 0.005, 0, 0.2, "0 = tắt sửa theo ToF"),
        _p("FIX_MAX", "Tổng mức sửa tối đa mỗi lượt", "cm", 0.5, 0, 15),
    ]},
    {"title": "BÁM ĐƯỜNG", "params": [
        _p("LA_MIN", "Nhìn trước tối thiểu", "cm", 0.5, 2, 30),
        _p("LA_MAX", "Nhìn trước tối đa", "cm", 0.5, 2, 30),
        _p("LA_KV", "Nhìn trước theo tốc độ", "s", 0.05, 0, 2),
        _p("OMEGA_MAX", "Tốc độ quay tối đa", "rad/s", 0.1, 0.1, 10),
        _p("ALAT", "Gia tốc ngang tối đa", "cm/s²", 10, 50, 1000),
        _p("XTEK", "Hệ số kéo về đường", "", 0.05, 0, 1.5),
        _p("GYRO_K", "Hệ số thang gyro", "", 0.001, 0.9, 1.1,
           "Xoay tay 5 vòng: 1800 ÷ số độ xe đọc được, nhân với giá trị đang đặt"),
    ]},
    {"title": "VÒNG TỐC ĐỘ BÁNH", "params": [
        _p("KV", "KV", "V/(cm/s)", 0.001, 0, 0.5),
        _p("KS", "KS", "V", 0.01, 0, 3),
        _p("KP", "KP", "V/(cm/s)", 0.005, 0, 1),
        _p("KI", "KI", "V/cm", 0.05, 0, 10),
        _p("KD", "KD", "", 0.005, 0, 1.275),
        _p("SLEW", "Giới hạn đổi duty", "", 0.01, 0.01, 2),
    ]},
    {"title": "HIỆU CHUẨN TRÊN XE", "params": [
        _p("ODO_K", "Hệ số quãng đường bánh xe", "", 0.001, 0.9, 1.1,
           "$CAL,ODO,0 rồi đẩy xe thẳng đúng N cm, gửi $CAL,ODO,N để xe tự đặt"),
        _p("TOF_BU0", "Bù ToF chéo trái", "mm", 1, -80, 80,
           "Tấm phẳng vuông góc cách mặt cảm biến đúng mm: $CAL,TOF,0,mm"),
        _p("TOF_BU1", "Bù ToF trước trái", "mm", 1, -80, 80, "$CAL,TOF,1,mm"),
        _p("TOF_BU2", "Bù ToF trước phải", "mm", 1, -80, 80, "$CAL,TOF,2,mm"),
        _p("TOF_BU3", "Bù ToF chéo phải", "mm", 1, -80, 80, "$CAL,TOF,3,mm"),
    ]},
]


BUILTIN_PRESETS: dict[str, dict[str, float]] = {
    "Safe 18 (An toàn)": {
        "CRUISE": 18.0, "ACCEL": 90.0, "DECEL": 120.0,
        "OMEGA_MAX": 4.2, "ALAT": 350.0,
        "LA_MIN": 7.5, "LA_MAX": 13.0, "LA_KV": 0.20,
        "XTEK": 0.55, "EARLY_MAX": 420.0,
    },
    "Fast 32 (Nhanh êm)": {
        "CRUISE": 32.0, "ACCEL": 140.0, "DECEL": 170.0,
        "OMEGA_MAX": 6.0, "ALAT": 480.0,
        "LA_MIN": 8.0, "LA_MAX": 16.0, "LA_KV": 0.25,
        "XTEK": 0.40, "EARLY_MAX": 450.0,
    },
    "Race 45 (Tốc độ)": {
        "CRUISE": 45.0, "ACCEL": 180.0, "DECEL": 220.0,
        "OMEGA_MAX": 7.2, "ALAT": 580.0,
        "LA_MIN": 8.5, "LA_MAX": 18.0, "LA_KV": 0.28,
        "XTEK": 0.35, "EARLY_MAX": 450.0,
    },
}


def known_names() -> set[str]:
    return {p["name"] for g in GROUPS for p in g["params"]}


def load_profiles(path: Path) -> dict:
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}
    return data if isinstance(data, dict) else {}


def all_profiles(path: Path) -> dict:
    """Built-in speed presets merged under user-saved profiles (user values win on name collision)."""
    out = {k: dict(v) for k, v in BUILTIN_PRESETS.items()}
    out.update(load_profiles(path))
    return out


def save_profile(path: Path, name: str, values: dict | None) -> dict:
    """values=None thì xoá hồ sơ. Chỉ giữ giá trị là số."""
    profiles = load_profiles(path)
    if values is None:
        profiles.pop(name, None)
    else:
        profiles[name] = {k: float(v) for k, v in values.items() if isinstance(v, (int, float))}
    path = Path(path)
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(profiles, ensure_ascii=False, indent=1), encoding="utf-8")
    return profiles
