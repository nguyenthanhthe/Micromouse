"""Quản lý hồ sơ bản đồ động (lưu trữ, chuyển bản đồ chạy thật/sim, kiểm tra khe hở)."""
from __future__ import annotations

import json
import math
import re
import shutil
import time
import unicodedata
from pathlib import Path
from typing import Any

from core import map_vision

OFFICIAL_ID = "official"
OFFICIAL_NAME = "Sa bàn chuẩn (12/10/2026)"
_SAFE_ID = re.compile(r"^[a-z0-9][a-z0-9_-]{0,47}$")


def _slugify(name: str) -> str:
    norm = unicodedata.normalize("NFKD", name).encode("ascii", "ignore").decode("ascii")
    slug = re.sub(r"[^a-z0-9]+", "-", norm.lower()).strip("-")
    slug = slug[:28].strip("-") or "map"
    if slug == OFFICIAL_ID:
        slug = "custom-map"
    stamp = time.strftime("%m%d-%H%M%S")
    return f"{slug}-{stamp}"


def validate_map_id(map_id: str, allow_official: bool = True) -> str:
    mid = str(map_id).strip()
    if mid == OFFICIAL_ID:
        if not allow_official:
            raise ValueError("Không thể ghi đè hoặc xóa bản đồ chuẩn 12/10/2026.")
        return mid
    if not _SAFE_ID.match(mid):
        raise ValueError("Mã bản đồ không hợp lệ.")
    return mid


def _map_dir(maps_dir: Path, map_id: str) -> Path:
    mid = validate_map_id(map_id, allow_official=False)
    base = maps_dir.resolve()
    target = (base / mid).resolve()
    if target.parent != base:
        raise ValueError("Đường dẫn bản đồ không hợp lệ.")
    return target


def _load_official_layout():
    from sim import arena as A
    return A.Layout.official()


def _official_record(maps_dir: Path | None = None) -> dict[str, Any]:
    lay = _load_official_layout()
    placed = None
    if maps_dir is not None:
        ov = maps_dir / "official_random.json"
        if ov.exists():
            try:
                raw = json.loads(ov.read_text(encoding="utf-8")).get("random_placed")
                if raw is not None:
                    placed = _validate_pt(raw, "khối ngẫu nhiên")
            except Exception:
                placed = None
    return {
        "id": OFFICIAL_ID,
        "name": OFFICIAL_NAME,
        "source": "official",
        "created_at": "2026-10-12T00:00:00",
        "updated_at": "2026-10-12T00:00:00",
        "cubes": [[float(o.x), float(o.y)] for o in lay.static_obstacles],
        "random": [list(c) for c in lay.random_candidates],
        "random_placed": placed,
        "random_measured": bool(lay.candidates_measured),
        "has_photo": False,
        "photo_url": None,
        "raw_photo_url": None,
        "corners": None,
        "rotation": 0,
        "enhance": True,
        "photo_opacity": 0.72,
        "notes": "Bản gốc trích từ Luật thi 12/10/2026 (17 khối tĩnh + 4 vị trí bốc thăm Ô 4/Ô 5).",
    }


def _validate_pt(pt: Any, label: str = "tọa độ") -> list[float]:
    if not isinstance(pt, (list, tuple)) or len(pt) != 2:
        raise ValueError(f"{label} phải có dạng [x, y].")
    x, y = float(pt[0]), float(pt[1])
    if not (math.isfinite(x) and math.isfinite(y)):
        raise ValueError(f"{label} chứa giá trị không hữu hạn.")
    if not (0.0 <= x <= 180.0 and 0.0 <= y <= 120.0):
        raise ValueError(f"{label} ({x}, {y}) nằm ngoài sân 180 × 120 cm.")
    return [round(x, 1), round(y, 1)]


def _normalize_meta(meta: dict[str, Any], mdir: Path) -> dict[str, Any]:
    mid = meta["id"]
    has_raw = (mdir / "raw.jpg").exists()
    has_rect = (mdir / "rectified.jpg").exists()
    ver = int(meta.get("photo_ver", 1))
    return {
        "id": mid,
        "name": str(meta.get("name", mid)),
        "source": str(meta.get("source", "photo" if has_raw else "custom")),
        "created_at": meta.get("created_at", ""),
        "updated_at": meta.get("updated_at", ""),
        "cubes": [_validate_pt(p, "khối tĩnh") for p in meta.get("cubes", [])],
        "random": [_validate_pt(p, "vị trí ngẫu nhiên") for p in meta.get("random", [])],
        "random_placed": _validate_pt(meta["random_placed"], "khối ngẫu nhiên") if meta.get("random_placed") else None,
        "random_measured": bool(meta.get("random_measured", False)),
        "has_photo": has_rect or has_raw,
        "photo_url": f"/api/maps/{mid}/image?v={ver}" if has_rect else None,
        "raw_photo_url": f"/api/maps/{mid}/raw?v={ver}" if has_raw else None,
        "corners": meta.get("corners"),
        "rotation": int(meta.get("rotation", 0)),
        "enhance": bool(meta.get("enhance", True)),
        "photo_opacity": float(meta.get("photo_opacity", 0.72)),
        "photo_ver": ver,
        "notes": str(meta.get("notes", "")),
    }


