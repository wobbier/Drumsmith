"""The broke-drummer basement, the hideout's first room (Assets/Hideout/Basement.lvl).

Unfinished concrete block, open joists with pink insulation, a duct and copper pipe, the stairs
up to the kitchen, a window well with the streetlight coming through it and dust in the beam.
The kit (and the player's drummer, playing along with the radio) on a carpet offcut in front of
egg cartons and a spray-painted bedsheet; Christmas lights chasing the beat along the back wall.
A couch with the cat asleep on it, the boombox above it pumping (its display scrolling the song),
a CRT showing mom's camcorder, the furnace with its pilot light. The workbench with a dying
fluorescent tube and a desk lamp, the gig board, posters for bands that don't exist. Bucket drums
from before there was a kit, the setlist taped to the floor (the last songs played), the gear
wishlist taped to the post, masking tape marking where the gear will go, the clock on the
player's time. By day the sun comes down through the window well instead of the streetlight.

Room space: x across (+x the couch side), y up, z from the stairs (the camera) to the back wall.
"""
import math
import random

from hideoutgen import journey, lava_lamp
from hideoutgen import kick_logo  # noqa: E402
from hideoutgen import (flyer_name, band_name, band_name_text, sound, BLACK, BRASS, CHROME, CORK, GOLD, MARKER, OFFWHITE, PEN, STEEL, WHITE, WOOD, Scene,
                        boombox_display, clock_hands, couch_seat, drummer, dust, glow_light, light, look_rotation, member, motion, plank, poster, readout, rod, scrawl,
                        setlist, slot, speaker, stand_in, station, tally, tape_outline, textured, view, when)
from hideoutgen import laptop_page, later, menu_only, milk_crate, records  # noqa: E402
from hideoutgen import slot_machine  # noqa: E402
from hideoutgen import records_station  # noqa: E402
from hideoutgen import zone  # noqa: E402
from laundry import SHIRTS, SPAN, line_height
from records_dress import record_milk_crate, shoebox, tape_pile, taped_wall  # noqa: E402
from tour_passes import tour_passes
from story_items import place_all  # noqa: E402

H = 3.2        # half the width
D = 6.0        # the back wall's face
TOP = 2.35     # the subfloor overhead
JOIST = 2.15   # the joists' undersides
STAIR_EDGE = -2.18
STAIR_END = 1.78
RECORD_CENTRE = (H - 0.015, 1.88, 4.6)
SLOTS = (-2.5, 0.0, 5.64)     # the slot cabinet's foot (its front faces -z turned SLOTS_YAW)
SLOTS_YAW = -8.0
MIC = (-1.9, 0.0, 5.15)       # the vocal test's mic stand (MicStand.obj; its mic 1.5 m up, 0.17 m out)

PLASTIC_RED = (0.62, 0.08, 0.07)
PLASTIC_BLUE = (0.08, 0.2, 0.55)
COPPER = (0.72, 0.42, 0.25)
PINK = (0.6, 0.4, 0.43)
BULB_COLOURS = [(1.0, 0.12, 0.08), (0.1, 0.9, 0.2), (0.15, 0.35, 1.0), (1.0, 0.65, 0.08), (1.0, 0.25, 0.7)]


def shell(s, geo):
    # Slab and block walls. The stairs exit through the ceiling above the front wall.
    textured(s.slab("Floor", geo, -H, H, -0.1, 0.0, -1.6, D, (1, 1, 1), rough=0.92), "ConcreteFloor", (1.6, 1.9))
    textured(s.slab("Back Wall", geo, -H, H, 0.0, TOP, D, D + 0.12, (1, 1, 1), rough=0.95), "BasementBrick", (4.0, 2.94))
    for name, x0, x1 in (("Left Wall", -H - 0.12, -H), ("Right Wall", H, H + 0.12)):
        textured(s.slab(name, geo, x0, x1, 0.0, TOP, -1.6, D, (1, 1, 1), rough=0.95), "BasementBrick", (4.75, 2.94))
    textured(s.slab("Front Wall", geo, -H, H, 0.0, TOP, -1.72, -1.6, (1, 1, 1), rough=0.95), "BasementBrick", (4, 2.94))
    # Overhead: the subfloor, joists every 40 cm, insulation in some bays (one batt sagging).
    # The subfloor casts shadows: it's what keeps the sky (the engine's sun, when a scene has no
    # directional of its own) out; through the joists alone it falls in stripes.
    textured(s.slab("Subfloor", geo, STAIR_EDGE, H, TOP, TOP + 0.04, -1.6, D, (1, 1, 1), rough=0.9), "Plywood", (3.4, 4), tint=(0.45, 0.4, 0.36))
    rnd = random.Random(7)
    z = -1.4
    bay = 0
    while z < D:
        left = STAIR_EDGE if z < STAIR_END else -H
        textured(s.slab(f"Joist {bay}", geo, left, H, JOIST, TOP, z - 0.025, z + 0.025, (1, 1, 1), rough=0.85), "Wood", ((H - left) / 0.8, 0.4), tint=(0.62, 0.56, 0.5))
        if z + 0.4 < D and rnd.random() < 0.55:
            sag = 6.0 if rnd.random() < 0.15 else 0.0
            s.box(f"Insulation {bay}", geo, ((left + H) / 2, TOP - 0.045 - (0.03 if sag else 0.0), z + 0.2), (H - left - 0.1, 0.07, 0.33), PINK,
                  rot=(sag, 0, 0), rough=1.0, shadows=False)
        z += 0.4
        bay += 1
    # The duct from the furnace to the front, the copper and the wiring.
    s.slab("Duct", geo, 1.75, 2.07, 1.93, 2.15, -1.6, 5.15, (0.62, 0.63, 0.66), metallic=0.85, rough=0.35)
    s.slab("Duct Elbow", geo, 1.75, 2.9, 1.93, 2.15, 5.15, 5.45, (0.62, 0.63, 0.66), metallic=0.85, rough=0.35)
    for i, x in enumerate((-0.92, -0.84)):
        rod(s, geo, f"Copper Pipe {i}", (x, 2.1, -1.6), (x, 2.1, D), 0.022, COPPER, metallic=0.85, rough=0.3)
    rod(s, geo, "Cable Run", (0.42, 2.13, -1.6), (0.42, 2.13, D), 0.012, BLACK)
    s.box("Junction Box", geo, (0.42, JOIST - 0.03, 2.6), (0.1, 0.06, 0.1), STEEL, metallic=0.6)
    # The steel post holding the house up, rust at its foot.
    rod(s, geo, "Lally Column", (-1.65, 0.0, 2.65), (-1.65, JOIST, 2.65), 0.09, (0.5, 0.14, 0.1), metallic=0.5, rough=0.5)
    s.box("Column Foot", geo, (-1.65, 0.01, 2.65), (0.2, 0.02, 0.2), (0.28, 0.16, 0.1), metallic=0.4, rough=0.8)
    s.box("Column Cap", geo, (-1.65, JOIST - 0.01, 2.65), (0.2, 0.02, 0.2), STEEL, metallic=0.6)
    # A floor drain and an old oil stain.
    s.box("Drain", geo, (0.95, 0.002, 2.9), (0.18, 0.004, 0.18), (0.05, 0.05, 0.05), shape="Cylinder", metallic=0.6, rough=0.4,
          shadows=False)


def stairs(s, geo, items):
    """Open wooden stairs up to the kitchen, by the camera, with the light from upstairs."""
    rise, run = 0.2, 0.27

    def step(i):
        return rise * (i + 1), 1.62 - run * i

    for i in range(11):
        y, z = step(i)
        textured(s.box(f"Tread {i}", geo, (-2.7, y - 0.02, z), (0.9, 0.04, 0.28), (1, 1, 1), rough=0.8), "WoodDark", (1, 0.3))
    low, front = step(0)
    high, back = step(10)
    for x in (-3.13, -2.27):
        plank(s, geo, f"Stringer {x}", (x, low - 0.15, front), (x, high + rise - 0.15, back - run), 0.22, 0.06, WHITE, "WoodDark", (0.2, 3))
    # On the wall side so the open side is clear at the foot of the flight.
    rail_x = -H + 0.085
    rod(s, geo, "Handrail", (rail_x, low + 0.85, front), (rail_x, high + 0.85, back), 0.045, WOOD)
    light(s, geo, "Upstairs", (-2.7, 3.45, -0.8), color=(1.0, 0.76, 0.48), intensity=6.0, range_=4.5)
    # Under the stairs: the boxes.
    textured(s.box("Box Xmas", items, (-2.78, 0.25, -0.15), (0.5, 0.5, 0.5), (1, 1, 1), rot=(0, 8, 0), rough=0.9), "BoxXmas")
    textured(s.box("Box Moms", items, (-2.78, 0.72, -0.15), (0.46, 0.44, 0.46), (1, 1, 1), rot=(0, 5, 0), rough=0.9), "BoxMoms")
    textured(s.box("Box Cables", items, (-2.7, 0.2, 0.42), (0.42, 0.4, 0.42), (1, 1, 1), rot=(0, 15, 0), rough=0.9), "BoxCables")
    for i in (0, 5, 10):
        y, z = step(i)
        rod(s, geo, f"Rail Bracket {i}", (-H, y + 0.79, z), (rail_x, y + 0.84, z), 0.018, STEEL)
    textured(s.slab("Subfloor Beyond Stairs", geo, -H, STAIR_EDGE, TOP, TOP + 0.04, STAIR_END, D, WHITE),
             "Plywood", (0.65, 2.2), tint=(0.45, 0.4, 0.36))
    textured(s.slab("Stairwell Trimmer", geo, STAIR_EDGE - 0.05, STAIR_EDGE, JOIST, TOP, -1.6, STAIR_END, WHITE), "WoodDark", (3, 0.4))
    textured(s.slab("Kitchen Landing", geo, -H, STAIR_EDGE, TOP, TOP + 0.04, -1.72, back - run / 2, WHITE), "WoodDark", (1, 0.5))
    # Enclose the lit stairwell above the opening.
    plaster = (0.67, 0.61, 0.48)
    s.slab("Stairwell Left Wall", geo, -H - 0.12, -H, TOP, 4.5, -1.72, STAIR_END, plaster)
    s.slab("Stairwell Right Wall", geo, STAIR_EDGE, STAIR_EDGE + 0.1, TOP + 0.04, 4.5, -1.72, STAIR_END, plaster)
    s.slab("Stairwell End Wall", geo, -H, STAIR_EDGE, TOP, 4.5, STAIR_END, STAIR_END + 0.1, plaster)
    s.slab("Landing Wall", geo, -H, STAIR_EDGE, 4.38, 4.5, -1.82, -1.72, plaster)
    s.slab("Stairwell Ceiling", geo, -H, STAIR_EDGE, 4.5, 4.55, -1.72, STAIR_END, plaster)
    door = s.slab("Kitchen Door", geo, -3.1, -2.28, TOP + 0.04, 4.38, -1.72, -1.68, OFFWHITE)
    knob = s.box("Kitchen Door Knob", geo, (-2.38, 3.36, -1.65), (0.055, 0.055, 0.07), BRASS, shape="Sphere", metallic=0.7)
    return door, knob


