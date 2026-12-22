"""The studio, the hideout's last room (Assets/Hideout/Studio.lvl): the live room of a real
recording studio, the band's for the album after the festival.

An oak floor and a slatted oak wall behind the kit, fabric absorbers and skyline diffusers down the
sides, wooden clouds overhead and three Edison bulbs on long cords over the kit, which sits on a
big old rug among gobos, overheads and room mics. Through the glass on the left, the control room:
the console glowing, the session up on the big screen, monitors either side, a rack of outboard
blinking. The vocal booth in the back left corner (the gig board on its front, RECORDING over its
door). On the right: the lounge under a window with blinds (sun through them in stripes by day,
the city by night), the turntable that is the radio (its record turning, its meters bouncing), the
gold and platinum on the wall, the record wall behind them, the guitars at the front, and the
Hammond in the back corner with its Leslie spinning beside it.

Room space as the other rooms: x across (+x the lounge side), y up, z from the door (the camera)
to the back wall.
"""
import math
import random

from hideoutgen import lava_lamp
from hideoutgen import kick_logo  # noqa: E402
from hideoutgen import (flyer_name, band_name, band_name_text, BLACK, BRASS, CHROME, GOLD, MARKER, OFFWHITE, STEEL, WHITE, WOOD, Scene, boombox_display, cat,
                        clock_hands, couch_seat, drummer, dust, glow_light, light, look_rotation, member, motion, poster, readout, rod, scrawl, setlist, slot, sound,
                        speaker, stand_in, station, tally, tape_outline, textured, view, when)
from hideoutgen import laptop_page, later, menu_only, records, records_station  # noqa: E402
from hideoutgen import journey, slot_machine, zone  # noqa: E402
from records_dress import (framed_wall, picture_light, record_face_out, record_row, tape_pile, tape_run, turntable_record,  # noqa: E402
                           walnut_cubes)
from tour_passes import tour_passes
from story_items import place_all  # noqa: E402
from studio_props import CANOPIES

H = 4.6        # half the width
D = 8.2        # the back wall's face
TOP = 3.6      # the ceiling
RECORD_CUBE = (H - 0.42, H - 0.02, 4.45, 4.9)     # the library's record cube by the hi-fi: x0, x1, z0, z1
WIN = (3.2, 6.0, 0.95, 2.35)      # the control room window in the left wall: z from, z to, y from, y to
CR = 4.2       # the control room's depth behind the left wall
BOOTH = (2.0, 2.0)                # the vocal booth in the back left corner: across, deep
LOUNGE_WIN = (1.6, 3.2, 1.1, 2.5)  # the lounge window in the right wall
LAPTOP = (-3.4, 3.5)              # the laptop's side table, by the control room glass behind the practice corner: x, z
LAPTOP_TOP = 0.6                  # its top
LAPTOP_YAW = -34.0                # the laptop's turn: its screen faces the overview
WISHLIST = (2.45, 0.95)           # the wishlist's chart stand, at the lounge's near end (clear of COLLECTION's line to the record wall): x, z
WISHLIST_YAW = 45.0               # turned to the overview
MIC = (-1.75, 0.0, 4.95)           # the vocal test's mic stand (MicStand.obj; its mic 1.5 m up, 0.17 m out), by the slot cabinet
SLOTS = (-2.45, 0.0, 5.7)         # the slot cabinet's foot, against the vocal booth's front
XF = H - 0.38                     # the record wall's cubes' front edge, on the right wall (walnut_cubes' depth)
TOUR_CASE = (-1.37, 0.0, 2.35)
TOUR_YAW = -13.0
ORGAN = (3.46, 0.0, D - 0.64)
CENTER_DROP = 0.48       # leave the view of the band's sign open below the chandelier
BASS_STOOL = (-4.11, 0.0, 4.19)

WALNUT = (0.32, 0.2, 0.12)
INK = (0.12, 0.16, 0.42)
PLATINUM = (0.86, 0.87, 0.9)


def shell(s, geo):
    textured(s.slab("Floor", geo, -H, H, -0.1, 0.0, -1.6, D, (1, 1, 1), rough=0.45), "OakFloor", (3.85, 4.1))
    textured(s.slab("Back Wall", geo, -H, H, 0.0, TOP, D, D + 0.12, (1, 1, 1), rough=0.7), "WoodSlats", (11.5, 4.5))
    side = (0.09, 0.155, 0.18)
    z0, z1, y0, y1 = WIN
    # The left wall, round the control room window.
    s.slab("Left Wall Front", geo, -H - 0.3, -H, 0.0, TOP, -1.6, z0, side, rough=0.9)
    s.slab("Left Wall Back", geo, -H - 0.3, -H, 0.0, TOP, z1, D, side, rough=0.9)
    s.slab("Left Wall Under", geo, -H - 0.3, -H, 0.0, y0, z0, z1, side, rough=0.9)
    s.slab("Left Wall Over", geo, -H - 0.3, -H, y1, TOP, z0, z1, side, rough=0.9)
    for name, a, b in (("Sill", (y0 - 0.04, y0), None), ("Head", (y1, y1 + 0.04), None)):
        s.slab(f"Window {name}", geo, -H - 0.32, -H + 0.04, a[0], a[1], z0 - 0.04, z1 + 0.04, WALNUT, rough=0.5)
    for z in (z0, z1):
        s.slab(f"Window Jamb {z}", geo, -H - 0.32, -H + 0.04, y0, y1, z - 0.04, z + 0.04, WALNUT, rough=0.5)
    s.slab("Window Mullion", geo, -H - 0.32, -H + 0.02, y0, y1, (z0 + z1) / 2 - 0.03, (z0 + z1) / 2 + 0.03, WALNUT, rough=0.5)
    # The right wall, round the lounge window.
    w0, w1, v0, v1 = LOUNGE_WIN
    s.slab("Right Wall Front", geo, H, H + 0.15, 0.0, TOP, -1.6, w0, side, rough=0.9)
    s.slab("Right Wall Back", geo, H, H + 0.15, 0.0, TOP, w1, D, side, rough=0.9)
    s.slab("Right Wall Under", geo, H, H + 0.15, 0.0, v0, w0, w1, side, rough=0.9)
    s.slab("Right Wall Over", geo, H, H + 0.15, v1, TOP, w0, w1, side, rough=0.9)
    s.slab("Front Wall", geo, -H, H, 0.0, TOP, -1.72, -1.6, side, rough=0.9)
    # The ceiling (it casts shadows: the engine's sun stays out), and the wooden clouds under it.
    s.slab("Ceiling", geo, -H - CR - 0.3, H + 0.15, TOP, TOP + 0.1, -1.72, D + 0.12, (0.07, 0.07, 0.075), rough=0.95)
    for i, (x, z, w, d) in enumerate(CANOPIES):
        textured(s.box(f"Cloud {i}", geo, (x, TOP - 0.45, z), (w, 0.06, d), (1, 1, 1), rough=0.7), "WoodSlats", (w / 0.8, d / 0.8))
        for dx in (-w / 2 + 0.1, w / 2 - 0.1):
            for dz in (-d / 2 + 0.1, d / 2 - 0.1):
                rod(s, geo, f"Cloud Wire {i} {dx} {dz}", (x + dx, TOP, z + dz), (x + dx, TOP - 0.42, z + dz), 0.006, STEEL, metallic=0.8, shadows=False)
    s.slab("Skirting", geo, -H, H, 0.0, 0.08, D - 0.02, D, WALNUT)


def side_walls(s, geo, items, lights):
    """Fabric absorbers (the foam, grown up) and skyline diffusers down both sides; uplights."""
    foam = slot(s, items, "Acoustic Panels", "Foam", view=(0.0, 0.4, -4.0))
    # The right wall's teal one hangs between the band poster and the lounge window: the back of
    # that wall is the record collection's (collection()).
    panels = (("-x", 0.6, "FabricCharcoal"), ("-x", 6.6, "FabricTeal"), ("+x", 1.0, "FabricTeal"), ("+x", 0.2, "FabricCharcoal"))
    for facing, z, texture in panels:
        x = -H + 0.05 if facing == "-x" else H - 0.05
        if facing == "+x" and z < 1.0:
            continue
        textured(s.box(f"Panel {facing} {z}", foam, (x, 1.7, z), (0.1, 1.8, 1.0), (1, 1, 1), rough=1.0), texture)
        s.box(f"Panel Frame {facing} {z}", foam, (x, 1.7, z), (0.08, 1.86, 1.06), WALNUT, rough=0.6)
    for i, z in enumerate((1.1, 2.3)):
        textured(s.box(f"Panel Front {i}", foam, (-H + 0.05, 1.7, -0.3 + i * 1.2 if i else -0.3), (0.1, 1.8, 1.0), (1, 1, 1), rough=1.0), "FabricTeal")
    bare = stand_in(s, items, "No Panels Yet", "Foam")
    s.box("Bare Wall Note", bare, (-H + 0.01, 1.6, 0.6), (0.01, 0.2, 0.3), (0.95, 0.95, 0.9))
    # Skyline diffusers: 6 x 6 blocks of different depths (a fixed random field, so it reads as one).
    rnd = random.Random(808)
    depths = [[rnd.choice((0.02, 0.05, 0.08, 0.11, 0.14)) for _ in range(6)] for _ in range(6)]
    # The right one is over the guitars at the front of the right wall.
    for name, x, z, sign in (("Diffuser L1", -H, 2.1, 1), ("Diffuser R1", H, -0.75, -1)):
        for row in range(2):
            for col in range(2):
                for i in range(6):
                    for j in range(6):
                        d = depths[i][j]
                        y = 1.2 + row * 0.62 + i * 0.1 + 0.05
                        zz = z - 0.6 + col * 0.62 + j * 0.1 + 0.05
                        s.box(f"{name} {row}{col} {i}{j}", geo, (x + sign * d / 2, y, zz), (d, 0.096, 0.096), (0.62, 0.45, 0.3) if (i + j) % 2 else (0.55, 0.4, 0.26),
                              rough=0.7, shadows=False)
    # Uplights on the floor, washing the slat wall and the sides.
    for i, x in enumerate((-3.6, -1.8, 0.65, 2.41)):
        at = (x, 0.06, D - 0.53)
        colour = (1.0, 0.41, 0.14) if i != 2 else (0.14, 0.53, 1.0)
        s.box(f"Uplight {i}", items, at, (0.12, 0.1, 0.12), BLACK, shape="Cylinder", metallic=0.6)
        light(s, lights, f"Uplight Beam {i}", (at[0], 0.12, at[2]), kind="Spot", color=colour, intensity=15.0, range_=4.5,
              rot=look_rotation((at[0], 0.12, at[2]), (x, 3.0, D)), inner=18.0, outer=34.0, volumetric=0.6)


