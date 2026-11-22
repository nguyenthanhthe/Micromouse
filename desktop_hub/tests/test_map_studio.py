"""Kiểm thử Studio Bản đồ Ảnh thực tế: CV phẳng hóa, nhận diện khối, API CRUD & ArenaSim sync."""
from __future__ import annotations

import io
import json
import math
import sys
from pathlib import Path

import cv2
import numpy as np
import pytest
from fastapi.testclient import TestClient
from PIL import Image

HUB_DIR = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HUB_DIR))

import server  # noqa: E402
from core import map_manager, map_vision  # noqa: E402
from core.ble_engine import BleEngine  # noqa: E402


def _make_synthetic_arena_photo(
    cubes_cm: list[tuple[float, float]],
    perspective: bool = True,
) -> tuple[bytes, list[list[float]]]:
    """Tạo ảnh sa bàn 180×120 cm có băng dính đen + khối màu, tùy chọn biến dạng phối cảnh."""
    w, h = 1800, 1200
    canvas = np.full((h, w, 3), (235, 236, 232), dtype=np.uint8)  # sàn gạch sáng

    # Đường mạch gạch 60×60 cm
    for x in (600, 1200):
        cv2.line(canvas, (x, 0), (x, h), (208, 210, 206), 3)
    cv2.line(canvas, (0, 600), (w, 600), (208, 210, 206), 3)

    # Vùng cấm [60..120] × [0..60] cm -> px x: 600..1200, y: 600..1200
    cv2.rectangle(canvas, (600, 600), (1200, 1200), (218, 215, 224), -1)

    # Băng dính đen ngoài biên (rộng ~18 px)
    cv2.rectangle(canvas, (0, 0), (w - 1, h - 1), (18, 18, 20), 22)
    cv2.line(canvas, (600, 600), (600, 1200), (18, 18, 20), 22)
    cv2.line(canvas, (600, 600), (1200, 600), (18, 18, 20), 22)
    cv2.line(canvas, (1200, 600), (1200, 1200), (18, 18, 20), 22)

    # Vạch xuất phát xanh lá & vạch đích vàng
    cv2.line(canvas, (10, 1192), (590, 1192), (60, 185, 80), 14)
    cv2.line(canvas, (1210, 1192), (1790, 1192), (40, 180, 230), 14)

    # Vẽ các khối xốp 10×10 cm (100×100 px) có độ tương phản với sàn
    colors = [(45, 95, 215), (175, 75, 55), (55, 135, 195), (90, 80, 165), (40, 125, 95)]
    for idx, (cx, cy) in enumerate(cubes_cm):
        px = int(round(cx * 10))
        py = int(round((120.0 - cy) * 10))
        col = colors[idx % len(colors)]
        cv2.rectangle(canvas, (px - 50, py - 50), (px + 50, py + 50), col, -1)
        cv2.rectangle(canvas, (px - 50, py - 50), (px + 50, py + 50), (35, 35, 35), 3)

    if not perspective:
        return map_vision.encode_jpeg(canvas, 92), [[0.0, 0.0], [1.0, 0.0], [1.0, 1.0], [0.0, 1.0]]

    # Chiếu phối cảnh lên nền bàn tối 1600×1100 px như ảnh chụp điện thoại
    out_w, out_h = 1600, 1100
    bg = np.full((out_h, out_w, 3), (48, 52, 58), dtype=np.uint8)
    src = np.array([[0, 0], [w, 0], [w, h], [0, h]], dtype=np.float32)
    dst_px = np.array([[220, 140], [1390, 115], [1480, 960], [130, 930]], dtype=np.float32)
    M = cv2.getPerspectiveTransform(src, dst_px)
    warped = cv2.warpPerspective(canvas, M, (out_w, out_h), borderValue=(48, 52, 58))
    mask = np.zeros((out_h, out_w), dtype=np.uint8)
    cv2.fillConvexPoly(mask, dst_px.astype(np.int32), 255)
    bg[mask > 0] = warped[mask > 0]
    norm_corners = [[round(float(p[0] / out_w), 5), round(float(p[1] / out_h), 5)] for p in dst_px]
    return map_vision.encode_jpeg(bg, 92), norm_corners


def test_exif_transpose_and_rotation():
    raw, _ = _make_synthetic_arena_photo([(30.0, 35.0)], perspective=False)
    pil = Image.open(io.BytesIO(raw))
    exif = pil.getexif()
    exif[274] = 6  # Orientation: Rotate 90 CW
    buf = io.BytesIO()
    pil.save(buf, format="JPEG", exif=exif)
    arr = map_vision.load_and_normalize_image(buf.getvalue())
    # Ảnh gốc 1800×1200 xoay EXIF thành 1200×1800 (cao > rộng)
    assert arr.shape[0] > arr.shape[1]