def back_wall(s, geo, items, lights):
    # The bedsheet, and egg cartons stapled up round it (a few missing, one hanging off).
    # "BAND NAME TBD" until the player names the band; then a blank sheet with the name over it.
    band_name(poster(s, items, "Banner", "Banner", (0.0, 1.62, D - 0.012), 2.3, 1.15, "-z", tilt=-1.5), "Unnamed")
    band_name(poster(s, items, "Banner Blank", "BannerBlank", (0.0, 1.62, D - 0.013), 2.3, 1.15, "-z", tilt=-1.5), "Named")
    sheet = band_name_text(s, items, "Band Name On The Sheet", (0.0, 1.74, D - 0.03), 0.3, (0.6, 0.05, 0.07), fit=11)
    sheet.components[0]["Rotation"] = [0.0, 0.0, -1.5]
    for x in (-1.12, 1.1):
        s.box(f"Thumbtack {x}", items, (x, 2.17, D - 0.016), (0.02, 0.02, 0.01), (0.8, 0.1, 0.1), shape="Sphere", shadows=False)
    cartons = []
    rnd = random.Random(23)
    y = 0.72
    while y < 2.08:
        x = -2.12
        while x < 2.14:
            behind_banner = abs(x) < 1.22 and y > 0.98
            if not behind_banner and rnd.random() > 0.08:
                crooked = rnd.uniform(-2.5, 2.5) if rnd.random() > 0.05 else 14.0
                cartons.append(textured(s.box(f"Egg Carton {x:.2f} {y:.2f}", items, (x, y, D - 0.02), (0.3, 0.3, 0.035), (1, 1, 1),
                               rot=(0, 0, crooked), rough=1.0, shadows=False), "EggCarton"))
            x += 0.31
        y += 0.31
    # Christmas lights along the top, chasing the beat: one beat in four each.
    string = s.group("Christmas Lights", lights)
    count = 28
    prev = None
    for i in range(count):
        t = i / (count - 1)
        x = -3.0 + 6.0 * t
        y = 2.10 - 0.093 * (1.0 - (2.0 * t - 1.0) ** 2) + (0.03 if i % 2 else 0.0)
        p = (x, y, D - 0.125)
        colour = BULB_COLOURS[i % len(BULB_COLOURS)]
        bulb = s.box(f"Bulb {i}", string, p, (0.033, 0.05, 0.033), colour, shape="Sphere", emissive=colour, emissive_intensity=5.2,
                     shadows=False)
        if i % 3 == 0:
            glow_light(bulb, color=colour, intensity=0.62, range_=1.55)
        motion(bulb, "Pulse", amount=0.85, speed=0.25, phase=((i % 4) + 0.5) / 4.0, music=True)
        if prev:
            rod(s, string, f"Wire {i}", prev, (p[0], p[1] + 0.02, p[2]), 0.006, (0.05, 0.18, 0.06), shadows=False)
        prev = (p[0], p[1] + 0.02, p[2])
    # The window well: the night outside, the streetlight through grimy glass, dust in the beam;
    # by day the sun comes straight down it.
    wx, wy = 1.9, 2.0
    s.box("Window Frame", geo, (wx, wy, D - 0.03), (0.98, 0.44, 0.06), (0.32, 0.22, 0.14), rough=0.8)
    s.box("Window Bar", geo, (wx, wy, D - 0.07), (0.03, 0.32, 0.012), (0.3, 0.2, 0.12))
    night = when(s.group("Night", lights), "Night")
    textured(s.box("Window Glass", night, (wx, wy, D - 0.064), (0.86, 0.32, 0.01), (1, 1, 1), rough=0.15, shadows=False),
             "WindowNight", emissive=True, emissive_intensity=1.6)
    eye = (wx, wy - 0.05, D - 0.18)
    target = (0.3, 0.0, 3.9)
    light(s, night, "Streetlight Through The Window", eye, kind="Spot", color=(0.6, 0.72, 1.0), intensity=23.0, range_=8.0,
          rot=look_rotation(eye, target), inner=12.0, outer=24.0, shadows=True, volumetric=4.2)
    # Now and then a car goes by up on the street: its headlights sweep the ceiling through the glass.
    car = (wx, wy + 0.05, D - 0.25)
    sweep = light(s, night, "Passing Car", car, kind="Spot", color=(1.0, 0.95, 0.82), intensity=26.0, range_=7.0,
                  rot=look_rotation(car, (wx - 1.2, TOP, 2.6)), inner=10.0, outer=22.0, volumetric=5.0)
    motion(sweep, "Pass", amount=0.45, speed=1.0 / 23.0, axis=(1, 0, 0), phase=0.6)
    day = when(s.group("Day", lights), "Day")
    textured(s.box("Window Glass Day", day, (wx, wy, D - 0.064), (0.86, 0.32, 0.01), (1, 1, 1), rough=0.15, shadows=False),
             "WindowDay", emissive=True, emissive_intensity=2.6)
    sun = (wx + 0.1, wy + 0.08, D - 0.12)
    light(s, day, "Sun Down The Window Well", sun, kind="Spot", color=(1.0, 0.9, 0.72), intensity=52.0, range_=9.0,
          rot=look_rotation(sun, (1.05, 0.0, 3.85)), inner=10.0, outer=18.0, shadows=True, volumetric=6.5)
    light(s, day, "Sky Through The Glass", (wx, wy - 0.2, D - 0.5), color=(0.7, 0.82, 1.0), intensity=2.2, range_=4.5)
    dust(s, lights, "Dust", (0.9, 1.15, 4.4), (2.6, 2.1, 2.6), count=260, rate=36.0)
    # The power strip that powers everything (and one more strip plugged into it).
    s.box("Outlet", geo, (-2.2, 0.35, D - 0.01), (0.08, 0.12, 0.02), OFFWHITE)
    s.box("Power Strip", items, (-2.0, 0.03, 5.75), (0.36, 0.04, 0.07), WHITE)
    s.box("Power Strip 2", items, (-1.55, 0.03, 5.55), (0.36, 0.04, 0.07), WHITE, rot=(0, 30, 0))
    rod(s, items, "Cord Wall", (-2.2, 0.3, D - 0.02), (-2.0, 0.02, 5.78), 0.012, BLACK)
    rod(s, items, "Cord Amp", (-1.82, 0.02, 5.72), (1.2, 0.02, 4.85), 0.012, (0.85, 0.45, 0.08))
    rod(s, items, "Cord Fan", (-1.7, 0.02, 5.5), (-1.55, 0.02, 4.75), 0.012, BLACK)
    # Posters either side.
    poster(s, items, "Poster Kick Drum Kids", "PosterKickDrumKids", (2.78, 1.72, D - 0.012), 0.42, 0.63, "-z", tilt=2.5)
    # (On the left wall by the rudiment chart: the slot cabinet has the back-left corner.)
    poster(s, items, "Calendar", "Calendar", (-H + 0.012, 1.5, 1.95), 0.36, 0.48, "+x", tilt=-1.0)
    return cartons


def kit_corner(s, geo, items, stations, lights):
    drummer(s, items, (0.0, 0.0, 5.3), yaw=180.0)
    # The kick's front head with the band's name on it: Band builds the kick 0.9 m ahead of the
    # throne, its front head 0.24 m further (Kick.obj), so 4.16 here; a cut-out disc just proud of it.
    kick_logo(s, items, (0.0, 0.31, 4.148))
    # The imported guitar's neck points along -X and its strings face +Z.
    # Rest the body on the slab and the back of the neck against the amp's top front edge.
    guitar = s.entity("Guitar", items, (1.61, 0.291, 4.418), (180.0, 12.0, -80.0))
    guitar.add({"Type": "Model", "ModelPath": "Assets/Models/Instruments/Runtime/Guitar.obj"})
    station(s, stations, "Kit", "Kit", (0.0, 0.95, 4.55), (0.3, 0.7, -2.1), 42)
    # The box fan on a milk crate, blowing at the drummer.
    fan = s.group("Box Fan", items, (-1.55, 0.0, 4.75))
    milk_crate(s, fan, "Fan Crate", (0.0, 0.16, 0.0), (0.34, 0.32, 0.34), "CrateBlue", inverted=True)
    s.box("Fan Frame", fan, (0.0, 0.58, 0.0), (0.12, 0.52, 0.52), (0.82, 0.8, 0.76), rough=0.5)
    hub = s.entity("Fan Blades", fan, (0.07, 0.6, 0.0))
    motion(hub, "Spin", speed=720.0, axis=(1, 0, 0))
    for k in range(3):
        s.box(f"Blade {k}", hub, (0.0, 0.0, 0.0), (0.01, 0.42, 0.09), (0.72, 0.75, 0.8), rot=(k * 60.0, 0, 0), shadows=False)
    for i in range(-3, 4):
        s.box(f"Fan Grille Bar {i}", fan, (0.08, 0.6, i * 0.065), (0.007, 0.46, 0.008), STEEL, shadows=False)
    # Bucket drums: where it started.
    # The scuffed pail and sticks are the same ones that turn up on the stadium stage.
    bucket = s.prop("First Bucket", items, "Assets/Hideout/Models/FromVenues/Bucket.obj", (-1.0, 0.0, 3.75), yaw=23)
    sticks = s.prop("First Sticks", items, "Assets/Hideout/Models/FromVenues/Sticks.obj", (-1.0, 0.367, 3.75), yaw=-18)
    for i, (x, z) in enumerate(((-0.62, 3.52), (-1.28, 3.38)), start=1):
        s.prop(f"Bucket {i}", items, "Assets/Hideout/Models/PracticePail.obj", (x, 0, z), yaw=25 if i == 1 else -32)
    # The setlist, taped to the floor: the last songs played (the radio's, before there are any).
    setlist(s, items, (0.66, 0.003, 3.55), -12.0)
    # The amp the settings live in, its power light on.
    amp = (1.45, 0.0, 4.65)
    s.prop("Amp", stations, "Assets/Hideout/Models/PracticeCombo.obj", amp)
    s.box("Amp Light", stations, (amp[0] + 0.22, 0.57, amp[2] - 0.172), (0.016, 0.016, 0.006), (1, 0.1, 0.05), shape="Sphere",
          emissive=(1.0, 0.1, 0.05), emissive_intensity=8.0, shadows=False)
    station(s, stations, "Mixer", "Mixer", (amp[0], 0.45, amp[2]), (-0.5, 0.65, -1.4), 45, label="SETTINGS")
    # The bare bulb over the kit, swinging a little on its cord (the fan).
    pivot = s.entity("Bulb Pivot", lights, (0.85, JOIST, 3.8))
    motion(pivot, "Sway", amount=5.0, speed=0.33, axis=(1, 0, 0.35))
    rod(s, pivot, "Bulb Cord", (0.0, 0.0, 0.0), (0.0, -0.36, 0.0), 0.01, BLACK, shadows=False)
    s.box("Bulb Socket", pivot, (0.0, -0.39, 0.0), (0.05, 0.07, 0.05), (0.15, 0.13, 0.1), shape="Cylinder")
    bulb = s.box("Bare Bulb", pivot, (0.0, -0.46, 0.0), (0.07, 0.09, 0.07), (1.0, 0.85, 0.6), shape="Sphere",
                 emissive=(1.0, 0.78, 0.45), emissive_intensity=14.0, shadows=False)
    glow_light(bulb, color=(1.0, 0.72, 0.42), intensity=10.0, range_=6.5, shadows=True, volumetric=1.0)
    rod(s, pivot, "Pull Chain", (0.03, -0.42, 0.0), (0.03, -0.75, 0.0), 0.004, BRASS, metallic=0.9, shadows=False)
    return bucket, sticks