def kit(s, geo, items, stations, lights):
    """The rug, the drummer, the mics round the kit, the gobos, the bulbs, the neon name."""
    throne = 6.55
    kx = 0.4
    rug = slot(s, items, "Rug", "Rug", view=(1.0, 2.2, -3.0))
    textured(s.box("Persian Rug", rug, (kx, 0.006, 6.0), (3.4, 0.01, 2.9), (1, 1, 1), rot=(0, 90, 0), rough=1.0, shadows=False), "RugRed")
    # A kit that has been on records: natural maple under satin.
    drummer(s, items, (kx, 0.0, throne), yaw=180.0, finish=(0.5, 0.29, 0.12), metallic=0.0, roughness=0.35)
    station(s, stations, "Kit", "Kit", (kx, 1.15, 5.35), (0.3, 0.8, -2.4), 42, label_at=(kx, 0.32, 5.35))
    kz = throne - 1.152
    kick_logo(s, items, (kx, 0.31, kz))
    # Overheads on booms, a kick mic, a pair of room mics out front.
    for side in (-1, 1):
        base = (kx + side * 1.3, 0.0, throne + 0.2)
        rod(s, items, f"Overhead Stand {side}", base, (base[0], 1.7, base[2]), 0.025, BLACK, metallic=0.5)
        tip = (kx + side * 0.35, 2.05, throne - 0.75)
        rod(s, items, f"Overhead Boom {side}", (base[0], 1.7, base[2]), tip, 0.02, BLACK, metallic=0.5)
        s.box(f"Overhead Mic {side}", items, (tip[0], tip[1] - 0.06, tip[2]), (0.045, 0.16, 0.045), (0.75, 0.75, 0.78), shape="Capsule", metallic=0.8)
    for side in (-1, 1):
        base = (kx + side * 1.0, 0.0, 4.3)
        rod(s, items, f"Room Mic Stand {side}", base, (base[0], 1.55, base[2]), 0.02, BLACK, metallic=0.5)
        s.box(f"Room Mic {side}", items, (base[0], 1.62, base[2]), (0.06, 0.18, 0.06), (0.2, 0.2, 0.22), shape="Capsule", metallic=0.7)
    s.box("Kick Mic", items, (kx + 0.05, 0.25, kz - 0.18), (0.07, 0.16, 0.07), BLACK, rot=(90, 0, 0), shape="Capsule", metallic=0.6)
    for k in range(3):
        a = math.radians(120 * k)
        rod(s, items, f"Headphone Stand Leg {k}", (-1.4 + 0.2 * math.cos(a), 0.0, 6.9 + 0.2 * math.sin(a)), (-1.4, 0.3, 6.9), 0.015, BLACK)
    rod(s, items, "Headphone Stand", (-1.4, 0.3, 6.9), (-1.4, 1.2, 6.9), 0.02, BLACK)
    s.prop("Headphones", items, "Assets/Hideout/Models/Headphones.obj", (-1.4, 1.2, 6.9), yaw=24.0)
    # Gobos either side, on wheels.
    for side, yaw in ((-1, -25.0), (1, 25.0)):
        g = s.group(f"Gobo {side}", items, (kx + side * 2.0, 0.0, 6.4))
        g.components[0]["Rotation"] = [0.0, yaw, 0.0]
        textured(s.box("Gobo Panel", g, (0.0, 0.955, 0.0), (1.05, 1.58, 0.1), (1, 1, 1), rough=1.0), "FabricTeal")
        textured(s.box("Gobo Frame", g, (0.0, 0.955, 0.0), (1.15, 1.68, 0.08), WHITE, rough=0.6), "WoodDark")
        for dx in (-0.45, 0.45):
            s.box(f"Gobo Wheel {dx}", g, (dx, 0.06, 0.0), (0.1, 0.04, 0.1), BLACK, rot=(0, 0, 90), shape="Cylinder")
    # The Edison bulbs on their cords, swaying a little.
    pendants = []
    for i, (x, z, drop) in enumerate(((kx - 1.3, 5.6, 1.1), (0.26, 3.75, CENTER_DROP), (kx + 1.35, 5.4, 1.2))):
        pivot = s.entity(f"Pendant {i}", lights, (x, TOP, z))
        pendants.append(pivot)
        motion(pivot, "Sway", amount=1.5, speed=0.2 + 0.03 * i, axis=(1, 0, 0.4), phase=0.3 * i)
        rod(s, pivot, "Cord", (0.0, 0.0, 0.0), (0.0, -drop, 0.0), 0.01, BLACK, shadows=False)
        s.box("Socket", pivot, (0.0, -drop - 0.03, 0.0), (0.05, 0.07, 0.05), BRASS, shape="Cylinder", metallic=0.8)
        bulb = s.box("Edison Bulb", pivot, (0.0, -drop - 0.13, 0.0), (0.1, 0.15, 0.1), (1.0, 0.7, 0.35), shape="Capsule", emissive=(1.0, 0.62, 0.28),
                     emissive_intensity=9.0, shadows=False)
        glow_light(bulb, color=(1.0, 0.57, 0.31), intensity=3.5, range_=4.6, shadows=i == 1, volumetric=0.45)
    # A key light from the front, soft, on the drummer.
    key = (kx - 1.2, TOP - 0.56, 3.71)
    light(s, lights, "Key Light", key, kind="Spot", color=(1.0, 0.88, 0.74), intensity=26.0, range_=9.0, rot=look_rotation(key, (kx, 1.0, throne)),
          inner=18.0, outer=36.0, shadows=True, volumetric=1.0)
    # The setlist (taped to the rug's edge), the stick bag, the spare cymbal.
    setlist(s, items, (kx + 0.9, 0.013, 4.75), -10.0)
    bag = slot(s, items, "Stick Bag", "StickBag")
    s.box("Bag", bag, (kx + 0.72, 0.45, 6.25), (0.06, 0.42, 0.15), (0.35, 0.2, 0.1), rough=0.8)
    for i in range(4):
        rod(s, bag, f"Bag Stick {i}", (kx + 0.72, 0.5, 6.2 + i * 0.03), (kx + 0.72, 0.75, 6.2 + i * 0.03), 0.014, (0.86, 0.72, 0.46))
    spare = slot(s, items, "Spare Cymbal", "CymbalStand")
    rod(s, spare, "Stand", (kx - 1.15, 0.0, 7.1), (kx - 1.15, 1.35, 7.1), 0.025, CHROME, metallic=0.9)
    s.box("Cymbal", spare, (kx - 1.15, 1.37, 7.1), (0.5, 0.012, 0.5), BRASS, rot=(-16, 0, 0), shape="Cylinder", metallic=0.9, rough=0.25)
    # The neon: the band's own name, in pink, on the slat wall over the kit.
    sign = slot(s, items, "Neon Sign", "Neon")
    neon_text = scrawl(s, sign, "Neon Name", (kx, 2.75, D - 0.03), "", 0.36, (1.0, 0.3, 0.8), facing="-z", font=MARKER, lit=False)
    readout(neon_text, "BandName", max_letters=18)
    glow = light(s, sign, "Neon Glow", (kx, 2.7, D - 0.5), color=(1.0, 0.25, 0.7), intensity=4.0, range_=4.0)
    motion(glow, "Pulse", amount=0.25, speed=0.2, music=True)
    s.box("Neon Backer", sign, (kx, 2.75, D - 0.015), (2.6, 0.5, 0.01), (0.03, 0.02, 0.04), rough=0.2)
    return pendants[1]


def control_room(s, geo, items, stations, lights):
    """Through the glass: the console, the big screen with the session, the monitors, the rack."""
    x0 = -H - 0.3            # the control room's side of the wall
    xb = x0 - CR             # its far wall
    z0, z1 = 1.8, 7.6
    s.slab("CR Floor", geo, xb, x0, -0.1, 0.0, z0, z1, (0.2, 0.17, 0.15), rough=0.6)
    textured(s.slab("CR Far Wall", geo, xb - 0.12, xb, 0.0, TOP, z0, z1, (1, 1, 1), rough=0.8), "WoodSlats", (7.25, 4.5))
    s.slab("CR Front", geo, xb, x0, 0.0, TOP, z0 - 0.12, z0, (0.12, 0.12, 0.13), rough=0.9)
    s.slab("CR Back", geo, xb, x0, 0.0, TOP, z1, z1 + 0.12, (0.12, 0.12, 0.13), rough=0.9)
    # The console (the room's own reward: the mixing desk), facing the big screen.
    desk = slot(s, items, "Console", "Desk", view=(2.9, 1.0, -1.1))
    cx, cz0, cz1 = x0 - 1.5, 3.3, 5.9
    s.box("Console Body", desk, (cx, 0.42, (cz0 + cz1) / 2), (1.1, 0.84, cz1 - cz0), WALNUT, rough=0.5)
    s.box("Console Surface", desk, (cx - 0.05, 0.9, (cz0 + cz1) / 2), (1.0, 0.06, cz1 - cz0 - 0.1), (0.14, 0.14, 0.16), rot=(0, 0, -8), metallic=0.3,
          rough=0.4)
    rnd = random.Random(909)
    strips = int((cz1 - cz0 - 0.2) / 0.075)
    for i in range(strips):
        z = cz0 + 0.15 + i * 0.075
        s.box(f"Fader {i}", desk, (cx - 0.38, 0.95, z), (0.03, 0.02, 0.015), (0.85, 0.85, 0.85), metallic=0.5)
        s.box(f"Fader Slot {i}", desk, (cx - 0.3, 0.935, z), (0.22, 0.004, 0.006), BLACK)
        for k in range(4):
            s.box(f"Knob {i} {k}", desk, (cx - 0.05 + k * 0.09, 0.96 - k * 0.012, z), (0.018, 0.022, 0.018),
                  [(0.9, 0.2, 0.2), (0.2, 0.6, 0.95), (0.95, 0.8, 0.2), (0.85, 0.85, 0.85)][k], shape="Cylinder")
        meter = s.box(f"Meter {i}", desk, (cx + 0.55, 1.12, z), (0.01, rnd.uniform(0.05, 0.114), 0.024), (0.2, 1.0, 0.35), emissive=(0.2, 1.0, 0.35),
                      emissive_intensity=2.2, shadows=False)
        motion(meter, "Pulse", amount=0.53, speed=0.5, phase=((i % 4) + 0.5) / 4.0, music=True)
    s.box("Meter Bridge", desk, (cx + 0.5, 1.12, (cz0 + cz1) / 2), (0.08, 0.2, cz1 - cz0), (0.1, 0.1, 0.11), metallic=0.4)
    empty = stand_in(s, items, "Empty Desk", "Desk")
    s.box("Plain Desk", empty, (cx, 0.75, (cz0 + cz1) / 2), (1.0, 0.05, cz1 - cz0), WALNUT, rough=0.6)
    # The big screen on the far wall, monitors either side, a rack.
    screen = textured(s.box("Session Screen", items, (xb + 0.05, 1.75, 4.6), (0.04, 0.95, 1.7), (1, 1, 1), rough=0.2, shadows=False), "DawScreen",
                      emissive=True, emissive_intensity=1.6)
    glow_light(screen, color=(0.55, 0.7, 1.0), intensity=3.0, range_=4.0)
    for side, z in ((-1, 3.4), (1, 5.8)):
        rod(s, items, f"Monitor Stand {side}", (xb + 0.6, 0.0, z), (xb + 0.6, 1.0, z), 0.06, BLACK, metallic=0.4)
        s.box(f"Monitor {side}", items, (xb + 0.6, 1.3, z), (0.38, 0.55, 0.32), (0.92, 0.92, 0.9), rough=0.4)
        s.box(f"Woofer {side}", items, (xb + 0.79, 1.2, z), (0.22, 0.012, 0.22), (0.15, 0.15, 0.16), rot=(0, 0, 90), shape="Cylinder")
        cone = s.entity(f"Woofer Cone {side}", items, (xb + 0.8, 1.2, z))
        motion(cone, "Bob", amount=0.006, speed=2.0, axis=(1, 0, 0), music=True)
        s.box("Cone", cone, (0.0, 0.0, 0.0), (0.12, 0.01, 0.12), (0.85, 0.75, 0.2), rot=(0, 0, 90), shape="Cylinder", metallic=0.5)
    s.prop("Outboard Rack", items, "Assets/Models/Venue/AmpRack.obj", (xb + 0.5, 0.0, 6.9), yaw=90.0)
    for i in range(10):
        led = s.box(f"Rack LED {i}", lights, (xb + 0.83, 0.25 + i * 0.1, 6.75 + (i % 3) * 0.1), (0.01, 0.012, 0.012),
                    [(1.0, 0.2, 0.1), (0.2, 1.0, 0.3), (1.0, 0.8, 0.2)][i % 3], shape="Sphere", emissive=[(1.0, 0.2, 0.1), (0.2, 1.0, 0.3), (1.0, 0.8, 0.2)][i % 3],
                    emissive_intensity=10.0, shadows=False)
        motion(led, "Blink", amount=0.6, speed=0.3 + 0.17 * i, phase=0.13 * i)
    # The engineer's chair, the producer's couch along the back, a desk lamp.
    s.prop("Engineer Chair", items, "Assets/Hideout/Models/EngineerChair.obj", (x0 - 0.6, 0.0, 4.6))
    s.prop("Producer Couch", items, "Assets/Venues/Backyard/Models/Sofa.obj", (x0 - 2.0, 0.0, z1 - 0.5), yaw=0.0)
    lamp = (cx + 0.45, 1.3, cz1 + 0.2)
    shade = s.box("Desk Lamp", items, lamp, (0.18, 0.12, 0.18), (0.15, 0.3, 0.2), shape="Cylinder", metallic=0.5, emissive=(1.0, 0.7, 0.4),
                  emissive_intensity=0.6)
    glow_light(shade, color=(1.0, 0.72, 0.42), intensity=2.5, range_=3.0)
    light(s, lights, "CR Fill", (x0 - 1.5, 2.8, 4.6), color=(0.75, 0.8, 1.0), intensity=7.0, range_=6.0)
    light(s, lights, "CR Warm", (x0 - 0.8, 2.2, 6.6), color=(1.0, 0.7, 0.42), intensity=5.0, range_=4.5)
    for z in (2.6, 6.8):
        sconce = s.box(f"CR Sconce {z}", items, (xb + 0.08, 2.3, z), (0.08, 0.2, 0.14), (1.0, 0.75, 0.45), emissive=(1.0, 0.7, 0.4),
                       emissive_intensity=4.0, shadows=False)
        glow_light(sconce, color=(1.0, 0.72, 0.45), intensity=2.5, range_=3.0)
    # The settings live at the console; the label sits at the glass.
    station(s, stations, "Mixer", "Mixer", (-H - 0.1, 1.45, 4.6), (1.75, 0.45, -1.3), 46, label="SETTINGS")


