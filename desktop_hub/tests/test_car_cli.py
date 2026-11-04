"""Tổng kết telemetry của cli/car.py."""
from cli.car import CM_PER_COUNT, analyze


def _f(tseq, state="RUN", enc=(40, 40), tof=(100, 90, 80, 70), vbat=7.6, failsafe=False, dn=0):
    return {"tseq": tseq, "state": state, "enc_l": enc[0], "enc_r": enc[1], "tof_cm": list(tof),
            "vbat_v": vbat, "failsafe": failsafe, "dn_lost": dn, "yaw_deg": 12.5}


def test_empty_is_reported():
    assert analyze([], ["# x"])["frames"] == 0


def test_summary():
    r = analyze([_f(254, "START_DELAY", enc=(0, 0)), _f(255, tof=(50, 90, 80, 70)), _f(2, vbat=7.1, failsafe=True, dn=3),
                 _f(3, "FINISHED", enc=(0, 0))], ["# FINISH"])
    assert r["states"] == ["START_DELAY", "RUN", "FINISHED"]
    assert r["end_state"] == "FINISHED"
    assert r["frames_missed"] == 2                       # 255 -> 2 qua vòng 0: mất 0 và 1
    assert abs(r["distance_cm"] - 80 * CM_PER_COUNT) < 0.1
    assert r["tof_min_cm"]["diag_l"] == 50 and r["tof_min_cm"]["diag_r"] == 70
    assert r["vbat_min_v"] == 7.1 and r["failsafe_frames"] == 1 and r["dn_lost"] == 0