def camcorder(s, items, lights):
    """Mom's camcorder on its tripod at the front of the kit, filming practice for the TV."""
    base = (-0.95, 0.0, 3.05)
    target = (0.0, 0.95, 5.15)
    # CameraTripod includes the camera. Its lens projects 34 cm along imported -Z.
    yaw = look_rotation(base, target)[1]
    tripod = s.prop("Tripod", items, "Assets/Models/Venue/CameraTripod.obj", base, yaw=yaw + 180.0, scale=0.82)
    rec = s.box("Rec Light", tripod, (0.055, 1.32, -0.13), (0.029, 0.029, 0.029), (1, 0.05, 0.05), shape="Sphere",
                emissive=(1.0, 0.05, 0.05), emissive_intensity=10.0, shadows=False)
    journey(motion(rec, "Blink", amount=0.75, speed=1.0), story="s01-basement", songs=1)
    lens = (base[0] + 0.29 * math.sin(math.radians(yaw)), 1.02, base[2] + 0.29 * math.cos(math.radians(yaw)))
    eye = s.entity("Camcorder View", lights, lens, look_rotation(lens, target))
    eye.add({"Type": "Camera", "IsCurrent": False, "TargetTexture": "Assets/Hideout/Camcorder.rendertexture", "UpdateInterval": 4,
             "FieldOfView": 40.0, "Near": 0.05, "Far": 14.0, "ClearType": "Color", "ClearColor": [0.02, 0.02, 0.02],
             "AmbientOcclusion": False, "VolumetricFog": False, "SunShadows": False})


def couch_corner(s, geo, items, stations, lights):
    # The couch, against the wall, facing the room; the cat asleep at the near end.
    s.prop("Couch", items, "Assets/Venues/Backyard/Models/Sofa.obj", (2.74, 0.0, 2.15), yaw=90.0)
    cat = s.group("Cat", items, (2.57, 0.60, 1.72))
    body = s.prop("Sleeping Tabby", cat, "Assets/Hideout/Models/SleepingTabby.obj", (0, 0, 0), yaw=186)
    motion(body, "Breathe", amount=0.05, speed=0.22, axis=(0.3, 1.0, 0.0))
    # Its tail hangs down over the seam of the cushion.
    tail = s.entity("Cat Tail Root", body, (0.11, 0.055, -0.122))
    motion(tail, "Sway", amount=7.0, speed=0.13, axis=(0, 1, 0))
    last = (0, 0, 0)
    for i, point in enumerate(((.054, -.016, .04), (.088, -.026, .103), (.09, -.026, .172),
                               (.08, -.025, .221), (.065, -.022, .242))):
        rod(s, tail, f"Tail Band {i}", last, point, .039-.002*i, (0.72, .25, .038) if i%2 == 0 else (.41, .17, .037))
        last = point
    s.prop("Blanket", items, "Assets/Venues/Backyard/Models/BeachTowel.obj", (2.58, 0.39, 1.23), yaw=3.0, scale=0.68)
    # The boombox on its shelf over the couch, speakers pumping.
    shelf_x = H - 0.18
    s.slab("Radio Shelf", geo, H - 0.36, H, 1.34, 1.38, 2.3, 3.3, WOOD, rough=0.8)
    for z in (2.42, 3.18):
        s.box(f"Shelf Bracket {z}", geo, (H - 0.1, 1.25, z), (0.18, 0.16, 0.02), STEEL, metallic=0.6)
    radio = slot(s, items, "Radio", "Radio")
    rx, ry, rz = shelf_x, 1.51, 2.8
    s.prop("Boombox", radio, "Assets/Hideout/Models/CassetteRadio.obj", (rx, ry, rz))
    boombox_display(s, radio, (rx - 0.112, ry + 0.095, rz), "-x")
    rod(s, radio, "Boombox Handle", (rx, ry + 0.17, rz - 0.22), (rx, ry + 0.17, rz + 0.22), 0.02, CHROME, metallic=0.9)
    for dz in (-0.22, 0.22):
        rod(s, radio, f"Handle Mount {dz}", (rx, ry + 0.13, rz + dz), (rx, ry + 0.17, rz + dz), 0.02, CHROME, metallic=0.9)
    for i, z in enumerate((rz - 0.2, rz + 0.2)):
        cone = s.entity(f"Speaker {i}", radio, (rx - 0.112, ry - 0.01, z))
        motion(cone, "Bob", amount=0.012, speed=2.0, axis=(-1, 0, 0), music=True)
        s.box("Cone", cone, (0.0, 0.0, 0.0), (0.18, 0.012, 0.18), (0.06, 0.06, 0.06), rot=(0, 0, 90), shape="Cylinder", rough=0.7)
        s.box("Dust Cap", cone, (-0.008, 0.0, 0.0), (0.06, 0.012, 0.06), (0.2, 0.2, 0.2), rot=(0, 0, 90), shape="Cylinder")
    # It sounds like it looks: no bass, a honk, the cones a hand apart, the batteries going.
    speaker(station(s, stations, "Radio", "Radio", (rx, ry, rz), (-1.45, 0.05, -0.35), 40),
            low_cut=170.0, high_cut=5500.0, honk=5.0, honk_at=1300.0, width=0.3, drive=0.18)
    # Posters over the couch.
    poster(s, items, "Poster Death Squad", "PosterDeathSquad", (H - 0.012, 1.78, 1.55), 0.46, 0.69, "-x", tilt=3.0)
    poster(s, items, "Poster Magazine", "PosterMagazine", (H - 0.012, 1.86, 3.48), 0.3, 0.41, "-x", tilt=-4.0)
    tv = television(s, items, (2.15, 0.0, 3.82), (-0.6, -0.8))
    # The space heater by the couch, glowing.
    s.prop("Heater", items, "Assets/Hideout/Models/FloorHeater.obj", (1.75, 0, 1.9), yaw=-25)
    coils = s.box("Heater Coils", items, (1.782, 0.17, 1.832), (0.2, 0.24, 0.01), (1.0, 0.4, 0.1), rot=(0, -25, 0),
                  emissive=(1.0, 0.32, 0.06), emissive_intensity=3.0, shadows=False)
    glow_light(coils, color=(1.0, 0.42, 0.12), intensity=1.6, range_=2.2)
    motion(coils, "Pulse", amount=0.25, speed=0.12)
    return tv


def television(s, items, base, screen_dir):
    # Rabbit ears up, console under the glass, the whole thing on a milk crate.
    tv = s.group("TV", items, base)
    milk_crate(s, tv, "TV Crate", (0.0, 0.16, 0.0), (0.46, 0.32, 0.36), "CrateRed", inverted=True)
    s.box("Console", tv, (0.0, 0.345, 0.0), (0.3, 0.05, 0.22), (0.16, 0.16, 0.18), rough=0.4)
    yaw = math.degrees(math.atan2(screen_dir[0], screen_dir[1]))
    body = s.group("TV Body", tv, (0.0, 0.0, 0.0))
    body.components[0]["Rotation"] = [0.0, round(yaw, 4), 0.0]
    s.prop("TV Housing", body, "Assets/Hideout/Models/PortableCRT.obj", (0.0, 0.59, 0.0))
    # The picture is mom's camcorder's, on the tripod by the kit (camcorder() below), a few frames
    # a second like a tape.
    screen = s.box("Screen", body, (0.0, 0.602, 0.244), (0.42, 0.32, 0.01), (1, 1, 1), rough=0.1, shadows=False)
    feed = "Assets/Hideout/Camcorder.rendertexture"
    m = screen.components[-1]["Material"]
    m["Textures"] = {"Diffuse": {"Path": feed}, "Emissive": {"Path": feed}}
    m["EmissiveColor"] = [0.85, 0.9, 1.0]
    m["EmissiveIntensity"] = 1.3
    m["Tiling"] = [1.0, -1.0]
    m["Offset"] = [0.0, 1.0]
    motion(screen, "Flicker", amount=0.35, speed=3.0)
    for side in (-1, 1):
        rod(s, body, f"Rabbit Ear {side}", (0.0, 0.8, -0.05), (side * 0.22, 1.18, -0.08), 0.008, CHROME, metallic=0.9)
    tvlight = s.entity("TV Glow", body, (0.0, 0.65, 0.5))
    tvlight.add({"Type": "Light", "LightType": "Point", "Color": [0.55, 0.7, 1.0], "Intensity": 2.6, "Range": 3.0,
                 "VolumetricMultiplier": 0.0})
    motion(tvlight, "Flicker", amount=0.4, speed=3.0)
    return tv


def utilities(s, geo, items, lights):
    """Back right: the furnace (pilot light flickering) and the water heater."""
    s.prop("Furnace", geo, "Assets/Hideout/Models/Furnace.obj", (2.75, 0, 5.45))
    s.box("Plenum Collar", geo, (2.75, 1.375, 5.45), (0.31, 0.05, 0.31), STEEL, metallic=0.7)
    pilot = s.box("Pilot Light", lights, (2.75, 0.22, 5.03), (0.08, 0.05, 0.005), (0.3, 0.5, 1.0), emissive=(0.35, 0.55, 1.0),
                  emissive_intensity=8.0, shadows=False)
    glow_light(pilot, color=(0.4, 0.55, 1.0), intensity=0.5, range_=1.2)
    motion(pilot, "Flicker", amount=0.5, speed=4.0)
    s.slab("Furnace Flue", geo, 2.62, 2.88, 1.35, 1.93, 5.32, 5.58, (0.62, 0.63, 0.66), metallic=0.85, rough=0.35)
    s.prop("Water Heater", geo, "Assets/Hideout/Models/WaterHeater.obj", (2.02, 0, 5.62))
    for i, x in enumerate((1.94, 2.1)):
        rod(s, geo, f"Heater Pipe {i}", (x, 1.52, 5.62), (x, TOP, 5.62), 0.022, COPPER, metallic=0.85, rough=0.3)


