"""The rehearsal space, the hideout's third room (Assets/Hideout/Rehearsal.lvl): Room 14 of a
lockout complex, rented by the month after the club booking.

Black-painted block, wedge foam in squares behind the kit, moving blankets nailed up on the left,
a drop ceiling with a few tiles missing and a water stain. The kit on a carpeted riser under a
printed vinyl banner (the band's name once it has one), a guitar half-stack and a bass fridge
either side, a PA on tripods, PAR cans on a flown bridge throwing red and blue on the beat.
The steel door is open on the hallway (a tube flickering out there, a vending machine down
the far end); a frosted transom high on the left wall shows day or the sodium night. The lounge on
the right: a beat couch with the whiteboard over it (the week's bookings with the band's name on
Mondays and Thursdays, the gear list magneted to its corner), a road case for a coffee table, the
fridge with the radio on top; past it the steel bays of records, the library's shelf and the
trophies. The laptop on a road case by the left PA, the slot cabinet in the back-left corner. The
landlord's rules by the door. Through the right wall, the band next door.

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
from hideoutgen import laptop_page, later, menu_only, record_crate, records, records_station  # noqa: E402
from hideoutgen import slot_machine, zone, journey  # noqa: E402
from records_dress import (CARDBOARD, framed_wall, record_face_out, record_milk_crate, record_row, shoebox, steel_bay, tape_pile,  # noqa: E402
                           tape_run)
from tour_passes import tour_passes
from story_items import place_all  # noqa: E402

H = 3.9        # half the width
D = 7.4        # the back wall's face
TOP = 2.8      # the drop ceiling
RISER = 0.2    # the drum riser's height
DOOR = (-0.75, 0.35)   # the doorway in the front wall (x)
# The front-end menu's parts of the room (Docs/Hideout-and-Progression.md -> The rehearsal space):
LAPTOP = (-1.95, 3.95)          # the laptop's road case, left of the riser (PLAY), its screen to the door
LAPTOP_CASE = (0.7, 0.62, 0.5)  # that case: wide, high, deep
WZ = 1.45                       # the whiteboard's middle along the right wall, over the couch (BAND)
WY = 0.25                       # how far it sits above where it hung before, clear of the couch's back
SLOTS = (-3.25, 0.0, 6.15)      # the slot cabinet's foot in the back-left corner (its front faces -z turned SLOTS_YAW)
SLOTS_YAW = -30.0
MIC = (-2.25, 0.0, 5.85)        # the test mic faces along local -Z, 1.54 m up, 0.16 m out
MIC_YAW = -18.0
LEAD_MIC = (0.74, 0, 4.35)
LEAD_YAW = 14.0
BRIDGE = (0, TOP - 0.23, 4.42)

PAINT_PEN = (0.92, 0.92, 0.88)    # a white paint pen on black walls
INK = (0.12, 0.16, 0.42)
RED = (0.62, 0.08, 0.08)
TOLEX = (0.05, 0.05, 0.055)


def road_case(s, parent, name, centre, size, yaw=0.0):
    """A black road case: aluminium edging, corner caps, latches. centre is its footprint's middle."""
    group = s.group(name, parent, centre)
    group.components[0]["Rotation"] = [0.0, yaw, 0.0]
    w, h, d = size
    s.box("Body", group, (0.0, h / 2, 0.0), (w, h, d), (0.06, 0.06, 0.065), rough=0.6)
    alu = (0.7, 0.72, 0.74)
    for y in (0.02, h - 0.02):
        s.box(f"Edge Front {y}", group, (0.0, y, -d / 2 - 0.004), (w + 0.01, 0.03, 0.012), alu, metallic=0.8, rough=0.35)
        s.box(f"Edge Back {y}", group, (0.0, y, d / 2 + 0.004), (w + 0.01, 0.03, 0.012), alu, metallic=0.8, rough=0.35)
    s.box("Lid Seam", group, (0.0, h * 0.7, -d / 2 - 0.005), (w + 0.01, 0.025, 0.012), alu, metallic=0.8, rough=0.35)
    for dx in (-w / 2, w / 2):
        for dz in (-d / 2, d / 2):
            for y in (0.03, h - 0.03):
                s.box(f"Corner {dx} {dz} {y}", group, (dx, y, dz), (0.06, 0.06, 0.06), (0.8, 0.8, 0.82), shape="Sphere", metallic=0.8, rough=0.3)
    for dx in (-w / 4, w / 4):
        s.box(f"Latch {dx}", group, (dx, h * 0.7, -d / 2 - 0.012), (0.08, 0.05, 0.015), alu, metallic=0.9, rough=0.3)
    return group


def shell(s, geo):
    textured(s.slab("Floor", geo, -H, H, -0.1, 0.0, -1.6, D, (1, 1, 1), rough=0.8), "ConcreteFloor", (1.95, 2.25), tint=(0.62, 0.62, 0.66))
    textured(s.slab("Back Wall", geo, -H, H, 0.0, TOP, D, D + 0.12, (1, 1, 1), rough=0.95), "BlackWall", (4.9, 3.5))
    for name, x0, x1 in (("Left Wall", -H - 0.12, -H), ("Right Wall", H, H + 0.12)):
        textured(s.slab(name, geo, x0, x1, 0.0, TOP, -1.6, D, (1, 1, 1), rough=0.95), "BlackWall", (5.6, 3.5))
    for name, x0, x1 in (("Front Wall Left", -H, DOOR[0]), ("Front Wall Right", DOOR[1], H)):
        textured(s.slab(name, geo, x0, x1, 0.0, TOP, -1.72, -1.6, (1, 1, 1), rough=0.95), "BlackWall", ((x1 - x0) / 1.6, 3.5))
    s.slab("Door Header", geo, DOOR[0], DOOR[1], 2.1, TOP, -1.72, -1.6, (0.16, 0.16, 0.18), rough=0.9)
    # The drop ceiling: tiles in their grid, a few gone (black above), one stained. It casts
    # shadows (keeps the engine's sun out).
    textured(s.slab("Ceiling", geo, -H, H, TOP, TOP + 0.03, -1.72, D + 0.12, (1, 1, 1), rough=0.95), "CeilingTile", (13.0, 15.2))
    for i, (x, z) in enumerate(((-2.4, 1.0), (1.2, 5.2), (2.4, 0.4))):
        s.box(f"Missing Tile {i}", geo, (x, TOP - 0.002, z), (0.58, 0.004, 0.58), (0.01, 0.01, 0.012), rough=1.0, shadows=False)
    s.box("Water Stain", geo, (-0.9, TOP - 0.002, 3.2), (0.52, 0.004, 0.36), (0.24, 0.21, 0.18), shape="Cylinder", rough=1.0, shadows=False)
    # The baseboard, a cable tray along the left wall, conduit to the outlets.
    for name, x in (("Baseboard Left", -H + 0.01), ("Baseboard Right", H - 0.01)):
        s.slab(name, geo, x - 0.01, x + 0.01, 0.0, 0.1, -1.6, D, (0.12, 0.12, 0.13))
    rod(s, geo, "Conduit", (-H + 0.03, 2.6, -1.6), (-H + 0.03, 2.6, D), 0.025, STEEL, metallic=0.7)
    for z in (0.8, 3.0, 5.6):
        s.box(f"Outlet {z}", geo, (-H + 0.01, 0.4, z), (0.02, 0.12, 0.08), (0.75, 0.73, 0.68))
        rod(s, geo, f"Conduit Drop {z}", (-H + 0.03, 2.6, z), (-H + 0.03, 0.46, z), 0.02, STEEL, metallic=0.7)


def door_and_hallway(s, geo, items, lights):
    """The steel door, open; the hallway's tube flickering; the vending machine down the end."""
    door = s.group("Steel Door", geo, (DOOR[0], 0.0, -1.66))
    door.components[0]["Rotation"] = [0.0, -100.0, 0.0]
    s.box("Door Leaf", door, (0.55, 1.03, 0.0), (1.08, 2.06, 0.05), (0.32, 0.34, 0.36), metallic=0.5, rough=0.45)
    s.box("Door Window", door, (0.55, 1.5, -0.028), (0.2, 0.36, 0.006), (0.4, 0.45, 0.5), rough=0.15, metallic=0.2)
    s.box("Door Handle", door, (0.95, 1.0, -0.05), (0.14, 0.03, 0.03), CHROME, metallic=0.9)
    s.box("Kick Plate", door, (0.55, 0.12, -0.028), (1.0, 0.22, 0.006), CHROME, metallic=0.8, rough=0.3)
    scrawl(s, door, "Room Number", (0.55, 1.86, -0.032), "14", 0.12, PAINT_PEN, facing="-z", font=MARKER)
    # The hallway: linoleum, block walls, a tube over the door that won't make up its mind.
    s.slab("Hall Floor", geo, -3.0, 3.0, -0.1, 0.0, -4.6, -1.72, (0.42, 0.4, 0.36), rough=0.5)
    s.slab("Hall Ceiling", geo, -3.0, 3.0, 2.6, 2.7, -4.6, -1.72, (0.6, 0.6, 0.58))
    textured(s.slab("Hall Wall", geo, -3.0, 3.0, 0.0, 2.6, -4.7, -4.6, (1, 1, 1), rough=0.9), "ConcreteBlock", (3.75, 3.25), tint=(0.8, 0.82, 0.8))
    tube = s.box("Hall Tube", lights, (-0.2, 2.56, -2.6), (0.035, 1.2, 0.035), (0.9, 0.95, 1.0), rot=(0, 0, 90), shape="Cylinder",
                 emissive=(0.85, 0.93, 1.0), emissive_intensity=5.0, shadows=False)
    glow_light(tube, color=(0.75, 0.88, 1.0), intensity=6.0, range_=4.5)
    motion(tube, "Flicker", amount=0.85, speed=0.8)
    vend = s.group("Vending Machine", geo, (2.4, 0.0, -4.2))
    s.box("Vend Body", vend, (0.0, 0.9, 0.0), (0.9, 1.8, 0.7), (0.62, 0.08, 0.1), rough=0.4, metallic=0.2)
    panel = s.box("Vend Panel", vend, (-0.1, 1.05, 0.355), (0.55, 1.2, 0.01), (0.9, 0.9, 0.85), emissive=(1.0, 0.95, 0.85), emissive_intensity=2.5,
                  shadows=False)
    glow_light(panel, color=(1.0, 0.92, 0.8), intensity=2.0, range_=3.0)
    poster(s, items, "Rules", "RulesSign", (DOOR[1] + 0.55, 1.5, -1.59), 0.36, 0.48, "+z")