def _read_meta(maps_dir: Path, map_id: str) -> dict[str, Any]:
    if map_id == OFFICIAL_ID:
        return _official_record(maps_dir)
    mdir = _map_dir(maps_dir, map_id)
    meta_file = mdir / "meta.json"
    if not meta_file.exists():
        raise FileNotFoundError(f"Không tìm thấy bản đồ '{map_id}'.")
    return _normalize_meta(json.loads(meta_file.read_text(encoding="utf-8")), mdir)


def _write_meta(maps_dir: Path, meta: dict[str, Any]) -> dict[str, Any]:
    mdir = _map_dir(maps_dir, meta["id"])
    mdir.mkdir(parents=True, exist_ok=True)
    meta["updated_at"] = time.strftime("%Y-%m-%dT%H:%M:%S")
    (mdir / "meta.json").write_text(json.dumps(meta, ensure_ascii=False, indent=2), encoding="utf-8")
    return _normalize_meta(meta, mdir)


def get_active_id(maps_dir: Path) -> str:
    active_file = maps_dir / "active.json"
    if not active_file.exists():
        return OFFICIAL_ID
    try:
        mid = str(json.loads(active_file.read_text(encoding="utf-8")).get("active_id", OFFICIAL_ID))
        if mid == OFFICIAL_ID:
            return OFFICIAL_ID
        if _SAFE_ID.match(mid) and (maps_dir / mid / "meta.json").exists():
            return mid
    except Exception:
        pass
    return OFFICIAL_ID


def set_active_id(maps_dir: Path, map_id: str) -> str:
    mid = validate_map_id(map_id, allow_official=True)
    if mid != OFFICIAL_ID:
        _read_meta(maps_dir, mid)
    maps_dir.mkdir(parents=True, exist_ok=True)
    (maps_dir / "active.json").write_text(json.dumps({"active_id": mid}), encoding="utf-8")
    return mid


def list_maps(maps_dir: Path) -> tuple[str, list[dict[str, Any]]]:
    active_id = get_active_id(maps_dir)
    items: list[dict[str, Any]] = [_official_record(maps_dir)]
    customs: list[dict[str, Any]] = []
    if maps_dir.exists():
        for entry in maps_dir.iterdir():
            if not entry.is_dir() or not _SAFE_ID.match(entry.name):
                continue
            mf = entry / "meta.json"
            if not mf.exists():
                continue
            try:
                customs.append(_normalize_meta(json.loads(mf.read_text(encoding="utf-8")), entry))
            except Exception:
                continue
    customs.sort(key=lambda m: m.get("updated_at", "") or m.get("created_at", ""), reverse=True)
    items.extend(customs)
    summaries = [
        {
            "id": m["id"],
            "name": m["name"],
            "source": m["source"],
            "cube_count": len(m["cubes"]),
            "has_photo": m["has_photo"],
            "has_random_placed": m["random_placed"] is not None,
            "updated_at": m["updated_at"],
            "active": m["id"] == active_id,
        }
        for m in items
    ]
    return active_id, summaries


def get_map(maps_dir: Path, map_id: str) -> dict[str, Any]:
    return _read_meta(maps_dir, validate_map_id(map_id, allow_official=True))


def _unique_id(maps_dir: Path, name: str) -> str:
    base = _slugify(name)
    mid = base
    n = 2
    while (maps_dir / mid).exists():
        mid = f"{base[:42]}-{n}"
        n += 1
    return mid