def workbench(s, geo, items, stations, lights):
    """Left wall: the bench (the practice pad), the pegboard, the lamp, the dying tube; the fridge."""
    bz = 3.8
    textured(s.slab("Bench Top", geo, -H, -H + 0.62, 0.82, 0.87, bz - 0.72, bz + 0.72, (1, 1, 1), rough=0.8), "Wood", (1, 2))
    for dz in (-0.66, 0.66):
        s.box(f"Bench Leg {dz}", geo, (-H + 0.55, 0.41, bz + dz), (0.06, 0.82, 0.06), WOOD)
    textured(s.slab("Bench Shelf", geo, -H, -H + 0.6, 0.2, 0.23, bz - 0.7, bz + 0.7, (1, 1, 1)), "WoodDark", (1, 2))
    s.prop("Toolbox", items, "Assets/Models/Venue/ToolBox.obj", (-H + 0.3, 0.23, bz - 0.35), yaw=90.0)
    textured(s.slab("Pegboard", geo, -H, -H + 0.02, 1.0, 1.9, bz - 0.7, bz + 0.7, (1, 1, 1), rough=0.9), "Pegboard", (2.8, 1.8))
    rod(s, items, "Hammer Handle", (-H + 0.04, 1.55, bz + 0.45), (-H + 0.04, 1.25, bz + 0.45), 0.025, (0.6, 0.42, 0.22))
    s.box("Hammer Head", items, (-H + 0.04, 1.57, bz + 0.45), (0.03, 0.04, 0.13), STEEL, metallic=0.8, rough=0.35)
    s.box("Wrench", items, (-H + 0.035, 1.45, bz + 0.25), (0.01, 0.24, 0.035), CHROME, metallic=0.9, rough=0.3, rot=(10, 0, 0))
    for i, z in enumerate((bz - 0.05, bz + 0.0, bz + 0.05)):
        rod(s, items, f"Spare Stick {i}", (-H + 0.05, 1.82, z), (-H + 0.05, 1.42, z + 0.03), 0.014, (0.86, 0.72, 0.46))
    poster(s, items, "Sticky Practice", "StickyPractice", (-H + 0.025, 1.76, bz - 0.5), 0.09, 0.09, "+x", tilt=-6.0)
    poster(s, items, "Sticky Rent", "StickyRent", (-H + 0.025, 1.2, bz - 0.55), 0.09, 0.09, "+x", tilt=5.0)
    poster(s, items, "Rudiment Chart", "PosterRudiments", (-H + 0.012, 1.5, 2.45), 0.44, 0.69, "+x", tilt=1.5)
    # The coffee can of sticks.
    s.box("Stick Can", items, (-H + 0.42, 0.955, bz - 0.55), (0.12, 0.17, 0.12), (0.35, 0.12, 0.1), shape="Cylinder", metallic=0.5)
    for i, (dx, dz) in enumerate(((0.02, 0.0), (-0.02, 0.02), (0.0, -0.025), (0.03, 0.03))):
        rod(s, items, f"Can Stick {i}", (-H + 0.42 + dx, 0.9, bz - 0.55 + dz), (-H + 0.42 + dx * 4, 1.3, bz - 0.55 + dz * 4), 0.013,
            (0.86, 0.72, 0.46))
    # Before there was a pad: a phone book with gaffer tape on it. And the magazines.
    s.box("Phone Book", items, (-H + 0.33, 0.905, bz + 0.08), (0.24, 0.07, 0.3), (0.85, 0.75, 0.25), rot=(0, 8, 0), rough=0.9)
    s.box("Gaffer Tape", items, (-H + 0.33, 0.941, bz + 0.08), (0.1, 0.003, 0.3), (0.12, 0.07, 0.12), rot=(0, 8, 0), rough=0.6)
    for i in range(4):
        s.box(f"Magazine {i}", items, (-H + 0.45, 0.875 + i * 0.01, bz + 0.5), (0.21, 0.01, 0.28),
              [(0.8, 0.2, 0.2), (0.9, 0.9, 0.85), (0.2, 0.3, 0.6), (0.85, 0.7, 0.2)][i], rot=(0, 10 * i - 12, 0), rough=0.7)
    # The practice pad's station, and the things the ladder gives (pad, metronome, lamp).
    station(s, stations, "Practice Pad", "PracticePad", (-H + 0.3, 0.95, bz), (1.45, 0.65, -0.55), 40)
    pad = slot(s, items, "Practice Pad", "PracticePad")
    s.box("Pad", pad, (-H + 0.32, 0.905, bz - 0.25), (0.3, 0.03, 0.3), (0.12, 0.12, 0.12), shape="Cylinder", rough=0.9)
    s.box("Pad Rim", pad, (-H + 0.32, 0.88, bz - 0.25), (0.32, 0.02, 0.32), (0.75, 0.1, 0.1), shape="Cylinder", rough=0.6)
    rod(s, pad, "Pad Stick L", (-H + 0.18, 0.927, bz - 0.2), (-H + 0.56, 0.927, bz - 0.3), 0.014, (0.86, 0.72, 0.46))
    rod(s, pad, "Pad Stick R", (-H + 0.2, 0.927, bz - 0.15), (-H + 0.58, 0.927, bz - 0.24), 0.014, (0.86, 0.72, 0.46))
    met = slot(s, items, "Metronome", "Metronome")
    s.box("Metronome", met, (-H + 0.3, 0.96, bz + 0.27), (0.1, 0.18, 0.08), (0.45, 0.12, 0.08), rough=0.6)
    arm = s.entity("Metronome Arm", met, (-H + 0.3, 0.9, bz + 0.23))
    motion(arm, "Sway", amount=25.0, speed=0.0, axis=(1, 0, 0), music=True)
    s.box("Arm", arm, (0.0, 0.08, 0.0), (0.006, 0.16, 0.006), CHROME, metallic=0.9, shadows=False)
    lava_lamp(s, items, (-H + 0.22, 0.87, bz + 0.6))
    # The desk lamp clamped to the bench, pooled on the pad.
    base = (-H + 0.12, 0.87, bz + 0.55)
    elbow = (-H + 0.2, 1.38, bz + 0.4)
    head = (-H + 0.32, 1.32, bz + 0.12)
    rod(s, items, "Lamp Arm 1", base, elbow, 0.02, (0.15, 0.15, 0.16), metallic=0.6)
    rod(s, items, "Lamp Arm 2", elbow, head, 0.02, (0.15, 0.15, 0.16), metallic=0.6)
    s.box("Lamp Shade", items, head, (0.15, 0.13, 0.15), (0.12, 0.25, 0.18), shape="Cylinder", rot=(20, 0, -20), metallic=0.4, rough=0.4)
    target = (-H + 0.32, 0.88, bz)
    light(s, lights, "Desk Lamp", (head[0], head[1] - 0.05, head[2]), kind="Spot", color=(1.0, 0.8, 0.52), intensity=4.5,
          range_=2.4, rot=look_rotation((head[0], head[1] - 0.05, head[2]), target), inner=22.0, outer=48.0, shadows=True,
          volumetric=0.6)
    # The shop light over the bench: a fluorescent tube on its last legs.
    tx, ty = -H + 0.55, 1.98
    rod(s, items, "Shop Light Chain A", (tx, JOIST, bz - 0.4), (tx, ty + 0.04, bz - 0.4), 0.006, STEEL, metallic=0.8, shadows=False)
    rod(s, items, "Shop Light Chain B", (tx, JOIST, bz + 0.4), (tx, ty + 0.04, bz + 0.4), 0.006, STEEL, metallic=0.8, shadows=False)
    s.box("Shop Light", items, (tx, ty + 0.02, bz), (0.17, 0.05, 1.25), (0.85, 0.85, 0.82), rough=0.5)
    tube = s.box("Tube", lights, (tx, ty - 0.012, bz), (0.035, 1.18, 0.035), (0.9, 0.95, 1.0), rot=(90, 0, 0), shape="Cylinder",
                 emissive=(0.85, 0.93, 1.0), emissive_intensity=5.0, shadows=False)
    glow_light(tube, color=(0.82, 0.92, 1.0), intensity=7.0, range_=4.5, volumetric=0.4)
    motion(tube, "Flicker", amount=0.95, speed=1.2)
    # The mini fridge (mom's note on it), with the kit repair supplies on top.
    s.prop("Fridge", items, "Assets/Hideout/Models/MiniFridge.obj", (-H + 0.27, 0, 2.72))
    s.box("Dinner Note Magnet", items, (-H + 0.53, 0.661, 2.69), (0.012, 0.018, 0.021), PLASTIC_RED)
    poster(s, items, "Sticky Dinner", "StickyDinner", (-H + 0.523, 0.62, 2.69), 0.11, 0.11, "+x", tilt=-4.0)
    s.prop("Gaffer Roll", items, "Assets/Hideout/Models/GafferRoll.obj", (-H + 0.17, 0.84, 2.78), yaw=16)
    s.prop("Drum Key", items, "Assets/Hideout/Models/DrumKey.obj", (-H + 0.37, 0.84, 2.65), yaw=28)
    s.prop("Spare Shaker", items, "Assets/Hideout/Models/EggShaker.obj", (-H + 0.26, 0.84, 2.60), yaw=-32)