def riser_and_kit(s, geo, items, stations, lights):
    """The carpeted riser, the drummer, the banner, the foam behind them."""
    rz0, rz1 = 5.15, 7.3
    textured(s.slab("Riser", geo, -1.5, 1.5, 0.0, RISER, rz0, rz1, (1, 1, 1), rough=1.0), "CarpetDark", (1.5, 1.1))
    s.slab("Riser Edge", geo, -1.52, 1.52, 0.0, RISER, rz0 - 0.02, rz0, (0.1, 0.1, 0.11), rough=0.9)
    s.box("Riser Gaffer", geo, (0.0, RISER + 0.001, rz0 + 0.03), (2.9, 0.002, 0.05), (0.9, 0.85, 0.2), rough=0.8, shadows=False)
    throne = 6.35
    # The kit everyone in the complex borrows: black, glossy.
    drummer(s, items, (0.0, RISER, throne), yaw=180.0, finish=(0.012, 0.012, 0.014), metallic=0.2, roughness=0.15)
    station(s, stations, "Kit", "Kit", (0.0, 0.78, 5.3), (0.3, 1.05, -2.1), 42)
    # The kick head: the band's name, as in the basement.
    kz = throne - 1.152
    kick_logo(s, items, (0.0, RISER + 0.31, kz))
    # The banner: the band's name printed on vinyl (the shop's sample until there is one).
    band_name(poster(s, items, "Vinyl Banner", "VinylBanner", (0.0, 1.95, D - 0.02), 3.2, 1.2, "-z", thick=0.006), "Unnamed")
    band_name(poster(s, items, "Vinyl Banner Blank", "VinylBannerBlank", (0.0, 1.95, D - 0.021), 3.2, 1.2, "-z", thick=0.006), "Named")
    band_name_text(s, items, "Band Name On The Banner", (0.0, 2.0, D - 0.03), 0.42, (0.95, 0.95, 0.95), fit=12, weight=3,
                   font="Assets/Fonts/Inter-Regular.ttf")
    # Foam squares either side of the banner.
    for side in (-1, 1):
        for i in range(3):
            for j in range(4):
                x = side * (1.85 + i * 0.6)
                textured(s.box(f"Foam {side} {i} {j}", items, (x, 0.45 + j * 0.6, D - 0.04), (0.58, 0.58, 0.07), (1, 1, 1), rough=1.0, shadows=False),
                         "FoamWedge", (0.5, 0.5))
    # The setlist taped to the riser's carpet, the stick bag, the spare cymbal.
    setlist(s, items, (0.75, RISER + 0.019, 5.42), -15.0)
    bag = slot(s, items, "Stick Bag", "StickBag")
    s.box("Bag", bag, (0.72, RISER + 0.45, 6.05), (0.06, 0.42, 0.15), (0.1, 0.1, 0.12), rough=0.9)
    for i in range(4):
        rod(s, bag, f"Bag Stick {i}", (0.72, RISER + 0.5, 6.0 + i * 0.03), (0.72, RISER + 0.75, 6.0 + i * 0.03), 0.014, (0.86, 0.72, 0.46))
    spare = slot(s, items, "Spare Cymbal", "CymbalStand")
    rod(s, spare, "Stand", (-1.15, RISER, 6.9), (-1.15, RISER + 1.3, 6.9), 0.025, CHROME, metallic=0.9)
    s.box("Cymbal", spare, (-1.15, RISER + 1.32, 6.9), (0.46, 0.012, 0.46), BRASS, rot=(-16, 0, 0), shape="Cylinder", metallic=0.9, rough=0.25)
    rug = slot(s, items, "Rug", "Rug", view=(0.8, 1.9, -2.6))
    textured(s.box("Drum Rug", rug, (0.0, RISER + 0.012, 6.2), (2.5, 0.01, 2.0), (1, 1, 1), rough=1.0, shadows=False), "RugRed")
    # Keep the cans above and in front of the PA cabinets. One crosses the kit, one picks
    # out the floor on that side. Mount the light just outside the 30 cm housing.
    for side, colour, phase in ((-1, (1.0, 0.115, 0.07), 0.125), (1, (0.055, 0.42, 1.0), 0.625)):
        x, y, z = side * 2.15, BRIDGE[1], BRIDGE[2]
        rod(s, items, f"T-Bar Stand {side}", (x, y, z), (x, y - 0.06, z), 0.048, BLACK, metallic=0.5)
        rod(s, items, f"T-Bar {side}", (x - 0.3, y - 0.06, z), (x + 0.3, y - 0.06, z), 0.03, BLACK, metallic=0.5)
        for k in (-1, 1):
            can = (x + k * 0.22, y - 0.165, z)
            kit = side != k
            aim = (-side * 0.44, 1.02, 5.9) if kit else (side * 1.38, 0.03, 2.95)
            pitch, yaw, _ = look_rotation(can, aim)
            s.box(f"PAR {side} {k}", items, can, (0.2, 0.3, 0.2), BLACK, rot=(pitch + 90.0, yaw, 0.0), shape="Cylinder", metallic=0.6, rough=0.4)
            lens = tuple(a + (b - a) * 0.155 / math.dist(can, aim) for a, b in zip(can, aim))
            beam = light(s, lights, f"PAR Beam {side} {k}", lens, kind="Spot", color=colour, intensity=27.0 if kit else 14.0, range_=6.0,
                         rot=look_rotation(lens, aim), inner=11.0, outer=24.0, volumetric=2.2 if kit else 0.7)
            motion(beam, "Pulse", amount=0.65, speed=0.3, phase=phase + 0.25 * (k + 1), music=True)
            glass = s.box(f"PAR Lens {side} {k}", lights, lens, (0.17, 0.01, 0.17), colour, rot=(pitch + 90.0, yaw, 0.0), shape="Cylinder",
                          emissive=colour, emissive_intensity=6.0, shadows=False)
            motion(glass, "Pulse", amount=0.12, speed=0.3, phase=phase + 0.25 * (k + 1), music=True)
    # A red LED strip along the top of the back wall.
    strip = s.box("LED Strip", lights, (0.0, TOP - 0.06, D - 0.02), (2 * H - 0.2, 0.02, 0.01), (1.0, 0.1, 0.12), emissive=(1.0, 0.08, 0.12),
                  emissive_intensity=6.0, shadows=False)
    motion(strip, "Pulse", amount=0.5, speed=0.15, music=True)
    for x in (-2.6, 0.0, 2.6):
        glow = light(s, lights, f"LED Wash {x}", (x, TOP - 0.15, D - 0.25), color=(1.0, 0.12, 0.15), intensity=2.5, range_=3.0)
        motion(glow, "Pulse", amount=0.5, speed=0.15, music=True)