def booth(s, geo, items, stations, lights):
    """The vocal booth in the back left corner: the gig board on its front, RECORDING over its door."""
    bw, bd = BOOTH
    bx1 = -H + bw          # its side wall (the door's)
    bz0 = D - bd           # its front wall (the gig board's)
    textured(s.slab("Booth Front", geo, -H, bx1, 0.0, 2.6, bz0 - 0.12, bz0, (1, 1, 1), rough=0.95), "FabricRust", (2, 2.6))
    s.slab("Booth Side Front", geo, bx1, bx1 + 0.12, 0.0, 2.6, bz0 - 0.12, bz0 + 0.4, (0.16, 0.15, 0.15), rough=0.9)
    s.slab("Booth Side Back", geo, bx1, bx1 + 0.12, 0.0, 2.6, bz0 + 1.3, D, (0.16, 0.15, 0.15), rough=0.9)
    s.slab("Booth Side Header", geo, bx1, bx1 + 0.12, 2.1, 2.6, bz0 + 0.4, bz0 + 1.3, (0.16, 0.15, 0.15), rough=0.9)
    s.slab("Booth Roof", geo, -H, bx1 + 0.12, 2.6, 2.7, bz0 - 0.12, D, (0.12, 0.11, 0.11), rough=0.9)
    door = s.group("Booth Door", geo, (bx1 + 0.06, 0.0, bz0 + 0.4))
    door.components[0]["Rotation"] = [0.0, -70.0, 0.0]
    s.box("Booth Door Leaf", door, (0.0, 1.03, 0.45), (0.06, 2.06, 0.9), WALNUT, rough=0.5)
    s.box("Booth Door Glass", door, (0.035, 1.45, 0.45), (0.01, 0.5, 0.3), (0.3, 0.35, 0.4), rough=0.1, metallic=0.2)
    # Inside: the mic with its pop filter, a stool, a warm light.
    mic = (-H + 1.0, 0.0, bz0 + 1.0)
    rod(s, items, "Booth Mic Stand", mic, (mic[0], 1.5, mic[2]), 0.025, BLACK, metallic=0.5)
    s.prop("Booth Ribbon Mic", items, "Assets/Hideout/Models/RibbonMic.obj", (mic[0], 1.50, mic[2]))
    s.box("Pop Filter", items, (mic[0], 1.6, mic[2] - 0.2), (0.16, 0.01, 0.16), (0.1, 0.1, 0.1), rot=(90, 0, 0), shape="Cylinder", rough=0.5)
    s.prop("Booth Stool", items, "Assets/Models/Venue/Stool.obj", (mic[0] + 0.1, 0.0, mic[2] + 0.5), scale=0.9)
    light(s, lights, "Booth Light", (-H + 1.0, 2.4, bz0 + 1.0), color=(1.0, 0.72, 0.45), intensity=4.0, range_=3.0)
    # RECORDING, over the door: lit while the radio plays.
    sign = s.box("Recording Sign", items, (bx1 + 0.13, 2.35, bz0 + 0.85), (0.05, 0.18, 0.62), (0.4, 0.02, 0.02), emissive=(1.0, 0.06, 0.04),
                 emissive_intensity=4.0, shadows=False)
    motion(sign, "Pulse", amount=0.35, speed=0.25, music=True)
    scrawl(s, items, "Recording Word", (bx1 + 0.16, 2.35, bz0 + 0.85), "RECORDING", 0.1, (1.0, 0.92, 0.88), facing="+x", lit=False)
    glow = light(s, lights, "Recording Glow", (bx1 + 0.5, 2.3, bz0 + 0.85), color=(1.0, 0.1, 0.06), intensity=1.6, range_=2.5)
    motion(glow, "Pulse", amount=0.35, speed=0.25, music=True)
    # The gig board on the booth's front: the tour so far.
    gx = -H + 1.0
    textured(s.slab("Gig Board", geo, gx - 0.75, gx + 0.75, 1.1, 2.0, bz0 - 0.15, bz0 - 0.12, (1, 1, 1), rough=0.95), "Cork", (1.5, 0.9))
    s.slab("Gig Board Frame", geo, gx - 0.78, gx + 0.78, 2.0, 2.04, bz0 - 0.16, bz0 - 0.12, WALNUT)
    station(s, stations, "Gig Board", "GigBoard", (gx, 1.55, bz0 - 0.16), (0.3, 0.05, -1.7), 45)
    flyers = (("FlyerA", "FlyerBackyard", -0.45, 1.6, -3.0), ("FlyerB", "FlyerClub", -0.05, 1.5, 2.0), ("FlyerC", "FlyerFestival", 0.38, 1.62, -1.5))
    for slot_name, texture, dx, y, tilt in flyers:
        f = slot(s, items, f"Flyer {slot_name[-1]}", slot_name)
        poster(s, f, "Flyer", texture, (gx + dx, y, bz0 - 0.158), 0.27, 0.36, "-z", tilt=tilt)
        flyer_name(s, f, (gx + dx, y, bz0 - 0.158), "-z", tilt)
        card = stand_in(s, items, f"{slot_name} Card", slot_name)
        s.box("Index Card", card, (gx + dx, y, bz0 - 0.158), (0.16, 0.11, 0.003), (0.97, 0.96, 0.9), rot=(0, 0, tilt), shadows=False)
        scrawl(s, card, "Card Text", (gx + dx, y, bz0 - 0.161), "TBA", 0.04, INK, font=MARKER, tilt=tilt)
    return (gx, 1.206, bz0 - .15)