def test_perspective_warp_and_obstacle_detection_recovery():
    expected = [(5.0, 15.0), (30.0, 35.0), (85.0, 100.0), (145.0, 45.0), (175.0, 25.0)]
    raw_bytes, exact_corners = _make_synthetic_arena_photo(expected, perspective=True)
    img = map_vision.load_and_normalize_image(raw_bytes)

    det_c = map_vision.auto_detect_arena_corners(img)
    assert det_c["detected"] is True
    for i in range(4):
        assert math.hypot(det_c["corners"][i][0] - exact_corners[i][0],
                          det_c["corners"][i][1] - exact_corners[i][1]) < 0.03

    rect = map_vision.warp_arena_photo(img, exact_corners, rotation=0, enhance=True)
    assert rect.shape == (1200, 1800, 3)

    det_obs = map_vision.detect_obstacles_from_rectified(rect, sensitivity=0.5, snap_cm=5.0)
    assert det_obs["count"] == len(expected)
    for ex, ey in expected:
        assert any(math.hypot(cx - ex, cy - ey) <= 3.0 for cx, cy in det_obs["cubes"]), (
            f"Thiếu khối ({ex}, {ey}) trong {det_obs['cubes']}"
        )


def test_api_map_studio_crud_and_sim_sync(tmp_path, monkeypatch):
    fake_logs = tmp_path / "logs"
    fake_logs.mkdir()
    monkeypatch.setattr(server, "LOGS_DIR", fake_logs)

    eng = BleEngine(mock=True)
    monkeypatch.setattr(server, "engine", eng)
    try:
        client = TestClient(server.app)

        # Giao diện chính & tài nguyên offline Team 16 · UET
        home = client.get("/")
        assert home.status_code == 200
        assert "Team 16 · UET" in home.text
        assert "Không làm hỏng phần cứng cho tới hôm thi" in home.text
        for asset in ("/assets/logo_uet.svg", "/assets/fonts/fonts.css", "/assets/hub.css",
                      "/assets/map_renderer.js", "/assets/map_studio.js", "/assets/app.js"):
            assert client.get(asset).status_code == 200

        # Danh sách bản đồ khởi tạo chỉ có official
        r = client.get("/api/maps")
        assert r.status_code == 200 and r.json()["active_map_id"] == "official"

        # Upload ảnh chụp sân nghiêng
        expected = [(30.0, 35.0), (85.0, 100.0), (145.0, 45.0)]
        raw_bytes, exact_corners = _make_synthetic_arena_photo(expected, perspective=True)
        r = client.post(
            "/api/maps/upload",
            files={"file": ("san_thi_uet.jpg", raw_bytes, "image/jpeg")},
            data={"name": "Sân thi UET sáng"},
        )
        assert r.status_code == 200
        mid = r.json()["map"]["id"]
        assert mid != "official"
        assert r.json()["map"]["has_photo"] is True

        # Hiệu chỉnh lại 4 góc + tự nhận diện
        r = client.post(f"/api/maps/{mid}/calibrate", json={
            "corners": exact_corners,
            "rotation": 0,
            "enhance": True,
            "auto_detect": True,
            "sensitivity": 0.5,
            "snap_cm": 5.0,
        })
        assert r.status_code == 200
        assert len(r.json()["map"]["cubes"]) == 3

        # Ảnh gốc và ảnh phẳng hóa phục vụ thành công
        assert client.get(f"/api/maps/{mid}/raw").status_code == 200
        assert client.get(f"/api/maps/{mid}/image").status_code == 200

        # Sửa thêm 1 khối và đặt khối ngẫu nhiên Lượt 2
        cubes = r.json()["map"]["cubes"] + [[155.0, 105.0]]
        r = client.put(f"/api/maps/{mid}", json={"cubes": cubes, "random_placed": [125.0, 20.0]})
        assert r.status_code == 200
        assert len(r.json()["map"]["cubes"]) == 4
        assert r.json()["map"]["random_placed"] == [125.0, 20.0]

        # ArenaSim (--mock) đã tự đồng bộ theo bản đồ mới!
        assert len(eng.sim.layout.static_obstacles) == 4
        assert len(eng.sim.layout.random_obstacles) == 1

        # Kiểm tra clearance & export JSON
        clr = client.get(f"/api/maps/{mid}/clearance").json()
        assert clr["ok"] is True and clr["golden"]["min_clearance_cm"] is not None
        exp = client.get(f"/api/maps/{mid}/export").json()
        assert len(exp["static_obstacles"]) == 4
        assert len(exp["random_obstacles"]) == 1

        # Tạo bản đồ rỗng, kích hoạt, rồi quay lại official và xóa
        r2 = client.post("/api/maps/create", json={"name": "Bản trống", "clone_official": False})
        assert r2.status_code == 200
        mid2 = r2.json()["map"]["id"]
        assert client.get("/api/map").json()["cubes"] == []

        assert client.post("/api/maps/official/activate").status_code == 200
        assert len(eng.sim.layout.static_obstacles) == 17

        # Chặn path traversal và chặn xóa official
        assert client.delete("/api/maps/official").status_code == 400
        assert client.get("/api/maps/..%2Fsecret/image").status_code in (400, 404)

        assert client.delete(f"/api/maps/{mid}").status_code == 200
        assert client.delete(f"/api/maps/{mid2}").status_code == 200
        assert client.get("/api/maps").json()["active_map_id"] == "official"
    finally:
        eng.mock_robot.stop()