def amps(s, geo, items, stations, lights):
    """The guitarist's half-stack on the left, the bassist's fridge on the right, the PA and its mixer."""
    def head(name, parent, centre, size, panel, light_colour):
        x, y, z = centre
        s.box(name, parent, centre, size, TOLEX, rough=0.7)
        s.box(f"{name} Panel", parent, (x, y + 0.02, z - size[2] / 2 - 0.004), (size[0] - 0.06, 0.07, 0.006), panel, metallic=0.7, rough=0.3)
        for i in range(6):
            s.box(f"{name} Knob {i}", parent, (x - size[0] / 2 + 0.12 + i * 0.07, y + 0.02, z - size[2] / 2 - 0.012), (0.03, 0.02, 0.03), BLACK,
                  rot=(90, 0, 0), shape="Cylinder")
        lamp = s.box(f"{name} Jewel", parent, (x + size[0] / 2 - 0.07, y + 0.02, z - size[2] / 2 - 0.01), (0.025, 0.025, 0.012), light_colour,
                     shape="Sphere", emissive=light_colour, emissive_intensity=10.0, shadows=False)
        return lamp

    # Guitar: a 4x12 and a head, a guitar on a stand.
    gx, gz = -2.5, 6.85
    s.prop("Guitar Cab", items, "Assets/Hideout/Models/GuitarFour.obj", (gx, 0, gz))
    jewel = head("Guitar Head", items, (gx, 0.92, gz), (0.74, 0.27, 0.26), GOLD, (1.0, 0.12, 0.08))
    glow_light(jewel, color=(1.0, 0.3, 0.15), intensity=1.2, range_=1.8)
    light(s, lights, "Guitar Corner", (gx + 0.5, 1.6, gz - 0.9), color=(1.0, 0.7, 0.45), intensity=2.5, range_=2.6)
    s.box("Head Logo", items, (gx, 1.0, gz - 0.135), (0.22, 0.04, 0.004), (0.9, 0.85, 0.7), metallic=0.6)
    guitar = journey(s.entity("Guitar", items, (-1.85, 0.43, 6.55), (0.0, 180.0, 78.0)), seat="guitar")
    guitar.add({"Type": "Model", "ModelPath": "Assets/Models/Instruments/Runtime/Guitar.obj"})
    s.prop("Guitar Stand", items, "Assets/Hideout/Models/Room14Stand.obj", (-1.89, 0, 6.55))
    # Bass: an 8x10 fridge and a head.
    bx, bz = 2.55, 6.95
    s.prop("Bass Cab", items, "Assets/Hideout/Models/BassEight.obj", (bx, 0, bz))
    jewel = head("Bass Head", items, (bx, 1.45, bz), (0.6, 0.24, 0.3), (0.75, 0.75, 0.78), (0.2, 0.5, 1.0))
    glow_light(jewel, color=(0.3, 0.55, 1.0), intensity=1.2, range_=1.8)
    light(s, lights, "Bass Corner", (bx - 0.5, 1.9, bz - 0.9), color=(0.8, 0.85, 1.0), intensity=2.5, range_=2.6)
    bass = journey(s.entity("Bass", items, (1.95, 0.365, 6.6), (0.0, 180.0, 98.0)), seat="bass")
    bass.add({"Type": "Model", "ModelPath": "Assets/Models/Instruments/Runtime/Bass.obj"})
    # The PA: tops on tripods at the riser's corners, angled at the room.
    for side in (-1, 1):
        base = (side * 1.7, 0.0, 4.95)
        for k in range(3):
            a = math.radians(120 * k + 30)
            rod(s, items, f"PA Leg {side} {k}", (base[0] + 0.35 * math.cos(a), 0.0, base[2] + 0.35 * math.sin(a)), (base[0], 0.6, base[2]), 0.02, BLACK)
        rod(s, items, f"PA Pole {side}", (base[0], 0.6, base[2]), (base[0], 1.55, base[2]), 0.035, BLACK, metallic=0.5)
        top = s.group(f"PA Top {side}", items, (base[0], 1.95, base[2]))
        top.components[0]["Rotation"] = [0.0, round(180.0 - side * 18.0, 3), 0.0]
        s.prop("Box", top, "Assets/Hideout/Models/RoadPA.obj", (0, 0, 0), yaw=180)
        led = s.box("Power LED", top, (0.17, -0.32, 0.222), (0.012, 0.012, 0.006), (0.1, 1.0, 0.2), shape="Sphere", emissive=(0.1, 1.0, 0.2),
                    emissive_intensity=10.0, shadows=False)
    # The mixer on a road case, right of the riser: the settings.
    mx, mz = 2.45, 5.0
    road_case(s, items, "Mixer Case", (mx, 0.0, mz), (0.75, 0.62, 0.6))
    desk = s.group("PA Mixer", stations, (mx, 0.66, mz))
    desk.components[0]["Rotation"] = [0.0, -90.0, 0.0]
    s.box("Mixer Body", desk, (0.0, 0.05, 0.0), (0.62, 0.1, 0.45), (0.16, 0.16, 0.18), rot=(-12, 0, 0), metallic=0.4, rough=0.4)
    for i in range(8):
        for j in range(4):
            s.box(f"Knob {i} {j}", desk, (-0.26 + i * 0.075, 0.143 - j * 0.014, 0.15 - j * 0.067), (0.024, 0.024, 0.024),
                  [(0.9, 0.2, 0.2), (0.9, 0.8, 0.2), (0.2, 0.6, 0.9), (0.85, 0.85, 0.85)][j], shape="Cylinder", rot=(-12, 0, 0))
        meter = s.box(f"Meter {i}", desk, (-0.26 + i * 0.075, 0.076, -0.13), (0.012, 0.004, 0.066), (0.2, 1.0, 0.3), emissive=(0.2, 1.0, 0.3),
                      rot=(-12, 0, 0), emissive_intensity=2.0, shadows=False)
        motion(meter, "Pulse", amount=0.9, speed=0.4, phase=((i % 4) + 0.5) / 4.0, music=True)
    # A gooseneck lamp on the desk, as on any live mixer.
    neck = (mx + 0.2, 0.8, mz + 0.15)
    head = (mx + 0.05, 1.08, mz - 0.02)
    rod(s, items, "Gooseneck", neck, head, 0.012, BLACK, metallic=0.6, shadows=False)
    s.box("Gooseneck Head", items, head, (0.05, 0.04, 0.08), BLACK, metallic=0.5)
    light(s, lights, "Gooseneck Light", (head[0], head[1] - 0.03, head[2]), kind="Spot", color=(1.0, 0.88, 0.7), intensity=6.0, range_=2.0,
          rot=look_rotation(head, (mx, 0.7, mz)), inner=30.0, outer=60.0)
    station(s, stations, "Mixer", "Mixer", (mx, 0.85, mz), (-0.75, 0.6, -1.35), 45, label="SETTINGS")
    # The vocal mic in front of the riser, its cable away across the floor.
    journey(s.prop("Vocal Mic", items, "Assets/Models/Instruments/Runtime/MicStand.obj", LEAD_MIC, yaw=LEAD_YAW), seat="vocals")
    s.prop("Cable Run", items, "Assets/Models/Venue/CableA.obj", (1.2, 0.0, 4.3), yaw=70.0)
    s.prop("Cable Coil", items, "Assets/Models/Venue/CableCoil.obj", (-1.25, 0.0, 4.6), yaw=15.0)
    wedge = s.group("Wedge", items, (-0.65, 0.0, 4.6))
    wedge.components[0]["Rotation"] = [0.0, 20.0, 0.0]
    s.box("Wedge Body", wedge, (0.0, 0.17, 0.0), (0.55, 0.34, 0.42), TOLEX, rot=(35, 0, 0), rough=0.7)
    s.box("Wedge Grille", wedge, (0.0, 0.2, 0.06), (0.48, 0.28, 0.01), (0.12, 0.12, 0.13), rot=(35, 0, 0), metallic=0.5)
    # The desk with the mixing desk on it, once there's one: along the right wall in the back
    # corner, under the trophies, facing the room.
    desk_slot = slot(s, items, "Mixing Desk", "Desk")
    kx, kz = 3.52, 6.72
    s.box("Desk Table", desk_slot, (kx, 0.72, kz), (0.6, 0.04, 1.1), (0.3, 0.22, 0.16), rough=0.7)
    for dx in (-0.5, 0.5):
        rod(s, desk_slot, f"Desk Leg {dx}", (kx, 0.0, kz + dx), (kx, 0.7, kz + dx), 0.03, BLACK)
    # The four-track from the garage, this time on its own table.
    s.prop("Desk", desk_slot, "Assets/Hideout/Models/Portastudio.obj", (kx, 0.74, kz + 0.1), yaw=90)
    s.prop("Desk Faders", desk_slot, "Assets/Hideout/Models/AudioInterface.obj", (kx - 0.1, 0.74, kz - 0.415), yaw=90)