def lounge(s, geo, items, stations, lights):
    """The right side: the couch under the window, the coffee table, the turntable."""
    w0, w1, v0, v1 = LOUNGE_WIN
    wz = (w0 + w1) / 2
    # The window: blinds, half open, and the city beyond (day or night).
    for i in range(14):
        y = v0 + 0.05 + i * 0.1
        s.box(f"Blind Slat {i}", items, (H - 0.04, y, wz), (0.06, 0.008, w1 - w0 - 0.04), (0.9, 0.88, 0.82), rot=(0, 0, 35), rough=0.6, shadows=True)
    for z in (w0 + 0.3, w1 - 0.3):
        rod(s, items, f"Blind Cord {z}", (H - 0.06, v1, z), (H - 0.06, v0 - 0.3, z), 0.004, OFFWHITE, shadows=False)
    s.box("Blind Head", items, (H - 0.05, v1 + 0.03, wz), (0.08, 0.06, w1 - w0), (0.9, 0.88, 0.82))
    night = when(s.group("Night", lights), "Night")
    textured(s.box("City Night", night, (H + 3.0, 1.8, wz), (0.02, 3.0, 4.6), (1, 1, 1), shadows=False), "CityNight", emissive=True, emissive_intensity=1.2)
    light(s, night, "City Glow", (H - 0.5, 1.9, wz), color=(0.55, 0.62, 1.0), intensity=2.2, range_=4.0)
    day = when(s.group("Day", lights), "Day")
    textured(s.box("City Day", day, (H + 3.0, 1.8, wz), (0.02, 3.0, 4.6), (1, 1, 1), shadows=False), "CityDay", emissive=True, emissive_intensity=1.8)
    sun = (H + 2.6, 3.9, wz - 0.4)
    light(s, day, "Sun Through The Blinds", sun, kind="Spot", color=(1.0, 0.9, 0.72), intensity=140.0, range_=12.0,
          rot=look_rotation(sun, (H - 2.6, 0.0, wz + 0.4)), inner=12.0, outer=22.0, shadows=True, volumetric=7.0)
    light(s, day, "Sky Fill", (H - 0.6, 2.0, wz), color=(0.75, 0.85, 1.0), intensity=3.0, range_=5.0)
    # The couch under it, the rug, the coffee table (and the lava lamp, once earned).
    s.prop("Couch", items, "Assets/Venues/Backyard/Models/Sofa.obj", (H - 0.5, 0.0, wz), yaw=90.0)
    # The cat made it to the big time too: the studio's couch arm is the best spot in the building
    # (the seats are the band's).
    cat(s, items, (H - 0.55, 0.62, wz - 0.95), yaw=200.0)
    textured(s.box("Lounge Rug", items, (H - 1.5, 0.006, wz), (1.8, 0.01, 2.6), (1, 1, 1), rough=1.0, shadows=False), "RugBlue")
    tx, tz = H - 1.55, wz
    s.box("Coffee Table", items, (tx, 0.4, tz), (0.6, 0.05, 1.1), WALNUT, rough=0.4)
    for dx in (-0.25, 0.25):
        for dz in (-0.5, 0.5):
            s.box(f"Table Leg {dx} {dz}", items, (tx + dx, 0.19, tz + dz), (0.04, 0.38, 0.04), WALNUT)
    # The laptop (GET SONGS) is on the left with the rest of PLAY: on its side table by the practice
    # corner (front_end_menu()), its screen to the overview.
    lx, lz = LAPTOP
    back = (math.sin(math.radians(LAPTOP_YAW)), math.cos(math.radians(LAPTOP_YAW)))
    s.prop("Laptop Base", stations, "Assets/Hideout/Models/LaptopDeck.obj", (lx, LAPTOP_TOP + 0.01, lz), yaw=LAPTOP_YAW)
    scr = s.group("Laptop Lid", stations, (round(lx + back[0] * 0.14, 4), LAPTOP_TOP + 0.128, round(lz + back[1] * 0.14, 4)))
    scr.components[0]["Rotation"] = [0.0, LAPTOP_YAW, 0.0]
    laptop_page(textured(s.box("Laptop Screen", scr, (0.0, 0.0, 0.0), (0.34, 0.22, 0.012), (1, 1, 1), rot=(12, 0, 0), rough=0.2, shadows=False), "LaptopScreen",
             emissive=True, emissive_intensity=1.1))
    station(s, stations, "Laptop", "Laptop", (lx, LAPTOP_TOP + 0.075, lz), (-back[0] * 0.95, 0.5, -back[1] * 0.95), 40,
            label_at=(lx, LAPTOP_TOP + 0.7, lz))
    s.prop("Listening Interface", items, "Assets/Hideout/Models/AudioInterface.obj", (tx + 0.10, 0.425, tz + 0.17), yaw=90)
    s.prop("Demo Tapes", items, "Assets/Hideout/Models/DemoTapes.obj", (tx - 0.14, 0.425, tz + 0.27), yaw=78)
    lava_lamp(s, items, (tx, 0.425, tz + 0.42))
    s.prop("Plant", items, "Assets/Venues/Backyard/Models/PottedPlant.obj", (H - 0.45, 0.0, 0.6), scale=1.3)
    s.box("Fig Trunk", items, (H - 0.45, 1.0, 0.6), (0.04, 1.2, 0.04), (0.35, 0.25, 0.15), shape="Cylinder")
    rnd = random.Random(717)
    for i in range(14):
        s.box(f"Fig Leaf {i}", items, (H - 0.45 + rnd.uniform(-0.3, 0.3), 1.3 + rnd.uniform(0, 0.6), 0.6 + rnd.uniform(-0.3, 0.3)), (0.22, 0.03, 0.15),
              (0.18, 0.4, 0.15), rot=(rnd.uniform(-30, 30), rnd.uniform(0, 180), rnd.uniform(-20, 20)), shape="Sphere", rough=0.7)
    # The turntable on its cabinet (the radio): the record turns, the meters bounce; records below.
    rx, rz = H - 0.4, 3.95
    s.box("Cabinet", items, (rx, 0.36, rz), (0.6, 0.72, 0.9), WALNUT, rough=0.5)
    radio = slot(s, items, "Turntable", "Radio")
    s.box("Plinth", radio, (rx, 0.77, rz - 0.15), (0.4, 0.08, 0.46), (0.18, 0.12, 0.08), rough=0.4)
    platter = s.entity("Platter", radio, (rx, 0.82, rz - 0.15))
    motion(platter, "Spin", speed=200.0, axis=(0, 1, 0))
    # The placeholder disc sits under the collection's own record (collection(): turntable_record at
    # the platter's top, 0.8245), shrunk and sunk so none of it pokes through.
    s.box("Record", platter, (0.0, 0.0, 0.0), (0.27, 0.008, 0.27), (0.04, 0.04, 0.045), shape="Cylinder", metallic=0.3, rough=0.25)
    s.box("Label", platter, (0.0, 0.0, 0.0), (0.1, 0.004, 0.1), (0.85, 0.2, 0.15), shape="Cylinder")
    s.box("Label Stripe", platter, (0.025, 0.0, 0.0), (0.04, 0.003, 0.01), (0.95, 0.9, 0.8))
    s.studio_radio = radio
    rod(s, radio, "Tonearm", (rx + 0.15, 0.86, rz + 0.02), (rx + 0.03, 0.84, rz - 0.2), 0.008, CHROME, metallic=0.9)
    amp = (rx, 0.84, rz + 0.3)
    s.box("Tube Amp", radio, amp, (0.36, 0.14, 0.26), (0.2, 0.2, 0.22), metallic=0.5, rough=0.4)
    for k, dz in enumerate((-0.07, 0.07)):
        tube = s.box(f"Valve {k}", radio, (amp[0] + 0.05, amp[1] + 0.12, amp[2] + dz), (0.04, 0.1, 0.04), (1.0, 0.6, 0.25), shape="Capsule",
                     emissive=(1.0, 0.5, 0.15), emissive_intensity=3.0, shadows=False)
        motion(tube, "Pulse", amount=0.3, speed=0.1, music=True)
    for k, dz in enumerate((-0.06, 0.06)):
        s.box(f"VU {k}", radio, (amp[0] - 0.181, amp[1], amp[2] + dz), (0.004, 0.06, 0.09), (1.0, 0.85, 0.5), emissive=(1.0, 0.75, 0.35),
              emissive_intensity=2.5, shadows=False)
        needle = s.entity(f"VU Needle {k}", radio, (amp[0] - 0.185, amp[1] - 0.025, amp[2] + dz))
        motion(needle, "Sway", amount=22.0, speed=0.6, axis=(1, 0, 0), music=True, phase=0.5 * k)
        s.box("Needle", needle, (0.0, 0.025, 0.0), (0.002, 0.05, 0.003), BLACK, shadows=False)
    boombox_display(s, radio, (rx - 0.302, 0.6, rz), "-x", width=0.36)
    # The hi-fi: the song as it is, standing at it.
    speaker(station(s, stations, "Radio", "Radio", (rx, 0.85, rz), (-1.4, 0.55, -0.4), 40))
    shelf = slot(s, items, "Records", "Shelf")
    for i in range(12):
        menu_only(s.box(f"Sleeve {i}", shelf, (rx - 0.05, 0.3, rz - 0.4 + i * 0.065), (0.32, 0.31, 0.02),
                        [(0.8, 0.2, 0.2), (0.2, 0.5, 0.8), (0.9, 0.8, 0.2), (0.1, 0.1, 0.1), (0.9, 0.9, 0.85)][i % 5], rough=0.7))
    # Beside the hi-fi, between it and the record wall, an open walnut cube of records: the song
    # library's (it's the studio's own, there whether the record shelf item is in or not).
    def record_cube():
        x0, x1, z0, z1 = RECORD_CUBE
        cube = s.group("Record Cube", items)
        s.slab("Record Cube Bottom", cube, x0, x1, 0.0, 0.03, z0, z1, WALNUT, rough=0.5)
        s.slab("Record Cube Top", cube, x0, x1, 0.42, 0.45, z0, z1, WALNUT, rough=0.5)
        s.slab("Record Cube Side A", cube, x0, x1, 0.03, 0.42, z0, z0 + 0.02, WALNUT, rough=0.5)
        s.slab("Record Cube Side B", cube, x0, x1, 0.03, 0.42, z1 - 0.02, z1, WALNUT, rough=0.5)
        s.slab("Record Cube Back", cube, x1 - 0.02, x1, 0.03, 0.42, z0 + 0.02, z1 - 0.02, WALNUT, rough=0.5)
        records(s, cube, "Library Shelf", (H - 0.22, 0.03, (z0 + z1) / 2), slots=11, spacing=0.03, lean=4.0, slide_out=0.36)
    later(s, record_cube)
    # A floor lamp by the couch.
    fl = (H - 0.5, 0.0, w0 - 0.35)
    rod(s, items, "Floor Lamp Pole", fl, (fl[0], 1.6, fl[2]), 0.025, BRASS, metallic=0.8)
    shade = s.box("Floor Lamp Shade", items, (fl[0], 1.65, fl[2]), (0.4, 0.3, 0.4), (0.9, 0.85, 0.72), shape="Cylinder", rough=0.9,
                  emissive=(1.0, 0.82, 0.55), emissive_intensity=0.9)
    glow_light(shade, color=(1.0, 0.78, 0.5), intensity=7.0, range_=5.0)


def right_wall(s, geo, items, stations, lights):
    """The gold and platinum, the trophies, the guitars, the Hammond and its Leslie."""
    tz = 3.95
    station(s, stations, "Trophy Wall", "TrophyWall", (H - 0.05, 2.15, tz), (-2.0, -0.25, -0.5), 50)
    # Platinum, always (the studio's own), and the band's gold once they have it.
    for i, (z, y) in enumerate(((tz - 0.55, 2.45), (tz + 0.55, 2.45))):
        s.box(f"Plat Frame {i}", items, (H - 0.03, y, z), (0.04, 0.5, 0.42), BLACK, rough=0.4)
        s.box(f"Plat Mat {i}", items, (H - 0.052, y, z), (0.004, 0.44, 0.36), (0.92, 0.9, 0.86))
        s.box(f"Plat Record {i}", items, (H - 0.058, y + 0.04, z), (0.28, 0.006, 0.28), PLATINUM, rot=(0, 0, 90), shape="Cylinder", metallic=0.75, rough=0.35, emissive=(0.5, 0.5, 0.55), emissive_intensity=0.25)
        s.box(f"Plat Plate {i}", items, (H - 0.058, y - 0.18, z), (0.004, 0.04, 0.16), GOLD, metallic=0.9, rough=0.25)
    rec = slot(s, items, "Gold Record", "GoldRecord", view=(-1.14, -0.06, -0.2))
    s.box("Gold Frame", rec, (H - 0.03, 2.45, tz), (0.04, 0.56, 0.46), BLACK, rough=0.4)
    s.box("Gold Mat", rec, (H - 0.052, 2.45, tz), (0.004, 0.5, 0.4), (0.92, 0.9, 0.86))
    s.box("Gold Disc", rec, (H - 0.058, 2.49, tz), (0.32, 0.006, 0.32), GOLD, rot=(0, 0, 90), shape="Cylinder", metallic=0.8, rough=0.3, emissive=(0.6, 0.45, 0.15), emissive_intensity=0.3)
    readout(scrawl(s, rec, "Gold Plate", (H - 0.06, 2.24, tz), "", 0.022, (0.1, 0.08, 0.04), facing="-x"), "BandName", max_letters=20, upper=True)
    gold_slot = stand_in(s, items, "Gold Goes Here", "GoldRecord")
    s.box("Empty Frame", gold_slot, (H - 0.03, 2.45, tz), (0.04, 0.56, 0.46), BLACK, rough=0.4)
    s.box("Empty Mat", gold_slot, (H - 0.052, 2.45, tz), (0.004, 0.5, 0.4), (0.92, 0.9, 0.86))
    scrawl(s, gold_slot, "Empty Note", (H - 0.056, 2.45, tz), "reserved:\nYOUR\nFIRST GOLD", 0.045, (0.3, 0.3, 0.32), facing="-x")
    plaques = {}
    for slot_name, z in (("PlaqueA", tz - 0.55), ("PlaqueB", tz + 0.55)):
        p = slot(s, items, slot_name, slot_name, view=(-0.82, 0.05, -0.14))
        plaques[slot_name] = p
        s.box("Plaque", p, (H - 0.03, 1.7, z), (0.03, 0.32, 0.26), WALNUT, rough=0.5)
        s.box("Plate", p, (H - 0.05, 1.7, z), (0.01, 0.18, 0.18), GOLD, metallic=0.9, rough=0.25)
    head = slot(s, items, "Signed Snare Head", "WallLeft", view=(-0.86, 0.04, 0.07))
    s.box("Signed Head", head, (H - 0.03, 1.72, tz), (0.36, 0.01, 0.36), WHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.6)
    scrawl(s, head, "Signature", (H - 0.04, 1.72, tz), "rock on!\n- T.", 0.045, (0.1, 0.1, 0.12), facing="-x", font=MARKER, tilt=12.0)
    # The front of the wall: the band poster by the teal absorber, the guitars under the diffuser.
    # The back of it is the record collection's.
    band = slot(s, items, "Band Poster", "PosterA")
    s.box("Poster Frame", band, (H - 0.03, 1.85, 0.2), (0.03, 0.66, 0.46), BLACK)
    poster(s, band, "Poster", "PosterGhostNotes", (H - 0.05, 1.85, 0.2), 0.4, 0.6, "-x")
    poster(s, plaques["PlaqueB"], "Certificate", "Certificate", (H - 0.059, 1.71, tz + 0.55), 0.23, 0.165, "-x")
    tally(s, items, (H - 0.012, 1.15, tz + 0.6), "-x")
    # The guitars, on stands along the wall.
    for i, (z, model) in enumerate(((-1.3, "Guitar"), (-0.85, "Guitar"), (-0.4, "Bass"), (0.05, "Guitar"))):
        g = s.entity(f"Wall {model} {i}", items, (H - 0.32, 0.62 if model == "Guitar" else 0.66, z), (0.0, -100.0 + 8 * i, -80.0))
        g.add({"Type": "Model", "ModelPath": f"Assets/Models/Instruments/Runtime/{model}.obj"})
        rod(s, items, f"Guitar Stand {i}", (H - 0.35, 0.0, z), (H - 0.32, 0.5, z), 0.02, BLACK)
    # The Hammond in the back right corner, its Leslie beside it toward the kit.
    s.prop("Hammond", items, "Assets/Hideout/Models/TonewheelOrgan.obj", ORGAN)
    # The Leslie on the Hammond's other side, so the corner is the record wall's.
    lx, lz = 1.4, D - 0.5
    s.prop("Leslie", items, "Assets/Hideout/Models/RotaryCabinet.obj", (lx, 0, lz))
    horn = s.entity("Leslie Horn", items, (lx, 0.95, lz))
    motion(horn, "Spin", speed=420.0, axis=(0, 1, 0))
    for k in (-1, 1):
        s.box(f"Horn {k}", horn, (k * 0.12, 0.0, 0.0), (0.22, 0.07, 0.07), (0.6, 0.6, 0.62), rot=(0, 0, 90), shape="Cylinder", metallic=0.7)


