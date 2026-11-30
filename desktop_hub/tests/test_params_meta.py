"""Bảng tham số dashboard khớp firmware, nhận $P từ xe, lưu hồ sơ."""
import re
from pathlib import Path

from core import params_meta
from core.ble_engine import BleEngine

REPO = Path(__file__).resolve().parents[2]


def _firmware_table():
    src = (REPO / "firmware" / "control" / "params.c").read_text(encoding="utf-8")
    out = {}
    for name, lo, hi in re.findall(r'P\("(\w+)",\s*\w+,\s*\w+,\s*([-\d.]+)f?,\s*([-\d.]+)f?\)', src):
        out[name] = (float(lo), float(hi))
    return out


def test_every_firmware_param_is_on_the_dashboard_and_ranges_match():
    table = _firmware_table()
    assert len(table) >= 32
    assert {"LINE_EN", "LINE_THR", "YAW_K"} <= params_meta.known_names()
    assert params_meta.known_names() == set(table)
    for g in params_meta.GROUPS:
        for p in g["params"]:
            assert (p["min"], p["max"]) == table[p["name"]], p["name"]
    for pname, pvals in params_meta.BUILTIN_PRESETS.items():
        for k, v in pvals.items():
            assert k in table, f"Preset {pname} has unknown param {k}"
            lo, hi = table[k]
            assert lo <= v <= hi, f"Preset {pname}.{k}={v} outside [{lo}, {hi}]"


def _line(body: str) -> str:
    cs = 0
    for b in body.encode():
        cs ^= b
    return f"${body}*{cs:02X}"


def test_chip_param_lines_update_values_and_a_bad_checksum_is_ignored():
    e = BleEngine(mock=True)
    assert e._feed_param(_line("P,FENCE,15.00000"))
    assert e.params["FENCE"] == 15.0
    assert not e._feed_param("$P,FENCE,99.0*00")
    assert e.params["FENCE"] == 15.0
    assert not e._feed_param(_line("ACK,GET,28"))     # vẫn hiện trong log chip
    assert e._params_total == 28
    assert e.status_dict()["params"]["FENCE"] == 15.0


def test_profiles_round_trip_and_delete(tmp_path):
    f = tmp_path / "p.json"
    assert params_meta.load_profiles(f) == {}
    assert params_meta.save_profile(f, "san nha", {"CRUISE": 10, "X": "bad"}) == {"san nha": {"CRUISE": 10.0}}
    assert params_meta.load_profiles(f)["san nha"]["CRUISE"] == 10.0
    assert params_meta.save_profile(f, "san nha", None) == {}
    f.write_text("not json", encoding="utf-8")
    assert params_meta.load_profiles(f) == {}