def gig_board(s, geo, items, stations):
    gz = 5.1
    textured(s.slab("Gig Board", geo, -H, -H + 0.03, 1.12, 2.0, gz - 0.72, gz + 0.72, (1, 1, 1), rough=0.95), "Cork", (1.4, 0.9))
    s.slab("Board Frame Top", geo, -H, -H + 0.04, 1.99, 2.02, gz - 0.74, gz + 0.74, WOOD)
    s.slab("Board Frame Bottom", geo, -H, -H + 0.04, 1.1, 1.13, gz - 0.74, gz + 0.74, WOOD)
    station(s, stations, "Gig Board", "GigBoard", (-H + 0.05, 1.56, gz), (1.75, 0.0, -0.85), 45)
    # Always up: the ads the kid put up and answered.
    poster(s, items, "Bassist Wanted", "FlyerBassist", (-H + 0.034, 1.52, gz - 0.48), 0.27, 0.36, "+x", tilt=2.5)
    poster(s, items, "Lawns Mowed", "FlyerLawns", (-H + 0.034, 1.5, gz + 0.5), 0.27, 0.36, "+x", tilt=-3.5)
    for z, y in ((gz - 0.48, 1.69), (gz + 0.5, 1.67)):
        s.box(f"Pin {z}", items, (-H + 0.042, y, z), (0.018, 0.018, 0.018), (0.1, 0.35, 0.85), shape="Sphere", shadows=False)
    # The gigs, as they're played.
    flyers = (("FlyerA", "FlyerBackyard", 1.62, -0.08, -3.0), ("FlyerB", "FlyerClub", 1.45, 0.18, 2.0), ("FlyerC", "FlyerFestival", 1.7, 0.05, -1.5))
    for slot_name, texture, y, dz, tilt in flyers:
        f = slot(s, items, f"Flyer {slot_name[-1]}", slot_name)
        poster(s, f, "Flyer", texture, (-H + 0.038, y, gz + dz), 0.27, 0.36, "+x", tilt=tilt)
        flyer_name(s, f, (-H + 0.038, y, gz + dz), "+x", tilt)
        s.box("Pin", f, (-H + 0.046, y + 0.16, gz + dz), (0.018, 0.018, 0.018), (0.85, 0.12, 0.1), shape="Sphere", shadows=False)
    return (-H + .03, 1.206, gz)


def trophies(s, items, stations):
    """Right wall, back: what the player has earned (and the 7th-grade certificate, always)."""
    wz = 4.35
    station(s, stations, "Trophy Wall", "TrophyWall", (H - 0.05, 1.6, wz), (-1.75, -0.05, -0.45), 52)
    poster(s, items, "Certificate", "Certificate", (H - 0.012, 1.45, wz + 0.25), 0.5, 0.375, "-x", tilt=-1.0)
    ribbon = s.group("Ribbon", items, (H - 0.03, 1.1, wz - 0.1))
    s.box("Rosette", ribbon, (0.0, 0.0, 0.0), (0.12, 0.02, 0.12), (0.15, 0.3, 0.75), rot=(0, 0, 90), shape="Cylinder", rough=0.8)
    s.box("Rosette Middle", ribbon, (-0.012, 0.0, 0.0), (0.06, 0.012, 0.06), (0.85, 0.75, 0.3), rot=(0, 0, 90), shape="Cylinder")
    for side in (-1, 1):
        s.box(f"Tail {side}", ribbon, (-0.005, -0.1, side * 0.025), (0.004, 0.16, 0.04), (0.15, 0.3, 0.75), rot=(side * 8, 0, 0))
    band = slot(s, items, "Band Poster", "PosterA")
    poster(s, band, "Poster", "PosterGhostNotes", (H - 0.012, 1.55, wz - 0.42), 0.4, 0.6, "-x", tilt=-2.0)
    for slot_name, z in (("PlaqueA", wz + 0.62), ("PlaqueB", wz + 0.92)):
        p = slot(s, items, slot_name, slot_name)
        s.box("Plaque", p, (H - 0.015, 1.82, z), (0.03, 0.3, 0.24), WOOD, rough=0.6)
        s.box("Plate", p, (H - 0.035, 1.82, z), (0.01, 0.16, 0.16), GOLD, metallic=0.9, rough=0.25)
    rec = slot(s, items, "Gold Record", "GoldRecord")
    x, y, z = RECORD_CENTRE
    s.box("Frame", rec, RECORD_CENTRE, (0.03, 0.4, 0.34), BLACK, rough=0.5)
    s.box("Record", rec, (x - 0.02, y, z), (0.26, 0.01, 0.26), GOLD, rot=(0, 0, 90), shape="Cylinder", metallic=1.0,
          rough=0.15)
    s.box("Record Label", rec, (x - 0.026, y, z), (0.085, 0.002, 0.085), (0.27, 0.07, 0.05), rot=(0, 0, 90), shape="Cylinder")
    head = slot(s, items, "Signed Snare Head", "WallLeft")
    s.box("Snare Hoop", head, (H - 0.01, 1.02, wz - 0.42), (0.32, 0.02, 0.32), CHROME, rot=(0, 0, 90), shape="Cylinder", metallic=0.8)
    s.box("Signed Head", head, (H - 0.025, 1.02, wz - 0.42), (0.3, 0.01, 0.3), WHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.6)
    shelf = slot(s, items, "Vinyl Shelf", "Shelf")
    s.slab("Shelf", shelf, H - 0.3, H, 0.0, 0.62, 3.25, 3.75, WOOD, rough=0.8)
    for i in range(7):
        menu_only(s.box(f"Sleeve {i}", shelf, (H - 0.15, 0.77, 3.3 + i * 0.065), (0.25, 0.3, 0.02),
                        [(0.8, 0.2, 0.2), (0.2, 0.5, 0.8), (0.9, 0.8, 0.2), (0.1, 0.1, 0.1)][i % 4], rough=0.7))
    # The song library's records stand on it (behind the library page).
    later(s, lambda: records(s, shelf, "Library Shelf", (H - 0.15, 0.62, 3.5)))