def practice_corner(s, items, stations):
    """Front left: the pad on its stand and the metronome. The wishlist's chart stand is built
    here too, though it stands in the lounge (BAND's part of the room)."""
    px, pz = -2.6, 2.3
    station(s, stations, "Practice Pad", "PracticePad", (px, 0.78, pz), (1.35, 0.6, -0.75), 40)
    rod(s, items, "Pad Stand", (px, 0.0, pz), (px, 0.7, pz), 0.025, CHROME, metallic=0.9)
    for k in range(3):
        a = math.radians(120 * k)
        rod(s, items, f"Pad Stand Leg {k}", (px + 0.25 * math.cos(a), 0.0, pz + 0.25 * math.sin(a)), (px, 0.25, pz), 0.018, CHROME, metallic=0.9)
    pad = slot(s, items, "Practice Pad", "PracticePad")
    s.box("Pad", pad, (px, 0.74, pz), (0.32, 0.035, 0.32), (0.12, 0.12, 0.12), shape="Cylinder", rough=0.9)
    s.box("Pad Rim", pad, (px, 0.725, pz), (0.34, 0.025, 0.34), (0.75, 0.1, 0.1), shape="Cylinder", rough=0.6)
    rod(s, pad, "Pad Stick", (px - 0.15, 0.77, pz - 0.05), (px + 0.2, 0.77, pz - 0.15), 0.014, (0.86, 0.72, 0.46))
    bare = stand_in(s, items, "No Pad Yet", "PracticePad")
    s.box("Bare Basket", bare, (px, 0.71, pz), (0.3, 0.02, 0.3), CHROME, shape="Cylinder", metallic=0.9)
    s.prop("Practice Stool", items, "Assets/Models/Venue/Stool.obj", (px + 0.45, 0.0, pz - 0.1), scale=0.8)
    light(s, stations, "Practice Corner", (px + 0.4, 1.9, pz - 0.4), color=(1.0, 0.88, 0.72), intensity=6.0, range_=3.5)
    met = slot(s, items, "Metronome", "Metronome")
    s.box("Metronome Table", met, (px - 0.5, 0.6, pz + 0.1), (0.35, 0.03, 0.35), WALNUT)
    rod(s, met, "Metronome Table Leg", (px - 0.5, 0.0, pz + 0.1), (px - 0.5, 0.6, pz + 0.1), 0.03, BLACK)
    s.box("Metronome", met, (px - 0.5, 0.71, pz + 0.1), (0.1, 0.18, 0.08), (0.45, 0.12, 0.08), rough=0.6)
    arm = s.entity("Metronome Arm", met, (px - 0.5, 0.65, pz + 0.05))
    motion(arm, "Sway", amount=25.0, speed=0.0, axis=(0, 0, 1), music=True)
    s.box("Arm", arm, (0.0, 0.08, 0.0), (0.006, 0.16, 0.006), CHROME, metallic=0.9, shadows=False)
    # The wishlist: on the chart stand at the lounge's near end, where the band would read it,
    # turned to the overview.
    ms = (WISHLIST[0], 0.0, WISHLIST[1])
    rod(s, items, "Chart Stand Pole", ms, (ms[0], 1.1, ms[2]), 0.015, BLACK, metallic=0.5)
    stand = s.group("Chart Stand", items, (ms[0], 1.22, ms[2]))
    stand.components[0]["Rotation"] = [-20.0, WISHLIST_YAW, 0.0]
    s.box("Chart Stand Desk", stand, (0.0, 0.0, 0.01), (0.5, 0.34, 0.01), BLACK, metallic=0.4)
    textured(s.box("Wishlist Page", stand, (0.0, 0.02, 0.0), (0.27, 0.35, 0.003), (1, 1, 1), rough=0.9, shadows=False), "NotebookRehearsal",
             emissive=True, emissive_intensity=0.25)
    wishes = ("gold-record", "teacher-certificate", "fc-plaque", "signed-snare-head", "neon-sign", "lava-lamp", "vinyl-shelf", "spare-cymbal", "stick-bag")
    for i, item in enumerate(wishes):
        readout(scrawl(s, stand, f"Wish {i}", (-0.098, 0.124 - i * 0.0202, -0.003), "", 0.017, INK, align="Left", anchor="Bottom"), "Wishlist", item=item)
    turn = math.radians(WISHLIST_YAW)
    view_at = (0.2 * math.cos(turn) - 0.85 * math.sin(turn), 0.2, -0.85 * math.cos(turn) - 0.2 * math.sin(turn))
    station(s, stations, "Wishlist", "Wishlist", (ms[0], 1.25, ms[2]), view_at, 40, label_at=(ms[0], 1.5, ms[2]))


def moving_in(s, items):
    """The first visit: flight cases from the van by the door."""
    cases = when(s.group("Moving In", items), "MovingIn")
    for i, (x, z, y, yaw) in enumerate(((-1.4, 0.4, 0.0, 10.0), (-1.3, 0.45, 0.62, -6.0), (1.3, 0.6, 0.0, -14.0))):
        g = s.group(f"Case {i}", cases, (x, y, z))
        g.components[0]["Rotation"] = [0.0, yaw, 0.0]
        s.prop("Body", g, "Assets/Hideout/Models/TourRoadCase.obj", (0, 0, 0))
        for yy in (0.02, 0.6):
            s.box(f"Edge {yy}", g, (0.0, yy, -0.288), (0.33, 0.023, 0.003), ((0.31, 0.66, 0.8), GOLD, OFFWHITE)[i], rough=0.65)
        scrawl(s, g, "Stencil", (0.0, 0.25, -0.29), ("STANDS", "RIBBON MICS", "TAPES")[i], 0.08, WHITE, font=MARKER)


def band(s, items):
    """The bassist listens from by the control room. Keys and vocals share the couch, the
    guitarist has the far end of its rug beside the old four-track."""
    drummer_head = (0.4, 1.15, 6.45)
    wz = (LOUNGE_WIN[0] + LOUNGE_WIN[1]) / 2
    pos, yaw = couch_seat((H - 0.5, 0.0, wz), 90.0, 0.55, back=0.02)
    member(s, items, "keys", pos, yaw, "Lounge", seat_height=0.68, phone=True, look_at=drummer_head)
    member(s, items, "bass", BASS_STOOL, 73.0, "Perch", seat_height=0.64, look_at=drummer_head)
    pos, yaw = couch_seat((H - 0.5, 0.0, wz), 90.0, 0.0, back=0.02)
    member(s, items, "vocals", pos, yaw, "Lounge", seat_height=0.68, phone=True, look_at=drummer_head)
    member(s, items, "guitar", (2.46, 0.011, 3.29), -76.0, "Floor", seat_height=0.1, look_at=drummer_head)


# ---- the record collection (DRU-103; moved to the right wall for DRU-120) ----------------------
# The back of the right wall, from the trophies' tally to the back wall (z 4.93 to 8.19), with the
# rest of COLLECTION: the trophies, the turntable and the library's record cube are just in front
# of it. Four stacks of walnut cube modules, each storage unit its own module appearing with the
# unit; the earliest units nearest the trophies, so a small collection isn't strung along the
# wall: the tapes' stack (stack and shoebox side by side on the floor, the crate's two cubes on
# them, the rack's on top), the vinyl's stack (lean and crate, the cabinet, the shelves), the tape
# wall's six cubes, the vinyl wall's six in the corner. A unit of one format only ever comes after
# the ones before it, so a module standing on an earlier unit's never floats. The ten most played
# hang over it all in black frames.
#
# Positions along the wall are room z ("across": the room's right as it faces the wall is -z, so
# a module's column 0, on the left as seen, is its +z end); into a cell is +x, from the cubes'
# front edge XF to the wall.

CELL, BOARD = 0.36, 0.025
TAPE_LAYER = 0.125           # a tape cell's insert shelves, a layer this far apart
SPINE = (0.9, 0.88, 0.84)
REEL_BOX = (0.5, 0.36, 0.22)
TURN = -90.0                 # the cells' pieces were laid out facing the room along +z: this turns them to face -x


def _at(across, y, into):
    """A room point in the record wall: across is room z, into how far into a cell from its front."""
    return (round(XF + into, 4), round(y, 4), round(across, 4))


def _cells(columns, rows, plinth):
    """walnut_cubes' cells, worked out before it is built: (bottom of each row from the module's
    floor, the middle across of each column in its own frame, + the room's right as it faces it)."""
    wide = columns * CELL + (columns + 1) * BOARD
    bottoms = [plinth + BOARD + r * (CELL + BOARD) for r in range(rows)]
    centres = [-wide / 2 + BOARD + CELL / 2 + c * (CELL + BOARD) for c in range(columns)]
    return bottoms, centres


def _module_cells(z, y, columns, rows):
    """Each cell's (middle across in room z, floor y) for a module whose front edge's middle is at
    room z, standing at height y; [row][column], row 0 the bottom, column 0 on the left as seen."""
    plinth = 0.06 if y == 0.0 else 0.002
    bottoms, centres = _cells(columns, rows, plinth)
    return [[(round(z - centres[c], 4), round(y + bottoms[r], 4)) for c in range(columns)] for r in range(rows)]


def _local(marker_at, at):
    return tuple(round(at[i] - marker_at[i], 4) for i in range(3))


def _module(s, marker, marker_at, name, z, y, columns, rows):
    """The unit's walnut cubes, under its first marker (positions under a marker are its own)."""
    walnut_cubes(s, marker, name, _local(marker_at, _at(z, y, 0.0)), columns, rows, facing="-x", plinth=0.06 if y == 0.0 else 0.002)


def _tape_inserts(s, marker, marker_at, cell, name, layers=3):
    """Thin walnut shelves across a tape cell, one under each layer of tapes but the bottom."""
    z, y = cell
    for k in range(1, layers):
        s.box(f"{name} Insert {k}", marker, _local(marker_at, _at(z, y + k * TAPE_LAYER - 0.005, 0.18)), (0.34, 0.01, CELL - 0.004), WALNUT, rough=0.5)


def _tape_cell(s, shows, unit, cell, layers, name, host=None):
    """A tape cell: runs of tapes on three layers, spines to the room. host: (marker, its position)
    that the cell's inserts go under (the unit's first marker); none: this cell's first run is it."""
    z, y = cell
    first = None
    for k, cap in enumerate(layers):
        if cap <= 0:
            continue
        at = _at(z, y + k * TAPE_LAYER, 0.075)
        e = tape_run(s, shows, f"{name} {k}", at, "-x", unit, cap)
        if first is None:
            first = (e, at)
    host = host or first
    _tape_inserts(s, host[0], host[1], cell, name, len(layers))
    return first


