"""Giao diện Hub (web/index.html, web/cu.html, web/assets): chạy offline, đúng lệnh của firmware/xe.

Gọi thẳng hàm route và kiểm file trên đĩa, không cần TestClient (gói httpx).
"""
import asyncio
import re

import server

ASSET_RE = re.compile(r"""(?:href|src)="/assets/([^"]+)\"""")
FONT_RE = re.compile(r"""url\('/assets/([^']+)'\)""")


def _page(route) -> str:
    return asyncio.run(route()).body.decode("utf-8")


def test_index_uses_only_local_assets_that_exist():
    html = _page(server.index)
    assets = set(ASSET_RE.findall(html))
    assert {"app.js", "hub.css", "map_renderer.js", "fonts/fonts.css", "logo_uet.svg"} <= assets
    for a in assets:
        assert (server.ASSETS_DIR / a).is_file(), a
    # chỉ link ra ngoài là trang repo; không tải script, CSS hay font từ mạng
    assert not re.search(r"""(?:src|href)="https?://[^"]+\.(?:js|css|woff2?)\"""", html)


def test_fonts_are_bundled():
    css = (server.ASSETS_DIR / "fonts" / "fonts.css").read_text(encoding="utf-8")
    fonts = FONT_RE.findall(css)
    assert fonts
    for f in fonts:
        assert (server.ASSETS_DIR / f).is_file(), f


def test_line_sensor_controls_use_commands_firmware_xe_accepts():
    """firmware/xe không có tham số LINE_THR / YAW_K: ngưỡng vạch học bằng $CAL,LINE."""
    for text in (_page(server.index), _page(server.index_cu),
                 (server.ASSETS_DIR / "app.js").read_text(encoding="utf-8")):
        assert "LINE_THR" not in text
        assert "YAW_K" not in text
    assert "$CAL,LINE" in _page(server.index)
    assert "$CAL,LINE" in _page(server.index_cu)


def test_main_routes_exist_and_old_map_studio_is_gone():
    paths = {getattr(r, "path", None) for r in server.app.routes}
    assert {"/", "/cu", "/api/status", "/api/map", "/api/params", "/assets"} <= paths
    assert "/api/maps" not in paths