def front(s, geo, items, stations):
    """By the camera: the laptop on its milk crate (the DLC), the beanbag, a thrift-store keyboard and hand percussion."""
    cx, cz = -1.3, 1.9
    milk_crate(s, items, "Laptop Crate", (cx, 0.165, cz), (0.36, 0.33, 0.36), "CrateRed", inverted=True)
    s.prop("Laptop Base", stations, "Assets/Hideout/Models/LaptopDeck.obj", (cx, 0.34, cz - 0.02))
    laptop_page(textured(s.box("Laptop Screen", stations, (cx, 0.456, cz + 0.123), (0.34, 0.22, 0.012), (1, 1, 1), rot=(12, 0, 0), rough=0.2,
                   shadows=False), "LaptopScreen", emissive=True, emissive_intensity=1.1))
    station(s, stations, "Laptop", "Laptop", (cx, 0.45, cz), (0.35, 0.5, -0.95), 40)
    # A board across two bricks brings the thrift-store keys up to beanbag height.
    for dx in (-0.21, 0.21):
        s.box(f"Keyboard Brick {dx}", items, (-0.60 + dx, 0.082, 2.10), (0.10, 0.164, 0.21), (0.38, 0.19, 0.13), rough=0.95)
    s.box("Keyboard Plank", items, (-0.60, 0.18, 2.10), (0.77, 0.032, 0.25), WOOD, rough=0.9)
    s.prop("Thrift Store Keys", items, "Assets/Hideout/Models/MiniKeys.obj", (-0.65, 0.196, 2.10))
    s.prop("Keyboard Demos", items, "Assets/Hideout/Models/DemoTapes.obj", (-0.29, 0.196, 2.09), yaw=-8)
    s.prop("Beanbag", items, "Assets/Hideout/Models/Beanbag.obj", (-0.75, 0.0, 1.4), yaw=25.0)
    s.prop("Snare Case", items, "Assets/Hideout/Models/SnareCase.obj", (0.42, 0, 1.10), yaw=-17)
    s.prop("Tambourine", items, "Assets/Hideout/Models/Tambourine.obj", (0.40, 0.232, 1.10), yaw=7)
    s.prop("Egg Shaker", items, "Assets/Hideout/Models/EggShaker.obj", (0.40, 0.232, 1.10), yaw=26)
    # The smoke detector, its light blinking.
    s.box("Smoke Detector", geo, (0.65, JOIST - 0.02, 2.2), (0.13, 0.04, 0.13), OFFWHITE, shape="Cylinder")
    led = s.box("Smoke Detector Light", geo, (0.68, JOIST - 0.041, 2.2), (0.012, 0.012, 0.012), (1, 0.05, 0.05), shape="Sphere",
                emissive=(1.0, 0.05, 0.05), emissive_intensity=12.0, shadows=False)
    motion(led, "Blink", amount=0.06, speed=0.5)
    # Laundry drying on a line across the corner, nodding in the fan's draught.
    a, b = (2.24, 2.04, 0.2), (H, 2.04, 2.0)
    yaw = math.degrees(math.atan2(a[2] - b[2], b[0] - a[0]))
    line = s.prop("Clothesline", items, "Assets/Hideout/Models/Clothesline.obj", a, yaw=yaw)
    for i, (name, t, _, _) in enumerate(SHIRTS):
        shirt = s.prop(name, line, f"Assets/Hideout/Models/{name}.obj", (SPAN * t, line_height(t), 0))
        motion(shirt, "Sway", amount=3.0, speed=0.4 + 0.07 * i, axis=(1, 0, 0), phase=0.17 * i)
        if name == "BandTee":
            print_area = band_name(s.group("Tee Print", shirt, (0, -0.18, 0.025)), "Unnamed")
            scrawl(s, print_area, "Tee Lettering", (0, 0, 0), "BAND NAME\nTBD", 0.065, OFFWHITE, facing="+z", font=MARKER)
    # The clock over the stairs, five minutes fast since forever.
    clock_z = 1.35
    s.box("Clock", geo, (-H + 0.02, 1.95, clock_z), (0.3, 0.03, 0.3), OFFWHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    s.box("Clock Rim", geo, (-H + 0.01, 1.95, clock_z), (0.33, 0.02, 0.33), BLACK, rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    for k in range(12):
        a = math.radians(k * 30)
        tick = 0.02 if k % 3 == 0 else 0.01
        s.box(f"Clock Tick {k}", geo, (-H + 0.036, 1.95 + 0.125 * math.cos(a), clock_z - 0.125 * math.sin(a)), (0.003, tick, 0.006), BLACK,
              rot=(-k * 30, 0, 0), shadows=False)
    clock_hands(s, geo, (-H + 0.036, 1.95, clock_z), "+x", 0.14)
    # A carpet offcut where the laptop lives.
    textured(s.box("Offcut", items, (-1.05, 0.006, 1.6), (1.5, 0.012, 1.1), WHITE, rot=(0, 9, 0),
                   rough=1.0, shadows=False), "RugBlue", tint=(.68, .78, .8))
    # A dim fill from the stairs side, so the near things read.
    light(s, geo, "Fill", (-1.25, 1.65, 1.2), color=(0.54, 0.73, 1.0), intensity=4.2, range_=5.0)


def wishlist(s, items, stations):
    """The gear wishlist, a notebook page taped to the wall over the couch, in the lounge (BAND's
    part of the room): each thing ticked off once it's in (HideoutReadout Wishlist). The Wishlist
    station opens the whole list, with how to get each one."""
    x, y, z = H - 0.006, 1.52, 2.12
    page = s.group("Wishlist", items, (x, y, z))
    # Built facing -z; turned to face the room from the right wall (-x).
    page.components[0]["Rotation"] = [0.0, 90.0, 0.0]
    textured(s.box("Wishlist Page", page, (0.0, 0.0, 0.0), (0.27, 0.35, 0.003), (1, 1, 1), rot=(0, 0, 2.0), rough=0.9, shadows=False),
             "Notebook", emissive=True, emissive_intensity=0.4)
    for k, dx in enumerate((-0.09, 0.09)):
        s.box(f"Wishlist Tape {k}", page, (dx, 0.17, -0.002), (0.08, 0.025, 0.002), (0.86, 0.8, 0.62), rot=(0, 0, 18 - 36 * k), shadows=False)
    wishes = ("practice-pad", "metronome", "stick-bag", "band-poster", "lava-lamp", "vinyl-shelf", "spare-cymbal", "neon-sign", "gold-record")
    for i, item in enumerate(wishes):
        p = (-0.098, 0.104 - i * 0.0202, -0.003)
        readout(scrawl(s, page, f"Wish {i}", p, "", 0.017, (0.12, 0.16, 0.42), align="Left", anchor="Bottom", tilt=2.0), "Wishlist", item=item)
    scrawl(s, page, "Wishlist Footnote", (0.03, -0.165, -0.003), "(ask for xmas??)", 0.014, (0.55, 0.08, 0.08), tilt=4.0)
    # Its tag over the page, not on it.
    station(s, stations, "Wishlist", "Wishlist", (x - 0.01, y, z), (-0.8, 0.35, -0.25), 38, label_at=(x - 0.01, y + 0.4, z))


def stand_ins(s, items):
    """Where the gear will go, until it comes: masking tape and notes in pen."""
    bz = 3.8
    tape = (0.86, 0.8, 0.62)
    ink = (0.12, 0.16, 0.42)
    red = (0.62, 0.08, 0.08)
    pad = stand_in(s, items, "Practice Pad Goes Here", "PracticePad")
    tape_outline(s, pad, "Pad Tape", (-H + 0.32, 0.8715, bz - 0.25), 0.3, 0.3)
    scrawl(s, pad, "Pad Note", (-H + 0.32, 0.873, bz - 0.25), "PAD\nhere", 0.075, (0.05, 0.05, 0.06), facing="up", spin=-90.0, font=MARKER)
    met = stand_in(s, items, "Metronome Note", "Metronome")
    s.box("Sticky", met, (-H + 0.026, 1.3, bz + 0.3), (0.003, 0.09, 0.09), (0.98, 0.9, 0.36), rot=(5, 0, 0), shadows=False)
    scrawl(s, met, "Sticky Text", (-H + 0.029, 1.3, bz + 0.3), "buy a\nMETRONOME", 0.016, ink, facing="+x", tilt=5.0)
    neon = stand_in(s, items, "Neon Goes Here", "Neon")
    tape_outline(s, neon, "Neon Tape", (-1.55, 2.0, D - 0.04), 0.74, 0.2, facing="-z", colour=tape)
    scrawl(s, neon, "Neon Note", (-1.55, 2.0, D - 0.045), "NEON SIGN (SOMEDAY)", 0.06, (0.98, 0.95, 0.85), font=MARKER, tilt=-2.0)
    wz = 4.35
    record = stand_in(s, items, "Gold Record Goes Here", "GoldRecord")
    _, y, z = RECORD_CENTRE
    tape_outline(s, record, "Record Tape", (H - 0.002, y, z), 0.34, 0.4, facing="-x", colour=tape)
    scrawl(s, record, "Record Note", (H - 0.004, y, z), "GOLD\nRECORD\nhere", 0.075, red, facing="-x", font=MARKER)
    for slot_name, z, text in (("PlaqueA", wz + 0.62, "FC\nplaque"), ("PlaqueB", wz + 0.92, "teacher\ncert.")):
        p = stand_in(s, items, f"{slot_name} Goes Here", slot_name)
        tape_outline(s, p, f"{slot_name} Tape", (H - 0.012, 1.82, z), 0.24, 0.3, facing="-x", colour=tape, tape=0.018)
        scrawl(s, p, f"{slot_name} Note", (H - 0.015, 1.82, z), text, 0.05, ink, facing="-x", font=MARKER)
    band = stand_in(s, items, "Band Poster Goes Here", "PosterA")
    tape_outline(s, band, "Poster Tape", (H - 0.012, 1.55, wz - 0.42), 0.4, 0.6, facing="-x", colour=tape)
    scrawl(s, band, "Poster Note", (H - 0.015, 1.58, wz - 0.42), "OUR\nPOSTER\nHERE", 0.1, red, facing="-x", font=MARKER, tilt=-4.0)
    crate = stand_in(s, items, "Records In A Crate", "Shelf")
    # On open floor in front of the kit, not in the corner: the library's camera looks over it at the room.
    milk_crate(s, crate, "Record Crate", (1.25, 0.165, 2.95), (0.34, 0.33, 0.34), "CrateRed")
    for i in range(3):
        menu_only(s.box(f"Crate Record {i}", crate, (1.25, 0.3, 2.85 + i * 0.07), (0.3, 0.3, 0.012), [(0.9, 0.8, 0.2), (0.1, 0.1, 0.1), (0.2, 0.5, 0.8)][i],
                        rot=(8 - i * 6, 0, 0), rough=0.7))
    later(s, lambda: records(s, crate, "Library Crate", (1.25, 0.15, 2.95), mode="Crate", along=(0, 0, -1), out=(0, 1, 0), spacing=0.022, slots=11,
                             sleeve=(0.3, 0.3, 0.006), slide_out=0.22, lift=0.0, lean=12.0, view=(-0.25, 0.95, -2.3)))
    gz = 5.1
    for slot_name, y, dz, text in (("FlyerA", 1.62, -0.08, "GIG #1\n???"), ("FlyerB", 1.45, 0.18, "a REAL\ngig"), ("FlyerC", 1.7, 0.05, "FEST\n(lol)")):
        card = stand_in(s, items, f"{slot_name} Card", slot_name)
        s.box("Index Card", card, (-H + 0.036, y, gz + dz), (0.003, 0.11, 0.16), (0.97, 0.96, 0.9), rot=(-3, 0, 0), shadows=False)
        scrawl(s, card, "Card Text", (-H + 0.039, y, gz + dz), text, 0.034, ink, facing="+x", tilt=-3.0, font=MARKER)
    # The counts, on a scrap under the certificate.
    tally(s, items, (H - 0.012, 1.12, wz + 0.62), "-x")


def moving_in(s, items):
    """The first visit: the boxes from upstairs not unpacked yet (HideoutWhen MovingIn)."""
    boxes = when(s.group("Moving Boxes", items), "MovingIn")
    textured(s.box("Box Drums", boxes, (-1.75, 0.24, 1.15), (0.6, 0.48, 0.48), (1, 1, 1), rot=(0, 12, 0), rough=0.9), "BoxDrums")
    textured(s.box("Box Stuff", boxes, (-1.7, 0.66, 1.18), (0.44, 0.36, 0.4), (1, 1, 1), rot=(0, -8, 0), rough=0.9), "BoxStuff")
    textured(s.box("Box Fragile", boxes, (0.15, 0.2, 2.2), (0.5, 0.4, 0.42), (1, 1, 1), rot=(0, 25, 0), rough=0.9), "BoxFragile")


def unlocked_extras(s, items):
    """The rest of the items' slots, so they appear here too once earned."""
    rug = slot(s, items, "Rug", "Rug", view=(0.8, 1.9, -2.4))
    textured(s.box("Rug", rug, (0.0, 0.005, 4.75), (2.5, 0.01, 2.2), WHITE, rough=1.0, shadows=False), "RugRed")
    bag = slot(s, items, "Stick Bag", "StickBag")
    s.prop("Bag", bag, "Assets/Models/Venue/CanvasStickBag.obj", (0.95, 0.011, 4.53), yaw=-12)
    spare = slot(s, items, "Spare Cymbal", "CymbalStand")
    rod(s, spare, "Stand", (-1.0, 0.0, 5.55), (-1.0, 1.18, 5.55), 0.025, CHROME, metallic=0.9)
    s.box("Cymbal", spare, (-1.0, 1.18, 5.55), (0.42, 0.012, 0.42), BRASS, rot=(-14, 0, 0), shape="Cylinder", metallic=0.9, rough=0.25)
    for leg in range(3):
        angle = math.tau * leg / 3
        foot = (-1.0 + 0.21 * math.cos(angle), 0.01, 5.55 + 0.21 * math.sin(angle))
        rod(s, spare, f"Cymbal Leg {leg}", foot, (-1.0, 0.24, 5.55), 0.018, CHROME, metallic=0.9)
    neon = slot(s, items, "Neon Sign", "Neon")
    sign = s.box("Neon", neon, (-1.55, 2.0, D - 0.04), (0.7, 0.16, 0.02), (0.11, 0.035, 0.05), rough=0.45)
    glow_light(sign, color=(1.0, 0.2, 0.6), intensity=2.0, range_=3.0)
    foam = slot(s, items, "Acoustic Foam", "Foam")
    # Fitted wings flank the homemade band banner, below the window on the right.
    for side in (-1, 1):
        for column in range(3):
            x = side * (1.33 + column * 0.32)
            for row in range(2):
                y = 0.86 + row * 0.58
                textured(s.box(f"Absorber {side} {column} {row}", foam, (x, y, D - 0.018),
                               (0.30, 0.55, 0.035), WHITE, rough=1.0), "FoamWedge")
    desk = slot(s, items, "Mixing Desk", "Desk")
    s.box("Desk", desk, (1.0, 0.8, 1.9), (1.0, 0.1, 0.55), (0.15, 0.15, 0.16), rot=(-10, 0, 0), rough=0.4)
    for x in (0.58, 1.42):
        for z in (1.7, 2.1):
            height = 0.75 + (z - 1.9) * math.tan(math.radians(10))
            s.box(f"Desk Leg {x} {z}", desk, (x, height / 2, z), (0.05, height, 0.05), STEEL)

    return desk, neon


def progression_dressing(s, items, cartons, desk, neon):
    diy = stand_in(s, items, "Homemade Sound Treatment", "Foam")
    for carton in cartons:
        carton.parent = diy

    offcut = stand_in(s, items, "Salvaged Drum Carpet", "Rug")
    textured(s.box("Carpet Remnant", offcut, (0.0, 0.003, 4.85), (1.82, 0.006, 1.78),
                   WHITE, rot=(0, -4, 0), shadows=False), "CarpetDark", tint=(0.55, 0.48, 0.40))
    for x, z in ((-0.84, 4.05), (0.92, 4.15), (-0.93, 5.67)):
        s.box("Gaffer Patch", offcut, (x, 0.008, z), (0.17, 0.003, 0.05), BLACK, rot=(0, 37, 0), shadows=False)

    # Two generations of home recording occupy the same patch of slab.
    demo = stand_in(s, items, "First Demo Setup", "Desk")
    milk_crate(s, demo, "Borrowed Bottle Crate", (1.04, 0.165, 1.9), (0.4, 0.33, 0.34), "CrateBlue", inverted=True)
    textured(s.box("Demo Board", demo, (1.04, 0.342, 1.9), (0.54, 0.024, 0.34), WHITE), "Plywood")
    s.prop("Tape Deck", demo, "Assets/Hideout/Models/CassetteRadio.obj", (1.12, 0.445, 1.92), yaw=-82, scale=0.7)
    s.prop("Practice Cassettes", demo, "Assets/Hideout/Models/DemoTapes.obj", (0.84, 0.354, 1.85), yaw=11)
    s.prop("Spare Lead", demo, "Assets/Models/Venue/CableCoil.obj", (0.69, 0.0, 1.81), scale=0.65)

    surface = s.entity("Console Surface", desk, (1.0, 0.8, 1.9), (-10, 0, 0))
    for side in (-1, 1):
        textured(s.box("Wood End Cheek", surface, (side * 0.484, 0.052, 0),
                       (0.032, 0.03, 0.55), WHITE), "WoodDark")
    for channel, level in enumerate((0.04, -0.02, 0.0, -0.055, 0.055, 0.02)):
        x = -0.405 + channel * 0.074
        s.box("Fader Track", surface, (x, 0.052, -0.06), (0.016, 0.004, 0.18), BLACK)
        s.box("Fader Cap", surface, (x, 0.061, level - 0.06), (0.042, 0.015, 0.025), OFFWHITE)
        s.box("Gain Knob", surface, (x, 0.068, 0.08), (0.031, 0.036, 0.031),
              (0.24, 0.47, 0.46), shape="Cylinder")
    s.prop("Sampler", surface, "Assets/Hideout/Models/BeatSampler.obj", (0.25, 0.05, -0.055))
    s.prop("Interface", surface, "Assets/Hideout/Models/AudioInterface.obj", (0.26, 0.05, 0.15))
    s.prop("Console Travel Case", desk, "Assets/Models/Venue/FlightCaseWide.obj", (1.0, 0, 1.9), scale=0.60)
    # Slim wall washers frame the sheet without covering the player's name or record sleeves.
    for x, colour in ((-1.17, (1.0, 0.22, 0.09)), (1.17, (0.10, 0.68, 0.86))):
        s.box("Wall Washer Channel", neon, (x, 1.32, D - 0.065), (0.045, 0.98, 0.055), BLACK)
        s.box("Wall Washer Lens", neon, (x, 1.32, D - 0.095), (0.022, 0.94, 0.009), colour,
              emissive=colour, emissive_intensity=4.0, shadows=False)
        light(s, neon, "Wall Washer Spill", (x, 1.32, D - 0.16), color=colour, intensity=4.0, range_=2.1)
    scrawl(s, neon, "On Air Lettering", (-1.55, 2.0, D - 0.054), "ON AIR", 0.12,
           (1.0, 0.38, 0.55), lit=False)



def band(s, items):
    """Where the band hangs out once it's hired (HideoutMember), watching the drummer: the bassist
    sunk into the couch, the keys player perched on its far end, the guitarist and the singer on
    the floor in front of its near end: the lounge, BAND's part of the room. Kept low and to the
    front, so COLLECTION's view of the right wall sees past them."""
    drummer_head = (0.0, 1.15, 5.2)
    pos, yaw = couch_seat((2.74, 0.0, 2.15), 90.0, -0.05, back=0.02)
    member(s, items, "bass", pos, yaw, "Lounge", seat_height=0.68, look_at=drummer_head)
    member(s, items, "guitar", (1.95, 0.0, 1.6), -115.0, "Floor", seat_height=0.1, look_at=drummer_head)
    member(s, items, "vocals", (1.95, 0.0, 0.7), -45.0, "Floor", seat_height=0.1, phone=True, look_at=drummer_head)
    keys, keys_yaw = couch_seat((2.74, 0.0, 2.15), 90.0, 0.62)
    member(s, items, "keys", keys, keys_yaw, "Perch", seat_height=0.52, look_at=drummer_head)


def collection(s, items):
    """The player's own records (Tools/Hideout/records_dress.py), each storage unit's furniture
    appearing with the unit: the first three tapes piled by the boombox, then a shoebox of them on
    the floor by the keys; the first records in a blue milk crate against the right wall under the
    trophies (COLLECTION's wall), a red one beside it later, their covers to the room. The three most played are taped to the egg cartons left of the sheet."""
    shows = s.group("Collection", items)
    taped_wall(s, shows, "Most Played", (-1.62, 1.52, D - 0.04), "-z", count=3, spacing=0.31, crooked=12.0)
    tape_pile(s, shows, "Loose Tapes", (H - 0.22, 1.38, 3.17))
    shoebox(s, shows, "Shoebox Of Tapes", (0.15, 0.0, 2.75), yaw=-12.0)
    # Against the right wall under the trophies, between the library's block and the furnace, the
    # covers to the room.
    record_milk_crate(s, shows, "First Crate", (2.98, 4.46), "vinyl-lean", capacity=5, model="CrateBlue", yaw=90.0)
    record_milk_crate(s, shows, "Second Crate", (2.98, 4.84), "vinyl-crate", capacity=15, model="CrateRed", yaw=90.0)


def arcade_and_band(s, items, stations, marks):
    """The front-end menu's parts of the room (Docs/Hideout-and-Progression.md -> The basement):
    ARCADE is the back-left corner (the slot cabinet and a mic stand beside it for VOCAL TEST), BAND
    the lounge on the right (the couch, the wishlist over it) with the banner on the back wall.
    Each category has its view (HideoutZone): the eye a step from the overview's, so moving between
    them reads as a head turn, and the category's props right of the menu's list."""
    # The mic stand the singer tries out the vocal test on, its mic toward the room.
    s.prop("Vocal Test Mic", items, "Assets/Models/Instruments/Runtime/MicStand.obj", MIC, yaw=180.0)
    mic = (MIC[0], 1.52, MIC[2] - 0.17)
    station(s, stations, "Vocal Test", "VocalTest", mic, (0.55, 0.1, -1.4), 40, label_at=(mic[0], 1.85, mic[2]))
    # The band: the lounge (picked, the band panel opens over the overview); its name: the banner.
    station(s, stations, "The Band", "Band", (2.3, 1.15, 1.95), (-1.6, 0.35, -1.4), 50, label_at=(2.35, 1.3, 2.05))
    station(s, stations, "Band Name", "BandName", (0.0, 1.62, D - 0.03), (0.2, -0.1, -2.6), 45, label_at=(0.85, 1.95, D - 0.03))
    # A clamp lamp on a joist over the trophies and the record crates, so COLLECTION's wall reads
    # from across the room at night.
    clamp = (H - 0.45, JOIST - 0.06, 4.5)
    s.box("Trophy Lamp Shade", items, clamp, (0.13, 0.12, 0.13), (0.12, 0.25, 0.18), shape="Cylinder", rot=(0, 0, -35), metallic=0.4, rough=0.4)
    rod(s, items, "Trophy Lamp Clamp", (clamp[0] - 0.04, JOIST, clamp[2]), (clamp[0], clamp[1] + 0.05, clamp[2]), 0.015, STEEL, metallic=0.7)
    light(s, items, "Trophy Lamp", (clamp[0] + 0.03, clamp[1] - 0.05, clamp[2]), kind="Spot", color=(1.0, 0.8, 0.55), intensity=7.0, range_=3.2,
          rot=look_rotation((clamp[0] + 0.03, clamp[1] - 0.05, clamp[2]), (H, 0.7, 4.5)), inner=28.0, outer=55.0, shadows=True, volumetric=0.4)
    # The views, one per category (FrontEnd.json's zones). The overview's eye is (0.15, 1.5, -1.3).
    zone(s, marks, "play", (0.0, 1.5, -1.3), (-3.17, 0.41, 3.68), 54.0)
    zone(s, marks, "collection", (-0.4, 1.6, -1.3), (1.59, 0.87, 4.31), 46.0)
    zone(s, marks, "arcade", (0.6, 1.5, -1.3), (-2.97, 1.24, 3.52), 38.0)
    zone(s, marks, "band", (0.6, 1.55, -1.3), (0.7, 1.24, 4.69), 58.0)
    zone(s, marks, "settings", (0.15, 1.5, -1.3), (-0.0, 0.3, 4.58), 40.0)


def kitchen_light(s, room, door):
    """Someone upstairs starts listening. The landing is also visible in the crate tour."""
    for part in door:
        journey(part, story="s01-basement", songs=3, invert=True)
    warm = (1.0, .65, .31)
    for x in (-3.15, -2.23):
        s.box("Door Jamb", room, (x, 3.38, -1.76), (.10, 2.00, .10), OFFWHITE)
    s.box("Kitchen Floor", room, (-2.69, 2.37, -2.61), (1.5, .04, 1.8), WOOD)
    s.box("Pantry", room, (-2.69, 3.50, -3.5), (3, 2.3, .10), warm, emissive=warm, emissive_intensity=.8)
    for x in (-3.43, -1.95):
        s.box("Kitchen Wall", room, (x, 3.49, -2.6), (.1, 2.25, 1.8), OFFWHITE)
    s.box("Kitchen Ceiling", room, (-2.69, 4.52, -2.61), (1.5, .05, 1.8), OFFWHITE)
    light(s, room, "Kitchen Pendant", (-2.69, 4.05, -2.64), color=warm, intensity=3.0, range_=2.2)
    for song, angle in ((3, 16), (4, 78)):
        state = journey(s.group("Listening Upstairs", room), story="s01-basement", songs=song)
        if song == 3:
            state = journey(s.group("A Crack", state), story="s01-basement", songs=4, invert=True)
        else:
            s.prop("Doorstop", state, "Assets/Models/Venue/LaundryBasket.obj", (-2.92, 2.39, -2.12))
        leaf = s.entity("Hinge", state, (-3.1, 2.39, -1.72), (0, angle, 0))
        textured(s.box("Kitchen Door", leaf, (.41, .995, 0), (.82, 1.99, .04), WHITE), "Wood")
        s.box("Kitchen Door Knob", leaf, (.72, .97, .05), (.055, .055, .07), BRASS, shape="Sphere", metallic=.7)
        eye = (-2.63, 3.68, -1.53)
        light(s, state, "Kitchen Down The Stairs", eye, kind="Spot", color=warm, range_=7.0,
              intensity=42 if song == 3 else 92, rot=look_rotation(eye, (-2.56, .05, 2.10)),
              inner=4 if song == 3 else 10, outer=9 if song == 3 else 19, shadows=True, volumetric=1.6)


def first_takes(s, parent, pail, tv, door):
    room = s.group("After School", parent)
    s.prop("Duct Straps and Stopcocks", room, "Assets/Hideout/Models/CellarServices.obj", (0, 0, 0))
    s.prop("Patched In", room, "Assets/Hideout/Models/PracticeLeads.obj", (0, 0, 0))
    # A clamp and a salvaged shop reflector make a key for the camcorder. The shade
    # points out of the frame, away from the camera and down into the drum shells.
    eye = (-1.05, 2.01, 3.38)
    aim = look_rotation(eye, (0.05, .78, 5.04))
    clamp = s.prop("Video Light", room, "Assets/Models/Venue/ClampLamp.obj", eye, scale=.8)
    clamp.components[0]["Rotation"] = aim
    light(s, room, "Sunday Matinee", eye, kind="Spot", color=(1, .68, .43), intensity=16,
          range_=5.2, rot=aim, inner=17, outer=36, shadows=True, volumetric=.45)
    # Frame the face of the hopper window with a timber sill, a latch and a pair of stays.
    textured(s.box("Sill", room, (1.9, 1.77, 5.92), (1.07, .04, .16), WHITE), "WoodDark")
    for x in (1.47, 2.33):
        rod(s, room, "Window Stay", (x, 1.8, 5.89), (x, 2.1, 5.94), .014, STEEL, metallic=.75)
    s.box("Sash Latch", room, (1.9, 2.13, 5.912), (.09, .042, .025), BRASS, metallic=.7)
    # Brass spring clips keep the banner on its cord. The knots sit above the lettering.
    rod(s, room, "Banner Line", (-1.34, 2.134, 5.94), (1.32, 2.13, 5.94), .007, WOOD)
    for x in (-1.04, -.53, .58, 1.06):
        s.box("Clothes Peg", room, (x, 2.123, 5.957), (.022, .094, .058), BRASS, rot=(0, 0, x*10))
    # Only the hand-me-down pail leaves the kit. Its sticks travel with it.
    for part in pail:
        journey(part, story="s01-basement", invert=True)
    kitchen_light(s, room, door)
    # The first take gets its own cassette by the radio. The following song
    # turns the monitor so the drummer can watch, trailing coax across the slab.
    tape = journey(s.entity("Mum's Copy", room, (2.98, 1.38, 3.231), (0, 92, 0)),
                   story="s01-basement", songs=1)
    s.prop("Home Video", tape, "Assets/Hideout/Models/HomeVideo.obj", (0, 0, 0))
    scrawl(s, tape, "Spine", (0, .045, -.054), "DO NOT TAPE OVER", .012, (.09, .12, .31))
    journey(tv, story="s01-basement", songs=2, invert=True)
    facing = journey(s.group("Playback", room), story="s01-basement", songs=2)
    television(s, facing, (1.83, 0, 3.09), (-1.83, 2.16))
    for dx in (-.18, .18):
        s.box("Crate Scuff", facing, (1.99+dx, .001, 3.45), (.019, .002, .72), (.14, .13, .12),
              rot=(0, 24, 0), shadows=False)
    for target, end in ((journey(s.group("Original Coax", room), story="s01-basement", songs=2, invert=True),
                         (2.28, .52, 3.95)), (facing, (1.99, .52, 2.95))):
        floor = (end[0]+.06, .012, end[2])
        rod(s, target, "Coax", (1.36, .009, 3.4), floor, .014, BLACK, shadows=False)
        rod(s, target, "Coax Jack", floor, end, .014, BLACK, shadows=False)

    # The family at the busking pitch leaves a drawing. It goes straight on the fridge.
    card = journey(s.entity("First Fan Mail", room, (-H+.526, .39, 2.67), (0, -90, -5)),
                   story="s02-busking", songs=3)
    textured(s.box("Page", card, (0, 0, 0), (.218, .24, .002), WHITE, shadows=False), "Notebook")
    s.box("Magnet", card, (0, .104, -.005), (.06, .022, .008), PLASTIC_BLUE)
    scrawl(s, card, "Thanks", (0, -.064, -.003), "play it again!", .03, (.65, .03, .04), tilt=4)
    for x, height, ink in ((-.061, .046, PLASTIC_BLUE), (0, .08, (.15, .44, .23)), (.06, .045, PLASTIC_RED)):
        rod(s, card, "Head", (x, height, -.004), (x, height, -.006), .024, ink, shadows=False)
        rod(s, card, "Body", (x, height-.012, -.004), (x, 0, -.004), .005, ink, shadows=False)
        for side in (-1, 1):
            rod(s, card, "Hands Up", (x, .019, -.004), (x+side*.023, height+.008, -.004), .004, ink, shadows=False)
            rod(s, card, "Feet", (x, 0, -.004), (x+side*.016, -.032, -.004), .004, ink, shadows=False)

    # Paid in breakfast. The coffee and foil sit clear of the repair supplies.
    journey(s.prop("Breakfast To Go", room, "Assets/Hideout/Models/EarlyShift.obj",
                   (-H+.32, .84, 2.86), yaw=83), story="s03-coffee-shop", songs=1)
    # Two callers, one seat. Cover the missing tabs until the audition comes up.
    tabs = journey(s.entity("Before The Calls", room, (-H+.038, 1.52, 4.62), (0, -90, 2.5)),
                   story="s03-coffee-shop", invert=True)
    for x in (-.047, .047):
        s.box("Tear Off", tabs, (x, -.134, 0), (.033, .094, .002), WHITE, shadows=False)
        scrawl(s, tabs, "Phone Number", (x, -.136, -.002), "555-0142", .014, BLACK, tilt=-90)
    hired = journey(s.entity("Answer To The Ad", room, (-H+.046, 1.5, 4.62), (0, -90, -8)), seat="bass")
    s.box("Masking Tape", hired, (0, 0, 0), (.32, .063, .002), (.98, .78, .34), shadows=False)
    scrawl(s, hired, "Found One", (0, 0, -.002), "FOUND ONE!", .044, (.55, .026, .023), font=MARKER)
    journey(s.prop("Jules's Apron", room, "Assets/Hideout/Models/ShiftApron.obj", (1.335, .635, 4.47)),
            seat="bass", candidate="jules")
    ness = journey(s.group("Ness Was Here", room), seat="bass", candidate="ness")
    s.box("Kick Mark", ness, (0, .014, 4.113), (.69, .003, .051), OFFWHITE, rot=(0, -1, 0), shadows=False)
    s.prop("White Tape", ness, "Assets/Hideout/Models/GafferRoll.obj", (-.51, .009, 4.15), yaw=22)


def build_basement():
    s = Scene(seed=2101)
    root = s.group("Hideout Basement")
    geo = s.group("Room", root)
    items = s.group("Things", root)
    stations = s.group("Stations", root)
    lights = s.group("Lights", root)
    marks = s.group("Markers", root)
    shell(s, geo)
    door = stairs(s, geo, items)
    cartons = back_wall(s, geo, items, lights)
    pail = kit_corner(s, geo, items, stations, lights)
    tv = couch_corner(s, geo, items, stations, lights)
    camcorder(s, items, lights)
    utilities(s, geo, items, lights)
    workbench(s, geo, items, stations, lights)
    pass_row = gig_board(s, geo, items, stations)
    trophies(s, items, stations)
    front(s, geo, items, stations)
    desk, neon = unlocked_extras(s, items)
    wishlist(s, items, stations)
    stand_ins(s, items)
    moving_in(s, items)
    # Room tone: the furnace, the tube, the fan, the drip (Tools/Hideout/make_sounds.py).
    tone = s.group("Room Tone", root)
    sound(s, tone, "Furnace Hum", (2.75, 0.6, 5.4), "Furnace", volume=0.55, near=1.0, far=9.0)
    sound(s, tone, "Tube Buzz", (-H + 0.55, 1.98, 3.8), "TubeBuzz", volume=0.18, near=0.4, far=4.5)
    sound(s, tone, "Fan Whir", (-1.55, 0.6, 4.75), "FanWhir", volume=0.4, near=0.6, far=6.0)
    sound(s, tone, "Drip", (1.94, 1.9, 5.5), "Drip", volume=0.35, near=0.5, far=6.0)
    # Start partway down the stairs so the glide into the room clears the trimmer and treads.
    view(s, marks, (0.15, 1.5, -1.3), (0.05, 0.92, 4.4), 56.0, intro_eye=(-2.65, 2.09, 1.08), intro_target=(-0.6, 0.6, 3.6))
    band(s, items)
    later(s, lambda: s.prop("Demo Tapes", items, "Assets/Hideout/Models/DemoTapes.obj", (H - 0.21, 1.38, 2.39), yaw=70))
    later(s, lambda: collection(s, items))
    # The records station: the crates under the trophies, from by the amp, the covers facing the camera.
    later(s, lambda: records_station(s, stations, (2.98, 0.45, 4.9), (-2.38, 0.65, -0.75), 50.0, label_at=(2.98, 0.8, 4.65)))
    # The story's keepsakes (Tools/Hideout/story_items.py): the busking crate under the stairs, the
    # café transfer and the first tip over the BASSIST WANTED ad, the brushes on the magazines.
    later(s, lambda: place_all(s, items, {
        "milk-crate": ((-2.53, 0.0, 2.07), 23.0, {"view": (1.1, 0.65, 0.72)}),
        "drilled-loonie": ((-H + 0.031, 1.875, 4.56), -90.0),
        "espresso-tin": ((-H + 0.45, 0.915, 4.32), 20.0),
    }))
    # The starter kit's place: the drummer's kit, which the room builds as it loads (a marker with
    # nothing under it, for the new items' tour and the wishlist's SHOW ME).
    later(s, lambda: slot(s, items, "Starter Kit", "Kit", (0.0, 0.75, 4.7), view=(0.3, 0.6, -2.3)))
    later(s, lambda: progression_dressing(s, items, cartons, desk, neon))
    # DRUM ROLL, the slot machine (somebody's uncle's): against the back wall in the left corner,
    # past the end of the gig board; its station in the stations group (room space).
    later(s, lambda: slot_machine(s, stations, SLOTS, yaw=SLOTS_YAW, glow=0.8, station_parent=stations,
                                 label_at=(SLOTS[0], 1.95, SLOTS[2] - 0.1)))
    # The front-end menu's parts of the room (DRU-117): the mic stand for VOCAL TEST, the band's
    # stations and a view for each category.
    later(s, lambda: arcade_and_band(s, items, stations, marks))
    later(s, lambda: first_takes(s, items, pail, tv, door))
    later(s, lambda: tour_passes(s, items, pass_row, -90))
    return s