def _vinyl_cell(s, shows, unit, cell, cap, name):
    z, y = cell
    at = _at(z, y, 0.175)
    return record_row(s, shows, name, at, (0.0, 0.0, -1.0), unit, cap, spacing=0.016, lean=3.0), at


def _face_cell(s, shows, unit, cell, cap, name):
    z, y = cell
    at = _at(z, y, 0.02 + cap * 0.008)
    return record_face_out(s, shows, name, at, "-x", unit, cap, spacing=0.016, lean=12.0), at


def _reel_boxes(s, marker, marker_at, cell, name):
    """A cell of quarter-inch reel boxes, the studio's own masters: three lying, two leaning."""
    z, y = cell
    for k in range(3):
        s.box(f"{name} Reel Box {k}", marker, _local(marker_at, _at(z + 0.01 * (k - 1), y + 0.014 + k * 0.028, 0.18)), (0.28, 0.026, 0.28), REEL_BOX,
              rot=(0.0, 4.0 * (k - 1) + TURN, 0.0), rough=0.85)
        s.box(f"{name} Reel Spine {k}", marker, _local(marker_at, _at(z + 0.01 * (k - 1), y + 0.014 + k * 0.028, 0.039)), (0.2, 0.012, 0.002), SPINE,
              rot=(0.0, 4.0 * (k - 1) + TURN, 0.0), rough=0.9, shadows=False)
    for k in range(2):
        s.box(f"{name} Reel Lean {k}", marker, _local(marker_at, _at(z - 0.06 + k * 0.03, y + 0.235, 0.25 + k * 0.03)), (0.28, 0.28, 0.026), REEL_BOX,
              rot=(-8.0, TURN, 0.0), rough=0.85)


def _plant(s, marker, marker_at, cell, name):
    """A little potted plant in a cell."""
    z, y = cell
    s.box(f"{name} Pot", marker, _local(marker_at, _at(z, y + 0.06, 0.18)), (0.13, 0.12, 0.13), (0.86, 0.84, 0.8), shape="Cylinder", rough=0.6)
    rnd = random.Random(sum(map(ord, name)))
    for k in range(7):
        side = rnd.uniform(-0.07, 0.07)
        up = rnd.uniform(0.0, 0.1)
        out = rnd.uniform(-0.07, 0.07)
        s.box(f"{name} Leaf {k}", marker, _local(marker_at, _at(z + side, y + 0.16 + up, 0.18 - out)),
              (0.12, 0.02, 0.07), (0.2, 0.42, 0.17), rot=(rnd.uniform(-30, 30), rnd.uniform(0, 180) + TURN, rnd.uniform(-25, 25)), shape="Sphere", rough=0.7)


def _monitor(s, marker, marker_at, cell, name):
    """A little white nearfield monitor standing in a cell, facing the room."""
    z, y = cell
    s.box(f"{name} Cabinet", marker, _local(marker_at, _at(z, y + 0.13, 0.14)), (0.2, 0.26, 0.17), (0.9, 0.9, 0.88), rough=0.4)
    s.box(f"{name} Woofer", marker, _local(marker_at, _at(z, y + 0.095, 0.039)), (0.12, 0.006, 0.12), (0.12, 0.12, 0.13), rot=(90, TURN, 0), shape="Cylinder")
    s.box(f"{name} Tweeter", marker, _local(marker_at, _at(z, y + 0.205, 0.039)), (0.04, 0.006, 0.04), (0.12, 0.12, 0.13), rot=(90, TURN, 0), shape="Cylinder")


RECORD_WALL = (4.93, 8.19)   # the record wall along the right wall: z from, z to
RECORD_WALL_MID = round((RECORD_WALL[0] + RECORD_WALL[1]) / 2, 4)


def collection(s, items):
    """The player's records (Tools/Hideout/records_dress.py): the record wall on the back of the
    right wall, the ten most played over it, the radio song's record on the turntable."""
    shows = s.group("Collection", items)
    # The tapes' stack: z 4.93 to 5.75, by the trophies' tally.
    tz = 5.34
    band0 = [_module_cells(tz + 0.205, 0.0, 1, 1)[0][0], _module_cells(tz - 0.205, 0.0, 1, 1)[0][0]]
    stack_cell = band0[0]
    at = _at(stack_cell[0], stack_cell[1], 0.16)
    e = tape_pile(s, shows, "Tape Stack", at)
    _module(s, e, at, "Tape Stack Cube", tz + 0.205, 0.0, 1, 1)
    first, first_at = e, at        # in the room as soon as anything is owned, as the wall is
    e, at = _tape_cell(s, shows, "tape-shoebox", band0[1], (9, 8), "Shoebox Tapes")
    _module(s, e, at, "Shoebox Cube", tz - 0.205, 0.0, 1, 1)
    y1 = 0.47
    crate = _module_cells(tz, y1, 2, 1)[0]
    e, at = _tape_cell(s, shows, "tape-crate", crate[0], (10, 10), "Crate Tapes")
    _module(s, e, at, "Tape Crate Cubes", tz, y1, 2, 1)
    _reel_boxes(s, e, at, crate[1], "Crate")
    y2 = round(y1 + 0.002 + CELL + 2 * BOARD, 4)
    rack = _module_cells(tz, y2, 2, 1)[0]
    e, at = _tape_cell(s, shows, "tape-rack", rack[0], (14, 13, 13), "Rack Tapes")
    _module(s, e, at, "Tape Rack Cubes", tz, y2, 2, 1)
    hz, hy = rack[1]
    s.prop("Rack Headphones", e, "Assets/Hideout/Models/Headphones.obj", _local(at, _at(hz, hy + 0.27, 0.16)), yaw=180.0 + TURN)
    # The tape wall: six cubes on the floor, the top two of tapes (left first), reel boxes and a
    # plant in the middle, a pair of little monitors at the bottom, so a wall still waiting for its
    # tapes isn't bare.
    wz = 6.99
    wall = _module_cells(wz, 0.0, 2, 3)
    e, at = _tape_cell(s, shows, "tape-wall", wall[2][0], (16, 16, 16), "Tape Wall A")
    _module(s, e, at, "Tape Wall Cubes", wz, 0.0, 2, 3)
    _tape_cell(s, shows, "tape-wall", wall[2][1], (16, 16), "Tape Wall B", host=(e, at))
    _reel_boxes(s, e, at, wall[1][0], "Tape Wall")
    _plant(s, e, at, wall[1][1], "Tape Wall")
    _monitor(s, e, at, wall[0][0], "Tape Wall Monitor L")
    _monitor(s, e, at, wall[0][1], "Tape Wall Monitor R")
    # The vinyl wall, in the back corner: the top row first (a face-out cell, then spines), then
    # the middle; reel boxes and a plant at the bottom.
    vz = 7.79
    wall = _module_cells(vz, 0.0, 2, 3)
    e, at = _face_cell(s, shows, "vinyl-wall", wall[2][0], 10, "Vinyl Wall A")
    _module(s, e, at, "Vinyl Wall Cubes", vz, 0.0, 2, 3)
    _vinyl_cell(s, shows, "vinyl-wall", wall[2][1], 20, "Vinyl Wall B")
    _vinyl_cell(s, shows, "vinyl-wall", wall[1][0], 20, "Vinyl Wall C")
    _face_cell(s, shows, "vinyl-wall", wall[1][1], 10, "Vinyl Wall D")
    _reel_boxes(s, e, at, wall[0][0], "Vinyl Wall")
    _plant(s, e, at, wall[0][1], "Vinyl Wall")
    # The vinyl's stack: z 5.76 to 6.58, beside the tapes'.
    sz = 6.17
    band0 = [_module_cells(sz + 0.205, 0.0, 1, 1)[0][0], _module_cells(sz - 0.205, 0.0, 1, 1)[0][0]]
    e, at = _face_cell(s, shows, "vinyl-lean", band0[0], 5, "Vinyl Lean")
    _module(s, e, at, "Vinyl Lean Cube", sz + 0.205, 0.0, 1, 1)
    e, at = _vinyl_cell(s, shows, "vinyl-crate", band0[1], 15, "Vinyl Crate")
    _module(s, e, at, "Vinyl Crate Cube", sz - 0.205, 0.0, 1, 1)
    cab = _module_cells(sz, y1, 2, 1)[0]
    e, at = _vinyl_cell(s, shows, "vinyl-cabinet", cab[0], 12, "Cabinet Spines")
    _module(s, e, at, "Vinyl Cabinet Cubes", sz, y1, 2, 1)
    _face_cell(s, shows, "vinyl-cabinet", cab[1], 8, "Cabinet Faces")
    shelves = _module_cells(sz, y2, 2, 1)[0]
    e, at = _vinyl_cell(s, shows, "vinyl-shelves", shelves[0], 20, "Shelves A")
    _module(s, e, at, "Vinyl Shelves Cubes", sz, y2, 2, 1)
    _vinyl_cell(s, shows, "vinyl-shelves", shelves[1], 20, "Shelves B")
    # The ten most played over it all, the gold pressings first, a picture light over each column.
    mz, my = RECORD_WALL_MID, 2.0
    framed_wall(s, shows, "Most Played", (H, my, mz), "-x", 10, 5, (0.035, 0.03, 0.028), spacing=0.42, gold_first=True)
    for c in range(5):
        # Under the first unit's marker, so a wall with nothing on it isn't lit up.
        picture_light(s, first, f"Most Played Light {c}", _local(first_at, (H, 2.48, round(mz + (2 - c) * 0.42, 4))), "-x", width=0.3, intensity=1.6,
                      reach=0.75)
    # A low warm fill in front of the cubes, so the first few modules aren't black in the records
    # station's shot.
    light(s, first, "Record Wall Fill", _local(first_at, (XF - 0.27, 0.9, RECORD_WALL_MID)), color=(1.0, 0.8, 0.58), intensity=2.5, range_=2.0)
    # Two ceiling spots washing the cubes.
    for i, z in enumerate((5.75, 7.45)):
        at = (H - 2.1, TOP - 0.06, z)
        aim = (H, 0.55, z + 0.05)
        pitch, yaw, _ = look_rotation(at, aim)
        s.box(f"Record Wall Can {i}", shows, at, (0.1, 0.1, 0.1), BLACK, rot=(pitch + 90.0, yaw, 0.0), shape="Cylinder", metallic=0.6)
        light(s, shows, f"Record Wall Spot {i}", at, kind="Spot", color=(1.0, 0.88, 0.7), intensity=20.0, range_=6.0, rot=look_rotation(at, aim),
              inner=20.0, outer=34.0)
    # The radio's song on the turntable: on the platter's top, gone with the radio.
    rx, rz = H - 0.4, 3.95
    turntable_record(s, s.studio_radio, "Turntable Record", (rx, 0.8245, rz - 0.15))
    # A small warm spot from above the cabinet so the label's art reads in the dark corner.
    lamp = (rx - 0.35, 1.55, rz - 0.15)
    light(s, s.studio_radio, "Turntable Spot", lamp, kind="Spot", color=(1.0, 0.85, 0.65), intensity=4.0, range_=2.0,
          rot=look_rotation(lamp, (rx, 0.82, rz - 0.15)), inner=12.0, outer=24.0)