def left_wall(s, geo, items, stations, lights):
    """Moving blankets, the gig board, the practice corner, the transom, the clock."""
    # Moving blankets nailed up: the front one always, the back one until there's foam there.
    for i, (z, texture) in enumerate(((0.9, "MovingBlanketBlue"), (5.4, "MovingBlanketGrey"))):
        parent = items if i == 0 else stand_in(s, items, "Blanket Until Foam", "Foam")
        textured(s.box(f"Blanket {i}", parent, (-H + 0.02, 1.35, z), (0.02, 1.9, 1.7), (1, 1, 1), rough=1.0, shadows=False), texture)
        for dz in (-0.75, 0.0, 0.75):
            s.box(f"Blanket Nail {i} {dz}", parent, (-H + 0.035, 2.27, z + dz), (0.015, 0.02, 0.02), STEEL, metallic=0.8, shadows=False)
    # The transom: frosted wire glass high on the wall. By day, white; by night, the car park's
    # sodium light.
    tz = 3.0
    s.box("Transom Frame", geo, (-H + 0.02, 2.45, tz), (0.05, 0.4, 1.9), (0.3, 0.32, 0.34), metallic=0.5)
    night = when(s.group("Night", lights), "Night")
    s.box("Transom Glass", night, (-H + 0.06, 2.45, tz), (0.01, 0.32, 1.8), (0.9, 0.55, 0.2), emissive=(1.0, 0.55, 0.18), emissive_intensity=1.6,
          rough=0.3, shadows=False)
    light(s, night, "Sodium Through The Transom", (-H + 0.25, 2.5, tz), kind="Spot", color=(1.0, 0.58, 0.22), intensity=14.0, range_=7.0,
          rot=look_rotation((-H + 0.25, 2.5, tz), (-0.8, 0.0, tz + 0.4)), inner=25.0, outer=45.0, volumetric=0.95)
    day = when(s.group("Day", lights), "Day")
    s.box("Transom Glass Day", day, (-H + 0.06, 2.45, tz), (0.01, 0.32, 1.8), (0.9, 0.95, 1.0), emissive=(0.9, 0.95, 1.0), emissive_intensity=3.0,
          rough=0.3, shadows=False)
    light(s, day, "Daylight Through The Transom", (-H + 0.25, 2.5, tz), kind="Spot", color=(0.92, 0.95, 1.0), intensity=26.0, range_=8.0,
          rot=look_rotation((-H + 0.25, 2.5, tz), (-0.5, 0.0, tz + 0.6)), inner=18.0, outer=34.0, shadows=True, volumetric=2.5)
    for k in range(6):
        s.box(f"Wire {k}", geo, (-H + 0.071, 2.45, tz - 0.75 + k * 0.3), (0.012, 0.32, 0.012), (0.2, 0.2, 0.2), shadows=False)
    # The gig board.
    gz = 3.35
    textured(s.slab("Gig Board", geo, -H, -H + 0.03, 1.12, 2.0, gz - 0.72, gz + 0.72, (1, 1, 1), rough=0.95), "Cork", (1.4, 0.9))
    s.slab("Board Frame", geo, -H, -H + 0.04, 2.0, 2.03, gz - 0.74, gz + 0.74, WOOD)
    station(s, stations, "Gig Board", "GigBoard", (-H + 0.05, 1.56, gz), (1.75, 0.0, -0.85), 45)
    journey(poster(s, items, "Bassist Wanted", "FlyerBassist", (-H + 0.034, 1.52, gz - 0.5), 0.27, 0.36, "+x", tilt=2.5),
            seat="bass", invert=True)
    poster(s, items, "Lawns", "FlyerLawns", (-H + 0.034, 1.50, gz + 0.52), 0.27, 0.36, "+x", tilt=-3.5)
    flyers = (("FlyerA", "FlyerBackyard", 1.62, -0.12, -3.0), ("FlyerB", "FlyerClub", 1.48, 0.15, 2.0), ("FlyerC", "FlyerFestival", 1.72, 0.08, -1.5))
    for slot_name, texture, y, dz, tilt in flyers:
        f = slot(s, items, f"Flyer {slot_name[-1]}", slot_name)
        poster(s, f, "Flyer", texture, (-H + 0.038, y, gz + dz), 0.27, 0.36, "+x", tilt=tilt)
        flyer_name(s, f, (-H + 0.038, y, gz + dz), "+x", tilt)
    for slot_name, y, dz, text in (("FlyerA", 1.62, -0.12, "GIG #1\n???"), ("FlyerB", 1.48, 0.15, "a REAL\ngig"), ("FlyerC", 1.72, 0.08, "FEST\n(lol)")):
        card = stand_in(s, items, f"{slot_name} Card", slot_name)
        s.box("Index Card", card, (-H + 0.036, y, gz + dz), (0.003, 0.11, 0.16), (0.97, 0.96, 0.9), rot=(-3, 0, 0), shadows=False)
        scrawl(s, card, "Card Text", (-H + 0.039, y, gz + dz), text, 0.034, INK, facing="+x", tilt=-3.0, font=MARKER)
    # The practice corner: a pad on a snare stand, a chair, a music stand with the rudiments.
    px, pz = -2.55, 1.9
    station(s, stations, "Practice Pad", "PracticePad", (px, 0.78, pz), (1.35, 0.6, -0.75), 40)
    rod(s, items, "Pad Stand", (px, 0.0, pz), (px, 0.7, pz), 0.025, CHROME, metallic=0.9)
    for k in range(3):
        a = math.radians(120 * k)
        rod(s, items, f"Pad Stand Leg {k}", (px + 0.25 * math.cos(a), 0.0, pz + 0.25 * math.sin(a)), (px, 0.25, pz), 0.018, CHROME, metallic=0.9)
    pad = slot(s, items, "Practice Pad", "PracticePad")
    s.box("Pad", pad, (px, 0.74, pz), (0.32, 0.035, 0.32), (0.12, 0.12, 0.12), shape="Cylinder", rough=0.9)
    s.box("Pad Rim", pad, (px, 0.725, pz), (0.34, 0.025, 0.34), (0.1, 0.25, 0.7), shape="Cylinder", rough=0.6)
    rod(s, pad, "Pad Stick L", (px - 0.15, 0.77, pz - 0.05), (px + 0.2, 0.77, pz - 0.15), 0.014, (0.86, 0.72, 0.46))
    stand = stand_in(s, items, "No Pad Yet", "PracticePad")
    s.box("Bare Stand Basket", stand, (px, 0.71, pz), (0.3, 0.02, 0.3), CHROME, shape="Cylinder", metallic=0.9)
    scrawl(s, stand, "Pad Note", (px, 0.725, pz), "PAD?", 0.08, PAINT_PEN, facing="up", spin=-90.0, font=MARKER)
    s.prop("Practice Stool", items, "Assets/Models/Venue/Stool.obj", (px + 0.45, 0.0, pz - 0.1), yaw=0.0, scale=0.8)
    ms = (px - 0.1, 0.0, pz + 0.55)
    rod(s, items, "Music Stand Pole", ms, (ms[0], 1.1, ms[2]), 0.015, BLACK, metallic=0.5)
    s.box("Music Stand Desk", items, (ms[0], 1.15, ms[2]), (0.5, 0.32, 0.01), BLACK, rot=(-20, 0, 0), metallic=0.4)
    poster(s, items, "Rudiments On The Stand", "PosterRudiments", (ms[0], 1.17, ms[2] - 0.015), 0.28, 0.42, "-z", tilt=0.0).components[0]["Rotation"] = [-20.0, 0.0, 0.0]
    # A stand light clipped to the top of the music stand, on the rudiments.
    lamp = (ms[0], 1.36, ms[2] - 0.08)
    rod(s, items, "Stand Light Neck", (ms[0], 1.31, ms[2] + 0.02), lamp, 0.008, BLACK, shadows=False)
    s.box("Stand Light Head", items, lamp, (0.1, 0.025, 0.04), BLACK, metallic=0.5)
    light(s, lights, "Stand Light", (lamp[0], lamp[1] - 0.02, lamp[2]), kind="Spot", color=(1.0, 0.86, 0.66), intensity=3.5, range_=1.8,
          rot=look_rotation(lamp, (ms[0], 1.0, ms[2] + 0.05)), inner=30.0, outer=55.0)
    light(s, lights, "Practice Corner", (px + 0.3, 1.9, pz - 0.3), color=(1.0, 0.8, 0.6), intensity=2.0, range_=2.8)
    met = slot(s, items, "Metronome", "Metronome")
    s.box("Metronome", met, (ms[0] + 0.32, 0.9, ms[2] - 0.05), (0.1, 0.18, 0.08), (0.45, 0.12, 0.08), rough=0.6)
    s.box("Metronome Shelf", met, (ms[0] + 0.32, 0.8, ms[2] - 0.05), (0.2, 0.02, 0.16), BLACK)
    rod(s, met, "Metronome Shelf Pole", (ms[0] + 0.32, 0.0, ms[2] - 0.05), (ms[0] + 0.32, 0.8, ms[2] - 0.05), 0.015, BLACK)
    arm = s.entity("Metronome Arm", met, (ms[0] + 0.32, 0.84, ms[2] - 0.09))
    motion(arm, "Sway", amount=25.0, speed=0.0, axis=(0, 0, 1), music=True)
    s.box("Arm", arm, (0.0, 0.08, 0.0), (0.006, 0.16, 0.006), CHROME, metallic=0.9, shadows=False)
    # The clock, a cheap office one.
    cz = 0.4
    s.box("Clock", items, (-H + 0.02, 2.25, cz), (0.3, 0.03, 0.3), OFFWHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    s.box("Clock Rim", items, (-H + 0.015, 2.25, cz), (0.33, 0.02, 0.33), BLACK, rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    for k in range(12):
        a = math.radians(k * 30)
        s.box(f"Clock Tick {k}", items, (-H + 0.036, 2.25 + 0.125 * math.cos(a), cz - 0.125 * math.sin(a)), (0.003, 0.02 if k % 3 == 0 else 0.01, 0.006),
              BLACK, rot=(-k * 30, 0, 0), shadows=False)
    clock_hands(s, items, (-H + 0.036, 2.25, cz), "+x", 0.14)
    # The floor lamp right in the corner, a red shade, behind the slot cabinet.
    fl = (-3.55, 0.0, 7.05)
    rod(s, items, "Floor Lamp Pole", fl, (fl[0], 1.55, fl[2]), 0.025, BRASS, metallic=0.8)
    s.box("Floor Lamp Base", items, (fl[0], 0.02, fl[2]), (0.3, 0.04, 0.3), BRASS, shape="Cylinder", metallic=0.8)
    shade = s.box("Floor Lamp Shade", items, (fl[0], 1.6, fl[2]), (0.42, 0.3, 0.42), (0.7, 0.08, 0.06), shape="Cylinder", rough=0.9,
                  emissive=(0.9, 0.18, 0.08), emissive_intensity=0.8)
    glow_light(shade, color=(1.0, 0.35, 0.18), intensity=4.0, range_=4.0)
    return (-H + .03, 1.206, gz)


def lounge(s, geo, items, stations, lights):
    """The right side: the couch with the whiteboard and the gear list over it (the lounge, BAND's),
    the road case table, then COLLECTION's wall: the fridge and the radio, the library's shelf, the
    trophies (the record bays are collection()'s)."""
    s.prop("Couch", items, "Assets/Venues/Backyard/Models/Sofa.obj", (3.4, 0.0, 1.45), yaw=90.0)
    textured(s.box("Lounge Rug", items, (2.3, 0.006, 1.45), (1.6, 0.01, 2.2), (1, 1, 1), rough=1.0, shadows=False), "RugBlue")
    s.box("Couch Tape", items, (3.05, 0.47, 1.1), (0.05, 0.004, 0.32), (0.55, 0.55, 0.55), rot=(0, 20, 0), metallic=0.4, rough=0.4)
    # The cat came too. It has opinions about the band next door.
    # On the rug by the bassist's feet, now the singer has its end of the couch.
    cat(s, items, (2.45, 0.01, 0.7), yaw=200.0)
    # The road case coffee table: sampler, hand percussion, the lava lamp once it's earned.
    tx, tz = 2.25, 1.45
    road_case(s, items, "Coffee Case", (tx, 0.0, tz), (0.9, 0.44, 0.5), yaw=90.0)
    # The laptop: on its own road case left of the riser (PLAY's side; the case is menu_parts()'s),
    # its screen to the doorway. Its tag sits over the screen.
    lx, lz = LAPTOP
    top = LAPTOP_CASE[1] + 0.01
    s.prop("Laptop Base", stations, "Assets/Hideout/Models/LaptopDeck.obj", (lx, top + 0.01, lz - 0.12))
    laptop_page(textured(s.box("Laptop Screen", stations, (lx, top + 0.128, lz + 0.013), (0.34, 0.22, 0.012), (1, 1, 1), rot=(12, 0, 0), rough=0.2,
                   shadows=False), "LaptopScreen", emissive=True, emissive_intensity=1.1))
    station(s, stations, "Laptop", "Laptop", (lx, top + 0.13, lz), (-0.2, 0.45, -0.8), 40, label_at=(lx, top + 0.42, lz))
    # Fairy lights along the wall over the couch, warm white.
    prev = None
    for i in range(18):
        t = i / 17
        p = (H - 0.05, 2.55 - 0.18 * (1.0 - (2.0 * t - 1.0) ** 2), 0.3 + 2.4 * t)
        bulb = s.box(f"Fairy Light {i}", lights, p, (0.03, 0.03, 0.03), (1.0, 0.85, 0.6), shape="Sphere", emissive=(1.0, 0.8, 0.5),
                     emissive_intensity=9.0, shadows=False)
        if i % 4 == 2:
            glow_light(bulb, color=(1.0, 0.78, 0.5), intensity=1.4, range_=2.4)
        else:
            motion(bulb, "Pulse", amount=0.5, speed=0.07 + 0.013 * (i % 5), phase=(i * 0.37) % 1.0)
        if prev:
            rod(s, lights, f"Fairy Wire {i}", prev, p, 0.004, (0.1, 0.1, 0.1), shadows=False)
        prev = p
    s.prop("Beat Sampler", items, "Assets/Hideout/Models/BeatSampler.obj", (tx - 0.06, 0.44, tz + 0.26), yaw=5)
    s.prop("Gaffer Roll", items, "Assets/Hideout/Models/GafferRoll.obj", (tx + 0.15, 0.44, tz + 0.30))
    s.prop("Egg Shaker", items, "Assets/Hideout/Models/EggShaker.obj", (tx + 0.16, 0.44, tz - 0.33), yaw=25)
    s.prop("Drum Key", items, "Assets/Hideout/Models/DrumKey.obj", (tx + 0.08, 0.44, tz - 0.34), yaw=-12)
    lava_lamp(s, items, (tx - 0.15, 0.44, tz - 0.37))
    # The fridge by the door with the radio on top (a big chrome boombox now).
    fx, fz = 3.5, 2.85
    s.prop("Fridge", items, "Assets/Hideout/Models/MiniFridge.obj", (fx, 0, fz), yaw=180, scale=1.075)
    for i, colour in enumerate(((0.9, 0.2, 0.2), (0.2, 0.6, 0.9), (0.95, 0.8, 0.1), (0.1, 0.1, 0.1))):
        s.box(f"Sticker {i}", items, (fx - 0.271, 0.3 + i * 0.13, fz - 0.05 + 0.1 * (i % 2)), (0.004, 0.08, 0.1), colour, rot=(i * 13 - 20, 0, 0), shadows=False)
    radio = slot(s, items, "Radio", "Radio")
    rx, ry, rz = fx, 1.05, fz
    s.prop("Boombox", radio, "Assets/Hideout/Models/ChromeRadio.obj", (rx, ry, rz), scale=1.1)
    rod(s, radio, "Boombox Handle", (rx, ry + 0.19, rz - 0.25), (rx, ry + 0.19, rz + 0.25), 0.022, CHROME, metallic=0.9)
    boombox_display(s, radio, (rx - 0.122, ry + 0.1, rz), "-x", width=0.26)
    for i, z in enumerate((rz - 0.22, rz + 0.22)):
        cone = s.entity(f"Speaker {i}", radio, (rx - 0.122, ry - 0.02, z))
        motion(cone, "Bob", amount=0.012, speed=2.0, axis=(-1, 0, 0), music=True)
        s.box("Cone", cone, (0.0, 0.0, 0.0), (0.2, 0.012, 0.2), (0.06, 0.06, 0.06), rot=(0, 0, 90), shape="Cylinder", rough=0.7)
        s.box("Dust Cap", cone, (-0.008, 0.0, 0.0), (0.07, 0.012, 0.07), CHROME, rot=(0, 0, 90), shape="Cylinder", metallic=0.9)
    # The big boombox: real bass, most of the top, the cones apart, a touch of its box left.
    speaker(station(s, stations, "Radio", "Radio", (rx, ry, rz), (-1.25, 0.4, -0.3), 40),
            low_cut=70.0, high_cut=13000.0, honk=1.5, honk_at=1000.0, width=0.7, drive=0.04)
    # The whiteboard over the couch: the week, with the band's nights in it; the gear list magneted
    # to its corner by the radio.
    wz = WZ
    textured(s.box("Whiteboard", items, (H - 0.025, 1.55 + WY, wz), (0.03, 1.0, 1.6), (1, 1, 1), rough=0.25, metallic=0.05), "Whiteboard")
    s.box("Marker Tray", items, (H - 0.06, 1.03 + WY, wz), (0.06, 0.03, 1.2), (0.6, 0.6, 0.62), metallic=0.5)
    for i, colour in enumerate(((0.1, 0.2, 0.7), (0.75, 0.1, 0.1), (0.1, 0.1, 0.1))):
        s.box(f"Marker {i}", items, (H - 0.07, 1.055 + WY, wz - 0.3 + i * 0.16), (0.02, 0.02, 0.13), colour, rot=(90, 0, 0), shape="Cylinder")
    nights = {0: None, 1: "grindcore guys (LOUD)", 2: "jazz trio - quiet pls", 3: None, 4: "ROOM CHECK", 5: "cover band", 6: "open"}
    for day in range(7):
        # On the day's line (the picture's rows, 72 px apart from 132 of 640), right of the days.
        y = 1.55 + WY + 0.5 - (128 + day * 72) / 640 * 1.0
        p = (H - 0.042, y, wz + 0.8 - 190 / 1024 * 1.6)
        e = scrawl(s, items, f"Booking {day}", p, nights[day] or "", 0.068, (0.04, 0.08, 0.4) if nights[day] else (0.7, 0.04, 0.06),
                   facing="-x", align="Left", anchor="Bottom", font=MARKER, tilt=-1.0)
        if nights[day] is None:
            readout(e, "BandName", max_letters=22)
    scrawl(s, items, "Rent Due", (H - 0.042, 1.17 + WY, wz - 0.4), "RENT DUE 1st!!", 0.05, (0.75, 0.08, 0.1), facing="-x", font=MARKER, tilt=4.0)
    page = s.group("Wishlist", items, (H - 0.045, 1.62 + WY, wz + 0.97))
    page.components[0]["Rotation"] = [0.0, 90.0, 0.0]
    textured(s.box("Wishlist Page", page, (0.0, 0.0, 0.0), (0.27, 0.35, 0.003), (1, 1, 1), rot=(0, 0, 3.0), rough=0.9, shadows=False),
             "NotebookRehearsal", emissive=True, emissive_intensity=0.25)
    s.box("Wishlist Magnet", page, (0.0, 0.16, -0.004), (0.04, 0.04, 0.012), (0.85, 0.2, 0.2), shape="Cylinder", rot=(90, 0, 0))
    wishes = ("neon-sign", "signed-snare-head", "spare-cymbal", "vinyl-shelf", "lava-lamp", "fc-plaque", "teacher-certificate", "mixing-desk", "gold-record")
    for i, item in enumerate(wishes):
        readout(scrawl(s, page, f"Wish {i}", (-0.098, 0.104 - i * 0.0202, -0.003), "", 0.017, INK, align="Left", anchor="Bottom", tilt=3.0), "Wishlist",
                item=item)
    # Its tag just over the page.
    station(s, stations, "Wishlist", "Wishlist", (H - 0.05, 1.62 + WY, wz + 0.97), (-1.5, 0.0, -0.75), 44,
            label_at=(H - 0.06, 1.62 + WY + 0.36, wz + 0.97))
    # The trophies, back right over the bass rig's shoulder.
    tz = 5.9
    station(s, stations, "Trophy Wall", "TrophyWall", (H - 0.05, 1.8, tz), (-1.9, -0.15, -0.6), 52)
    poster(s, items, "Certificate", "Certificate", (H - 0.012, 1.5, tz + 0.3), 0.5, 0.375, "-x", tilt=-1.0)
    poster(s, items, "Poster Kick Drum Kids", "PosterKickDrumKids", (H - 0.012, 2.2, tz - 0.45), 0.4, 0.6, "-x", tilt=2.0)
    band = slot(s, items, "Band Poster", "PosterA")
    poster(s, band, "Poster", "PosterGhostNotes", (H - 0.012, 1.55, tz - 0.4), 0.4, 0.6, "-x", tilt=-2.0)
    for slot_name, z in (("PlaqueA", tz + 0.75), ("PlaqueB", tz + 1.05)):
        p = slot(s, items, slot_name, slot_name)
        s.box("Plaque", p, (H - 0.03, 1.95, z), (0.03, 0.3, 0.24), WOOD, rough=0.6)
        s.box("Plate", p, (H - 0.05, 1.95, z), (0.01, 0.16, 0.16), GOLD, metallic=0.9, rough=0.25)
    rec = slot(s, items, "Gold Record", "GoldRecord")
    s.box("Frame", rec, (H - 0.03, 2.15, tz + 0.3), (0.03, 0.4, 0.34), BLACK, rough=0.5)
    s.box("Record", rec, (H - 0.05, 2.17, tz + 0.3), (0.26, 0.01, 0.26), GOLD, rot=(0, 0, 90), shape="Cylinder", metallic=1.0, rough=0.15)
    head = slot(s, items, "Signed Snare Head", "WallLeft")
    s.box("Signed Head", head, (H - 0.03, 1.2, tz + 0.85), (0.33, 0.01, 0.33), WHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.6)
    scrawl(s, head, "Signature", (H - 0.04, 1.2, tz + 0.85), "rock on!\n- T.", 0.04, (0.1, 0.1, 0.12), facing="-x", font=MARKER, tilt=12.0)
    shelf = slot(s, items, "Vinyl Shelf", "Shelf")
    # Under the trophies, past the record bays.
    s.slab("Vinyl Shelf", shelf, H - 0.32, H, 0.0, 0.62, 5.5, 6.05, WOOD, rough=0.8)
    for i in range(8):
        menu_only(s.box(f"Sleeve {i}", shelf, (H - 0.16, 0.45, 5.55 + i * 0.06), (0.26, 0.3, 0.02),
                        [(0.8, 0.2, 0.2), (0.2, 0.5, 0.8), (0.9, 0.8, 0.2), (0.1, 0.1, 0.1)][i % 4], rough=0.7))
    # The song library's records stand on it; a milk crate of them until it's in.
    later(s, lambda: records(s, shelf, "Library Shelf", (H - 0.16, 0.62, 5.775), slots=15))
    later(s, lambda: record_crate(s, items, "Records In A Crate", "Shelf", (1.25, 3.5), "CrateBlue"))
    tally(s, items, (H - 0.012, 1.1, tz + 0.15), "-x")
    # What's still to come, in paint pen on the black wall.
    for slot_name, centre, size, text in (("GoldRecord", (H - 0.012, 2.15, tz + 0.3), (0.34, 0.4), "GOLD\nRECORD"),
                                          ("PlaqueA", (H - 0.012, 1.95, tz + 0.75), (0.24, 0.3), "FC"),
                                          ("PlaqueB", (H - 0.012, 1.95, tz + 1.05), (0.24, 0.3), "cert."),
                                          ("PosterA", (H - 0.012, 1.55, tz - 0.4), (0.4, 0.6), "OUR\nPOSTER")):
        p = stand_in(s, items, f"{slot_name} Goes Here", slot_name)
        tape_outline(s, p, f"{slot_name} Outline", centre, size[0], size[1], facing="-x", colour=PAINT_PEN, tape=0.01)
        scrawl(s, p, f"{slot_name} Note", (centre[0] - 0.003, centre[1], centre[2]), text, 0.06, PAINT_PEN, facing="-x", font=MARKER, tilt=-3.0)


def neon(s, items):
    """The neon sign over the bass rig, once earned: LOUD in pink, buzzing on the beat."""
    # Outboard of the PA and just proud of the foam on the back wall.
    x, y = 3.15, 2.12
    sign = slot(s, items, "Neon Sign", "Neon", view=(-0.75, 0.0, -1.65))
    s.box("Neon Backing", sign, (x, y, D - 0.09), (1.1, 0.4, 0.02), (0.04, 0.03, 0.05), rough=0.3)
    scrawl(s, sign, "Neon Word", (x, y + 0.01, D - 0.105), "LOUD", 0.3, (1.0, 0.35, 0.85), facing="-z", font=MARKER, lit=False)
    glow = light(s, sign, "Neon Glow", (x, y - 0.07, D - 0.45), color=(1.0, 0.25, 0.7), intensity=3.5, range_=3.5)
    motion(glow, "Pulse", amount=0.3, speed=0.2, music=True)
    no = stand_in(s, items, "Neon Goes Here", "Neon")
    tape_outline(s, no, "Neon Outline", (x, y, D - 0.078), 1.1, 0.4, facing="-z", colour=PAINT_PEN, tape=0.01)
    scrawl(s, no, "Neon Note", (x, y, D - 0.083), "NEON HERE", 0.09, PAINT_PEN, facing="-z", font=MARKER, tilt=2.0)


def overhead(s, geo, items, lights):
    """The ceiling's fluorescent panels (one going), and a fill so the near things read."""
    for i, (x, z, flicker) in enumerate(((-1.8, 2.0, False), (1.8, 2.2, True), (0.0, 4.4, False))):
        s.box(f"Troffer {i}", geo, (x, TOP - 0.01, z), (0.62, 0.03, 1.22), (0.85, 0.85, 0.83), rough=0.5)
        colour = ((0.78, 0.9, 1.0), (1.0, 0.65, 0.38), (0.34, 0.72, 1.0))[i]
        panel = s.box(f"Troffer Panel {i}", lights, (x, TOP - 0.028, z), (0.56, 0.006, 1.16), colour,
                      emissive=colour, emissive_intensity=0.68, shadows=False)
        glow_light(panel, color=colour, intensity=5.2, range_=6.0, volumetric=0.12)
        if flicker:
            motion(panel, "Flicker", amount=0.38, speed=0.6)
    light(s, geo, "Fill", (0.3, 1.7, 1.4), color=(0.62, 0.76, 1.0), intensity=6.0, range_=6.0)
    # Warm key on the drummer, with a cooler wash over the banner.
    for x in (-1.2, 1.2):
        at = (x, BRIDGE[1] - 0.065, BRIDGE[2])
        aim = (0, 0.95, 6.2) if x < 0 else (-0.1, 1.9, D)
        pitch, yaw, _ = look_rotation(at, aim)
        s.box(f"Clamp Light {x}", items, at, (0.12, 0.16, 0.12), BLACK, rot=(pitch + 90, yaw, 0), shape="Cylinder", metallic=0.6, rough=0.4)
        colour = (1.0, 0.76, 0.49) if x < 0 else (0.55, 0.78, 1.0)
        light(s, lights, f"Clamp Light Beam {x}", (x, at[1] - 0.07, at[2] + 0.09), kind="Spot", color=colour, intensity=20.0, range_=6.0,
              rot=(pitch, yaw, 0), inner=19.0, outer=36.0, shadows=x < 0, volumetric=0.65)
    dust(s, lights, "Dust", (0.0, 1.4, 4.6), (3.6, 2.4, 3.0), count=240, rate=30.0)


def moving_in(s, items):
    """The first visit: the gear just carried up from the van, still in its cases."""
    boxes = when(s.group("Moving In", items), "MovingIn")
    road_case(s, boxes, "Case 1", (-1.6, 0.0, 0.5), (0.8, 0.7, 0.6), yaw=12.0)
    road_case(s, boxes, "Case 2", (-1.55, 0.7, 0.5), (0.7, 0.4, 0.5), yaw=-8.0)
    textured(s.box("Box Drums", boxes, (1.2, 0.24, 0.3), (0.6, 0.48, 0.48), (1, 1, 1), rot=(0, 20, 0), rough=0.9), "BoxDrums")
    textured(s.box("Box Fragile", boxes, (1.15, 0.68, 0.32), (0.5, 0.4, 0.42), (1, 1, 1), rot=(0, -10, 0), rough=0.9), "BoxFragile")
    s.prop("Cable Coil 2", boxes, "Assets/Models/Venue/CableCoil.obj", (0.2, 0.0, 0.9), yaw=40.0)


def walls_dressed(s, items):
    """Posters and stickers from the room's other tenants."""
    poster(s, items, "Poster Death Squad", "PosterDeathSquad", (-H + 0.081, 1.7, 4.55), 0.46, 0.69, "+x", tilt=-2.0)
    poster(s, items, "Poster Metronomes", "PosterMetronomes", (-0.9, 1.8, -1.59), 0.4, 0.6, "+z", tilt=1.5)
    poster(s, items, "Poster Magazine", "PosterMagazine", (H - 0.012, 1.7, 2.75), 0.3, 0.41, "-x", tilt=-3.0)
    rnd = random.Random(1414)
    for i in range(14):
        colour = rnd.choice(((0.9, 0.2, 0.2), (0.95, 0.85, 0.1), (0.2, 0.6, 0.95), (0.95, 0.95, 0.9), (0.1, 0.8, 0.4)))
        x = rnd.uniform(-3.4, 3.4)
        y = rnd.uniform(0.6, 1.2)
        if abs(x) < 1.7:
            continue
        s.box(f"Sticker {i}", items, (x, y, D - 0.078), (rnd.uniform(0.08, 0.16), rnd.uniform(0.05, 0.1), 0.003), colour,
              rot=(0, 0, rnd.uniform(-20, 20)), shadows=False)
    scrawl(s, items, "Graffiti", (-H + 0.013, 0.7, 2.6), "ROOM 14 RULES", 0.09, PAINT_PEN, facing="+x", font=MARKER, tilt=6.0)
    scrawl(s, items, "Graffiti 2", (H - 0.013, 2.5, 4.3), "tune ur drums", 0.06, (0.85, 0.2, 0.25), facing="-x", font=MARKER, tilt=-4.0)


def band(s, items):
    """Where the band hangs out once it's hired (HideoutMember): the bassist, the guitarist and the
    singer (on their phone) along the couch, the lounge, BAND's part of the room; the keys player
    perched on the riser's edge, inside BAND's view between the couch and the banner."""
    drummer_head = (0.0, 1.35, 6.25)
    pos, yaw = couch_seat((3.4, 0.0, 1.45), 90.0, -0.5, back=0.02)
    member(s, items, "bass", pos, yaw, "Lounge", seat_height=0.68, look_at=drummer_head)
    pos, yaw = couch_seat((3.4, 0.0, 1.45), 90.0, 0.05, back=0.02)
    member(s, items, "guitar", pos, yaw, "Lounge", seat_height=0.68, phone=True, look_at=drummer_head)
    pos, yaw = couch_seat((3.4, 0.0, 1.45), 90.0, 0.6, back=0.02)
    member(s, items, "vocals", pos, yaw, "Lounge", seat_height=0.68, phone=True, look_at=drummer_head)
    member(s, items, "keys", (1.3, 0.0, 5.3), 200.0, "Perch", seat_height=0.29, look_at=drummer_head)


INTO = -1.0                 # into the room from the bays' wall (the right wall, COLLECTION's)
BAY_FRONT = H - 0.5         # the steel bays' front edge
BAY_MID = BAY_FRONT - 0.2 * INTO   # the middle of their shelves' depth
BAY_WIDE = 0.7
BAY_SHELVES = (0.1, 0.6, 0.95, 1.3)
FRAME_SILVER = (0.74, 0.75, 0.78)   # cheap silver-effect plastic: reads on the black block
BAY_Z = (3.55, 4.27, 4.99)  # the three bays' middles, front to back: past the fridge, short of the library's shelf


def bay_lamp(s, parent, name, z):
    """A clamp light gripping a bay's top shelf, its neck out over the room, aimed back down the
    shelves so the spines read on the black wall."""
    grip = (BAY_FRONT + INTO * 0.01, BAY_SHELVES[-1] - 0.02, z)
    head = (BAY_FRONT + INTO * 0.32, BAY_SHELVES[-1] + 0.38, z)
    s.box(f"{name} Clamp", parent, grip, (0.04, 0.06, 0.05), (0.15, 0.15, 0.16), metallic=0.5, rough=0.5)
    rod(s, parent, f"{name} Neck", grip, head, 0.01, BLACK, metallic=0.5, shadows=False)
    aim = (BAY_MID, 0.55, z)
    pitch, yaw, _ = look_rotation(head, aim)
    s.box(f"{name} Shade", parent, head, (0.13, 0.12, 0.13), (0.62, 0.63, 0.66), rot=(pitch + 90.0, yaw, 0.0), shape="Cylinder", metallic=0.7,
          rough=0.35)
    light(s, parent, f"{name} Light", head, kind="Spot", color=(1.0, 0.88, 0.7), intensity=7.0, range_=3.0,
          rot=look_rotation(head, aim), inner=40.0, outer=75.0)


def cable_box(s, parent, name, centre, label):
    """A cardboard box of leads on a bay's bottom shelf, its contents in marker on the end."""
    s.box(name, parent, (centre[0], centre[1] + 0.13, centre[2]), (0.3, 0.26, 0.34), CARDBOARD, rough=0.95)
    scrawl(s, parent, f"{name} Label", (centre[0] + INTO * 0.152, centre[1] + 0.15, centre[2]), label, 0.05, (0.08, 0.08, 0.1), facing="-x",
           font=MARKER, tilt=-4.0)


def room_space(s, marker, base):
    """An entity under a display marker at base that puts its children back in room space, so a
    unit's furniture can be placed in room coordinates and still come and go with the unit."""
    return s.entity("Room Space", marker, (-base[0], -base[1], -base[2]))


def collection(s, items):
    """The player's own records (Tools/Hideout/records_dress.py): a run of three boltless steel
    bays against the right wall past the fridge (COLLECTION's wall), one bought at each stage, each
    under the marker of the first unit it holds so it appears with that unit (the old shoebox and
    milk crate moved onto the first); the seven most played in cheap silver frames over them, in
    two rows."""
    shows = s.group("Collection", items)
    z_a, z_b, z_c = BAY_Z
    # The first bay: the tapes and records carried over from the basement.
    at = (BAY_MID + INTO * 0.03, BAY_SHELVES[3], z_a + 0.2)
    first = room_space(s, tape_pile(s, shows, "Tape Pile", at), at)
    steel_bay(s, first, "First Bay", (BAY_FRONT, 0.0, z_a), BAY_WIDE, facing="-x", shelves=BAY_SHELVES, depth=0.4, top=BAY_SHELVES[-1] + 0.02)
    bay_lamp(s, first, "First Bay Lamp", z_a)
    shoebox(s, shows, "Shoebox Of Tapes", (BAY_MID, BAY_SHELVES[2], z_a - 0.08), yaw=90.0)
    record_face_out(s, shows, "Records Leant", (BAY_MID, BAY_SHELVES[1], z_a - 0.12), "-x", "vinyl-lean", 5)
    record_milk_crate(s, shows, "Crate On The Shelf", (BAY_MID, z_a - 0.15), "vinyl-crate", capacity=15, model="CrateRed", yaw=90.0,
                      floor=BAY_SHELVES[0])
    # The second: the tape crate's and the record cabinet's worth.
    at = (BAY_MID, BAY_SHELVES[2], z_b)
    second = room_space(s, tape_run(s, shows, "Tapes Second Bay", at, "-x", "tape-crate", 20), at)
    steel_bay(s, second, "Second Bay", (BAY_FRONT, 0.0, z_b), BAY_WIDE, facing="-x", shelves=BAY_SHELVES, depth=0.4, top=BAY_SHELVES[-1] + 0.02)
    bay_lamp(s, second, "Second Bay Lamp", z_b)
    cable_box(s, second, "Cable Box", (BAY_MID, BAY_SHELVES[0], z_b), "XLR\n+ 1/4")
    record_row(s, shows, "Records Second Bay", (BAY_MID, BAY_SHELVES[1], z_b), (0.0, 0.0, -1.0), "vinyl-cabinet", 20, spacing=0.015)
    # The third: the rack and the shelves, full height.
    at = (BAY_MID, BAY_SHELVES[3], z_c)
    third = room_space(s, tape_run(s, shows, "Tapes Third Bay Top", at, "-x", "tape-rack", 20), at)
    steel_bay(s, third, "Third Bay", (BAY_FRONT, 0.0, z_c), BAY_WIDE, facing="-x", shelves=BAY_SHELVES, depth=0.4, top=BAY_SHELVES[-1] + 0.02)
    bay_lamp(s, third, "Third Bay Lamp", z_c)
    tape_run(s, shows, "Tapes Third Bay", (BAY_MID, BAY_SHELVES[2], z_c), "-x", "tape-rack", 20)
    record_row(s, shows, "Records Third Bay", (BAY_MID, BAY_SHELVES[1], z_c), (0.0, 0.0, -1.0), "vinyl-shelves", 20, spacing=0.015)
    record_row(s, shows, "Records Third Bay Low", (BAY_MID, BAY_SHELVES[0], z_c), (0.0, 0.0, -1.0), "vinyl-shelves", 20, spacing=0.015)
    # Most played: over the bays, four and three.
    framed_wall(s, shows, "Most Played", (H, 2.0, z_b), "-x", count=7, columns=4, frame=FRAME_SILVER, spacing=0.37)


def menu_parts(s, items, stations, marks):
    """The front-end menu's parts of the room (Docs/Hideout-and-Progression.md -> The rehearsal
    space): PLAY the left wall and the kit (the gig board, the practice pad, the laptop on its road
    case left of the riser), COLLECTION the right wall past the lounge (the radio on the fridge, the
    record bays, the library's shelf, the trophies), ARCADE the back-left corner (the slot cabinet
    and a mic stand beside it for VOCAL TEST), BAND the lounge (the couch, the whiteboard with the
    wishlist over it) with the banner on the back wall, SETTINGS the mixer by the riser. Each has
    its view (HideoutZone): the eye a step from the overview's, so moving between them reads as a
    head turn, and the category's props right of the menu's list."""
    # The laptop's road case (the laptop itself is lounge()'s, placed on it).
    road_case(s, items, "Laptop Case", (LAPTOP[0], 0.0, LAPTOP[1]), LAPTOP_CASE)
    # The mic stand the singer tries out the vocal test on, its mic toward the room.
    s.prop("Vocal Test Mic", items, "Assets/Models/Instruments/Runtime/MicStand.obj", MIC, yaw=MIC_YAW)
    a = math.radians(MIC_YAW)
    mic = (round(MIC[0] - 0.16 * math.sin(a), 3), 1.54, round(MIC[2] - 0.16 * math.cos(a), 3))
    station(s, stations, "Vocal Test", "VocalTest", mic, (0.6, 0.1, -1.4), 40, label_at=(mic[0], 1.85, mic[2]))
    # The band: the lounge (picked, the band panel opens over the overview); its name: the banner.
    station(s, stations, "The Band", "Band", (2.9, 1.1, 1.5), (-1.7, 0.45, -1.5), 50, label_at=(2.95, 1.55, 1.6))
    station(s, stations, "Band Name", "BandName", (0.0, 1.95, D - 0.03), (0.2, -0.2, -2.8), 45, label_at=(0.95, 2.25, D - 0.03))
    # The views, one per category (FrontEnd.json's zones). The overview's eye is (0.0, 1.65, -1.25).
    zone(s, marks, "play", (0.0, 1.65, -1.25), (-3.96, 0.66, 3.15), 68.0)
    zone(s, marks, "collection", (-0.4, 1.7, -1.25), (1.98, 1.12, 4.23), 40.0)
    zone(s, marks, "arcade", (0.4, 2.0, -1.25), (-3.28, 1.47, 3.46), 40.0)
    zone(s, marks, "band", (0.4, 1.7, -1.25), (0.5, 1.49, 4.75), 70.0)
    zone(s, marks, "settings", (0.0, 1.65, -1.25), (0.77, 0.76, 4.63), 40.0)


def keys_corner(s, parent):
    """The projectionist offered one power bar. With no hire the empty sockets stay in view."""
    models = "Assets/Hideout/Models/"
    strip = journey(s.entity("Spare outlet", parent, (1.78, 0, 3.76), (0, -14, 0)), story="s09-drive-in")
    s.prop("Power from the booth", strip, models + "DriveInStrip.obj", (0, 0, 0))
    s.box("Rocker", strip, (0.149, 0.044, 0), (0.028, 0.004, 0.023), RED,
          emissive=(1.0, 0.08, 0.02), emissive_intensity=3.0, shadows=False)
    plug = journey(s.group("Patch in keys", strip), seat="keys")
    s.box("Wall wart", plug, (-0.13, 0.064, 0), (0.086, 0.055, 0.063), BLACK)
    rod(s, plug, "Power lead", (-0.13, 0.057, -0.02), (0.45, 0.008, -0.55), 0.008, BLACK)
    corner = s.entity("Keys corner", parent, (2.45, 0, 3.25), (0, 40, 0))
    dee = journey(s.group("Dee's rig", corner), seat="keys", candidate="dee")
    s.prop("Sampler case", dee, models + "TourRoadCase.obj", (0, 0, 0))
    s.prop("Two octaves", dee, models + "MiniKeys.obj", (0, 0.62, -0.08))
    s.prop("Blue gooseneck", dee, models + "DeeLamp.obj", (0, 0.62, -0.08))
    s.box("Blue lens", dee, (-0.115, 0.923, -0.096), (0.073, 0.008, 0.073), (0.2, 0.5, 1.0),
          shape="Cylinder", emissive=(0.15, 0.45, 1.0), emissive_intensity=3.0, shadows=False)
    light(s, dee, "Dee's blue lamp", (-0.115, 0.904, -0.096), color=(0.09, 0.4, 1.0), intensity=0.55, range_=1.8)
    s.prop("Drum loops", dee, models + "DemoTapes.obj", (0.31, 0.62, 0.11), yaw=11)
    otto = journey(s.group("Otto's rig", corner), seat="keys", candidate="otto")
    s.prop("Organ and bench", otto, models + "TonewheelOrgan.obj", (0, 0, 0))
    s.prop("Old scarf", otto, models + "OttoScarf.obj", (0, 0, 0))


def room_14(s, parent):
    """An hourly rental. Other bands use the room too, so every piece of kit has its mark."""
    room = s.group("Room 14", parent)
    models = "Assets/Hideout/Models/"
    s.prop("Flown bridge", room, models + "Room14Bridge.obj", BRIDGE)
    s.prop("Patch snake", room, models + "Room14Loom.obj", (1.14, 0, 4.53))
    s.prop("Bass stand", room, models + "Room14Stand.obj", (1.98, 0, 6.6))
    # Identify the singer's mic among the shared ones by the wrap just behind the basket.
    mic = s.entity("Lead vocal wrap", room, LEAD_MIC, (0, LEAD_YAW, 0))
    for singer, colour in (("kit", (0.92, 0.044, 0.02)), ("sol", (1.0, 0.55, 0.064))):
        journey(rod(s, mic, "Tape " + singer, (0, 1.509, -0.061), (0, 1.523, -0.102), 0.043, colour),
                seat="vocals", candidate=singer)
    # The runner stops before the signal cables and the hire rigs. The gaffer crosses mark the
    # PA and singer's positions.
    textured(s.box("Runner", room, (0.12, 0.003, 1.48), (1.61, 0.006, 3.22), WHITE, shadows=False), "Room14Runner")
    for x, z, colour in ((-1.7, 4.95, GOLD), (1.7, 4.95, GOLD), (0.74, 4.35, OFFWHITE), (2.45, 3.25, OFFWHITE)):
        for yaw in (17, 107):
            s.box(f"Spike {x} {yaw}", room, (x, 0.0015, z), (0.22, 0.002, 0.032), colour, rot=(0, yaw, 0), shadows=False)
    # A simple eggcrate baffle on the fluorescents. Keep the near openings dark for contrast.
    for i, (x, z) in enumerate(((-1.8, 2.0), (1.8, 2.2), (0.0, 4.4))):
        for k in range(-2, 3):
            s.box(f"Troffer louvre {i}.{k}", room, (x, TOP - 0.05, z + 0.195 * k), (0.56, 0.036, 0.012),
                  STEEL, metallic=0.55, rough=0.4, shadows=False)
        s.box(f"Troffer spine {i}", room, (x, TOP - 0.05, z), (0.016, 0.036, 1.16), STEEL, metallic=0.55, shadows=False)
    # The door number repeated on the riser. Light the right wall even with the bays empty.
    scrawl(s, room, "Stage number", (0, 0.1, 5.126), "14", 0.145, PAINT_PEN, font="Assets/Fonts/Inter-Bold.ttf")
    for x in (-1.12, 1.12):
        rod(s, room, f"Guard {x}", (x, 0.181, 5.12), (x, 0.019, 5.12), 0.019, STEEL, metallic=0.7)
    light(s, room, "Lounge pool", (2.15, 1.82, 2.58), color=(1.0, 0.55, 0.23), intensity=4.5, range_=3.8)
    light(s, room, "Steel bays", (2.73, 2.12, 4.88), color=(0.32, 0.68, 1.0), intensity=6.8, range_=4.8)
    light(s, room, "Booking board", (-2.77, 2.14, 3.68), color=(1.0, 0.68, 0.44), intensity=3.2, range_=3.0)
    # Spill from the bridge onto the stage lip, controls and floor. Stand clear of the
    # speaker cabinets so the front fills the shot even when there are no band members.
    light(s, room, "Stage apron", (0.38, 1.86, 3.76), color=(0.79, 0.82, 1.0), intensity=8.0, range_=5.8)
    light(s, room, "Rack spill", (-2.46, 1.04, 3.02), color=(0.4, 0.74, 1.0), intensity=2.3, range_=3.1)

    # Side gigs and the campaign can get the band here independently. Their equipment and
    # memories accumulate together when the player pursues both.
    club = journey(s.entity("Club door money", room, (-3.04, 0, 4.12), (0, -22, 0)), gig="club-night")
    s.prop("First paid hire", club, "Assets/Models/Venue/RoadRack.obj", (0, 0, 0), yaw=180)
    s.prop("Backup leads", club, "Assets/Models/Venue/CableCoil.obj", (0, 1.30, 0), scale=0.88)
    journey(s.prop("Interface", room, models + "AudioInterface.obj", (-1.725, 0.62, 4.06)), gig="club-night")
    # The RENT PAID sheet from the last phone bank fills the space the bassist ad left.
    paid = journey(s.group("Pledge night", room), story="s07-pledge-drive")
    poster(s, paid, "Last pledge", "ShiftPaid", (-H + 0.042, 1.52, 2.85), 0.32, 0.25, "+x", tilt=-5)
    # Drop-In supplied the promo art. By the last show a display deck has followed it home.
    flyer = journey(s.group("Farewell matinee", room), story="s08-food-court", songs=1)
    poster(s, flyer, "Skate shop promo", "DropIn", (-1.95, 0.24, 3.687), 0.58, 0.18, "-z", tilt=3)
    sign = journey(s.group("Mall security", room), story="s08-food-court", songs=3)
    poster(s, sign, "Retired sign", "NoSkating", (-H + 0.018, 0.82, 3.68), 0.34, 0.425, "+x", tilt=-3)
    skate = journey(s.entity("Drop-In display", room, (-2.205, 0.411, 3.565), (10, 0, -5)), story="s08-food-court")
    s.prop("Last deck", skate, models + "DropInDeck.obj", (0, 0, 0))
    scrawl(s, skate, "Shop", (0, 0.0, -0.004), "DROP\nIN", 0.052, BLACK, font=MARKER, tilt=-8)
    dial = journey(s.group("Frequency card", room), story="s09-drive-in", songs=1)
    poster(s, dial, "Hatchback radio", "DriveInCard", (3.22, 0.18, 2.85), 0.39, 0.166, "-x", tilt=2)
    keys_corner(s, room)

    # A sheet from each of the mill's five acts, in the same order as they hit the riser.
    # Hang them just above the line of sight to the banner, on the lower lighting bar.
    for index, angle in enumerate((-4, 3, -2, 5, -3)):
        anchor = ((index - 2) * 0.27, BRIDGE[1], BRIDGE[2] - 0.038)
        sheet = journey(s.entity(f"Mill changeover {index + 1}", room, anchor), story="s10-steel-mill", songs=index + 1)
        motion(sheet, "Sway", amount=3.5, speed=0.18, axis=(1, 0, 0), phase=index * 0.17)
        poster(s, sheet, "Set sheet", f"MillAct{index + 1}", (0, -0.126, 0), 0.19, 0.267, "-z", tilt=angle)
        s.box("Clip", sheet, (0, 0, 0), (0.053, 0.053, 0.048), BLACK, metallic=0.45, shadows=False)

    # Rehearse the Gardens cues on the room's little riser. After the encore
    # the banner hangs open, with the band's name, over the studio console.
    for song, side in ((1, -1), (2, 1)):
        beacon = journey(s.group("Goal Lamp", room, (side * 1.385, RISER, 5.28)), story="s11-gardens", songs=song)
        s.box("Foot", beacon, (0, 0.023, 0), (0.188, 0.046, 0.188), STEEL, shape="Cylinder", metallic=0.75)
        lens = s.box("Red Dome", beacon, (0, 0.094, 0), (0.141, 0.17, 0.141), (0.67, 0.012, 0.01), shape="Capsule",
                     emissive=(1, 0.024, 0.008), emissive_intensity=2.5, shadows=False)
        glow_light(lens, color=(1, 0.028, 0.009), intensity=0.95, range_=1.25)
        motion(lens, "Pulse", amount=0.72, speed=0.5, music=True, phase=0.5 * (song - 1))
    wave = journey(s.group("Board Wave", room), story="s11-gardens", songs=3)
    for i in range(10):
        x = (i - 4.5) * 0.21
        if abs(x) < 0.2:
            continue  # Room number
        strip = s.box("Chaser", wave, (x, 0.113, 5.126), (0.185, 0.03, 0.005), WHITE,
                      emissive=(0.22, 0.58, 1), emissive_intensity=1.8, shadows=False)
        motion(strip, "Pulse", amount=0.86, speed=0.25, music=True, phase=i / 10)
    roll = journey(s.group("Banner Test", room, (0, 2.61, D - 0.095)), story="s11-gardens", songs=4)
    rod(s, roll, "Furled Felt", (-0.43, 0, 0), (0.43, 0, 0), 0.115, (0.4, 0.02, 0.065))
    for x in (-0.36, 0.36):
        rod(s, roll, "Tie", (x - 0.017, 0, 0), (x + 0.017, 0, 0), 0.121, GOLD)
        rod(s, roll, "Rigging", (x, 0.055, 0), (x, 0.19, 0), 0.007, WHITE)


def build_rehearsal():
    s = Scene(seed=2103)
    root = s.group("Hideout Rehearsal")
    geo = s.group("Room", root)
    items = s.group("Things", root)
    stations = s.group("Stations", root)
    lights = s.group("Lights", root)
    marks = s.group("Markers", root)
    shell(s, geo)
    door_and_hallway(s, geo, items, lights)
    riser_and_kit(s, geo, items, stations, lights)
    amps(s, geo, items, stations, lights)
    pass_row = left_wall(s, geo, items, stations, lights)
    lounge(s, geo, items, stations, lights)
    neon(s, items)
    overhead(s, geo, items, lights)
    walls_dressed(s, items)
    moving_in(s, items)
    # Acoustic foam: the room's own reward, the left wall's back half covered (blankets till then).
    foam = slot(s, items, "Acoustic Foam", "Foam", view=(3.0, 0.2, -1.6))
    for i in range(4):
        for j in range(4):
            textured(s.box(f"Foam {i}.{j}", foam, (-H + 0.04, 0.55 + j * 0.6, 4.55 + i * 0.6), (0.07, 0.58, 0.58), (1, 1, 1), rough=1.0,
                           shadows=False), "FoamWedge", (0.5, 0.5))
    tone = s.group("Room Tone", root)
    sound(s, tone, "Band Next Door", (H + 0.4, 1.2, 3.8), "BandNextDoor", volume=0.32, near=1.0, far=9.0)
    sound(s, tone, "Hall Tube", (-0.2, 2.5, -2.6), "TubeBuzz", volume=0.14, near=0.4, far=5.0)
    sound(s, tone, "Amp Hum", (-2.5, 0.9, 6.7), "AmpHum", volume=0.2, near=0.5, far=5.0)
    # The overview from the doorway; the way in starts out in the hallway.
    view(s, marks, (0.0, 1.65, -1.25), (0.0, 1.05, 5.6), 60.0, intro_eye=(-0.2, 1.7, -3.9), intro_target=(0.1, 1.2, 2.0))
    band(s, items)
    later(s, lambda: journey(s.prop("Pedalboard", items, "Assets/Hideout/Models/Pedalboard.obj", (0.27, 0, 3.92), yaw=-12), seat="guitar"))
    later(s, lambda: collection(s, items))
    # The records station looks over the keys rig into the bays.
    later(s, lambda: records_station(s, stations, (BAY_MID, 0.75, BAY_Z[1]), (-2.35, 1.55, -0.71), 50.0))
    # The story's keepsakes (Tools/Hideout/story_items.py): what came from the basement and the
    # garage (the bar's rug rolled up by the crate), ON AIR over the door, the food court's kick
    # head on the foam over the guitar rig, the amber lamp by the PA, the crew's case by the door.
    later(s, lambda: place_all(s, items, {
        "milk-crate": ((-3.3, 0.0, 0.6), -90.0),
        "drilled-loonie": ((-H + 0.031, 1.875, 2.79), -90.0),
        "espresso-tin": ((2.16, 0.44, 1.4), 10.0),
        "bar-rug": ((-3.6, 0.0, -0.6), -90.0, {"rolled": True}),
        "family-photo": ((1.3, 1.5, D - 0.024), 0.0),
        "mirror-ball": ((-1.0, TOP, 3.4), 0.0),
        "on-air-lamp": ((-0.2, 2.42, -1.6), 180.0),
        "signed-kick-head": ((-3.14, 2.1, D - 0.075), 0.0, {"view": (1.0, 0.0, -1.25)}),
        "amber-lamp": ((2.0, 0.0, 4.3), -25.0),
        "stencilled-case": ((1.3, 0.0, -1.0), 180.0, {"view": (-0.6, 1.0, 1.6)}),
    }))
    # The starter kit's place: the drummer's kit, which the room builds as it loads (a marker with
    # nothing under it, for the new items' tour and the wishlist's SHOW ME).
    later(s, lambda: slot(s, items, "Starter Kit", "Kit", (0.0, 0.95, 5.75), view=(0.3, 0.6, -2.3)))
    # DRUM ROLL, the slot machine: the back-left corner, turned to the room, the floor lamp behind
    # it; its station in the stations group (room space), its tag over the cabinet.
    later(s, lambda: slot_machine(s, stations, SLOTS, yaw=SLOTS_YAW, glow=1.0, station_parent=stations,
                                 label_at=(SLOTS[0], 1.95, SLOTS[2] - 0.1)))
    # The front-end menu's parts of the room (DRU-119): the laptop's case, the mic stand for VOCAL
    # TEST, the band's stations and a view for each category.
    later(s, lambda: menu_parts(s, items, stations, marks))
    later(s, lambda: room_14(s, items))
    later(s, lambda: tour_passes(s, items, pass_row, -90))
    return s
