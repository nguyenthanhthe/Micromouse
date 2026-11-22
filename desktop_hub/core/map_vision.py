"""Thị giác máy tính cho Studio Bản đồ Ảnh thực tế (Team 16 · UET).

Chuyển ảnh chụp sa bàn 180 × 120 cm (từ điện thoại hoặc webcam, góc nghiêng bất kỳ)
thành bản đồ phẳng chuẩn tỷ lệ 10 px/cm (1800 × 1200 px) và tự động nhận diện các
khối vật cản 10 × 10 cm trong hành lang chữ U.
"""
from __future__ import annotations

import io
import math
from typing import Sequence

import cv2
import numpy as np
from PIL import Image, ImageOps

ARENA_W_CM = 180.0
ARENA_H_CM = 120.0
PX_PER_CM = 10
RECT_W = int(ARENA_W_CM * PX_PER_CM)   # 1800 px
RECT_H = int(ARENA_H_CM * PX_PER_CM)   # 1200 px

MAX_UPLOAD_BYTES = 25 * 1024 * 1024    # 25 MB
MAX_RAW_DIM = 2400                     # giới hạn cạnh dài để xử lý nhanh & mượt

DEFAULT_CORNERS: list[list[float]] = [
    [0.08, 0.12],  # Trên-Trái -> (0, 120)
    [0.92, 0.12],  # Trên-Phải -> (180, 120)
    [0.92, 0.88],  # Dưới-Phải -> (180, 0)
    [0.08, 0.88],  # Dưới-Trái -> (0, 0)
]


def load_and_normalize_image(raw_bytes: bytes) -> np.ndarray:
    """Giải mã ảnh upload, tự xoay đúng hướng EXIF điện thoại, trả về BGR ndarray."""
    if not raw_bytes:
        raise ValueError("Tệp ảnh rỗng.")
    if len(raw_bytes) > MAX_UPLOAD_BYTES:
        raise ValueError("Ảnh vượt quá giới hạn 25 MB.")
    try:
        with Image.open(io.BytesIO(raw_bytes)) as im:
            im = ImageOps.exif_transpose(im)
            rgb = im.convert("RGB")
            arr = np.asarray(rgb, dtype=np.uint8)
    except Exception as exc:
        raise ValueError(f"Không giải mã được tệp ảnh hợp lệ: {exc}") from exc

    bgr = cv2.cvtColor(arr, cv2.COLOR_RGB2BGR)
    h, w = bgr.shape[:2]
    if h < 60 or w < 60:
        raise ValueError("Ảnh quá nhỏ (tối thiểu 60 × 60 pixel).")
    scale = MAX_RAW_DIM / float(max(h, w))
    if scale < 1.0:
        bgr = cv2.resize(bgr, (int(round(w * scale)), int(round(h * scale))), interpolation=cv2.INTER_AREA)
    return bgr


def rotate_image(img_bgr: np.ndarray, rotation: int) -> np.ndarray:
    """Xoay ảnh theo bội số 90 độ cùng chiều kim đồng hồ (0, 90, 180, 270)."""
    rot = int(rotation) % 360
    if rot == 0:
        return img_bgr
    if rot == 90:
        return cv2.rotate(img_bgr, cv2.ROTATE_90_CLOCKWISE)
    if rot == 180:
        return cv2.rotate(img_bgr, cv2.ROTATE_180)
    if rot == 270:
        return cv2.rotate(img_bgr, cv2.ROTATE_90_COUNTERCLOCKWISE)
    raise ValueError("Góc xoay chỉ hỗ trợ 0, 90, 180 hoặc 270 độ.")


def encode_jpeg(img_bgr: np.ndarray, quality: int = 90) -> bytes:
    ok, buf = cv2.imencode(".jpg", img_bgr, [int(cv2.IMWRITE_JPEG_QUALITY), int(quality)])
    if not ok:
        raise ValueError("Lỗi nén ảnh JPEG.")
    return buf.tobytes()


def _order_quad_points(pts: np.ndarray) -> np.ndarray:
    """Sắp 4 đỉnh theo thứ tự [TL, TR, BR, BL] trong hệ tọa độ ảnh (Y xuống)."""
    pts = np.asarray(pts, dtype=np.float32).reshape(4, 2)
    s = pts.sum(axis=1)
    d = np.diff(pts, axis=1).reshape(4)
    tl = pts[int(np.argmin(s))]
    br = pts[int(np.argmax(s))]
    tr = pts[int(np.argmin(d))]
    bl = pts[int(np.argmax(d))]
    return np.array([tl, tr, br, bl], dtype=np.float32)