def create_map(
    maps_dir: Path,
    name: str,
    clone_official: bool = False,
    cubes: list | None = None,
    random_candidates: list | None = None,
    random_placed: list | None = None,
    activate: bool = True,
) -> dict[str, Any]:
    clean_name = str(name or "").strip() or f"Bản đồ {time.strftime('%d/%m %H:%M')}"
    mid = _unique_id(maps_dir, clean_name)
    off = _official_record()
    now = time.strftime("%Y-%m-%dT%H:%M:%S")
    meta = {
        "id": mid,
        "name": clean_name,
        "source": "custom",
        "created_at": now,
        "updated_at": now,
        "cubes": off["cubes"] if (clone_official and cubes is None) else (cubes or []),
        "random": off["random"] if random_candidates is None else random_candidates,
        "random_placed": random_placed,
        "random_measured": False,
        "corners": None,
        "rotation": 0,
        "enhance": True,
        "photo_opacity": 0.72,
        "photo_ver": 1,
        "notes": "",
    }
    res = _write_meta(maps_dir, meta)
    if activate:
        set_active_id(maps_dir, mid)
    return res


def upload_photo_map(
    maps_dir: Path,
    raw_bytes: bytes,
    name: str = "",
    clone_official: bool = False,
    activate: bool = True,
) -> dict[str, Any]:
    img_bgr = map_vision.load_and_normalize_image(raw_bytes)
    clean_name = str(name or "").strip() or f"Ảnh sa bàn {time.strftime('%H:%M:%S')}"
    mid = _unique_id(maps_dir, clean_name)
    mdir = _map_dir(maps_dir, mid)
    mdir.mkdir(parents=True, exist_ok=True)

    (mdir / "raw.jpg").write_bytes(map_vision.encode_jpeg(img_bgr, quality=92))
    det_corners = map_vision.auto_detect_arena_corners(img_bgr)
    corners = det_corners["corners"]
    rect = map_vision.warp_arena_photo(img_bgr, corners, rotation=0, enhance=True)
    (mdir / "rectified.jpg").write_bytes(map_vision.encode_jpeg(rect, quality=90))

    off = _official_record()
    det_obs = {"cubes": off["cubes"], "message": "Dùng 17 khối chuẩn làm khung khởi đầu."}
    if not clone_official:
        det_obs = map_vision.detect_obstacles_from_rectified(rect, sensitivity=0.5, snap_cm=5.0)

    now = time.strftime("%Y-%m-%dT%H:%M:%S")
    meta = {
        "id": mid,
        "name": clean_name,
        "source": "photo",
        "created_at": now,
        "updated_at": now,
        "cubes": det_obs["cubes"],
        "random": off["random"],
        "random_placed": None,
        "random_measured": True,
        "corners": corners,
        "rotation": 0,
        "enhance": True,
        "photo_opacity": 0.72,
        "photo_ver": 1,
        "notes": det_corners["message"],
    }
    res = _write_meta(maps_dir, meta)
    if activate:
        set_active_id(maps_dir, mid)
    res["corner_auto_detected"] = bool(det_corners["detected"])
    res["detect_message"] = det_obs.get("message", "")
    return res


def calibrate_photo_map(
    maps_dir: Path,
    map_id: str,
    corners: list[list[float]] | None = None,
    rotation: int = 0,
    enhance: bool = True,
    auto_corners: bool = False,
    auto_detect: bool = False,
    sensitivity: float = 0.5,
    snap_cm: float = 5.0,
) -> dict[str, Any]:
    meta = _read_meta(maps_dir, validate_map_id(map_id, allow_official=False))
    mdir = _map_dir(maps_dir, meta["id"])
    raw_file = mdir / "raw.jpg"
    if not raw_file.exists():
        raise ValueError("Bản đồ này chưa có ảnh gốc để hiệu chỉnh.")
    img_bgr = map_vision.load_and_normalize_image(raw_file.read_bytes())
    rot = int(rotation) % 360
    corner_auto_detected = None
    if auto_corners or corners is None:
        det_c = map_vision.auto_detect_arena_corners(map_vision.rotate_image(img_bgr, rot))
        corners = det_c["corners"]
        corner_auto_detected = bool(det_c["detected"])
        meta["notes"] = det_c["message"]
    rect = map_vision.warp_arena_photo(img_bgr, corners, rotation=rot, enhance=enhance)
    (mdir / "rectified.jpg").write_bytes(map_vision.encode_jpeg(rect, quality=90))

    meta["corners"] = [[round(float(u), 5), round(float(v), 5)] for u, v in corners]
    meta["rotation"] = rot
    meta["enhance"] = bool(enhance)
    meta["photo_ver"] = int(meta.get("photo_ver", 1)) + 1

    det_info = None
    if auto_detect:
        det_info = map_vision.detect_obstacles_from_rectified(rect, sensitivity=sensitivity, snap_cm=snap_cm)
        meta["cubes"] = det_info["cubes"]

    res = _write_meta(maps_dir, meta)
    if corner_auto_detected is not None:
        res["corner_auto_detected"] = corner_auto_detected
    if det_info is not None:
        res["detect_message"] = det_info["message"]
        res["confidences"] = det_info["confidences"]
    return res


