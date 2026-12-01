"""/api/map: bản đồ trên dashboard phải khớp layout của sim và đường trong firmware."""
import json
from pathlib import Path

from server import map_payload

ROOT = Path(__file__).resolve().parents[2]


def test_map_has_the_official_layout_and_the_golden_path(tmp_path):
    m = map_payload(ROOT, tmp_path)
    assert len(m["cubes"]) == 17
    assert m["random"] == [[145.0, 65.0], [155.0, 95.0]]
    assert m["random_measured"] is True
    assert m["part_lines"]
    assert m["taught"] is None
    assert m["golden"][0] == [30.0, -7.0]             # (0,0) của firmware là g_goc_duong_tren_san (30/11: giữa Ô 1)
    assert 120.0 <= m["golden"][-1][0] <= 180.0       # kết thúc ở chân chữ U bên đích


def test_map_takes_the_newest_taught_file_in_arena_coordinates(tmp_path):
    (tmp_path / "taught_20261101_000000.json").write_text(json.dumps({"points_mm": [[0, 0]]}), encoding="utf-8")
    (tmp_path / "taught_20261102_000000.json").write_text(json.dumps({"points_mm": [[0, 0], [10, 100]]}), encoding="utf-8")
    t = map_payload(ROOT, tmp_path)["taught"]
    assert t["name"] == "taught_20261102_000000"
    assert t["points"] == [[30.0, -7.0], [31.0, 3.0]]


def test_map_survives_a_corrupt_taught_file(tmp_path):
    (tmp_path / "taught_20261102_000000.json").write_text("{", encoding="utf-8")
    assert map_payload(ROOT, tmp_path)["taught"] is None