def _validate_corners_norm(corners: Sequence[Sequence[float]]) -> np.ndarray:
    if len(corners) != 4:
        raise ValueError("Cần đúng 4 điểm góc sa bàn.")
    arr = np.asarray(corners, dtype=np.float32)
    if arr.shape != (4, 2) or not np.all(np.isfinite(arr)):
        raise ValueError("Tọa độ 4 góc không hợp lệ.")
    if np.any(arr < -0.25) or np.any(arr > 1.25):
        raise ValueError("Tọa độ góc chuẩn hóa nằm ngoài vùng cho phép.")
    if cv2.contourArea(arr) < 1e-3:
        raise ValueError("4 điểm góc bị trùng hoặc thẳng hàng.")
    return arr


def auto_detect_arena_corners(img_bgr: np.ndarray) -> dict:
    """Tự động tìm 4 góc biên ngoài của sa bàn 180 × 120 cm.

    Trả về {"detected": bool, "corners": [[u,v] × 4], "message": str}.
    """
    h, w = img_bgr.shape[:2]
    img_area = float(h * w)
    gray = cv2.cvtColor(img_bgr, cv2.COLOR_BGR2GRAY)
    blur = cv2.GaussianBlur(gray, (5, 5), 0)

    # Tạo nhiều mặt nạ ứng viên: vùng sàn sáng + biên tối/cạnh Canny
    _, bright = cv2.threshold(blur, 0, 255, cv2.THRESH_BINARY + cv2.THRESH_OTSU)
    edges = cv2.Canny(blur, 45, 140)
    edges = cv2.dilate(edges, np.ones((5, 5), np.uint8), iterations=1)
    adapt = cv2.adaptiveThreshold(blur, 255, cv2.ADAPTIVE_THRESH_GAUSSIAN_C, cv2.THRESH_BINARY_INV, 51, 10)

    best_quad = None
    best_score = -1.0

    for mask in (bright, edges, adapt):
        contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
        for cnt in sorted(contours, key=cv2.contourArea, reverse=True)[:8]:
            area = cv2.contourArea(cnt)
            frac = area / img_area
            if frac < 0.14 or frac > 0.985:
                continue
            peri = cv2.arcLength(cnt, True)
            if peri < 100:
                continue
            for eps in (0.015, 0.025, 0.04, 0.06):
                approx = cv2.approxPolyDP(cnt, eps * peri, True)
                if len(approx) == 4 and cv2.isContourConvex(approx):
                    rect = cv2.minAreaRect(approx)
                    rw, rh = rect[1]
                    if min(rw, rh) < 40:
                        continue
                    ar = max(rw, rh) / min(rw, rh)
                    if 1.05 <= ar <= 2.35:
                        # Ưu tiên tứ giác lớn và tỷ lệ gần 1.5 (180/120)
                        score = frac * (1.0 - min(0.5, abs(ar - 1.5) * 0.35))
                        if score > best_score:
                            best_score = score
                            best_quad = approx.reshape(4, 2)
                    break

    if best_quad is None:
        return {
            "detected": False,
            "corners": [list(p) for p in DEFAULT_CORNERS],
            "message": "Chưa tự khớp chắc chắn viền ngoài; hãy kéo 4 góc vào đúng 4 góc băng dính ngoài sân.",
        }

    ordered = _order_quad_points(best_quad)
    norm = [[round(float(x / w), 5), round(float(y / h), 5)] for x, y in ordered]
    return {
        "detected": True,
        "corners": norm,
        "message": "Đã nhận diện tự động 4 góc khung sa bàn 180 × 120 cm.",
    }


def warp_arena_photo(
    img_bgr: np.ndarray,
    corners_norm: Sequence[Sequence[float]],
    rotation: int = 0,
    enhance: bool = True,
) -> np.ndarray:
    """Biến đổi phối cảnh ảnh gốc về bản đồ phẳng 1800 × 1200 px (10 px/cm)."""
    oriented = rotate_image(img_bgr, rotation)
    h, w = oriented.shape[:2]
    c = _validate_corners_norm(corners_norm)
    src = np.column_stack([c[:, 0] * w, c[:, 1] * h]).astype(np.float32)
    dst = np.array([[0.0, 0.0], [RECT_W, 0.0], [RECT_W, RECT_H], [0.0, RECT_H]], dtype=np.float32)

    mat = cv2.getPerspectiveTransform(src, dst)
    rect = cv2.warpPerspective(oriented, mat, (RECT_W, RECT_H), flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)

    if enhance:
        lab = cv2.cvtColor(rect, cv2.COLOR_BGR2LAB)
        l_ch, a_ch, b_ch = cv2.split(lab)
        clahe = cv2.createCLAHE(clipLimit=2.0, tileGridSize=(8, 8))
        l_eq = clahe.apply(l_ch)
        rect = cv2.cvtColor(cv2.merge([l_eq, a_ch, b_ch]), cv2.COLOR_LAB2BGR)
    return rect


