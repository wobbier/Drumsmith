#!/usr/bin/env python3
"""Writes Assets/Venues/Mainframe/: a test venue inside a computer, drawn as text.

    python3 Tools/Venues/make_mainframe.py

The band has been pulled into the machine: a black floor ruled with a glowing grid, a stage of
circuit board, server towers with rows of status lamps behind it, blocks of data hanging over the
crowd, and the whole picture drawn as ASCII (VenueInfo.Picture; Docs/Venue-Authoring.md). A block
out to try the look on: boxes and lights only, no models. Deterministic: rerun = same bytes.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from venuegen import Scene, repo_root, write_venue_json  # noqa: E402

VOID = (0.02, 0.025, 0.03)
BOARD = (0.03, 0.16, 0.09)
CASE = (0.07, 0.08, 0.1)
CYAN = (0.1, 0.9, 1.0)
GREEN = (0.2, 1.0, 0.35)
MAGENTA = (1.0, 0.15, 0.8)
AMBER = (1.0, 0.65, 0.1)
LAMPS = (GREEN, CYAN, AMBER, MAGENTA)


def glow(s, name, parent, pos, size, color, level=3.0):
    return s.box(name, parent, pos, size, color, emissive=color, emissive_intensity=level, shadows=False)


def build():
    s = Scene(seed=4004)
    root = s.group("Mainframe")
    geo = s.group("Geometry", root)
    lights = s.group("Lights", root)
    marks = s.group("Markers", root)

    # The floor: black, ruled every two metres with lines of light.
    s.slab("Floor", geo, -16, 16, -0.2, 0.0, -20, 14, VOID, rough=0.4)
    grid = s.group("Grid", geo)
    for i, x in enumerate(range(-16, 17, 2)):
        glow(s, f"Grid X {i}", grid, (x, 0.01, -3), (0.06, 0.02, 34), CYAN, 2.0)
    for i, z in enumerate(range(-20, 15, 2)):
        glow(s, f"Grid Z {i}", grid, (0, 0.01, z), (32, 0.02, 0.06), CYAN, 2.0)

    # The stage: a circuit board with a lit edge, and the drummer's chip on it.
    s.slab("Stage Board", geo, -7.5, 7.5, 0, 0.5, 0, 8.5, BOARD, rough=0.5)
    glow(s, "Stage Edge", geo, (0, 0.5, -0.02), (15, 0.08, 0.08), GREEN, 4.0)
    for i, x in enumerate((-7.5, 7.5)):
        glow(s, f"Stage Side {i}", geo, (x, 0.5, 4.25), (0.08, 0.08, 8.5), GREEN, 4.0)
    s.slab("Drummer Chip", geo, -2.4, 2.4, 0.5, 0.85, 4.4, 8.3, CASE, metallic=0.6, rough=0.35)
    for i, x in enumerate((-2.0, -1.2, -0.4, 0.4, 1.2, 2.0)):
        glow(s, f"Chip Pin {i}", geo, (x, 0.6, 4.3), (0.25, 0.12, 0.3), AMBER, 3.0)
    # Traces running out from the chip across the board.
    for i, (x, z, w, d) in enumerate(((-4.6, 6.4, 4.4, 0.07), (4.6, 6.4, 4.4, 0.07), (-6.8, 4.0, 0.07, 4.8),
                                      (6.8, 4.0, 0.07, 4.8), (-3.2, 2.2, 0.07, 4.4), (3.2, 2.2, 0.07, 4.4))):
        glow(s, f"Trace {i}", geo, (x, 0.51, z), (w, 0.02, d), GREEN, 2.5)

    # Behind the band: server towers, each a column of status lamps.
    towers = s.group("Towers", geo)
    for t, x in enumerate((-13, -9.5, -6, 6, 9.5, 13)):
        height = (9, 7, 8, 8, 7, 9)[t]
        s.slab(f"Tower {t}", towers, x - 1.3, x + 1.3, 0, height, 10.5, 13, CASE, metallic=0.5, rough=0.4)
        for row in range(height - 1):
            for col in range(3):
                color = LAMPS[(t * 5 + row * 3 + col * 7) % len(LAMPS)]
                if (t + row * 2 + col) % 5 == 0:
                    continue
                glow(s, f"Lamp {t} {row} {col}", towers, (x - 0.8 + col * 0.8, 0.9 + row, 10.46), (0.5, 0.18, 0.06), color, 4.0)
    # The back of the case, and the screen the program plays on between the towers.
    s.slab("Back Plane", geo, -16, 16, 0, 11, 13.2, 13.5, VOID)
    s.slab("Screen Frame", geo, -4.4, 4.4, 2.6, 7.8, 12.2, 12.5, CASE, metallic=0.6, rough=0.3)
    s.screen("Screen", marks, (0, 5.2, 12.15), 8.2, 4.6, feed="Program", emissive=2.5)

    # Blocks of data hanging over the crowd and the wings.
    data = s.group("Data", geo)
    blocks = ((-10, 6.5, -6, 1.4, CYAN), (-5, 8.0, -11, 1.0, MAGENTA), (3, 7.2, -8, 1.2, GREEN), (9, 6.0, -4, 1.6, AMBER),
              (12, 8.5, -13, 1.1, CYAN), (-12, 9.0, -15, 1.3, GREEN), (-13, 4.5, 4, 1.2, MAGENTA), (13, 5.0, 5, 1.0, CYAN))
    for i, (x, y, z, size, color) in enumerate(blocks):
        s.box(f"Data Block {i}", data, (x, y, z), (size, size, size), color, rot=(20 + i * 17, i * 37, 10 + i * 9),
              emissive=color, emissive_intensity=1.5, shadows=False)

    # Lights. The washes and beams are cued by the show; the key keeps the band readable as text,
    # which needs light on a face more than a stage usually has.
    s.light("Wash Left", lights, (-5, 7, 0.5), "Spot", CYAN, 2600.0, 18, rot=(65, 20, 0), inner=28, outer=48, show="Wash", group=0)
    s.light("Wash Right", lights, (5, 7, 0.5), "Spot", MAGENTA, 2600.0, 18, rot=(65, -20, 0), inner=28, outer=48, show="Wash", group=0)
    s.light("Wash Back", lights, (0, 7.5, 9.5), "Spot", GREEN, 2200.0, 18, rot=(115, 0, 0), inner=30, outer=55, show="Wash", group=1)
    for i, x in enumerate((-6, -2, 2, 6)):
        s.light(f"Beam {i}", lights, (x, 8.5, 9.0), "Spot", (CYAN, GREEN)[i % 2], 5000.0, 30, rot=(140, x * 2.0, 0),
                inner=4, outer=8, show="Beam", group=i % 2)
    s.light("Spot Drums", lights, (0, 8, 1.5), "Spot", (1.0, 1.0, 1.0), 2400.0, 16, rot=(58, 0, 0), inner=10, outer=18, show="Spot")
    s.light("Strobe Left", lights, (-7, 6.5, 9), "Point", (1.0, 1.0, 1.0), 900.0, 22, show="Strobe", group=0)
    s.light("Strobe Right", lights, (7, 6.5, 9), "Point", (1.0, 1.0, 1.0), 900.0, 22, show="Strobe", group=1)
    s.light("Key", lights, (0, 4.5, -4), "Point", (0.85, 1.0, 0.95), 420.0, 24, show="Static", fog=0.0)
    s.light("House", lights, (0, 7, -10), "Point", (0.3, 0.9, 1.0), 260.0, 26, show="Static", fog=0.0)

    s.info(marks, "The Mainframe", "Drumsmith", outdoor=False, room_back=-20, room_ceiling=11, half_width=16,
           desk_z=-17, ambient=(0.0, 0.01, 0.012), fog_color=(0.0, 0.02, 0.015), haze=0.35, quiet_look=False,
           picture="Ascii")
    s.spot(marks, "Drummer", (0, 0.85, 6.6))
    s.spot(marks, "Guitar", (-3.8, 0.5, 3.0))
    s.spot(marks, "Bass", (3.8, 0.5, 3.2))
    s.spot(marks, "Vocals", (0, 0.5, 1.4))
    s.spot(marks, "Keys", (-5.6, 0.5, 5.8))
    s.crowd("Crowd", marks, (0, 0, -9), 22, 14, 160, posed_rows=3)
    s.camera_spot("Camera Wide", marks, (0, 3.0, -13), (0, 2.2, 5), "Wide", 55)
    s.camera_spot("Camera Crane", marks, (-9, 7.5, -10), (0, 1.8, 4), "Crane", 50)
    s.camera_spot("Camera Desk", marks, (0, 2.4, -17), (0, 2.0, 5), "Desk", 30)
    return s


def main():
    folder = os.path.join(repo_root(), "Assets", "Venues", "Mainframe")
    build().write(os.path.join(folder, "Mainframe.lvl"))
    write_venue_json(folder, "The Mainframe", "Mainframe.lvl")
    print("wrote", folder)


if __name__ == "__main__":
    main()