def detect_obstacles(
    maps_dir: Path,
    map_id: str,
    sensitivity: float = 0.5,
    snap_cm: float = 5.0,
    apply: bool = True,
) -> dict[str, Any]:
    meta = _read_meta(maps_dir, validate_map_id(map_id, allow_official=False))
    mdir = _map_dir(maps_dir, meta["id"])
    rect_file = mdir / "rectified.jpg"
    if not rect_file.exists():
        raise ValueError("Chưa có ảnh đã phẳng hóa. Hãy bấm Phẳng hóa trước.")
    rect_bgr = map_vision.load_and_normalize_image(rect_file.read_bytes())
    det = map_vision.detect_obstacles_from_rectified(rect_bgr, sensitivity=sensitivity, snap_cm=snap_cm)
    if apply:
        meta["cubes"] = det["cubes"]
        res = _write_meta(maps_dir, meta)
        res["detect_message"] = det["message"]
        res["confidences"] = det["confidences"]
        return res
    return det


def update_map(maps_dir: Path, map_id: str, patch: dict[str, Any]) -> dict[str, Any]:
    mid = validate_map_id(map_id, allow_official=True)
    if mid == OFFICIAL_ID:
        # Trên bản đồ chuẩn, chỉ cho phép đánh dấu khối ngẫu nhiên Lượt 2 (không sửa 17 khối chuẩn)
        placed = patch.get("random_placed")
        val = _validate_pt(placed, "khối ngẫu nhiên") if placed is not None else None
        maps_dir.mkdir(parents=True, exist_ok=True)
        (maps_dir / "official_random.json").write_text(json.dumps({"random_placed": val}), encoding="utf-8")
        return _official_record(maps_dir)

    meta = _read_meta(maps_dir, mid)
    if "name" in patch and str(patch["name"]).strip():
        meta["name"] = str(patch["name"]).strip()[:80]
    if "cubes" in patch:
        meta["cubes"] = [_validate_pt(p, "khối tĩnh") for p in patch["cubes"]]
    if "random" in patch:
        meta["random"] = [_validate_pt(p, "vị trí ngẫu nhiên") for p in patch["random"]]
    if "random_placed" in patch:
        meta["random_placed"] = (
            _validate_pt(patch["random_placed"], "khối ngẫu nhiên")
            if patch["random_placed"] is not None
            else None
        )
    if "random_measured" in patch:
        meta["random_measured"] = bool(patch["random_measured"])
    if "photo_opacity" in patch:
        meta["photo_opacity"] = max(0.0, min(1.0, float(patch["photo_opacity"])))
    if "notes" in patch:
        meta["notes"] = str(patch["notes"])[:400]
    return _write_meta(maps_dir, meta)


def delete_map(maps_dir: Path, map_id: str) -> str:
    mdir = _map_dir(maps_dir, validate_map_id(map_id, allow_official=False))
    if mdir.exists():
        shutil.rmtree(mdir)
    active = get_active_id(maps_dir)
    if active == map_id:
        return set_active_id(maps_dir, OFFICIAL_ID)
    return active


def build_sim_layout(maps_dir: Path, map_id: str):
    """Tạo đối tượng sim.arena.Layout đồng bộ từ bản đồ đang kích hoạt."""
    from sim import arena as A

    rec = get_map(maps_dir, map_id)
    if rec["id"] == OFFICIAL_ID:
        return A.Layout.official()
    return A.Layout(
        name=rec["id"],
        static_obstacles=[A.Obstacle(x, y, A.OBSTACLE_SIZE, "static") for x, y in rec["cubes"]],
        random_candidates=[(float(x), float(y)) for x, y in rec["random"]],
        random_obstacles=[A.Obstacle(rec["random_placed"][0], rec["random_placed"][1], A.OBSTACLE_SIZE, "random")]
        if rec["random_placed"]
        else [],
        candidates_measured=bool(rec["random_measured"]),
    )


def export_layout_json(maps_dir: Path, map_id: str) -> dict[str, Any]:
    rec = get_map(maps_dir, map_id)
    return {
        "_exported_by": "UET Team 16 Micromouse Hub",
        "name": rec["id"],
        "static_obstacles": [{"x": x, "y": y} for x, y in rec["cubes"]],
        "random_candidates": rec["random"],
        "random_obstacles": [{"x": rec["random_placed"][0], "y": rec["random_placed"][1]}]
        if rec["random_placed"]
        else [],
        "random_candidates_measured": bool(rec["random_measured"]),
    }