def _snap_val(v: float, snap_cm: float) -> float:
    if snap_cm <= 0:
        return round(v, 1)
    return round(round(v / snap_cm) * snap_cm, 1)


def _clamp_cube_center(x_cm: float, y_cm: float, snap_cm: float) -> tuple[float, float]:
    """Giữ tâm khối 10×10 cm bên trong hành lang chữ U (tránh đè lên vùng cấm)."""
    x = max(5.0, min(ARENA_W_CM - 5.0, _snap_val(x_cm, snap_cm)))
    y = max(5.0, min(ARENA_H_CM - 5.0, _snap_val(y_cm, snap_cm)))
    # Vùng cấm [60..120] × [0..60]: tâm khối 10×10 phải nằm ngoài [55..125] × [0..65]
    if 55.0 < x < 125.0 and y < 65.0:
        dx_l = abs(x - 55.0)
        dx_r = abs(125.0 - x)
        dy_t = abs(65.0 - y)
        m = min(dx_l, dx_r, dy_t)
        if m == dy_t:
            y = 65.0
        elif m == dx_l:
            x = 55.0
        else:
            x = 125.0
    return round(x, 1), round(y, 1)


def _build_corridor_mask() -> np.ndarray:
    """Mặt nạ hành lang chữ U hợp lệ (1800×1200 px), loại trừ mép băng dính 1.8 cm."""
    mask = np.zeros((RECT_H, RECT_W), dtype=np.uint8)
    pad = int(round(1.8 * PX_PER_CM))
    mask[pad : RECT_H - pad, pad : RECT_W - pad] = 255
    # Loại trừ vùng cấm [60..120] × [0..60] (tương ứng py từ RECT_H - 60*10 tới RECT_H)
    fx0 = int(round(60.0 * PX_PER_CM)) - pad
    fx1 = int(round(120.0 * PX_PER_CM)) + pad
    fy_top = RECT_H - int(round(60.0 * PX_PER_CM)) - pad
    mask[fy_top:RECT_H, fx0:fx1] = 0
    return mask


