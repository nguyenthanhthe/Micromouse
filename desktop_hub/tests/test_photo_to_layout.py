"""Unit tests for scripts/photo_to_layout.py (homography, validation, overlay CLI)."""

from __future__ import annotations

import json
import sys
from pathlib import Path

import pytest

cv2 = pytest.importorskip("cv2", reason="cần gói opencv-python (pip install opencv-python)")
import numpy as np  # noqa: E402

REPO = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO / "scripts"))

import photo_to_layout as ptl  # noqa: E402


def test_official_layout_passes_validation():
    official = REPO / "sim" / "layouts" / "official_2026-10-12.json"
    data = json.loads(official.read_text(encoding="utf-8"))
    assert ptl.validate_layout_dict(data) == []
    assert ptl.main(["check", "--layout", str(official)]) == 0


def test_validation_rejects_uvoid_overlap_and_oob():
    bad = ptl.build_layout_dict(
        "bad",
        statics=[
            (90.0, 30.0),    # inside U-void
            (2.0, 15.0),     # out of left bound
            (145.0, 45.0),
            (148.0, 45.0),   # overlaps previous cube
        ],
        candidates=[
            (50.0, 50.0),    # outside right wing O4/O5
            (145.0, 46.0),   # overlaps static cube
        ],
        source_note="unit test",
    )
    errs = ptl.validate_layout_dict(bad)
    assert len(errs) >= 5


def test_homography_round_trip_submillimeter_accuracy():
    # Synthetic oblique perspective camera projection of the 180x120 cm arena
    corners_photo = np.array([
        [120.0, 920.0],   # BL (0, 0)
        [1480.0, 960.0],  # BR (180, 0)
        [1280.0, 180.0],  # TR (180, 120)
        [310.0, 140.0],   # TL (0, 120)
    ], dtype=np.float32)
    H = ptl.compute_homography(corners_photo)
    H_inv = np.linalg.inv(H)

    # Check corners and interior cube centers map back within < 0.05 cm
    test_pts = [(0.0, 0.0), (180.0, 0.0), (180.0, 120.0), (0.0, 120.0), (125.0, 85.0), (145.0, 45.0), (19.5, 10.0)]
    for x_cm, y_cm in test_pts:
        u_w, v_w = ptl.cm_to_px(x_cm, y_cm)
        p_raw = cv2.perspectiveTransform(np.array([[[u_w, v_w]]], dtype=np.float32), H_inv)[0, 0]
        rx, ry = ptl.photo_pt_to_cm(H, float(p_raw[0]), float(p_raw[1]))
        assert abs(rx - x_cm) < 0.05
        assert abs(ry - y_cm) < 0.05


def test_cli_warp_and_verify_round_trip(tmp_path):
    raw_img = np.full((1080, 1600, 3), 240, dtype=np.uint8)
    raw_path = tmp_path / "arena.png"
    cv2.imwrite(str(raw_path), raw_img)

    warped_path = tmp_path / "warped.png"
    overlay_path = tmp_path / "overlay.png"
    official = REPO / "sim" / "layouts" / "official_2026-10-12.json"

    rc = ptl.main([
        "warp", str(raw_path),
        "--corners", "120,920", "1480,960", "1280,180", "310,140",
        "--out", str(warped_path),
    ])
    assert rc == 0
    w_img = cv2.imread(str(warped_path))
    assert w_img is not None and w_img.shape == (ptl.WARP_H, ptl.WARP_W, 3)

    rc2 = ptl.main([
        "verify", str(raw_path),
        "--corners", "120,920", "1480,960", "1280,180", "310,140",
        "--layout", str(official),
        "--out", str(overlay_path),
    ])
    assert rc2 == 0
    o_img = cv2.imread(str(overlay_path))
    assert o_img is not None and o_img.shape == (ptl.WARP_H, ptl.WARP_W, 3)
