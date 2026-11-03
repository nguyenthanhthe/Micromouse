"""Đường lái mẫu: nhận dòng $RP từ xe và sinh đường cho Lượt 2."""
import json
import random
import sys
from functools import reduce
from operator import xor
from pathlib import Path

import pytest

from core.taught import TaughtCollector

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO))
sys.path.insert(0, str(REPO / "firmware" / "tools"))


def _line(body: str) -> str:
    return f"${body}*{reduce(xor, body.encode(), 0):02X}"


# ---- nhận dòng ---------------------------------------------------------------
def test_collector_gets_all_points_in_any_order_and_saves(tmp_path):
    c = TaughtCollector()
    assert c.feed(_line("RP,1,2,-20,35")) and not c.complete
    assert c.missing() == [0]
    assert c.feed(_line("RP,0,2,0,0")) and c.complete
    p = tmp_path / "t.json"
    c.save(p)
    assert json.loads(p.read_text())["points_mm"] == [[0, 0], [-20, 35]]


def test_collector_drops_corrupt_lines_and_passes_other_lines():
    c = TaughtCollector()
    assert c.feed("$RP,0,2,5,5*01")               # sai checksum: nuốt, không lấy
    assert c.feed("$RP,0,2,5")                    # dòng đứt do mất byte
    assert c.points == {}
    assert not c.feed("# boot: reset=SOFT, up 1 s")
    assert not c.feed(_line("ACK,REC,STOP,3"))


def test_collector_ack_alone_means_an_empty_recording():
    c = TaughtCollector()
    assert not c.feed(_line("ACK,REC,DUMP,0"))    # vẫn hiện ở log như ACK khác
    assert c.complete and c.total == 0


def _bare_engine(lost: set[int], total: int):
    """Engine thật, 'xe' giả: mỗi lần xin thì trả điểm từ `from`, mất các dòng trong `lost` một lần."""
    from core.ble_engine import BleEngine

    e = BleEngine(mock=True)
    e.state = "connected"
    sent = []

    def send_ascii(text):
        sent.append(text)
        for i in range(int(text.rsplit(",", 1)[1]), total):
            if i in lost:
                lost.discard(i)
                continue
            e.taught.feed(_line(f"RP,{i},{total},{i * 20},{i * 10}"))
        e.taught.feed(_line(f"ACK,REC,DUMP,{total}"))

    e.send_ascii = send_ascii
    return e, sent


def test_pull_asks_again_from_the_first_lost_point(tmp_path):
    e, sent = _bare_engine({3, 7}, 10)
    ok, text = e.pull_taught(tmp_path, quiet_s=0.05)
    assert ok, text
    assert sent == ["$REC,DUMP,0", "$REC,DUMP,3"]
    saved = json.loads(next(tmp_path.glob("taught_*.json")).read_text())
    assert saved["points_mm"][7] == [140, 70] and len(saved["points_mm"]) == 10


def test_pull_reports_an_empty_recording(tmp_path):
    e, _ = _bare_engine(set(), 0)
    ok, text = e.pull_taught(tmp_path, quiet_s=0.05)
    assert not ok and "$REC,START" in text
    assert not list(tmp_path.glob("taught_*.json"))


def test_pull_refuses_without_a_connection(tmp_path):
    from core.ble_engine import BleEngine

    ok, text = BleEngine(mock=True).pull_taught(tmp_path)
    assert not ok and "kết nối" in text


# ---- sinh đường --------------------------------------------------------------
@pytest.fixture(scope="module")
def good_path():
    """Đường giải sẵn, lệch nhẹ như tay lái, trong hệ START (mm, cách nhau 2 cm)."""
    from sim import arena as A
    from sim.solver import golden_route

    route, _ = golden_route(A.Layout.official(), "vote")
    x0, y0 = route["path"][0]
    rng = random.Random(1)
    pts = [[round((x - x0) * 10 + rng.uniform(-1.5, 1.5)), round((y - y0) * 10 + rng.uniform(-1.5, 1.5))]
           for x, y in route["path"][::2]]
    pts[0] = [0, 0]                        # xe luôn ghi điểm đầu đúng tại gốc
    return pts


def _gen(tmp_path, pts, *extra):
    import gen_golden_path as G

    src = tmp_path / "taught.json"
    src.write_text(json.dumps({"points_mm": pts}))
    out = tmp_path / "out.c"
    return G.main(["--taught", str(src), "--out", str(out), *extra]), out


def test_good_taught_path_makes_a_table(tmp_path, good_path):
    rc, out = _gen(tmp_path, good_path)
    assert rc == 0
    text = out.read_text(encoding="utf-8")
    assert "g_golden_path" in text and "g_bypass_paths" in text
    assert "{ 195, -70 }" in text


def test_reversing_is_rejected(tmp_path, good_path, capsys):
    pts = good_path[:60] + good_path[59:49:-1] + good_path[50:]
    rc, out = _gen(tmp_path, pts)
    assert rc == 1 and not out.exists()
    assert "backed up" in capsys.readouterr().out


def test_stopping_before_the_finish_is_rejected(tmp_path, good_path, capsys):
    rc, out = _gen(tmp_path, good_path[:-15])
    assert rc == 1 and not out.exists()
    assert "past the finish" in capsys.readouterr().out


def test_path_through_a_cube_is_rejected(tmp_path, good_path, capsys):
    """Lệch cả đường 8 cm sang phải là đi vào khối (30,35)."""
    rc, out = _gen(tmp_path, [[x + 80, y] for x, y in good_path])
    assert rc == 1 and not out.exists()
    assert "no file written" in capsys.readouterr().out