def detect_obstacles_from_rectified(
    rect_bgr: np.ndarray,
    sensitivity: float = 0.5,
    snap_cm: float = 5.0,
) -> dict:
    """Tự nhận diện các khối vật cản 10×10 cm từ ảnh sa bàn đã phẳng hóa 1800×1200 px."""
    if rect_bgr.shape[1] != RECT_W or rect_bgr.shape[0] != RECT_H:
        rect_bgr = cv2.resize(rect_bgr, (RECT_W, RECT_H), interpolation=cv2.INTER_AREA)

    sens = max(0.05, min(0.95, float(sensitivity)))
    corridor = _build_corridor_mask()
    lab = cv2.cvtColor(rect_bgr, cv2.COLOR_BGR2LAB).astype(np.float32)

    valid_pixels = lab[corridor > 0]
    floor_med = np.median(valid_pixels, axis=0)

    # Khoảng cách màu ΔE so với màu sàn chủ đạo (trọng số nhẹ hơn cho độ sáng L để chịu bóng đổ)
    dL = (lab[:, :, 0] - floor_med[0]) * 0.72
    da = lab[:, :, 1] - floor_med[1]
    db = lab[:, :, 2] - floor_med[2]
    delta_e = np.sqrt(dL * dL + da * da + db * db)

    # Ngưỡng thích nghi theo sensitivity (sens cao -> ngưỡng thấp -> bắt nhạy hơn)
    thr = 38.0 - sens * 24.0   # 0.5 -> ~26.0, 0.8 -> ~18.8, 0.2 -> ~33.2
    fg = np.where((delta_e > thr) & (corridor > 0), np.uint8(255), np.uint8(0))

    # Lọc nhiễu đường mạch gạch & nối liền mặt khối
    fg = cv2.morphologyEx(fg, cv2.MORPH_OPEN, np.ones((15, 15), np.uint8))
    fg = cv2.morphologyEx(fg, cv2.MORPH_CLOSE, np.ones((17, 17), np.uint8))

    contours, _ = cv2.findContours(fg, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    candidates: list[tuple[float, float, float]] = []

    for cnt in contours:
        area = cv2.contourArea(cnt)
        if area < 2600.0 or area > 42000.0:
            continue
        x, y, bw, bh = cv2.boundingRect(cnt)
        w_cm = bw / PX_PER_CM
        h_cm = bh / PX_PER_CM
        hull = cv2.convexHull(cnt)
        hull_area = max(1.0, cv2.contourArea(hull))
        solidity = area / hull_area
        if solidity < 0.42:
            continue

        # Trường hợp 2 khối đứng dính sát nhau theo ngang hoặc dọc (17..25 cm × 7..14 cm)
        if 16.5 <= w_cm <= 25.0 and 6.0 <= h_cm <= 15.0:
            pts_cm = [((x + bw * 0.25) / PX_PER_CM, ARENA_H_CM - (y + bh * 0.5) / PX_PER_CM),
                      ((x + bw * 0.75) / PX_PER_CM, ARENA_H_CM - (y + bh * 0.5) / PX_PER_CM)]
            for cx_cm, cy_cm in pts_cm:
                sx, sy = _clamp_cube_center(cx_cm, cy_cm, snap_cm)
                candidates.append((sx, sy, min(0.95, 0.55 + solidity * 0.3)))
            continue

        if 16.5 <= h_cm <= 25.0 and 6.0 <= w_cm <= 15.0:
            pts_cm = [((x + bw * 0.5) / PX_PER_CM, ARENA_H_CM - (y + bh * 0.25) / PX_PER_CM),
                      ((x + bw * 0.5) / PX_PER_CM, ARENA_H_CM - (y + bh * 0.75) / PX_PER_CM)]
            for cx_cm, cy_cm in pts_cm:
                sx, sy = _clamp_cube_center(cx_cm, cy_cm, snap_cm)
                candidates.append((sx, sy, min(0.95, 0.55 + solidity * 0.3)))
            continue

        if not (5.5 <= w_cm <= 17.5 and 5.5 <= h_cm <= 17.5):
            continue
        ar = max(w_cm, h_cm) / max(1.0, min(w_cm, h_cm))
        if ar > 1.95:
            continue

        m = cv2.moments(cnt)
        if m["m00"] > 1e-3:
            cx_px = m["m10"] / m["m00"]
            cy_px = m["m01"] / m["m00"]
        else:
            cx_px = x + bw * 0.5
            cy_px = y + bh * 0.5

        cx_cm = cx_px / PX_PER_CM
        cy_cm = ARENA_H_CM - (cy_px / PX_PER_CM)
        # Bù nửa bề rộng khi khối ép sát vào mép mặt nạ 1.8 cm (giúp khối sát biên khôi phục tâm 5 cm)
        if x <= int(2.4 * PX_PER_CM) and w_cm < 9.5:
            cx_cm = (x + bw) / PX_PER_CM - 5.0
        elif (x + bw) >= RECT_W - int(2.4 * PX_PER_CM) and w_cm < 9.5:
            cx_cm = x / PX_PER_CM + 5.0
        if y <= int(2.4 * PX_PER_CM) and h_cm < 9.5:
            cy_cm = ARENA_H_CM - ((y + bh) / PX_PER_CM - 5.0)
        elif (y + bh) >= RECT_H - int(2.4 * PX_PER_CM) and h_cm < 9.5:
            cy_cm = ARENA_H_CM - (y / PX_PER_CM + 5.0)

        sx, sy = _clamp_cube_center(cx_cm, cy_cm, snap_cm)
        area_cm2 = area / (PX_PER_CM * PX_PER_CM)
        area_score = max(0.0, 1.0 - abs(area_cm2 - 100.0) / 140.0)
        conf = round(min(0.99, 0.45 * solidity + 0.55 * area_score), 2)
        candidates.append((sx, sy, conf))

    # Khử trùng lặp các tâm quá gần nhau (< 7.5 cm), ưu tiên độ tin cậy cao hơn
    candidates.sort(key=lambda item: item[2], reverse=True)
    kept: list[tuple[float, float, float]] = []
    for cx, cy, conf in candidates:
        if any(math.hypot(cx - kx, cy - ky) < 7.5 for kx, ky, _ in kept):
            continue
        kept.append((cx, cy, conf))

    # Sắp xếp thứ tự tự nhiên từ trái qua phải, dưới lên trên
    kept.sort(key=lambda item: (item[0], item[1]))
    cubes = [[cx, cy] for cx, cy, _ in kept]
    confs = [c for _, _, c in kept]
    return {
        "cubes": cubes,
        "confidences": confs,
        "count": len(cubes),
        "message": (
            f"Nhận diện được {len(cubes)} khối vật cản từ ảnh sa bàn."
            if cubes
            else "Chưa thấy khối rõ nét; hãy thử tăng Độ nhạy hoặc bấm thêm khối thủ công."
        ),
    }
