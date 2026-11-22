"""Kiểm thử giao diện 4 tab Pit-Wall Instrument, tài nguyên tĩnh và hợp đồng /api/map."""
from fastapi.testclient import TestClient

import server


def test_index_has_hardware_guard_offline_assets_and_no_bloat():
    client = TestClient(server.app)
    r = client.get("/")
    assert r.status_code == 200
    html = r.text
    assert "Không làm hỏng phần cứng cho tới hôm thi" in html
    assert "SENS2 NGẮT · CHỈ DÙNG SENS1 (PB0)" in html
    for asset in (
        "/assets/logo_uet.svg",
        "/assets/fonts/fonts.css",
        "/assets/hub.css",
        "/assets/map_renderer.js",
        "/assets/app.js",
    ):
        assert asset in html
    assert "map_studio.js" not in html
    assert "Bản đồ ảnh" not in html
    assert "Độc quyền" not in html


def test_static_assets_and_fonts_serve_offline():
    client = TestClient(server.app)
    for asset in (
        "/assets/logo_uet.svg",
        "/assets/fonts/fonts.css",
        "/assets/hub.css",
        "/assets/map_renderer.js",
        "/assets/app.js",
    ):
        res = client.get(asset)
        assert res.status_code == 200, asset


def test_api_map_returns_official_layout_with_clearance_and_no_studio_routes(tmp_path, monkeypatch):
    monkeypatch.setattr(server, "LOGS_DIR", tmp_path)
    client = TestClient(server.app)
    r = client.get("/api/map")
    assert r.status_code == 200
    data = r.json()
    assert len(data["cubes"]) == 17
    assert len(data["random"]) == 4
    assert data["part_lines"]
    assert data["golden"]
    assert data["clearance"]["min_clearance_cm"] is not None
    assert data["clearance"]["min_clearance_cm"] > 0.0

    assert client.get("/api/maps").status_code == 404