def _point_to_seg_dist(px: float, py: float, ax: float, ay: float, bx: float, by: float) -> float:
    dx, dy = bx - ax, by - ay
    l2 = dx * dx + dy * dy
    if l2 < 1e-9:
        return math.hypot(px - ax, py - ay)
    t = max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / l2))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def _dist_seg_to_square(ax: float, ay: float, bx: float, by: float, cx: float, cy: float, half: float = 5.0) -> float:
    """Khoảng cách nhỏ nhất (cm) từ đoạn đường đi tới cạnh ngoài khối vuông 10×10 cm."""
    best = math.inf
    for k in range(5):
        u = k / 4.0
        px = ax + (bx - ax) * u
        py = ay + (by - ay) * u
        dx = max(0.0, abs(px - cx) - half)
        dy = max(0.0, abs(py - cy) - half)
        d = math.hypot(dx, dy)
        if d < best:
            best = d
    return best


def compute_clearance(
    cubes: list[list[float]],
    random_placed: list[float] | None,
    path_points: list[list[float]],
) -> dict[str, Any]:
    """Đánh giá khoảng hở thân xe (nửa rộng xe ~4.1 cm) giữa đường chạy và các khối 10×10 cm."""
    all_obs: list[tuple[str, float, float]] = [(f"#{i + 1}", c[0], c[1]) for i, c in enumerate(cubes)]
    if random_placed is not None:
        all_obs.append(("Ngẫu nhiên", random_placed[0], random_placed[1]))

    if len(path_points) < 2 or not all_obs:
        return {"min_clearance_cm": None, "min_edge_dist_cm": None, "risky_cubes": [], "path_points": len(path_points)}

    robot_half = 4.1
    min_edge = math.inf
    risky: list[dict[str, Any]] = []

    for label, cx, cy in all_obs:
        d_edge = math.inf
        for i in range(len(path_points) - 1):
            ax, ay = path_points[i]
            bx, by = path_points[i + 1]
            # Bỏ qua khối ở xa đoạn đường theo bounding box nhanh
            if max(ax, bx) + 15.0 < cx - 5.0 or min(ax, bx) - 15.0 > cx + 5.0:
                continue
            if max(ay, by) + 15.0 < cy - 5.0 or min(ay, by) - 15.0 > cy + 5.0:
                continue
            d = _dist_seg_to_square(ax, ay, bx, by, cx, cy, 5.0)
            if d < d_edge:
                d_edge = d
        if not math.isfinite(d_edge):
            # Fallback khoảng cách trực tiếp tới các đỉnh đường đi
            d_edge = min(
                math.hypot(max(0.0, abs(px - cx) - 5.0), max(0.0, abs(py - cy) - 5.0))
                for px, py in path_points
            )
        if d_edge < min_edge:
            min_edge = d_edge
        clear = d_edge - robot_half
        if clear < 2.5:
            risky.append({
                "label": label,
                "x": cx,
                "y": cy,
                "edge_dist_cm": round(d_edge, 1),
                "clearance_cm": round(clear, 1),
                "level": "collision" if clear <= 0.0 else "tight",
            })

    risky.sort(key=lambda r: r["clearance_cm"])
    return {
        "min_edge_dist_cm": round(min_edge, 1) if math.isfinite(min_edge) else None,
        "min_clearance_cm": round(min_edge - robot_half, 1) if math.isfinite(min_edge) else None,
        "risky_cubes": risky,
        "path_points": len(path_points),
    }


def read_image_bytes(maps_dir: Path, map_id: str, kind: str) -> bytes:
    mid = validate_map_id(map_id, allow_official=False)
    mdir = _map_dir(maps_dir, mid)
    if kind == "rectified":
        f = mdir / "rectified.jpg"
        if not f.exists():
            raise FileNotFoundError("Chưa có ảnh đã phẳng hóa.")
        return f.read_bytes()
    if kind == "raw":
        f = mdir / "raw.jpg"
        if not f.exists():
            raise FileNotFoundError("Chưa có ảnh gốc.")
        meta = _read_meta(maps_dir, mid)
        rot = int(meta.get("rotation", 0)) % 360
        if rot == 0:
            return f.read_bytes()
        img = map_vision.load_and_normalize_image(f.read_bytes())
        return map_vision.encode_jpeg(map_vision.rotate_image(img, rot), quality=92)
    raise ValueError("Loại ảnh không hợp lệ.")