def front_end_menu(s, items, stations, marks):
    """The front-end menu's parts of the room (Docs/Hideout-and-Progression.md -> The studio): PLAY
    the left and the kit (the gig board, the practice pad, the laptop on its side table, the
    kit), COLLECTION the right wall (the trophies, the turntable, the record wall behind them),
    ARCADE the slot cabinet against the vocal booth with a mic stand beside it, BAND the lounge
    (the couch, the wishlist's chart stand) with the band's name on the kick, SETTINGS the console
    through the control room glass. Each category has its view (HideoutZone): the eye a step from
    the overview's, so moving between them reads as a head turn, and the category's props right of
    the menu's list."""
    # The laptop's side table: a walnut top on a black pedestal, turned with the laptop.
    lx, lz = LAPTOP
    top = s.box("Laptop Table Top", items, (lx, LAPTOP_TOP - 0.0175, lz), (0.52, 0.035, 0.42), WALNUT, rot=(0, LAPTOP_YAW, 0), rough=0.45)
    rod(s, items, "Laptop Table Pedestal", (lx, 0.02, lz), (lx, LAPTOP_TOP - 0.035, lz), 0.03, BLACK, metallic=0.5)
    s.box("Laptop Table Foot", items, (lx, 0.012, lz), (0.36, 0.024, 0.36), BLACK, shape="Cylinder", metallic=0.5, rough=0.4)
    # The mic stand the singer tries out the vocal test on, by the cabinet, its mic toward the room.
    s.prop("Vocal Test Mic", items, "Assets/Models/Instruments/Runtime/MicStand.obj", MIC, yaw=180.0)
    mic = (MIC[0], 1.52, MIC[2] - 0.17)
    station(s, stations, "Vocal Test", "VocalTest", mic, (0.55, 0.1, -1.4), 40, label_at=(MIC[0], 1.85, MIC[2]))
    # The name tag hangs over the neon, leaving the player clear. The close-up
    # still frames the kick, where the name appears even before earning the neon.
    wz = (LOUNGE_WIN[0] + LOUNGE_WIN[1]) / 2
    station(s, stations, "The Band", "Band", (H - 0.75, 1.15, wz), (-2.2, 0.4, -1.3), 50, label_at=(H - 0.75, 1.5, 3.0))
    station(s, stations, "Band Name", "BandName", (0.4, 0.31, 5.37), (0.1, 0.4, -2.2), 40, label_at=(1.45, 2.97, D - 0.03))
    # The views, one per category (FrontEnd.json's zones). The overview's eye is (0.1, 1.75, -1.35).
    zone(s, marks, "play", (-0.3, 1.75, -1.35), (-3.54, 1.02, 3.64), 62.0)
    zone(s, marks, "collection", (-0.4, 2.25, -1.35), (2.08, 1.73, 4.09), 36.0)
    zone(s, marks, "arcade", (0.4, 1.75, -1.35), (-2.75, 0.97, 3.69), 34.0)
    zone(s, marks, "band", (0.7, 2.0, -1.35), (0.6, 0.45, 4.44), 66.0)
    zone(s, marks, "settings", (-0.5, 1.95, -0.85), (-4.96, 1.74, 3.16), 30.0)


def console_light(s, items):
    """SETTINGS looks through the control room glass at the console from the live room's front,
    where only the console's far end shows through the window: a second screen with the session
    on it stands on that end turned to the glass, a pendant hangs over it (its shade lit, a soft
    warm glow), a ceiling spot near the glass washes the faders there, and a low green spill
    comes off the meter bridge, so the desk reads as a desk from across the room without lifting
    the room."""
    x0 = -H - 0.3
    cx, cz = x0 - 1.5, 5.1             # the console's middle across, and the end the live room sees
    drop = (cx + 0.15, 2.35, cz + 0.35)
    rod(s, items, "Console Pendant Cord", (drop[0], TOP, drop[2]), (drop[0], drop[1] + 0.08, drop[2]), 0.01, BLACK, shadows=False)
    shade = s.box("Console Pendant", items, drop, (0.42, 0.16, 0.42), (0.16, 0.13, 0.1), shape="Cylinder", metallic=0.6, rough=0.4,
                  emissive=(1.0, 0.72, 0.42), emissive_intensity=1.2)
    glow_light(shade, color=(1.0, 0.72, 0.44), intensity=5.0, range_=3.2)
    spot = (x0 - 0.35, TOP - 0.1, cz + 0.3)
    light(s, items, "Console Spot", spot, kind="Spot", color=(1.0, 0.84, 0.64), intensity=12.0, range_=4.5,
          rot=look_rotation(spot, (cx - 0.1, 0.9, cz)), inner=18.0, outer=38.0)
    light(s, items, "Meter Bridge Spill", (cx + 0.3, 1.25, cz), color=(0.4, 1.0, 0.55), intensity=1.5, range_=1.6)
    # The second screen: the session's arrange page, on a short stand on the meter bridge, turned
    # to the window (its face the box's -Z, as the overview sees it).
    at = (cx + 0.4, 1.47, cz - 0.15)
    rod(s, items, "Console Screen Stand", (at[0], 1.22, at[2]), (at[0], at[1] - 0.12, at[2]), 0.02, BLACK, metallic=0.5)
    s.box("Console Screen Bezel", items, at, (0.74, 0.46, 0.03), (0.05, 0.05, 0.06), rot=(0, -43.5, 0), rough=0.4)
    face = (round(at[0] + 0.017 * math.sin(math.radians(-43.5 + 180.0)), 4), at[1], round(at[2] + 0.017 * math.cos(math.radians(-43.5 + 180.0)), 4))
    screen = textured(s.box("Console Screen", items, face, (0.7, 0.42, 0.006), (1, 1, 1), rot=(0, -43.5, 0), rough=0.2, shadows=False), "DawScreen",
                      emissive=True, emissive_intensity=1.6)
    glow_light(screen, color=(0.55, 0.7, 1.0), intensity=1.5, range_=1.8)


def live_room(s, items):
    """The woodwork, ceiling coves and patched mics belong to the room, whoever books it."""
    rig = s.group("Live Room Fitout", items)
    s.prop("Oak Clouds", rig, "Assets/Hideout/Models/StudioCanopy.obj", (0, 0, 0))
    s.prop("Mic Loom", rig, "Assets/Hideout/Models/StudioLoom.obj", (0, 0, 0))
    s.prop("Velvet Absorbers", rig, "Assets/Hideout/Models/StudioDrape.obj", (0.4, 0, D - 0.17))
    for side in (-1, 1):
        x = 0.4 + side * 2.18
        s.box("Cove Light", rig, (side * 4.39, 3.263, 3.3), (0.07, 0.013, 9.72), OFFWHITE, shadows=False,
              emissive=(1, 0.55, 0.24), emissive_intensity=2.7)
        light(s, rig, "Curtain Wash", (x, 2.99, D - 0.63), kind="Spot", color=(1.0, 0.62, 0.35),
              intensity=6.0, range_=3.5, inner=16, outer=39, rot=look_rotation((x, 2.99, D - 0.63), (x, 1.7, D)))
    # The rolling baffles and the sound lock are two different structures. Give the booth
    # its own fascia, with a lit reveal so it still reads against the dark control room.
    for x in (-4.51, -2.69):
        textured(s.box("Booth Return", rig, (x, 1.33, 6.05), (0.086, 2.66, 0.09), WHITE), "WoodDark")
    textured(s.box("Sound Lock Fascia", rig, (-3.54, 2.53, 6.0), (2.11, 0.25, 0.17), WHITE), "WoodDark")
    s.box("Booking Light", rig, (-3.6, 2.4, 5.96), (1.59, 0.014, 0.027), WHITE, shadows=False,
          emissive=(1.0, 0.58, 0.3), emissive_intensity=3.0)
    light(s, rig, "Booking Spill", (-3.6, 2.32, 5.7), kind="Spot", color=(1, 0.75, 0.5), intensity=2.4,
          rot=look_rotation((-3.6, 2.32, 5.7), (-3.6, 1.44, 6.05)), inner=18, outer=51, range_=1.9)
    light(s, rig, "Control Room Spill", (-4.17, 1.83, 4.52), color=(0.18, 0.55, 1.0), intensity=4.5, range_=4.8)
    light(s, rig, "Lounge Bounce", (2.91, 2.37, 4.65), color=(0.18, 0.48, 0.84), intensity=5.4, range_=5.6)
    light(s, rig, "Cloud Bounce", (-1.35, 2.48, 3.36), color=(0.44, 0.69, 0.9), intensity=5.8, range_=5.4)
    journey(s.prop("Listening Stool", rig, "Assets/Models/Venue/Stool.obj", BASS_STOOL, scale=0.8), seat="bass")
    rod(s, rig, "Lamp Arm", (-5.95, 1.31, 6.1), (-5.95, 1.18, 5.88), 0.018, BRASS, metallic=0.63)
    # The optional keys player brings their own rig into the old house organ corner.
    otto = journey(s.group("Otto's Bench", rig, ORGAN), seat="keys", candidate="otto")
    s.prop("Otto's Scarf", otto, "Assets/Hideout/Models/OttoScarf.obj", (0, 0, 0))
    s.prop("Spare Cans", otto, "Assets/Hideout/Models/Headphones.obj", (0.646, 1.1, -0.017), yaw=90)
    dee = journey(s.group("Dee's Overdubs", rig, (ORGAN[0], 1.125, ORGAN[2] + 0.09)), seat="keys", candidate="dee")
    s.prop("Dee's Keys", dee, "Assets/Hideout/Models/MiniKeys.obj", (0, 0, 0))
    s.prop("Gooseneck", dee, "Assets/Hideout/Models/DeeLamp.obj", (0, 0, 0))
    s.box("Lens", dee, (-0.115, 0.303, -0.016), (0.073, 0.008, 0.073), WHITE, shape="Cylinder", shadows=False,
          emissive=(0.3, 0.68, 1.0), emissive_intensity=4.0)
    light(s, dee, "Dee's Blue Lamp", (-0.115, 0.284, -0.016), color=(0.09, 0.4, 1), intensity=0.55, range_=1.8)
    # A separate celebration for the side gig. The house platinum stays on either side.
    gold = journey(s.group("Arena Master", rig), gig="arena-headline")
    picture_light(s, gold, "Master Light", (H, 2.8, 3.95), "-x", width=0.41, intensity=0.85, reach=0.46)
    for side in (-1, 1):
        s.box("Frame Fillet", gold, (H - 0.055, 2.45, 3.95 + 0.204 * side), (0.01, 0.51, 0.01), GOLD,
              metallic=0.7, rough=0.28)


def demos(s, items):
    """Back on the garage four-track between takes, right across from the touring case."""
    deck = when(s.entity("Demo Rig", items, (1.61, 0, 2.59), (0, 22, 0)), "Settled")
    s.prop("Master Case", deck, "Assets/Models/Venue/FlightCaseWide.obj", (0, 0, 0))
    s.prop("Old Four Track", deck, "Assets/Hideout/Models/Portastudio.obj", (-0.16, 0.6, 0))
    s.prop("Tape Stock", deck, "Assets/Hideout/Models/DemoTapes.obj", (0.371, 0.6, 0.136), yaw=7)
    s.prop("Click", deck, "Assets/Hideout/Models/Headphones.obj", (0.608, 0.596, -0.12), yaw=90)
    # Festival load-in. The crew's routing label is still stuck to the old case.
    tag = journey(s.entity("Festival Freight", deck, (0.33, 0.32, -0.334), (0, 0, -6)), gig="festival-slot")
    s.box("Stage Label", tag, (0, 0, 0), (0.298, 0.178, 0.003), (1, 0.53, 0.11), shadows=False)
    scrawl(s, tag, "Second Stage", (0, 0.032, -0.003), "STAGE 02", 0.052, BLACK)
    scrawl(s, tag, "Load In", (0, -0.035, -0.003), "3:15 / ARTIST", 0.032, INK, font=MARKER)
    master = journey(s.group("Arena Mix", deck), gig="arena-headline")
    s.box("Reel Box", master, (0.375, 0.614, -0.103), (0.253, 0.028, 0.253), OFFWHITE, rot=(0, -4, 0))
    reel = s.prop("Reference Reel", master, "Assets/Hideout/Models/PledgeTapeReel.obj", (0.375, 0.642, -0.138), scale=1.72)
    reel.components[0]["Rotation"] = [90, 0, 0]
    readout(scrawl(s, master, "Master Label", (0.375, 0.63, -0.016), "", 0.016, INK, facing="up", spin=-4),
            "BandName", max_letters=16)
    # Little traces of the auditions that made it this far, even while the players are on the couch.
    journey(s.prop("Jules' Apron", deck, "Assets/Hideout/Models/ShiftApron.obj", (-0.21, 0.605, -0.308)),
            seat="bass", candidate="jules")
    journey(s.box("Ness' Kick Mark", items, (0.4, 0.014, 5.32), (0.7, 0.003, 0.042), OFFWHITE, shadows=False),
            seat="bass", candidate="ness")
    journey(s.prop("Rory's Strap", deck, "Assets/Hideout/Models/FrayedStrap.obj", (-0.36, 0.0, -0.31), scale=1.18),
            seat="guitar", candidate="rory")
    journey(s.prop("Bea's Lead", deck, "Assets/Models/Venue/CableCoil.obj", (-0.51, 0, 0.47), scale=0.76),
            seat="guitar", candidate="bea")
    for singer, colour in (("kit", (0.89, 0.1, 0.09)), ("sol", (0.98, 0.57, 0.1))):
        grip = journey(s.entity("Mic Sleeve", items, MIC, (0, 180, 0)), seat="vocals", candidate=singer)
        rod(s, grip, "Grip Tape", (0, 1.486, -0.001), (0, 1.513, -0.075), 0.054, colour)
        rod(s, grip, "Stand Tape", (0, 0.885, 0), (0, 1.013, 0), 0.025, colour)


