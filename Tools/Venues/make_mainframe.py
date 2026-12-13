#!/usr/bin/env python3
"""Generate The Mainframe, a circuit-board concert set built for the ASCII picture.

    python3 Tools/Venues/make_mainframe.py

Emissive strips, dark recesses and large silhouettes carry through the post effect.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
from venuegen import Scene, look_rotation, repo_root, write_venue_json  # noqa: E402

VOID = (0.012, 0.018, 0.025)
CASE = (0.043, 0.065, 0.085)
BOARD = (0.025, 0.12, 0.105)
CYAN = (0.06, 0.78, 1.0)
BLUE = (0.08, 0.27, 0.65)
VENT = (0.12, 0.42, 0.64)
GREEN = (0.36, 1.0, 0.32)
AMBER = (1.0, 0.56, 0.14)
PINK = (1.0, 0.24, 0.59)
STAGE = 0.76
RISER = 1.12


def glow(s, name, parent, pos, size, color, level=1.5, **kwargs):
    return s.box(name, parent, pos, size, color, emissive=color, emissive_intensity=level,
                 shadows=False, **kwargs)


def trace(s, name, parent, points, width, color, level=1.5):
    """Lay an illuminated PCB trace with mitred-looking 45-degree turns."""
    for i, ((x0, z0), (x1, z1)) in enumerate(zip(points, points[1:])):
        length = math.hypot(x1 - x0, z1 - z0)
        yaw = math.degrees(math.atan2(x1 - x0, z1 - z0))
        glow(s, f"{name} {i + 1}", parent, ((x0 + x1) / 2, STAGE + 0.014, (z0 + z1) / 2),
             (width, 0.025, length + width * 0.5), color, level, rot=(0, yaw, 0))


def stage(s, parent):
    s.slab("Ground Plane", parent, -40, 40, -0.24, 0, -32, 24, VOID)
    s.slab("Board Substrate", parent, -8.5, 8.5, 0.05, STAGE, 0, 9.4, BOARD, rough=0.55)
    s.slab("Board Face", parent, -8.5, 8.5, 0.08, 0.44, -0.16, 0.05, CASE)
    s.slab("Processor Socket", parent, -2.45, 2.45, STAGE, RISER, 4.25, 8.75, CASE, metallic=0.4)
    glow(s, "Socket Status", parent, (0, 1.02, 4.23), (4.8, 0.17, 0.16), GREEN, 1.8)
    glow(s, "Board Front Edge", parent, (0, 0.69, -0.13), (17, 0.16, 0.23), CYAN, 1.1)

    for side in (-1, 1):
        wing = s.group("Left PCB" if side < 0 else "Right PCB", parent)
        for row in range(3):
            start = 4.95 + 0.48 * row
            path = [(2.45, start), (3.4 + 0.42 * row, start), (5.7 + 0.42 * row, start - 2.3),
                    (5.7 + 0.42 * row, 1.1 + 0.43 * row), (7.85, 1.1 + 0.43 * row)]
            trace(s, f"Signal Lane {row + 1}", wing, [(side * x, z) for x, z in path],
                  0.14, (GREEN, CYAN, BLUE)[row], 0.85)
        for pin in range(7):
            glow(s, f"Gold Edge Finger {pin + 1}", wing, (side * (4.38 + pin * 0.48), 0.4, -0.19),
                 (0.31, 0.36, 0.11), AMBER, 0.68)
        for z in (1.2, 3.9, 6.6):
            glow(s, f"Board Side Rail {z}", wing, (side * 8.37, 0.72, z),
                 (0.21, 0.13, 2.35), CYAN, 0.82)

        # A dark aisle splits the audience. Embedded strips carry the perspective toward the stage.
        glow(s, "Aisle Border", wing, (side * 1.7, 0.014, -10.1), (0.15, 0.024, 19.5), BLUE, 0.45)
        for z in (-17, -12, -7, -2):
            glow(s, f"Floor Crossbar {z}", wing, (side * 8.3, 0.013, z),
                 (12.9, 0.02, 0.22), BLUE, 0.28)


def racks(s, parent):
    s.slab("Rear Bulkhead", parent, -36, 36, -1, 20, 17.8, 18.2, VOID, shadows=False)
    for side in (-1, 1):
        wing = s.group("Left Server Bank" if side < 0 else "Right Server Bank", parent)
        for i, (x, height, front) in enumerate(((7.3, 8.1, 10.1), (10.4, 10.7, 11.4), (13.7, 12.4, 12.9))):
            bank = s.group(f"Rack {i + 1}", wing, (side * x, 0, front))
            s.slab("Cabinet", bank, -1.42, 1.42, 0, height, 0, 2.4, CASE)
            s.slab("Header", bank, -1.51, 1.51, height - 0.85, height, -0.26, 1.0, CASE)
            glow(s, "Header Strip", bank, (0, height - 0.39, -0.3), (2.72, 0.22, 0.11),
                 CYAN if i == 0 else BLUE, 1.0)
            for rail in (-1, 1):
                glow(s, f"Upright {rail}", bank, (rail * 1.34, (height - 0.9) * 0.5, -0.12),
                     (0.16, height - 0.9, 0.19), BLUE, 0.45)
            for slot in range(int((height - 1.1) / 1.35)):
                y = 1.15 + slot * 1.35
                s.box(f"Recessed Bay {slot + 1}", bank, (0, y, -0.045), (2.37, 0.88, 0.19), VOID)
                glow(s, f"Bay Vent {slot + 1}", bank, (-0.14, y - 0.17, -0.17),
                     (1.88, 0.16, 0.13), VENT, 0.59)
                glow(s, f"Status Lamp {slot + 1}", bank, (side * 0.81, y + 0.17, -0.18),
                     (0.36, 0.27, 0.14), AMBER if (slot + i) % 4 == 0 else GREEN, 1.1)

        for tier in range(3):
            x = side * (10.0 + tier * 1.05)
            y = 9.1 + tier * 0.74
            glow(s, f"Overhead Data Bus {tier + 1}", wing, (x, y, -1.0 + tier * 2.6),
                 (0.21, 0.24, 19.0), BLUE if tier != 1 else CYAN, 0.65)
            packet = s.group(f"Bus Packet {tier + 1}", wing, (x, y, -2.0 + tier * 3.2))
            packet.add({"Type": "VenueBeat", "Every": 4, "Phase": tier + (0.5 if side > 0 else 0),
                        "Offset": [0, 0, -2.8]})
            glow(s, "Packet", packet, (0, 0, 0), (0.39, 0.42, 1.65), CYAN, 2.1)


def processor(s, parent):
    core = s.group("Processor Halo", parent, (0, 5.6, 10.65))
    sweep = s.group("Beat-driven Halo Contacts", core)
    sweep.add({"Type": "VenueBeat", "Every": 4, "Offset": [0, 0, 0], "Turn": [0, 0, 22], "Sway": True})

    for segment in range(8):
        # The ring sits behind the kit, with a dark centre for the player's silhouette.
        angle = math.radians(22.5 + segment * 45)
        x, y = math.cos(angle), math.sin(angle)
        rot = (0, 0, 112.5 + segment * 45)
        s.box(f"Halo Armour {segment + 1}", core, (x * 4.35, y * 4.35, 0.35),
              (3.47, 0.91, 0.96), CASE, rot=rot, metallic=0.45)
        glow(s, f"Segmented Phosphor {segment + 1}", core, (x * 4.35, y * 4.35, -0.17),
             (3.18, 0.3, 0.18), CYAN, 1.25, rot=rot)
        glow(s, f"Inner Halo {segment + 1}", core, (x * 3.72, y * 3.72, 0.16),
             (2.88, 0.17, 0.2), GREEN, 0.85, rot=rot)
        if segment % 2 == 0:
            glow(s, f"Contact {segment + 1}", sweep, (x * 5.16, y * 5.16, -0.12),
                 (1.3, 0.37, 0.28), AMBER, 1.9, rot=rot)

    s.box("Processor Heat Sink", core, (0, 0.5, 2.1), (4.05, 3.55, 0.55), CASE, metallic=0.4)
    for i in range(5):
        y = -0.64 + i * 0.57
        glow(s, f"Heat Sink Channel {i + 1}", core, (0, y, 1.76),
             (3.25, 0.18, 0.17), BLUE, 0.35 if i != 2 else 0.8)
    for side in (-1, 1):
        glow(s, f"Heat Sink Spine {side}", core, (side * 2.04, 0.5, 1.73),
             (0.21, 2.94, 0.18), PINK, 0.66)


def lighting(s, parent):
    for i, side in enumerate((-1, 1)):
        key, aim = (side * 4.3, 5.6, -2.2), (side * 2.2, 1.8, 4.4)
        s.light(f"Face Key {i}", parent, key, "Spot", (0.86, 0.94, 1.0), 1600, 17,
                rot=look_rotation(key, aim), inner=27, outer=44, show="Static", fog=0)
        wash, aim = (side * 7.4, 7.6, 3.5), (0, 1.5, 5.8)
        s.light(f"Colour Wash {i}", parent, wash, "Spot", (CYAN, PINK)[i], 1800, 18,
                rot=look_rotation(wash, aim), inner=25, outer=45, show="Wash", group=i)
        beam, aim = (side * 6.25, 8.8, 9.6), (side * 1.6, 0.1, -6)
        s.light(f"Data Beam {i}", parent, beam, "Spot", CYAN, 3800, 28,
                rot=look_rotation(beam, aim), inner=4, outer=8, show="Beam", group=i, fog=0.75)
        s.light(f"Peak Flash {i}", parent, (side * 6.8, 5, 8.8), "Point", CYAN, 570, 16,
                show="Strobe", group=i)
    s.light("Drum Rim", parent, (0, 5.5, 8.5), "Point", (0.5, 0.95, 0.8), 370, 10,
            show="Static", fog=0.0)
    s.light("Crowd Fill", parent, (0, 7, -9), "Point", (0.25, 0.55, 1), 125, 20,
            show="Static", fog=0.0)


def build():
    s = Scene(seed=4004)
    root = s.group("Mainframe")
    stage(s, s.group("Circuit Board", root))
    racks(s, s.group("Server Hall", root))
    processor(s, s.group("Processor", root))
    lighting(s, s.group("Show Lighting", root))

    marks = s.group("Markers", root)
    s.info(marks, "The Mainframe", "Drumsmith", outdoor=False, room_back=-23, room_ceiling=14,
           half_width=17, desk_z=-19, ambient=(0.004, 0.01, 0.018), fog_color=(0.009, 0.015, 0.032),
           haze=0.22, quiet_look=False, picture="Ascii")
    s.spot(marks, "Drummer", (0, RISER, 6.6))
    s.spot(marks, "Guitar", (-3.8, STAGE, 3.0))
    s.spot(marks, "Bass", (3.8, STAGE, 3.2))
    s.spot(marks, "Vocals", (0, STAGE, 1.4))
    s.spot(marks, "Keys", (-5.6, STAGE, 5.8))
    for side in (-1, 1):
        s.crowd(f"Audience Bank {side}", marks, (side * 6.5, 0, -8.5), 9.3, 12, 52, posed_rows=1)
    s.camera_spot("Down the Aisle", marks, (0, 5.3, -15.5), (0, 4.2, 6.6), "Wide", 39, tag="wide")
    s.camera_spot("Server Crane", marks, (-10, 7.8, -9.8), (0.4, 3.7, 5.8), "Crane", 43, tag="crane")
    s.camera_spot("House Desk", marks, (0, 4.1, -18.5), (0, 3.85, 6.4), "Desk", 34, tag="desk")
    s.camera_spot("Processor Three-Quarter", marks, (2.6, 3.7, 0.4), (0, 2.35, 6.7), "Close", 39,
                  tag="processor")
    return s


def main():
    folder = os.path.join(repo_root(), "Assets", "Venues", "Mainframe")
    build().write(os.path.join(folder, "Mainframe.lvl"))
    write_venue_json(folder, "The Mainframe", "Mainframe.lvl")
    print("wrote", folder)


if __name__ == "__main__":
    main()
