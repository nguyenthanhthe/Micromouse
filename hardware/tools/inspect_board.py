#!/usr/bin/env python3
"""Inspect the Mircomouse PCB: nets, pads, footprints, tracks, zones, edge cuts.

Usage: python.exe inspect_board.py [board.kicad_pcb] [--pads] [--nets] [--fp]
"""
import sys
import json
from collections import defaultdict

import pcbnew


def mm(v):
    return round(pcbnew.ToMM(v), 4)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    flags = {a for a in sys.argv[1:] if a.startswith("--")}
    path = args[0] if args else "hardware/Mircomouse.kicad_pcb"
    board = pcbnew.LoadBoard(path)

    print("=" * 78)
    print("BOARD:", path)
    print("=" * 78)

    # --- Edge cuts bbox ---
    bbox = board.GetBoardEdgesBoundingBox()
    print(f"Edge.Cuts bbox: X {mm(bbox.GetX())} .. {mm(bbox.GetRight())}  "
          f"(W {mm(bbox.GetWidth())})")
    print(f"                Y {mm(bbox.GetY())} .. {mm(bbox.GetBottom())}  "
          f"(H {mm(bbox.GetHeight())})")

    # --- Tracks / vias ---
    tracks = list(board.GetTracks())
    segs = [t for t in tracks if t.Type() == pcbnew.PCB_TRACE_T]
    vias = [t for t in tracks if t.Type() == pcbnew.PCB_VIA_T]
    print(f"\nTracks: {len(segs)} segments, {len(vias)} vias")
    for t in segs:
        print(f"  SEG {t.GetNetname():<18} w={mm(t.GetWidth()):.2f} "
              f"{t.GetLayerName()} ({mm(t.GetStart().x)},{mm(t.GetStart().y)})"
              f"->({mm(t.GetEnd().x)},{mm(t.GetEnd().y)})")
    for t in vias:
        print(f"  VIA {t.GetNetname():<18} d={mm(t.GetWidth()):.2f} "
              f"drill={mm(t.GetDrillValue()):.2f} "
              f"({mm(t.GetPosition().x)},{mm(t.GetPosition().y)})")

    # --- Zones ---
    zones = board.Zones()
    print(f"\nZones: {len(zones)}")
    for z in zones:
        print(f"  ZONE net={z.GetNetname()} layers={z.GetLayerSet().FmtHex()} "
              f"uuid={z.m_Uuid.AsString()}")

    # --- Footprints / pads ---
    fps = board.GetFootprints()
    print(f"\nFootprints: {len(fps)}")
    pad_count = 0
    gnd_pads = []
    nc_pads = []
    net_pads = defaultdict(list)

    if "--fp" in flags or "--pads" in flags:
        for fp in sorted(fps, key=lambda f: f.GetReference()):
            pos = fp.GetPosition()
            print(f"  {fp.GetReference():<8} {fp.GetValue():<28} "
                  f"({mm(pos.x):8.3f},{mm(pos.y):8.3f}) rot={fp.GetOrientationDegrees():7.1f} "
                  f"layer={fp.GetLayerName()} pads={fp.GetPadCount()}")

    for fp in fps:
        for p in fp.Pads():
            pad_count += 1
            net = p.GetNetname()
            net_pads[net].append(f"{fp.GetReference()}:{p.GetNumber()}")
            if net == "GND":
                gnd_pads.append((fp.GetReference(), p.GetNumber(),
                                 mm(p.GetPosition().x), mm(p.GetPosition().y),
                                 p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD,
                                 p.GetLayerName()))
            if net == "":
                nc_pads.append(f"{fp.GetReference()}:{p.GetNumber()}")

    print(f"\nTotal pads: {pad_count}")
    print(f"Unconnected (no-net) pads: {len(nc_pads)}")
    if nc_pads:
        print("  " + ", ".join(sorted(nc_pads)))

    print(f"\nNets ({len(net_pads)}):")
    for net in sorted(net_pads, key=lambda n: (n == "", n)):
        members = net_pads[net]
        print(f"  {net or '<no-net>':<20} {len(members):>3}  {', '.join(sorted(members))}")

    # --- Ratsnest / connectivity ---
    board.BuildConnectivity()
    conn = board.GetConnectivity()
    unconnected = conn.GetUnconnectedCount(True)
    print(f"\nUnconnected ratsnest items: {unconnected}")

    # --- Netclass info ---
    print("\nNet classes:")
    ds = board.GetDesignSettings()
    for name, nc in ds.GetNetClasses().items():
        print(f"  {name:<22} width={mm(nc.GetTrackWidth()):.2f} "
              f"clear={mm(nc.GetClearance()):.2f} "
              f"via={mm(nc.GetViaDiameter()):.2f}/{mm(nc.GetViaDrill()):.2f}")

    print("\nBoard-level limits:")
    print(f"  min clearance = {mm(ds.m_MinClearance)}")
    print(f"  min track     = {mm(ds.m_TrackMinWidth)}")
    print(f"  min via drill = {mm(ds.m_ViasMinSize)} / {mm(ds.m_MinThroughDrill)}")


if __name__ == "__main__":
    main()