def hometown(s, items, pendant):
    """The stadium's five cues come home, followed by the Hall's invitation and induction."""
    home = s.group("Hometown Tapes", items)
    # The commuter who clapped along in the subway, on the big screen this time.
    scarf = s.prop("Front Row", home, "Assets/Hideout/Models/StadiumScarf.obj",
                   (TOUR_CASE[0], 0.626, TOUR_CASE[2]), yaw=TOUR_YAW)
    journey(scarf, story="s12-stadium", songs=1)
    # The two banks play back the two sides of the stadium. The strips above them
    # recall the phone lights running down the aisles during the second song.
    aisles = journey(s.group("Upper Deck", home), story="s12-stadium", songs=2)
    stereo = journey(s.group("The Stands Answer", home), story="s12-stadium", songs=3)
    for side, (x, z, w, d) in zip((-1, 1), CANOPIES[:2]):
        for dx in (-w / 2, w / 2):
            s.box("Aisle", aisles, (x + dx, 3.035, z), (0.026, 0.012, d - 0.05), WHITE, shadows=False,
                  emissive=(0.33, 0.69, 1.0), emissive_intensity=3.8)
        fill = light(s, aisles, "Phone Lights", (x, 2.87, z), color=(0.15, 0.47, 1.0), intensity=2.4, range_=3.9)
        motion(fill, "Pulse", amount=0.44, phase=0.125 if side < 0 else 0.625, music=True, speed=0.2)
        s.prop("Stage Wedge", stereo, "Assets/Models/Venue/FloorMonitor.obj", (0.4 + side * 2.05, 0, 5.74), yaw=side * 23)
    tip = journey(s.group("First Tip Spotlight", home), story="s12-stadium", songs=4)
    picture_light(s, tip, "First Tip Light", (H, 2.14, 5.26), "-x", width=0.24, intensity=0.6, reach=0.28)
    # The story's next booking is a sealed invitation tacked above the gig flyers.
    letter = journey(s.entity("Invitation", home, (-3.66, 1.876, 6.03), (0, 0, -4)), story="s12-stadium")
    s.box("Envelope", letter, (0, 0, 0), (0.41, 0.17, 0.004), (0.045, 0.08, 0.16), shadows=False)
    scrawl(s, letter, "Induction", (0.037, 0.025, -0.004), "DRUMMER HALL OF FAME", 0.024, GOLD)
    readout(scrawl(s, letter, "Invitee", (0.037, -0.022, -0.004), "", 0.023, WHITE, font=MARKER), "BandName", max_letters=16)
    s.box("Seal", letter, (-0.151, 0, -0.004), (0.074, 0.01, 0.074), GOLD, rot=(90, 0, 0), shape="Cylinder", metallic=0.45)
    # A little working model of the orbital Hall, on the middle pendant's spindle.
    # The five hoops rotate independently but sway with the lamp as a unit.
    mobile = journey(s.group("Five Rings", pendant, (0, -CENTER_DROP - 0.13, 0)), story="s13-event-horizon")
    for index, rate in enumerate((4, -6, 9, -12, 15)):
        ring = s.prop("Contact Ring", mobile, "Assets/Hideout/Models/InductionRing.obj", (0, 0, 0), scale=0.78 - 0.112 * index)
        motion(ring, "Spin", axis=(0, 1, 0), speed=rate, phase=0.072 * index)
    rod(s, mobile, "Spindle", (0, -0.412, 0), (0, -0.071, 0), 0.017, BRASS, metallic=0.75)


def build_studio():
    s = Scene(seed=2104)
    root = s.group("Hideout Studio")
    geo = s.group("Room", root)
    items = s.group("Things", root)
    stations = s.group("Stations", root)
    lights = s.group("Lights", root)
    marks = s.group("Markers", root)
    shell(s, geo)
    side_walls(s, geo, items, lights)
    pendant = kit(s, geo, items, stations, lights)
    control_room(s, geo, items, stations, lights)
    pass_row = booth(s, geo, items, stations, lights)
    lounge(s, geo, items, stations, lights)
    right_wall(s, geo, items, stations, lights)
    practice_corner(s, items, stations)
    moving_in(s, items)
    light(s, geo, "Fill", (0.4, 2.0, 0.4), color=(1.0, 0.86, 0.7), intensity=5.0, range_=8.0)
    # Track lights on a rail across the room, aimed at the walls: the trophies, the guitars, the
    # gig board, the glass.
    rod(s, geo, "Track Rail", (-3.4, TOP - 0.05, 3.0), (3.4, TOP - 0.05, 3.0), 0.04, BLACK, metallic=0.6)
    for i, (x, aim) in enumerate(((2.9, (H, 2.1, 3.95)), (3.3, (H, 1.2, 5.6)), (-2.6, (-H + 1.0, 1.5, D - 2.2)), (-3.2, (-H, 1.6, 2.4)))):
        at = (x, TOP - 0.15, 3.0)
        pitch, yaw, _ = look_rotation(at, aim)
        s.box(f"Track Head {i}", lights, at, (0.09, 0.16, 0.09), BLACK, rot=(pitch + 90.0, yaw, 0.0), shape="Cylinder", metallic=0.6)
        light(s, lights, f"Track Beam {i}", at, kind="Spot", color=(1.0, 0.86, 0.66), intensity=18.0, range_=8.0, rot=look_rotation(at, aim),
              inner=14.0, outer=28.0, volumetric=0.5)
    dust(s, lights, "Dust", (0.4, 1.6, 5.0), (4.0, 2.6, 3.2), count=200, rate=24.0)
    # The clock over the control room glass.
    cz, cy = 4.6, 2.95
    s.box("Clock", items, (-H + 0.02, cy, cz), (0.32, 0.03, 0.32), OFFWHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    s.box("Clock Rim", items, (-H + 0.015, cy, cz), (0.35, 0.02, 0.35), BLACK, rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    for k in range(12):
        a = math.radians(k * 30)
        s.box(f"Clock Tick {k}", items, (-H + 0.036, cy + 0.13 * math.cos(a), cz - 0.13 * math.sin(a)), (0.003, 0.02 if k % 3 == 0 else 0.01, 0.006),
              BLACK, rot=(-k * 30, 0, 0), shadows=False)
    clock_hands(s, items, (-H + 0.036, cy, cz), "+x", 0.15)
    tone = s.group("Room Tone", root)
    sound(s, tone, "Air", (0.0, TOP - 0.2, 3.0), "StudioAir", volume=0.2, near=1.0, far=10.0)
    sound(s, tone, "Leslie", (1.4, 0.9, D - 0.5), "AmpHum", volume=0.12, near=0.5, far=4.0)
    # The way in: from the drummer's shoulder, back out to the door.
    view(s, marks, (0.1, 1.75, -1.35), (0.2, 1.2, 6.0), 58.0, intro_eye=(0.75, 1.3, 4.5), intro_target=(0.4, 1.0, 6.4))
    band(s, items)
    later(s, lambda: s.prop("Reel-to-Reel", items, "Assets/Hideout/Models/ReelToReel.obj", (H - 0.22, 0.45, 4.675), yaw=90))
    later(s, lambda: collection(s, items))
    # The records station: the record wall on the right of the picture, the panel's side clear: the
    # camera looks at the wall's far end from by the lounge, so the wall runs off to the right of
    # it. Its tag sits on the wall over the first two stacks.
    later(s, lambda: records_station(s, stations, (4.3, 0.9, 7.9), (-3.3, 0.8, -5.3), 48.0, label_at=(4.35, 1.5, 5.75)))
    # The story's keepsakes (Tools/Hideout/story_items.py): everything the band brought, the
    # rafter banner over the console (seen through the glass), the headline ticket framed beside
    # the first tip, the Hall of Fame stand by the kit.
    later(s, lambda: place_all(s, items, {
        "milk-crate": ((-1.0, 0.0, 5.0), -8.0),
        "drilled-loonie": ((H - 0.001, 1.95, 5.32), 90.0, {"view": (-0.67, 0.07, -0.08)}),
        "espresso-tin": ((3.2, 0.425, 2.8), 30.0),
        "bar-rug": ((3.4, 0.0, 0.1), 0.0, {"rolled": True}),
        "family-photo": ((-1.576, 1.38, 6.35), -25.0),
        "mirror-ball": ((3.3, TOP, 1.3), 0.0),
        "on-air-lamp": ((-H, 2.62, 4.6), -90.0),
        "signed-kick-head": ((2.377, 1.25, 6.35), 25.0),
        "amber-lamp": ((2.3, 0.0, 4.9), -20.0),
        "stencilled-case": (TOUR_CASE, TOUR_YAW, {"view": (0.45, 0.91, -1.4)}),
        "gardens-banner": ((-6.4, 2.3, 4.6), -90.0, {"view": (2.9, -0.1, -0.6)}),
        "headline-ticket": ((H - 0.001, 1.95, 4.88), 90.0, {"view": (-0.94, 0.03, 0.21)}),
        "hall-of-fame-stand": ((-1.6, 0.0, 4.4), 20.0),
    }))
    # The starter kit's place: the drummer's kit, which the room builds as it loads (a marker with
    # nothing under it, for the new items' tour and the wishlist's SHOW ME).
    later(s, lambda: slot(s, items, "Starter Kit", "Kit", (0.4, 0.75, 5.95), view=(0.3, 0.6, -2.3)))
    # DRUM ROLL, the slot machine: against the vocal booth's front, right of the gig board; its
    # station in the stations group (room space), its tag over the cabinet.
    later(s, lambda: slot_machine(s, stations, SLOTS, yaw=-8.0, glow=1.0, station_parent=stations,
                                 label_at=(SLOTS[0], 1.95, SLOTS[2] - 0.1)))
    # The front-end menu's parts of the room (DRU-120): the laptop's table, the mic stand for VOCAL
    # TEST, the band's stations and a view for each category.
    later(s, lambda: front_end_menu(s, items, stations, marks))
    # The console lit so it reads through the glass from SETTINGS' view.
    later(s, lambda: console_light(s, items))
    later(s, lambda: live_room(s, items))
    later(s, lambda: hometown(s, items, pendant))
    later(s, lambda: demos(s, items))
    later(s, lambda: tour_passes(s, items, pass_row, 0))
    return s
