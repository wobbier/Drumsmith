#!/usr/bin/env python3
"""Writes Assets/Hideout/RecordsTest.lvl: a bare test room with one record display of each kind
(Docs/Hideout-and-Progression.md → The room's record displays), for checking the collection's
displays without dressing a real room. It is no tier's scene; load it with

    --hideout-room Assets/Hideout/RecordsTest.lvl --profile <scratch profile>

Every storage unit in Progression.json's Collection block has a run here, on a plinth labelled
with its id (the plinth goes with the run until the unit is in the room; give the profile
HideoutTier 3 to have every unit's room). The back wall has the most-played wall in frames and a
second, bare and crooked, from rank 10; a turntable stands front left, a pile of tapes on it. A
records station (COLLECTION) looks at the runs and opens the collection panel.

    python3 Tools/Hideout/make_records_test.py

Room space as the real rooms: metres, the floor at y = 0, the overview camera at the -z end
looking along +z, right is +x from there.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "Venues"))
from venuegen import Scene, repo_root  # noqa: E402
from hideoutgen import MARKER, record_display, records_station, scrawl, station, view, WOOD  # noqa: E402

W, D, TOP = 8.4, 6.2, 3.2
WALL = (0.62, 0.6, 0.56)
FLOOR = (0.3, 0.29, 0.28)
INK = (0.08, 0.08, 0.1)

# (unit id, capacity, x): tape units in the front row, vinyl units behind.
TAPES = [("tape-stack", 3, -3.2), ("tape-shoebox", 17, -1.6), ("tape-crate", 20, 0.0), ("tape-rack", 40, 1.6), ("tape-wall", 80, 3.2)]
VINYL = [("vinyl-lean", 5, -3.2), ("vinyl-crate", 15, -1.6), ("vinyl-cabinet", 20, 0.0), ("vinyl-shelves", 40, 1.6), ("vinyl-wall", 80, 3.2)]
TAPE_ROW_Z, VINYL_ROW_Z = 1.9, 4.0


def plinth(s, parent, label, length, height, width=0.5):
    """A plinth under a run (local to the marker, which sits on its top), labelled at its front."""
    s.box("Plinth", parent, (0.0, -height / 2.0, 0.0), (width, height, length), WOOD, rough=0.85)
    scrawl(s, parent, "Label", (0.0, -height / 2.0, -length / 2.0 - 0.012), label, 0.07, (0.95, 0.93, 0.85), facing="-z", font=MARKER)


def build():
    s = Scene(seed=2199)
    root = s.group("Hideout Records Test")
    geo = s.group("Room", root)
    shows = s.group("Displays", root)
    marks = s.group("Markers", root)
    h = W / 2.0

    s.slab("Floor", geo, -h, h, -0.1, 0.0, -1.5, D, FLOOR, rough=0.95)
    s.slab("Ceiling", geo, -h, h, TOP, TOP + 0.1, -1.5, D, WALL, rough=0.95)
    s.slab("Back Wall", geo, -h, h, 0, TOP, D, D + 0.1, WALL)
    s.slab("Left Wall", geo, -h - 0.1, -h, 0, TOP, -1.5, D, WALL)
    s.slab("Right Wall", geo, h, h + 0.1, 0, TOP, -1.5, D, WALL)
    s.light("Key Light", geo, (0.0, TOP - 0.3, 1.2), "Point", (1.0, 0.93, 0.85), 22.0, 10, shadows=True)
    s.light("Back Light", geo, (0.0, TOP - 0.4, D - 1.4), "Point", (1.0, 0.93, 0.85), 16.0, 8)
    s.light("Left Light", geo, (-h + 0.8, TOP - 0.5, 3.0), "Point", (1.0, 0.95, 0.9), 9.0, 6)
    s.light("Right Light", geo, (h - 0.8, TOP - 0.5, 3.0), "Point", (1.0, 0.95, 0.9), 9.0, 6)

    # Tapes: each unit's cassettes standing in a row from the front, the stack a pile.
    for unit, capacity, x in TAPES:
        if unit == "tape-stack":
            e = record_display(s, shows, f"Records {unit}", (x, 0.45, TAPE_ROW_Z), mode="Tapes", unit=unit, capacity=capacity,
                               stack=True, spacing=0.018)
            plinth(s, e, unit, 0.4, 0.45)
            continue
        spacing = 0.02
        length = capacity * spacing + 0.1
        e = record_display(s, shows, f"Records {unit}", (x, 0.45, TAPE_ROW_Z), mode="Tapes", unit=unit, capacity=capacity,
                           spacing=spacing, lean=10.0, covers=0 if capacity <= 20 else 6)
        plinth(s, e, unit, length, 0.45, 0.3)

    # Vinyl: crates and shelves of sleeves, covers to the front.
    for unit, capacity, x in VINYL:
        spacing = 0.03 if capacity <= 20 else 0.014
        length = capacity * spacing + 0.15
        mode = "Shelf" if unit in ("vinyl-lean", "vinyl-shelves") else "Crate"
        e = record_display(s, shows, f"Records {unit}", (x, 0.6, VINYL_ROW_Z), mode=mode, unit=unit, capacity=capacity,
                           spacing=spacing, lean=14.0 if unit == "vinyl-lean" else 8.0, covers=0 if capacity <= 20 else 6)
        plinth(s, e, unit, length, 0.6)

    # The most played: ten in frames, then a bare, crooked wall from rank 10.
    record_display(s, shows, "Most Played Wall", (0.0, 2.25, D - 0.01), mode="Wall", capacity=10, columns=5, along=(1, 0, 0),
                   out=(0, 0, -1), spacing=0.46, frame=(0.08, 0.07, 0.06))
    scrawl(s, shows, "Wall Label", (0.0, 2.98, D - 0.02), "MOST PLAYED (FRAMED, 1-10)", 0.09, INK, font=MARKER)
    record_display(s, shows, "Crooked Wall", (-2.9, 2.2, D - 0.01), mode="Wall", capacity=3, rank=10, along=(1, 0, 0), out=(0, 0, -1),
                   spacing=0.4, crooked=9.0)
    scrawl(s, shows, "Crooked Label", (-2.9, 2.55, D - 0.02), "RANK 11-13, CROOKED", 0.07, INK, font=MARKER)
    record_display(s, shows, "Gold Wall", (2.9, 2.2, D - 0.01), mode="Wall", capacity=3, along=(1, 0, 0), out=(0, 0, -1),
                   spacing=0.4, gold_first=True, frame=(0.75, 0.6, 0.25))
    scrawl(s, shows, "Gold Label", (2.9, 2.55, D - 0.02), "GOLD FIRST", 0.07, INK, font=MARKER)

    # Front left: a turntable on a stand, playing the radio's song.
    s.box("Turntable Stand", geo, (-2.4, 0.35, 0.6), (0.6, 0.7, 0.45), WOOD, rough=0.8)
    s.box("Turntable Plinth", geo, (-2.4, 0.74, 0.6), (0.46, 0.08, 0.36), (0.12, 0.12, 0.13), rough=0.5)
    s.box("Platter", geo, (-2.45, 0.79, 0.6), (0.31, 0.02, 0.31), (0.6, 0.6, 0.62), shape="Cylinder", metallic=0.6, rough=0.35)
    record_display(s, shows, "Turntable", (-2.45, 0.8, 0.6), mode="Turntable", sleeve=(0.31, 0.31, 0.006))
    scrawl(s, shows, "Turntable Label", (-2.4, 0.35, 0.37), "TURNTABLE", 0.06, (0.95, 0.93, 0.85), font=MARKER)

    station(s, shows, "Kit", "Kit", (0.0, 1.0, 3.0), (0.0, 0.6, -2.5), 50)
    # The records station: the camera on the tape row with the vinyl behind, the panel to its left.
    records_station(s, shows, (-2.0, 0.6, 2.9), (2.2, 0.9, -2.3), 52)
    view(s, marks, (0.0, 1.9, -1.2), (0.0, 1.0, 4.0), 66.0)
    return s


def main():
    path = os.path.join(repo_root(), "Assets", "Hideout", "RecordsTest.lvl")
    build().write(path)
    print("wrote", path)


if __name__ == "__main__":
    main()
