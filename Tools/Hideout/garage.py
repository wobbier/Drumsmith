"""The garage, the hideout's second room (Assets/Hideout/Garage.lvl): the kit has moved out of the
basement into the parents' garage after the first gig.

Painted drywall and a bigger slab, the roll-up door propped open a foot at the back with the
streetlight coming in under it behind the drummer, the opener's light on the ceiling, party
lights strung across. The workbench grew a vise and a proper pegboard; a ten-speed leans against the back
wall, the lawnmower that paid for the cymbals sits in the corner, paint and junk on the
shelves. The couch and the cat came too, with the boombox (its display scrolling the song), the
CRT and mom's camcorder; there's a dartboard now, and a soda fridge. The house door at the front,
the kitchen light on. By day the driveway's in the sun under the door; by night the streetlight.
The garage fills up with the band. The gig board replaces the wanted ad with rehearsal times,
and the rink's two pools of colour arrive a song apart, just like the two sets of skaters.

Room space as the basement: x across (+x the couch side), y up, z from the camera to the door.
"""
import math
import random

from hideoutgen import lava_lamp
from hideoutgen import kick_logo  # noqa: E402
from hideoutgen import (flyer_name, band_name, band_name_text, BLACK, CHROME, CORK, GOLD, MARKER, OFFWHITE, STEEL, WHITE, WOOD, Scene, boombox_display,
                        clock_hands, couch_seat, drummer, dust, glow_light, light, look_rotation, member, motion, poster, readout, rod, scrawl, setlist, slot, sound,
                        speaker, stand_in, station, tally, tape_outline, textured, view, when)
from hideoutgen import laptop_page, later, menu_only, milk_crate, record_crate, record_display, records, records_station  # noqa: E402
from hideoutgen import journey, slot_machine, zone  # noqa: E402
from records_dress import (CARDBOARD, PLANK, cinder_block, ledge_wall, record_face_out, record_milk_crate, record_row, shoebox,  # noqa: E402
                           tape_pile)
from tour_passes import tour_passes
from story_items import place_all  # noqa: E402

H = 3.8        # half the width
D = 7.2        # the back wall's face (the door)
TOP = 2.9      # the ceiling
DOOR = 1.75    # half the door's width
GAP = 0.42     # how far the door is propped open at night
GAP_DAY = 1.1  # and by day, for the air
SLOTS = (-3.02, 0.0, 6.78)    # the slot cabinet's foot, against the back wall left of the door (its front faces -z turned SLOTS_YAW)
SLOTS_YAW = -20.0
MIC = (-2.1, 0.0, 6.4)        # the vocal test's mic stand (MicStand.obj; its mic 1.5 m up, 0.17 m out)

PLASTIC_RED = (0.62, 0.08, 0.07)
PLASTIC_BLUE = (0.08, 0.2, 0.55)
GREEN = (0.15, 0.45, 0.2)
PAINT = [(0.8, 0.2, 0.15), (0.9, 0.85, 0.75), (0.2, 0.35, 0.7), (0.9, 0.7, 0.15), (0.3, 0.6, 0.3), (0.55, 0.55, 0.58)]
PARTY = [(1.0, 0.52, 0.19), (1.0, 0.68, 0.32), (1.0, 0.41, 0.15)]


def shell(s, geo):
    textured(s.slab("Floor", geo, -H, H, -0.1, 0.0, -1.6, D + 0.2, (1, 1, 1), rough=0.75), "ConcreteFloor", (1.9, 2.2),
             tint=(0.79, 0.79, 0.76))
    for name, x0, x1 in (("Left Wall", -H - 0.12, -H), ("Right Wall", H, H + 0.12)):
        textured(s.slab(name, geo, x0, x1, 0.0, TOP, -1.6, D, (1, 1, 1), rough=0.9), "Drywall", (7.4, 2.4), tint=(0.81, 0.82, 0.76))
    textured(s.slab("Front Wall", geo, -H, H, 0.0, TOP, -1.72, -1.6, (1, 1, 1), rough=0.9), "Drywall", (6.3, 2.4))
    # The back wall round the door's opening.
    for name, x0, x1 in (("Back Wall Left", -H, -DOOR - 0.12), ("Back Wall Right", DOOR + 0.12, H)):
        textured(s.slab(name, geo, x0, x1, 0.0, TOP, D, D + 0.12, (1, 1, 1), rough=0.9), "Drywall", (1.7, 2.4))
    textured(s.slab("Back Wall Header", geo, -DOOR - 0.12, DOOR + 0.12, 2.4, TOP, D, D + 0.12, (1, 1, 1), rough=0.9), "Drywall", (3, 0.4))
    for x in (-DOOR - 0.06, DOOR + 0.06):
        s.slab(f"Door Jamb {x}", geo, x - 0.06, x + 0.06, 0.0, 2.4, D - 0.02, D + 0.12, (0.85, 0.84, 0.8), rough=0.6)
    textured(s.slab("Ceiling", geo, -H, H, TOP, TOP + 0.08, -1.6, D + 0.12, (1, 1, 1), rough=0.95), "Plywood", (5, 7), tint=(0.65, 0.56, 0.47))
    for i in range(10):
        z = -1.2 + i * 0.87
        textured(s.box(f"Roof Joist {i}", geo, (0, TOP - 0.085, z), (2 * H, 0.17, 0.065), WHITE), "WoodDark", (7, 0.4))
    # The oil stain where a car used to be, and the drain.
    s.prop("Oil Stain", geo, "Assets/Hideout/Models/OilAndDrips.obj", (-1.25, 0, 3.0), yaw=12)
    s.prop("Drain", geo, "Assets/Hideout/Models/SlotDrain.obj", (1.1, 0, 3.4), yaw=14)


def door(s, geo, lights, items):
    """The roll-up door, propped up a foot at night and higher by day; the driveway outside."""
    for when_, gap in (("Night", GAP), ("Day", GAP_DAY)):
        panels = when(s.group(f"Roll Door {when_}", geo), when_)
        y = gap
        i = 0
        while y < 2.4:
            panel = s.prop(f"Door Panel {i}", panels, "Assets/Hideout/Models/RollUpSection.obj", (0, y, D))
            panel.components[0]["Scale"][1] = round(min(1, (2.4 - y) / .48), 5)
            y += 0.48
            i += 1
        s.box("Door Handle", panels, (0.0, gap + 0.18, D - 0.01), (0.18, 0.03, 0.03), STEEL, metallic=0.8)
    # The tracks the door runs up into, and the opener.
    for x in (-DOOR - 0.04, DOOR + 0.04):
        s.slab(f"Door Track {x}", geo, x - 0.03, x + 0.03, 0.0, 2.5, D - 0.05, D, STEEL, metallic=0.7, rough=0.4)
        s.slab(f"Ceiling Track {x}", geo, x - 0.03, x + 0.03, 2.5, 2.56, 4.2, D, STEEL, metallic=0.7, rough=0.4)
    rod(s, geo, "Opener Rail", (0.0, 2.78, 3.4), (0.0, 2.78, D), 0.05, STEEL, metallic=0.7)
    s.prop("Opener", geo, "Assets/Hideout/Models/ChainDrive.obj", (0, 2.7, 3.3))
    opener_bulb = s.box("Opener Light", lights, (0.0, 2.59, 3.3), (0.3, 0.02, 0.2), (1.0, 0.9, 0.7), emissive=(1.0, 0.85, 0.6),
                        emissive_intensity=4.0, shadows=False)
    glow_light(opener_bulb, color=(1.0, 0.8, 0.54), intensity=8.0, range_=6.2, shadows=True, volumetric=0.45)
    led = s.box("Opener LED", lights, (0.17, 2.67, 3.02), (0.014, 0.014, 0.014), (0.1, 1.0, 0.2), shape="Sphere",
                emissive=(0.1, 1.0, 0.2), emissive_intensity=10.0, shadows=False)
    motion(led, "Blink", amount=0.08, speed=0.6)
    # Outside: the driveway, the street's glow, the lamp over it shining in under the door. By
    # day, the driveway in the afternoon sun and the light off it coming in low.
    s.slab("Driveway", geo, -H - 2.0, H + 2.0, -0.12, -0.02, D + 0.12, D + 7.0, (0.25, 0.25, 0.27), rough=0.8)
    night = when(s.group("Night", lights), "Night")
    s.slab("Night Sky", night, -H - 4.0, H + 4.0, -0.2, 6.0, D + 9.0, D + 9.2, (0.02, 0.03, 0.06), emissive=(0.03, 0.05, 0.1),
           emissive_intensity=1.0)
    lamp = (1.1, 0.86, D + 4.4)
    light(s, night, "Streetlight Under The Door", lamp, kind="Spot", color=(0.28, 0.53, 1.0), intensity=75.0, range_=14.0,
          rot=look_rotation(lamp, (-0.2, 0.05, D - 2.3)), inner=16.0, outer=30.0, shadows=True, volumetric=6.0)
    light(s, night, "Driveway Bounce", (1.25, 1.16, 5.83), color=(0.24, 0.65, 1.0), intensity=8.0, range_=5.0)
    # Now and then a car goes past out there.
    car = (-4.5, 0.6, D + 3.0)
    sweep = light(s, night, "Passing Car", car, kind="Spot", color=(1.0, 0.95, 0.85), intensity=60.0, range_=14.0,
                  rot=look_rotation(car, (0.0, 0.2, D - 2.0)), inner=10.0, outer=20.0, volumetric=4.0)
    motion(sweep, "Pass", amount=4.0, speed=1.0 / 19.0, axis=(1, 0, 0), phase=0.3)
    day = when(s.group("Day", lights), "Day")
    s.slab("Day Sky", day, -H - 4.0, H + 4.0, -0.2, 6.0, D + 9.0, D + 9.2, (0.62, 0.74, 0.9), emissive=(0.62, 0.76, 0.98),
           emissive_intensity=2.2)
    s.slab("Lawn", day, -H - 4.0, H + 4.0, -0.11, -0.03, D + 4.0, D + 9.0, (0.22, 0.42, 0.14), rough=0.9)
    sun = (-2.6, 3.2, D + 6.0)
    light(s, day, "Sun Under The Door", sun, kind="Spot", color=(1.0, 0.88, 0.68), intensity=170.0, range_=16.0,
          rot=look_rotation(sun, (0.6, 0.0, D - 1.6)), inner=16.0, outer=28.0, shadows=True, volumetric=8.0)
    light(s, day, "Daylight Bounce", (0.0, 0.5, D - 0.6), color=(0.85, 0.9, 1.0), intensity=4.0, range_=5.5)
    # The neighbour's fence and a tree across the street, so the gap isn't just sky.
    for i in range(14):
        x = -H - 1.5 + i * 0.75
        s.box(f"Fence Board {i}", day, (x, 0.75, D + 4.2), (0.7, 1.5, 0.04), (0.78, 0.68, 0.52), rough=0.9)
    s.prop("Driveway Maple", day, "Assets/Venues/Backyard/Models/GardenTree.obj", (2.6, 0, D + 6.5), scale=0.83)
    s.prop("Recycling Bin", day, "Assets/Models/Venue/WheelieBin.obj", (-1.2, 0, D + 2.2), yaw=26)
    dust(s, lights, "Dust", (0.0, 0.7, D - 1.5), (3.4, 1.4, 2.6), count=220, rate=30.0)
    # The bedsheet came too, hung off the door tracks.
    band_name(poster(s, items, "Banner", "Banner", (0.0, 2.05, D - 0.25), 2.6, 1.1, "-z", tilt=1.0, thick=0.006), "Unnamed")
    band_name(poster(s, items, "Banner Blank", "BannerBlank", (0.0, 2.05, D - 0.252), 2.6, 1.1, "-z", tilt=1.0, thick=0.006), "Named")
    sheet = band_name_text(s, items, "Band Name On The Sheet", (0.0, 2.15, D - 0.27), 0.32, (0.6, 0.05, 0.07), fit=12)
    sheet.components[0]["Rotation"] = [0.0, 0.0, 1.0]


def kit_area(s, geo, items, stations, lights):
    # A used kit off the classifieds: blue sparkle.
    drummer(s, items, (0.0, 0.0, 5.25), yaw=180.0, finish=(0.05, 0.16, 0.55), metallic=0.25, roughness=0.25)
    kick_logo(s, items, (0.0, 0.31, 4.098))
    station(s, stations, "Kit", "Kit", (0.0, 0.95, 4.5), (0.3, 0.7, -2.1), 42)
    # The amp and the PA are here from day one. The players bring their own instruments.
    amp = (1.6, 0.0, 4.75)
    s.prop("Amp", stations, "Assets/Models/Venue/BandGuitarAmp.obj", amp, yaw=172, scale=0.92)
    s.prop("Mic Lead", items, "Assets/Models/Venue/CableA.obj", (-1.36, 0.008, 4.02), yaw=54, scale=0.72)
    journey(s.prop("Pedals", items, "Assets/Hideout/Models/Pedalboard.obj", (1.38, 0.0, 4.08), yaw=-9), seat="guitar")
    journey(s.prop("Guitar Lead", items, "Assets/Models/Venue/CableCoil.obj", (1.95, 0, 4.09), scale=0.68), seat="guitar", candidate="bea")
    journey(s.prop("Vocal Mic", items, "Assets/Models/Instruments/Runtime/MicStand.obj", (-0.91, 0, 4.20), yaw=155), seat="vocals")
    station(s, stations, "Mixer", "Mixer", (amp[0], 0.5, amp[2]), (-0.5, 0.65, -1.45), 45, label="SETTINGS")
    s.prop("Wedge", items, "Assets/Models/Venue/Wedge.obj", (-1.1, 0.0, 3.7), yaw=150.0)
    guitar = journey(s.entity("Guitar", items, (2.16, 0.412, 4.52), (180, 9, -90)), seat="guitar")
    guitar.add({"Type": "Model", "ModelPath": "Assets/Models/Instruments/Runtime/Guitar.obj"})
    bass = journey(s.entity("Bass", items, (2.55, 0.329, 4.74), (180, 9, -90)), seat="bass")
    bass.add({"Type": "Model", "ModelPath": "Assets/Models/Instruments/Runtime/Bass.obj"})
    setlist(s, items, (0.62, 0.003, 3.5), -12.0)
    s.prop("Pedestal Fan", items, "Assets/Models/Venue/StageFan.obj", (-1.66, 0, 4.9), yaw=105, scale=0.84)
    # The modeled camcorder lens looks along local -Z. Keep its live CRT feed at the glass.
    base = (-0.95, 0.0, 2.95)
    target = (0.0, 0.95, 5.1)
    yaw = look_rotation(base, target)[1]
    rig = s.prop("Tripod", items, "Assets/Models/Venue/CameraTripod.obj", base, yaw=yaw + 180, scale=0.82)
    rec = s.box("Rec Light", rig, (0.055, 1.32, -0.13), (0.012, 0.012, 0.012), (1, 0.05, 0.05), shape="Sphere",
                emissive=(1.0, 0.05, 0.05), emissive_intensity=8.0, shadows=False)
    motion(rec, "Blink", amount=0.5, speed=1.0)
    lens = (base[0] + 0.29 * math.sin(math.radians(yaw)), 1.02, base[2] + 0.29 * math.cos(math.radians(yaw)))
    eye = s.entity("Camcorder View", lights, lens, look_rotation(lens, target))
    eye.add({"Type": "Camera", "IsCurrent": False, "TargetTexture": "Assets/Hideout/Camcorder.rendertexture", "UpdateInterval": 4,
             "FieldOfView": 40.0, "Near": 0.05, "Far": 14.0, "ClearType": "Color", "ClearColor": [0.02, 0.02, 0.02],
             "AmbientOcclusion": False, "VolumetricFog": False, "SunShadows": False})


def party_lights(s, lights):
    """Two strings of big bulbs across the ceiling, chasing the beat."""
    for row, (a, b) in enumerate((((-H + 0.1, 2.75, 1.4), (H - 0.1, 2.75, 2.6)), ((-H + 0.1, 2.75, 3.9), (H - 0.1, 2.75, 5.2)))):
        string = s.group(f"Party Lights {row}", lights)
        count = 16
        prev = None
        for i in range(count):
            t = i / (count - 1)
            p = tuple(a[k] + (b[k] - a[k]) * t for k in range(3))
            p = (p[0], p[1] - 0.32 * (1.0 - (2.0 * t - 1.0) ** 2), p[2])
            colour = PARTY[(i + row) % len(PARTY)]
            bulb = s.box(f"Bulb {i}", string, p, (0.07, 0.09, 0.07), colour, shape="Sphere", emissive=colour, emissive_intensity=3.5,
                         shadows=False)
            if i % 4 == 1:
                glow_light(bulb, color=colour, intensity=1.15, range_=3.7)
            motion(bulb, "Pulse", amount=0.75, speed=0.2, phase=((i % 4) + 0.5) / 4.0, music=True)
            if prev:
                rod(s, string, f"Wire {i}", prev, (p[0], p[1] + 0.04, p[2]), 0.008, (0.08, 0.08, 0.08), shadows=False)
            prev = (p[0], p[1] + 0.04, p[2])


def workbench(s, geo, items, stations, lights):
    """Left wall: the bench (the practice pad, the real one now), a big pegboard, a vise."""
    bz = 4.3
    textured(s.slab("Bench Top", geo, -H, -H + 0.7, 0.86, 0.92, bz - 0.95, bz + 0.95, (1, 1, 1), rough=0.8), "Wood", (1, 2.5))
    for dz in (-0.88, 0.88):
        s.box(f"Bench Leg {dz}", geo, (-H + 0.62, 0.43, bz + dz), (0.07, 0.86, 0.07), WOOD)
    textured(s.slab("Bench Shelf", geo, -H, -H + 0.68, 0.22, 0.25, bz - 0.9, bz + 0.9, (1, 1, 1)), "WoodDark", (1, 2.5))
    textured(s.slab("Pegboard", geo, -H, -H + 0.02, 1.05, 2.2, bz - 0.95, bz + 0.95, (1, 1, 1), rough=0.9), "Pegboard", (3.8, 2.3))
    s.prop("Toolbox", items, "Assets/Models/Venue/ToolBox.obj", (-H + 0.3, 0.25, bz - 0.5), yaw=90.0)
    s.prop("Tool Chest", items, "Assets/Models/Venue/ToolChest.obj", (-H + 0.35, 0.0, bz + 1.55), yaw=90.0)
    s.prop("Vise", items, "Assets/Hideout/Models/BenchVise.obj", (-H + 0.62, 0.92, bz + 0.7))
    for tool, z, yaw in (("Hammer", bz - 0.74, 0), ("Spanner", bz - 0.52, 90), ("Wrench", bz + 0.25, 0)):
        s.prop(tool, items, f"Assets/Models/Venue/{tool}.obj", (-H + 0.055, 1.64, z), yaw=yaw)
    for i, z in enumerate((bz + 0.45, bz + 0.5, bz + 0.55, bz + 0.6)):
        rod(s, items, f"Spare Stick {i}", (-H + 0.05, 1.95, z), (-H + 0.05, 1.5, z + 0.03), 0.014, (0.86, 0.72, 0.46))
    poster(s, items, "Rudiment Chart", "PosterRudiments", (-H + 0.025, 1.65, bz - 0.15), 0.4, 0.62, "+x", tilt=1.0)
    poster(s, items, "Sticky Practice", "StickyPractice", (-H + 0.03, 1.32, bz + 0.25), 0.09, 0.09, "+x", tilt=-6.0)
    station(s, stations, "Practice Pad", "PracticePad", (-H + 0.32, 1.0, bz), (1.5, 0.65, -0.6), 40)
    pad = slot(s, items, "Practice Pad", "PracticePad")
    s.box("Pad", pad, (-H + 0.34, 0.94, bz), (0.3, 0.03, 0.3), (0.12, 0.12, 0.12), shape="Cylinder", rough=0.9)
    s.box("Pad Rim", pad, (-H + 0.34, 0.93, bz), (0.32, 0.02, 0.32), (0.75, 0.1, 0.1), shape="Cylinder", rough=0.6)
    rod(s, pad, "Pad Stick L", (-H + 0.2, 0.965, bz + 0.05), (-H + 0.58, 0.965, bz - 0.05), 0.014, (0.86, 0.72, 0.46))
    met = slot(s, items, "Metronome", "Metronome")
    s.box("Metronome", met, (-H + 0.32, 1.01, bz + 0.38), (0.1, 0.18, 0.08), (0.45, 0.12, 0.08), rough=0.6)
    arm = s.entity("Metronome Arm", met, (-H + 0.32, 0.95, bz + 0.34))
    motion(arm, "Sway", amount=25.0, speed=0.0, axis=(1, 0, 0), music=True)
    s.box("Arm", arm, (0.0, 0.08, 0.0), (0.006, 0.16, 0.006), CHROME, metallic=0.9, shadows=False)
    lava_lamp(s, items, (-H + 0.3, 0.92, bz + 0.75))
    # Two shop lights that work (mostly).
    for i, (x, z, flicker) in enumerate(((-H + 0.6, bz, False), (1.4, 2.2, True))):
        rod(s, items, f"Shop Light Chain {i}A", (x, TOP, z - 0.5), (x, 2.48, z - 0.5), 0.006, STEEL, metallic=0.8, shadows=False)
        rod(s, items, f"Shop Light Chain {i}B", (x, TOP, z + 0.5), (x, 2.48, z + 0.5), 0.006, STEEL, metallic=0.8, shadows=False)
        s.box(f"Shop Light {i}", items, (x, 2.47, z), (0.17, 0.05, 1.25), (0.85, 0.85, 0.82), rough=0.5)
        tube = s.box(f"Tube {i}", lights, (x, 2.437, z), (0.035, 1.18, 0.035), (0.9, 0.95, 1.0), rot=(90, 0, 0), shape="Cylinder",
                     emissive=(0.65, 0.79, 0.85), emissive_intensity=1.2 if flicker else 2.3, shadows=False)
        glow_light(tube, color=(0.63, 0.88, 1.0), intensity=6.2 if flicker else 5.3, range_=5.6, volumetric=0.2)
        if flicker:
            motion(tube, "Flicker", amount=0.5, speed=0.5)


def left_side(s, geo, items, stations):
    """The gig board, ten-speed, lawnmower and laptop on its folding table."""
    gz = 2.6
    textured(s.slab("Gig Board", geo, -H, -H + 0.03, 1.12, 2.0, gz - 0.72, gz + 0.72, (1, 1, 1), rough=0.95), "Cork", (1.4, 0.9))
    station(s, stations, "Gig Board", "GigBoard", (-H + 0.05, 1.56, gz), (1.75, 0.0, -0.85), 45)
    journey(poster(s, items, "Bassist Wanted", "FlyerBassist", (-H + 0.034, 1.52, gz - 0.5), 0.27, 0.36, "+x", tilt=2.5),
            seat="bass", invert=True)
    poster(s, items, "Calendar", "Calendar", (-H + 0.034, 1.55, gz + 0.5), 0.3, 0.4, "+x", tilt=-1.5)
    flyers = (("FlyerA", "FlyerBackyard", 1.6, -0.1, -3.0), ("FlyerB", "FlyerClub", 1.45, 0.16, 2.0), ("FlyerC", "FlyerFestival", 1.7, 0.05, -1.5))
    for slot_name, texture, y, dz, tilt in flyers:
        f = slot(s, items, f"Flyer {slot_name[-1]}", slot_name)
        poster(s, f, "Flyer", texture, (-H + 0.038, y, gz + dz), 0.27, 0.36, "+x", tilt=tilt)
        flyer_name(s, f, (-H + 0.038, y, gz + dz), "+x", tilt)
    # The bike leans on the wall under the gig board, the mower in the corner by the house door: the
    # back-left corner is the arcade's (the slot cabinet), the records went to the right wall.
    s.prop("Ten Speed", items, "Assets/Hideout/Models/TenSpeed.obj", (-H + 0.22, 0, 2.48), yaw=87)
    s.prop("Lawnmower", items, "Assets/Hideout/Models/PushMower.obj", (-3.1, 0, 0.85), yaw=60)
    s.prop("Hose", items, "Assets/Models/Venue/CableCoil.obj", (-2.64, 0, 5.85), yaw=20, scale=1.1)
    s.prop("Step Ladder", items, "Assets/Models/Venue/Ladder.obj", (-2.02, 0, D - 0.17), yaw=87, scale=0.79)
    # The laptop on a folding table, a camping chair at it.
    cx, cz = -1.6, 1.3
    s.box("Table Top", items, (cx, 0.72, cz), (0.8, 0.03, 0.55), (0.85, 0.85, 0.82), rough=0.5)
    for dx in (-0.35, 0.35):
        rod(s, items, f"Table Leg {dx}", (cx + dx, 0.0, cz - 0.2), (cx + dx, 0.71, cz + 0.2), 0.02, STEEL, metallic=0.7)
        rod(s, items, f"Table Leg B {dx}", (cx + dx, 0.0, cz + 0.2), (cx + dx, 0.71, cz - 0.2), 0.02, STEEL, metallic=0.7)
    s.prop("Laptop Base", stations, "Assets/Hideout/Models/LaptopDeck.obj", (cx, 0.745, cz - 0.02))
    laptop_page(textured(s.box("Laptop Screen", stations, (cx, 0.863, cz + 0.113), (0.34, 0.22, 0.012), (1, 1, 1), rot=(12, 0, 0), rough=0.2,
                   shadows=False), "LaptopScreen", emissive=True, emissive_intensity=1.1))
    station(s, stations, "Laptop", "Laptop", (cx, 0.85, cz), (0.35, 0.5, -0.95), 40)
    s.prop("Chair", items, "Assets/Venues/Backyard/Models/PatioChair.obj", (cx - 0.25, 0.0, cz - 0.6), yaw=32.0)
    s.prop("Scratch Recording Interface", items, "Assets/Hideout/Models/AudioInterface.obj", (cx + 0.282, 0.735, cz + 0.045))
    s.prop("Gaffer Roll", items, "Assets/Hideout/Models/GafferRoll.obj", (cx - 0.28, 0.735, cz - 0.08), yaw=-20)
    return (-H + .03, 1.206, gz)


def right_side(s, geo, items, stations, lights):
    """The couch and the cat, the boombox, the CRT, the dartboard, the fridge, the shelves, the trophies."""
    s.prop("Couch", items, "Assets/Venues/Backyard/Models/Sofa.obj", (3.2, 0.0, 2.1), yaw=90.0)
    cat = s.group("Cat", items, (3.02, 0.60, 2.8))
    body = s.prop("Sleeping Tabby", cat, "Assets/Hideout/Models/SleepingTabby.obj", (0, 0, 0), yaw=148)
    motion(body, "Breathe", amount=0.05, speed=0.22, axis=(0.3, 1.0, 0.0))
    tail = s.entity("Cat Tail Root", body, (0.08, 0.05, -0.11))
    motion(tail, "Sway", amount=8.0, speed=0.13, axis=(0, 1, 0))
    rod(s, tail, "Curled Tail", (0, 0, 0), (0.07, -0.015, 0.10), 0.035, (0.64, 0.29, 0.08))
    # The boombox on its shelf over the couch.
    s.slab("Radio Shelf", geo, H - 0.36, H, 1.44, 1.48, 2.0, 3.0, WOOD, rough=0.8)
    radio = slot(s, items, "Radio", "Radio")
    rx, ry, rz = H - 0.18, 1.62, 2.5
    s.prop("Boombox", radio, "Assets/Hideout/Models/CassetteRadio.obj", (rx, ry, rz))
    boombox_display(s, radio, (rx - 0.112, ry + 0.095, rz), "-x")
    rod(s, radio, "Boombox Handle", (rx, ry + 0.17, rz - 0.22), (rx, ry + 0.17, rz + 0.22), 0.02, CHROME, metallic=0.9)
    for i, z in enumerate((rz - 0.2, rz + 0.2)):
        cone = s.entity(f"Speaker {i}", radio, (rx - 0.112, ry - 0.01, z))
        motion(cone, "Bob", amount=0.012, speed=2.0, axis=(-1, 0, 0), music=True)
        s.box("Cone", cone, (0.0, 0.0, 0.0), (0.18, 0.012, 0.18), (0.06, 0.06, 0.06), rot=(0, 0, 90), shape="Cylinder", rough=0.7)
    # The same boombox, new batteries, off the floor: a little more bass and top, less honk.
    speaker(station(s, stations, "Radio", "Radio", (rx, ry, rz), (-1.45, 0.05, -0.35), 40),
            low_cut=120.0, high_cut=8000.0, honk=3.5, honk_at=1200.0, width=0.45, drive=0.1)
    # The CRT, now on a cooler in the back corner past the records, turned to the couch, showing
    # the camcorder.
    tv = s.group("TV", items, (3.52, 0.0, 6.55))
    s.prop("Cooler", tv, "Assets/Models/Venue/Cooler.obj", (0.0, 0.0, 0.0), yaw=90.0, scale=0.85)
    body = s.group("TV Body", tv, (0.0, 0.0, 0.0))
    body.components[0]["Rotation"] = [0.0, -150.0, 0.0]
    s.prop("TV Housing", body, "Assets/Hideout/Models/PortableCRT.obj", (0.0, 0.62, 0.0))
    screen = s.box("Screen", body, (0.0, 0.632, 0.244), (0.42, 0.32, 0.01), (1, 1, 1), rough=0.1, shadows=False)
    feed = "Assets/Hideout/Camcorder.rendertexture"
    m = screen.components[-1]["Material"]
    m["Textures"] = {"Diffuse": {"Path": feed}, "Emissive": {"Path": feed}}
    m["EmissiveColor"] = [0.85, 0.9, 1.0]
    m["EmissiveIntensity"] = 1.3
    m["Tiling"] = [1.0, -1.0]
    m["Offset"] = [0.0, 1.0]
    light(s, body, "TV Spill", (0.0, 0.66, 0.38), color=(0.50, 0.72, 0.95), intensity=1.4, range_=2.5)
    motion(screen, "Flicker", amount=0.35, speed=3.0)
    for side in (-1, 1):
        rod(s, body, f"Rabbit Ear {side}", (0.0, 0.84, -0.05), (side * 0.22, 1.22, -0.08), 0.008, CHROME, metallic=0.9)
    # The dartboard (darts in it, and in the wall round it).
    s.prop("Dart Cabinet", items, "Assets/Hideout/Models/FromVenues/Dartboard.obj", (H - 0.04, 1.72, 3.85), yaw=90, scale=0.7)
    for i, (y, z) in enumerate(((1.75, 3.8), (1.62, 3.95), (2.05, 4.2))):
        rod(s, items, f"Dart {i}", (H - 0.05, y, z), (H - 0.2, y + 0.02, z - 0.03), 0.012, (0.2, 0.6, 0.9))
    # A moving blanket behind the couch takes the edge off the reflections.
    textured(s.box("Quilted Moving Blanket", items, (H - 0.018, 1.38, 1.25), (0.028, 1.50, 1.22),
                   WHITE, rough=1.0), "MovingBlanketBlue")
    # The soda fridge by the house door.
    s.prop("Soda Fridge", items, "Assets/Hideout/Models/FromVenues/SM_Prop_Fridge_02.fbx",
           (H - 0.39, 0, 0.2), yaw=-90, scale=0.76)
    # Metal shelving by the door: paint cans, boxes, the Christmas decorations.
    sx = 2.75
    for level, y in enumerate((0.05, 0.6, 1.15, 1.7)):
        s.slab(f"Shelf {level}", geo, sx - 0.45, sx + 0.45, y, y + 0.03, D - 0.45, D - 0.05, STEEL, metallic=0.6, rough=0.4)
    for corner_x in (sx - 0.44, sx + 0.44):
        for corner_z in (D - 0.44, D - 0.06):
            s.box(f"Shelf Post {corner_x} {corner_z}", geo, (corner_x, 0.9, corner_z), (0.03, 1.8, 0.03), STEEL, metallic=0.6)
    rnd = random.Random(31)
    for i in range(4):
        y = 0.63
        x = sx - 0.31 + 0.205 * i
        s.box(f"Paint Can {i}", items, (x, y + 0.09, D - 0.25), (0.16, 0.18, 0.16), PAINT[i % len(PAINT)], shape="Cylinder", metallic=0.6, rough=0.4)
    textured(s.box("Box Xmas", items, (sx - 0.15, 1.15 + 0.25, D - 0.25), (0.5, 0.44, 0.36), (1, 1, 1), rot=(0, rnd.uniform(-6, 6), 0)), "BoxXmas")
    textured(s.box("Box Cables", items, (sx + 0.2, 1.73 + 0.18, D - 0.25), (0.4, 0.36, 0.34), (1, 1, 1), rot=(0, rnd.uniform(-6, 6), 0)), "BoxCables")
    textured(s.box("Box Moms", items, (sx, 0.05 + 0.24, D - 0.25), (0.6, 0.45, 0.36), (1, 1, 1)), "BoxMoms")
    # The trophy wall: the certificate, the ribbon, and room for more.
    wz = 5.0
    station(s, stations, "Trophy Wall", "TrophyWall", (H - 0.05, 1.6, wz), (-1.8, -0.05, -0.5), 52)
    poster(s, items, "Certificate", "Certificate", (H - 0.012, 1.45, wz + 0.25), 0.5, 0.375, "-x", tilt=-1.0)
    poster(s, items, "Poster Death Squad", "PosterDeathSquad", (H - 0.012, 1.95, wz - 0.85), 0.46, 0.69, "-x", tilt=2.0)
    band = slot(s, items, "Band Poster", "PosterA")
    poster(s, band, "Poster", "PosterGhostNotes", (H - 0.012, 1.55, wz - 0.4), 0.4, 0.6, "-x", tilt=-2.0)
    for slot_name, z in (("PlaqueA", wz + 0.65), ("PlaqueB", wz + 0.95)):
        p = slot(s, items, slot_name, slot_name)
        s.box("Plaque", p, (H - 0.03, 1.85, z), (0.03, 0.3, 0.24), WOOD, rough=0.6)
        s.box("Plate", p, (H - 0.05, 1.85, z), (0.01, 0.16, 0.16), GOLD, metallic=0.9, rough=0.25)
    rec = slot(s, items, "Gold Record", "GoldRecord")
    s.box("Frame", rec, (H - 0.03, 2.2, wz + 0.25), (0.03, 0.4, 0.34), BLACK, rough=0.5)
    s.box("Record", rec, (H - 0.05, 2.22, wz + 0.25), (0.26, 0.01, 0.26), GOLD, rot=(0, 0, 90), shape="Cylinder", metallic=1.0, rough=0.15)
    head = slot(s, items, "Signed Snare Head", "WallLeft")
    s.box("Signed Head", head, (H - 0.03, 2.25, wz - 0.4), (0.3, 0.01, 0.3), WHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.6)
    shelf = slot(s, items, "Vinyl Shelf", "Shelf")
    s.slab("Vinyl Shelf", shelf, H - 0.3, H, 0.0, 0.62, 4.1, 4.6, WOOD, rough=0.8)
    for i in range(7):
        menu_only(s.box(f"Sleeve {i}", shelf, (H - 0.15, 0.45, 4.15 + i * 0.065), (0.25, 0.3, 0.02),
                        [(0.8, 0.2, 0.2), (0.2, 0.5, 0.8), (0.9, 0.8, 0.2), (0.1, 0.1, 0.1)][i % 4], rough=0.7))
    # The song library's records stand on it; a milk crate of them until it's in.
    later(s, lambda: records(s, shelf, "Library Shelf", (H - 0.15, 0.62, 4.35)))
    later(s, lambda: record_crate(s, items, "Records In A Crate", "Shelf", (1.25, 2.9), "CrateRed"))


def wishlist(s, items, stations):
    """The gear list (HideoutReadout Wishlist), taped to the right wall in the lounge, past the
    couch's end between the boombox's shelf and the dartboard; the page faces the room (-x)."""
    x, y, z = H - 0.012, 1.5, 3.28
    page = s.group("Wishlist", items, (x, y, z))
    page.components[0]["Rotation"] = [0.0, 90.0, 0.0]
    textured(s.box("Wishlist Page", page, (0.0, 0.0, 0.0), (0.27, 0.35, 0.003), (1, 1, 1), rot=(0, 0, -2.0), rough=0.9, shadows=False),
             "Notebook", emissive=True, emissive_intensity=0.3)
    for k, dx in enumerate((-0.09, 0.09)):
        s.box(f"Wishlist Tape {k}", page, (dx, 0.17, -0.002), (0.08, 0.025, 0.002), (0.86, 0.8, 0.62), rot=(0, 0, 18 - 36 * k), shadows=False)
    wishes = ("practice-pad", "metronome", "stick-bag", "spare-cymbal", "neon-sign", "lava-lamp", "vinyl-shelf", "acoustic-foam", "gold-record")
    for i, item in enumerate(wishes):
        readout(scrawl(s, page, f"Wish {i}", (-0.098, 0.104 - i * 0.0202, -0.003), "", 0.017, (0.12, 0.16, 0.42), align="Left", anchor="Bottom",
                       tilt=-2.0), "Wishlist", item=item)
    scrawl(s, page, "Wishlist Footnote", (0.02, -0.165, -0.003), "(birthday??)", 0.014, (0.55, 0.08, 0.08), tilt=3.0)
    station(s, stations, "Wishlist", "Wishlist", (x, y, z), (-0.85, 0.05, -0.3), 38, label_at=(x - 0.02, 1.85, z))


def stand_ins(s, items):
    """Where the gear will go, until it comes."""
    tape = (0.86, 0.8, 0.62)
    ink = (0.12, 0.16, 0.42)
    red = (0.62, 0.08, 0.08)
    bz = 4.3
    pad = stand_in(s, items, "Practice Pad Goes Here", "PracticePad")
    tape_outline(s, pad, "Pad Tape", (-H + 0.34, 0.9215, bz), 0.3, 0.3)
    scrawl(s, pad, "Pad Note", (-H + 0.34, 0.923, bz), "PAD\nhere", 0.075, (0.05, 0.05, 0.06), facing="up", spin=-90.0, font=MARKER)
    met = stand_in(s, items, "Metronome Note", "Metronome")
    s.box("Sticky", met, (-H + 0.026, 1.25, bz + 0.6), (0.003, 0.09, 0.09), (0.98, 0.9, 0.36), rot=(5, 0, 0), shadows=False)
    scrawl(s, met, "Sticky Text", (-H + 0.029, 1.25, bz + 0.6), "buy a\nMETRONOME", 0.016, ink, facing="+x", tilt=5.0)
    neon = stand_in(s, items, "Neon Goes Here", "Neon")
    tape_outline(s, neon, "Neon Tape", (-2.6, 2.3, D - 0.03), 0.84, 0.22, facing="-z", colour=tape)
    scrawl(s, neon, "Neon Note", (-2.6, 2.3, D - 0.035), "NEON (SOMEDAY)", 0.06, red, font=MARKER, tilt=2.0)
    wz = 5.0
    record = stand_in(s, items, "Gold Record Goes Here", "GoldRecord")
    tape_outline(s, record, "Record Tape", (H - 0.012, 2.2, wz + 0.25), 0.34, 0.4, facing="-x", colour=tape)
    scrawl(s, record, "Record Note", (H - 0.015, 2.21, wz + 0.25), "GOLD\nRECORD\nhere", 0.075, red, facing="-x", font=MARKER, tilt=3.0)
    for slot_name, z, text in (("PlaqueA", wz + 0.65, "FC\nplaque"), ("PlaqueB", wz + 0.95, "teacher\ncert.")):
        p = stand_in(s, items, f"{slot_name} Goes Here", slot_name)
        tape_outline(s, p, f"{slot_name} Tape", (H - 0.012, 1.85, z), 0.24, 0.3, facing="-x", colour=tape, tape=0.018)
        scrawl(s, p, f"{slot_name} Note", (H - 0.015, 1.85, z), text, 0.05, ink, facing="-x", font=MARKER)
    band = stand_in(s, items, "Band Poster Goes Here", "PosterA")
    tape_outline(s, band, "Poster Tape", (H - 0.012, 1.55, wz - 0.4), 0.4, 0.6, facing="-x", colour=tape)
    scrawl(s, band, "Poster Note", (H - 0.015, 1.58, wz - 0.4), "OUR\nPOSTER\nHERE", 0.1, red, facing="-x", font=MARKER, tilt=-4.0)
    gz = 2.6
    for slot_name, y, dz, text in (("FlyerA", 1.6, -0.1, "GIG #1\n???"), ("FlyerB", 1.45, 0.16, "a REAL\ngig"), ("FlyerC", 1.7, 0.05, "FEST\n(lol)")):
        card = stand_in(s, items, f"{slot_name} Card", slot_name)
        s.box("Index Card", card, (-H + 0.036, y, gz + dz), (0.003, 0.11, 0.16), (0.97, 0.96, 0.9), rot=(-3, 0, 0), shadows=False)
        scrawl(s, card, "Card Text", (-H + 0.039, y, gz + dz), text, 0.034, ink, facing="+x", tilt=-3.0, font=MARKER)
    tally(s, items, (H - 0.012, 1.1, wz + 0.62), "-x")
    # A clock over the shelves, on the player's time.
    cx, cy, cz = 2.75, 2.45, D - 0.02
    s.box("Clock", items, (cx, cy, cz), (0.32, 0.03, 0.32), OFFWHITE, rot=(90, 0, 0), shape="Cylinder", rough=0.5)
    s.box("Clock Rim", items, (cx, cy, cz + 0.005), (0.35, 0.02, 0.35), BLACK, rot=(90, 0, 0), shape="Cylinder", rough=0.5)
    for k in range(12):
        a = math.radians(k * 30)
        s.box(f"Clock Tick {k}", items, (cx + 0.13 * math.sin(a), cy + 0.13 * math.cos(a), cz - 0.016), (0.006, 0.02 if k % 3 == 0 else 0.01, 0.003),
              BLACK, rot=(0, 0, -k * 30), shadows=False)
    clock_hands(s, items, (cx, cy, cz - 0.016), "-z", 0.15)


def moving_in(s, items):
    """The first visit: the basement's boxes by the house door, and the dolly that brought them."""
    boxes = when(s.group("Moving Boxes", items), "MovingIn")
    textured(s.box("Box Drums", boxes, (-2.45, 0.24, 0.1), (0.6, 0.48, 0.48), (1, 1, 1), rot=(0, 10, 0), rough=0.9), "BoxDrums")
    textured(s.box("Box Stuff", boxes, (-2.4, 0.66, 0.12), (0.44, 0.36, 0.4), (1, 1, 1), rot=(0, -6, 0), rough=0.9), "BoxStuff")
    textured(s.box("Box Fragile", boxes, (0.5, 0.2, 1.3), (0.5, 0.4, 0.42), (1, 1, 1), rot=(0, 25, 0), rough=0.9), "BoxFragile")
    textured(s.box("Box Cables 2", boxes, (0.95, 0.2, 1.05), (0.42, 0.4, 0.42), (1, 1, 1), rot=(0, -15, 0), rough=0.9), "BoxCables")
    dolly = s.group("Dolly", boxes, (-1.2, 0.0, 0.7))
    rod(s, dolly, "Dolly Rail L", (-0.18, 0.05, 0.0), (-0.18, 1.2, 0.25), 0.03, (0.75, 0.1, 0.08), metallic=0.5)
    rod(s, dolly, "Dolly Rail R", (0.18, 0.05, 0.0), (0.18, 1.2, 0.25), 0.03, (0.75, 0.1, 0.08), metallic=0.5)
    s.box("Dolly Plate", dolly, (0.0, 0.03, -0.1), (0.42, 0.02, 0.22), STEEL, metallic=0.7)
    for w in (-0.22, 0.22):
        s.box(f"Dolly Wheel {w}", dolly, (w, 0.1, 0.05), (0.2, 0.05, 0.2), BLACK, rot=(0, 0, 90), shape="Cylinder")


def front(s, geo, items, lights):
    """The house door (open a crack, the kitchen light on), the extras, a fill."""
    s.slab("House Door Frame", geo, -3.2, -2.3, 0.0, 2.1, -1.62, -1.55, (0.75, 0.7, 0.62), rough=0.6)
    door = s.group("House Door", geo, (-3.15, 0.0, -1.55))
    door.components[0]["Rotation"] = [0.0, 35.0, 0.0]
    s.box("Door", door, (0.42, 1.03, 0.0), (0.84, 2.05, 0.04), (0.72, 0.68, 0.6), rough=0.6)
    light(s, lights, "Kitchen", (-2.75, 1.8, -2.1), color=(1.0, 0.82, 0.58), intensity=6.0, range_=4.5)
    light(s, geo, "Fill", (0.4, 1.7, 0.55), color=(1.0, 0.74, 0.51), intensity=5.4, range_=5.5)
    rug = slot(s, items, "Rug", "Rug", view=(0.9, 2.1, -2.6))
    textured(s.box("Rug", rug, (0.0, 0.008, 4.7), (2.6, 0.01, 2.3), WHITE, rough=1.0, shadows=False), "RugRed")
    bag = slot(s, items, "Stick Bag", "StickBag")
    s.prop("Bag", bag, "Assets/Models/Venue/CanvasStickBag.obj", (0.98, 0.016, 4.62), yaw=8)
    spare = slot(s, items, "Spare Cymbal", "CymbalStand")
    rod(s, spare, "Stand", (-1.0, 0.0, 5.5), (-1.0, 1.18, 5.5), 0.025, CHROME, metallic=0.9)
    for i in range(3):
        angle = math.tau * i / 3
        rod(s, spare, f"Stand Foot {i}", (-1.0, 0.24, 5.5),
            (-1.0 + 0.23 * math.cos(angle), 0.014, 5.5 + 0.23 * math.sin(angle)), 0.018, CHROME, metallic=0.9)
    s.prop("Cymbal", spare, "Assets/Models/Instruments/Runtime/Crash1.obj", (-1.0, 1.18, 5.5))
    neon = slot(s, items, "Neon Sign", "Neon")
    # Bent garage-sign tubing: a heartbeat between two straight runs.
    points = [(-0.39, 0), (-0.15, 0), (-0.08, 0.06), (-0.02, -0.10), (0.055, 0.12), (0.12, 0), (0.39, 0)]
    for i, ((ax, ay), (bx, by)) in enumerate(zip(points, points[1:])):
        rod(s, neon, f"Pulse Tube {i}", (-2.6 + ax, 2.3 + ay, D - 0.05), (-2.6 + bx, 2.3 + by, D - 0.05),
            0.018, WHITE, emissive=(0.96, 0.19, 0.09), emissive_intensity=5, shadows=False)
    light(s, neon, "Sign Glow", (-2.6, 2.3, D - 0.24), color=(1, 0.35, 0.16), intensity=0.45, range_=1.65)
    foam = slot(s, items, "Acoustic Foam", "Foam")
    for i in range(4):
        for j in range(3):
            textured(s.box(f"Foam {i}.{j}", foam, (-H + 0.04, 1.0 + j * 0.5, -0.25 + i * 0.5),
                           (0.06, 0.46, 0.46), WHITE, rough=1.0, shadows=False), "FoamWedge")
    desk = slot(s, items, "Mixing Desk", "Desk")
    s.prop("Recording Case", desk, "Assets/Models/Venue/FlightCaseWide.obj", (1.1, 0, 1.41), yaw=-8)
    case_top = s.group("Recording Gear", desk, (1.1, 0.60, 1.41))
    case_top.components[0]["Rotation"] = [0, -8, 0]
    s.prop("Four Track", case_top, "Assets/Hideout/Models/Portastudio.obj", (-0.13, 0, 0))
    s.prop("Demo Cassettes", case_top, "Assets/Hideout/Models/DemoTapes.obj", (0.39, 0, 0.075), yaw=12)
    s.prop("Headphone Interface", case_top, "Assets/Hideout/Models/AudioInterface.obj", (0.36, 0, -0.11))


def band(s, items):
    """Where the band hangs out once it's hired (HideoutMember): the bassist and the keys player
    on the couch with the cat, the guitarist and the singer (on their phone) on the floor in front of
    the couch's near end, low enough not to hide the right wall's records and trophies."""
    drummer_head = (0.0, 1.15, 5.15)
    pos, yaw = couch_seat((3.2, 0.0, 2.1), 90.0, -0.7, back=0.02)
    member(s, items, "bass", pos, yaw, "Lounge", seat_height=0.68, look_at=drummer_head)
    pos, yaw = couch_seat((3.2, 0.0, 2.1), 90.0, -0.15, back=0.02)
    member(s, items, "keys", pos, yaw, "Lounge", seat_height=0.68, phone=True, look_at=drummer_head)
    member(s, items, "guitar", (2.15, 0.0, 0.7), -27.0, "Floor", seat_height=0.1, look_at=drummer_head)
    member(s, items, "vocals", (2.0, 0.0, 1.8), -25.0, "Floor", seat_height=0.1, phone=True, look_at=drummer_head)


def collection(s, items):
    """The player's own records (Tools/Hideout/records_dress.py), each storage unit's furniture
    appearing with the unit, on the right wall under the trophies (the menu's COLLECTION: Docs/
    Hideout-and-Progression.md -> The garage): three milk crates on the floor (the first records in
    a blue one, a red one beside it, then a blue crate of tapes), and once the cabinet's in, a plank
    on stacked cinder blocks over them with records on it, level with the library's shelf. The
    first tapes piled on the amp, a shoebox of them on the floor in front of the crates. The five
    most played stand on a plank ledge over the boombox."""
    shows = s.group("Collection", items)
    wall = H                       # the right wall's face
    z0, z1 = 4.62, 6.12            # the plank's ends (the library's shelf stops at 4.6, the trophies' tally is over it)
    plank_top = 0.594
    ledge_wall(s, shows, "Most Played", (wall, 2.32, 2.5), "-x", count=5, spacing=0.36)
    tape_pile(s, shows, "Loose Tapes", (1.42, 0.95, 4.83))     # on the amp head
    shoebox(s, shows, "Shoebox Of Tapes", (2.93, 0.0, 5.9), yaw=100.0)
    # The crates stand out from under the plank a little, so their front records show.
    cx = wall - 0.4
    record_milk_crate(s, shows, "First Crate", (cx, z0 + 0.4), "vinyl-lean", capacity=5, model="CrateBlue", yaw=90.0)
    record_milk_crate(s, shows, "Second Crate", (cx, z0 + 0.75), "vinyl-crate", capacity=15, model="CrateRed", yaw=90.0)
    tape_crate(s, shows, "Crate Of Tapes", (cx, z0 + 1.1))
    # A clamp lamp on the roof joist over the crates (the wall is dark at night), clear of the
    # trophies' frames and out of the records station's shot.
    jz = -1.2 + 8 * 0.87           # the ninth roof joist
    eye, aim = (wall - 0.55, 2.52, jz), (wall - 0.3, 0.3, 5.45)
    s.box("Lamp Clamp", shows, (wall - 0.55, TOP - 0.19, jz), (0.04, 0.05, 0.04), (0.15, 0.15, 0.16), metallic=0.5, rough=0.5)
    rod(s, shows, "Lamp Arm", (wall - 0.55, TOP - 0.19, jz), (eye[0], eye[1] + 0.05, eye[2]), 0.012, (0.15, 0.15, 0.16), metallic=0.5)
    lamp = s.entity("Clamp Lamp", shows, eye, look_rotation(eye, aim))
    s.box("Lamp Shade", lamp, (0.0, 0.0, 0.0), (0.13, 0.1, 0.13), (0.72, 0.73, 0.75), rot=(90.0, 0.0, 0.0), shape="Cylinder",
          metallic=0.6, rough=0.35)
    s.box("Lamp Bulb", lamp, (0.0, 0.0, 0.035), (0.055, 0.055, 0.055), (1.0, 0.9, 0.7), shape="Sphere", emissive=(1.0, 0.85, 0.6),
          emissive_intensity=6.0, shadows=False)
    light(s, shows, "Clamp Lamp Light", eye, kind="Spot", color=(1.0, 0.84, 0.62), intensity=6.0, range_=3.4,
          rot=look_rotation(eye, aim), inner=34.0, outer=64.0)
    # The cabinet: a plank on cinder blocks three high, the crates under it.
    at = (wall - 0.11, plank_top, z0 + 0.76)
    cab = record_face_out(s, shows, "Plank Records Face Out", at, "-x", "vinyl-cabinet", 4, lean=12.0)

    def local(p):                  # room space to the cabinet marker's (its children are placed relative to it)
        return tuple(round(p[i] - at[i], 4) for i in range(3))
    record_row(s, shows, "Plank Records", (wall - 0.185, plank_top, z0 + 1.18), (0.0, 0.0, -1.0), "vinyl-cabinet", 16, spacing=0.014)
    for k, z in enumerate((z0 + 0.12, z1 - 0.12)):
        for level in range(3):
            cinder_block(s, cab, f"Leg {k}.{level}", local((wall - 0.2 - 0.012 * ((level + k) % 2), 0.095 + 0.19 * level, z)),
                         yaw=(2.0 if level % 2 else -1.5))
    plank = s.box("Plank", cab, local((wall - 0.2, plank_top - 0.012, (z0 + z1) / 2)), (0.4, 0.024, z1 - z0), (1, 1, 1),
                  rot=(0.3, 0.0, 0.0), rough=0.85)
    textured(plank, "Plywood", (0.25, (z1 - z0) / 1.2), tint=PLANK)
    cinder_block(s, cab, "Bookend", local((wall - 0.2, plank_top + 0.095, z1 - 0.12)), yaw=0.0)
    s.box("Record Mailer", cab, local((wall - 0.2, plank_top + 0.025, z0 + 0.28)), (0.34, 0.05, 0.34), CARDBOARD, rot=(0.0, 8.0, 0.0), rough=0.9)


def tape_crate(s, parent, name, centre):
    """A milk crate of tapes (tape-crate, 20): two rows of ten standing in it on a board laid
    halfway down, fanned back as in the shoebox so the J-cards show from above, to the room
    (-x). The board alone until the shoebox is full."""
    x, z = centre
    floor = 0.165
    first = None
    for i, dz in enumerate((-0.062, 0.062)):
        e = record_display(s, parent, f"{name} {i}", (x, floor, z + dz), mode="Tapes", unit="tape-crate", capacity=10,
                           along=(1.0, 0.0, 0.0), spacing=0.02, lean=38.0, covers=0)
        if first is None:
            first = e
            milk_crate(s, e, "Milk Crate", (0.0, 0.165 - floor, -dz), (0.34, 0.33, 0.34), "CrateBlue")
            s.box("Crate Board", e, (0.0, -0.006, -dz), (0.3, 0.012, 0.3), (0.42, 0.36, 0.28), rough=0.9)
    return first


def arcade_and_band(s, items, stations, marks):
    """The front-end menu's parts of the room (Docs/Hideout-and-Progression.md -> The garage):
    ARCADE is the back-left corner (the slot cabinet and a mic stand beside it for VOCAL TEST), BAND
    the lounge on the right (the couch, the wishlist past its end) with the bedsheet banner on the
    door tracks. Each category has its view (HideoutZone): the eye a step from the overview's, so
    moving between them reads as a head turn, and the category's props right of the menu's list."""
    # The mic stand the singer tries out the vocal test on, its mic toward the room.
    s.prop("Vocal Test Mic", items, "Assets/Models/Instruments/Runtime/MicStand.obj", MIC, yaw=180.0)
    mic = (MIC[0], 1.52, MIC[2] - 0.17)
    station(s, stations, "Vocal Test", "VocalTest", mic, (0.55, 0.1, -1.4), 40, label_at=(mic[0], 1.85, mic[2]))
    # The band: the lounge (picked, the band panel opens over the overview); its name: the bedsheet.
    station(s, stations, "The Band", "Band", (2.75, 1.05, 1.6), (-1.6, 0.35, -1.4), 50, label_at=(2.75, 1.15, 1.6))
    station(s, stations, "Band Name", "BandName", (0.0, 2.05, D - 0.27), (0.2, -0.1, -2.6), 45, label_at=(0.95, 2.2, D - 0.27))
    # The views, one per category (FrontEnd.json's zones). The overview's eye is (0.2, 1.62, -1.5).
    zone(s, marks, "play", (0.0, 1.62, -1.5), (-4.17, 1.41, 2.81), 70.0)
    zone(s, marks, "collection", (-0.2, 1.9, -1.5), (1.99, 1.43, 4.07), 42.0)
    zone(s, marks, "arcade", (0.5, 1.62, -1.5), (-2.72, 1.83, 3.56), 34.0)
    zone(s, marks, "band", (0.6, 1.65, -1.5), (0.5, 1.34, 4.49), 58.0)
    zone(s, marks, "settings", (0.2, 1.62, -1.5), (0.04, 0.78, 4.44), 40.0)


def auto_shop(s, items):
    """The old two-tone service bay. The bedsheet is strung between the garage door tracks."""
    shop = s.group("Service Bay", items)
    for side in (-1, 1):
        for y, h, colour in ((.45, .9, (.055, .19, .22)), (.97, .08, (.74, .21, .075)),
                             (1.045, .026, (.82, .51, .13))):
            for at, size in (((side*(H-.002), y, 2.8), (.005, h, 8.8)),
                             ((side*2.835, y, D-.002), (1.93, h, .005))):
                textured(s.box(f"Shop Paint {side} {y}", shop, at, size, WHITE, shadows=False),
                         "Drywall", (max(size[0], size[2])*.82, h*.82), tint=colour)
        # Angle brackets carry the track under the joists and take the tension on the sheet.
        x = side * (DOOR + .04)
        for z in (4.89, 6.63):
            rod(s, shop, "Track Brace", (x, 2.52, z), (x+side*.22, 2.75, z), .026, STEEL, metallic=.6)
            s.box("Track Hanger", shop, (x, 2.63, z), (.032, .25, .044), STEEL, metallic=.6)
        for y in (1.54, 2.56):
            clip = (side*1.26, y + side*.022, D-.265)
            rod(s, shop, "Bungee", clip, (x, y-.04, D-.065), .017, BLACK)
            s.box("Spring Clip", shop, clip, (.064, .088, .03), PLASTIC_RED, rot=(0, 0, side*14))
    # A little light reflected off the door, especially on the sheet and the family photo.
    light(s, shop, "Door Spill", (-.62, 2.13, 5.89), color=(1, .75, .43), intensity=1.75, range_=2.95)
    # The boombox shelf is bolted to the wall over the couch.
    for z in (2.055, 2.945):
        rod(s, shop, "Shelf Brace", (H-.025, 1.24, z), (H-.313, 1.44, z), .022, STEEL)
        s.box("Shelf Mount", shop, (H-.015, 1.335, z), (.02, .21, .04), STEEL)
    light(s, shop, "Couch Bounce", (2.37, 1.55, 2.8), color=(1, .62, .32), intensity=2.8, range_=3.6)
    light(s, shop, "Workshop Bounce", (-2.38, 1.4, 2.95), color=(.54, .8, 1), intensity=2.7, range_=3.6)


def gig_souvenirs(s, items):
    # The Dead End and the birthday gig are separate ways to get the garage.
    birthday = journey(s.group("Backyard Party Favours", items), gig="backyard-party")
    for x in (-3.73, .13):
        flags = s.prop("Birthday Bunting", birthday, "Assets/Hideout/Models/BirthdayFlags.obj", (x, 2.77, 2.23))
        motion(flags, "Sway", amount=4, speed=.17, axis=(1, 0, 0), phase=.2 if x < 0 else .67)

    pool = journey(s.group("Dead End Pool Light", items, (-3.34, 2.265, 2.61)), story="s04-dive-bar")
    s.prop("Green Shades", pool, "Assets/Models/Venue/PoolTableLamp.obj", (0, 0, 0), yaw=90, scale=.82)
    rod(s, pool, "Brass Rail", (0, .084, -.5), (0, .084, .5), .033, GOLD, metallic=.7)
    for z in (-.476, .476):
        rod(s, pool, "Lamp Chain", (0, .085, z), (0, .63, z), .012, STEEL, metallic=.6)
    for z in (-.476, 0, .476):
        s.box("Diffuser", pool, (0, -.05, z), (.315, .01, .315), WHITE, shape="Cylinder",
              emissive=(1, .8, .44), emissive_intensity=2.25, shadows=False)
    light(s, pool, "Pool Light", (0, -.08, 0), color=(1, .76, .36), intensity=1.8, range_=2)

    # The second song at the Legion is the walk through the rain. The cousins' photo
    # doesn't come home until the last song. It goes on the sheet above the kit.
    wet = journey(s.group("Back From The Cemetery", items), story="s05-legion", songs=2)
    umbrella = s.prop("Wet Umbrella", wet, "Assets/Hideout/Models/LegionUmbrella.obj", (-2.93, 0, 3.55))
    umbrella.components[0]["Rotation"] = [0, 0, 11]
    s.box("Drip Tray", wet, (-2.96, .005, 3.55), (.31, .008, .25), STEEL, shape="Cylinder", rough=.2)

    # The orange rentals make it off the rail in song three. The two pools of colour
    # start with the first pair of regulars and spread to the other side in song two.
    skates = journey(s.group("Orange Rentals", items), story="s06-roller-rink", songs=3)
    for x, yaw in ((2.427, -83), (2.605, -104)):
        s.prop("Quad Skate", skates, "Assets/Hideout/Models/OrangeRental.obj", (x, 1.73, D-.25), yaw=yaw)
    for side, song, colour in ((-1, 1, (.1, .71, 1)), (1, 2, (1, .155, .39))):
        rink = journey(s.group("Rink Lights", items), story="s06-roller-rink", songs=song)
        x = side * 1.89
        s.box("Tube Housing", rink, (x, 1.39, D-.051), (.061, 1.98, .059), BLACK)
        rod(s, rink, "Lane Light", (x, .43, D-.087), (x, 2.35, D-.087), .032, WHITE,
            emissive=colour, emissive_intensity=4.8, shadows=False)
        glow = light(s, rink, "Lane Spill", (x, 1.56, D-.46), color=colour, intensity=1.85, range_=2.75)
        motion(glow, "Pulse", amount=.39, speed=.18, phase=song*.5, music=True)

    # Carbon copies of the pledge slips accumulate on the lip of the radio shelf.
    calls = ("night shift\nfirst call!", "campus MC\nline two", "halfway\nto rent", "all five\nringing!", "RENT\nPAID")
    for i, words in enumerate(calls):
        slip = journey(s.entity("Pledge Slip", items, (H-.364, 1.405, 2.87-.185*i), (3*(-1)**i, 90, 0)),
                       story="s07-pledge-drive", songs=i+1)
        s.box("Carbon Copy", slip, (0, 0, 0), (.161, .129, .003), (.96, .83, .52), shadows=False)
        scrawl(s, slip, "Caller", (0, -.009, -.003), words, .023, (.12, .14, .27), font=MARKER)
        s.box("Tape", slip, (0, .058, -.003), (.063, .025, .002), OFFWHITE, rot=(0, 0, 4), shadows=False)


def arrivals(s, items):
    """Small habits that identify each person even before the camera gets to the couch."""
    for x, z in ((2.16, 4.52), (2.55, 4.74)):
        s.prop("Instrument Stand", items, "Assets/Hideout/Models/InstrumentRest.obj", (x, 0, z))
    # Tape out the audition area at the edge of the bar rug. The pedals replace the tape.
    tryout = journey(s.group("Tryout", items), story="s04-dive-bar")
    mark = journey(s.group("Room For One More", tryout), seat="guitar", invert=True)
    tape_outline(s, mark, "Pedal Space", (1.54, .015, 4.06), .66, .36)
    scrawl(s, mark, "The Cut", (1.54, .018, 4.06), "WATCH FOR\nTHE NOD", .061, WHITE, facing="up", font=MARKER)
    hired = journey(s.group("Bass Ad Replaced", items), seat="bass")
    poster(s, hired, "Practice Times", "Notebook", (-H+.034, 1.52, 2.1), .27, .36, "+x", tilt=2.5)
    scrawl(s, hired, "Keep It Down", (-H+.039, 1.52, 2.1), "TUES + THURS\n6 to 9\n\nshut the door\nafter eight", .029,
           (.06, .12, .2), facing="+x", tilt=2.5)
    journey(s.prop("Cafe Apron", items, "Assets/Hideout/Models/ShiftApron.obj", (1.82, .952, 4.577), yaw=-8),
            seat="bass", candidate="jules")
    journey(s.box("Ness' Kick Mark", items, (0, .033, 4.049), (.65, .002, .045), WHITE, shadows=False),
            seat="bass", candidate="ness")
    journey(s.prop("Rory's Strap", items, "Assets/Hideout/Models/FrayedStrap.obj", (2.16, 0, 4.52)),
            seat="guitar", candidate="rory")
    for who, colour in (("kit", PLASTIC_RED), ("sol", (.98, .57, .1))):
        sleeve = journey(s.entity("Mic Sleeve", items, (-.91, 0, 4.20), (0, 155, 0)), seat="vocals", candidate=who)
        rod(s, sleeve, "Grip Tape", (0, 1.486, -.001), (0, 1.513, -.075), .054, colour)
        rod(s, sleeve, "Stand Tape", (0, .885, 0), (0, 1.013, 0), .025, colour)


def build_garage():
    s = Scene(seed=2102)
    root = s.group("Hideout Garage")
    geo = s.group("Room", root)
    items = s.group("Things", root)
    stations = s.group("Stations", root)
    lights = s.group("Lights", root)
    marks = s.group("Markers", root)
    shell(s, geo)
    door(s, geo, lights, items)
    kit_area(s, geo, items, stations, lights)
    party_lights(s, lights)
    # Shop clamp on the door track: warm cross-light on faces, cool spill through the door behind.
    eye = (-1.78, 2.43, 4.46)
    aim = look_rotation(eye, (0.35, 0.85, 4.97))
    clamp = s.prop("Borrowed Work Lamp", items, "Assets/Models/Venue/ClampLamp.obj", eye)
    clamp.components[0]["Rotation"] = aim
    light(s, lights, "Rehearsal Work Light", eye, kind="Spot", color=(1.0, 0.61, 0.33),
          intensity=38, range_=6.8, inner=20, outer=40, rot=aim, shadows=True, volumetric=0.55)
    workbench(s, geo, items, stations, lights)
    pass_row = left_side(s, geo, items, stations)
    right_side(s, geo, items, stations, lights)
    front(s, geo, items, lights)
    wishlist(s, items, stations)
    stand_ins(s, items)
    moving_in(s, items)
    tone = s.group("Room Tone", root)
    sound(s, tone, "Tube Buzz", (1.4, 2.44, 2.2), "TubeBuzz", volume=0.12, near=0.4, far=4.5)
    sound(s, tone, "Fan Whir", (-1.6, 0.64, 4.9), "FanWhir", volume=0.35, near=0.6, far=6.0)
    # Start just inside the jamb. The whole glide stays this side of the house wall.
    view(s, marks, (0.2, 1.62, -1.5), (0.0, 1.0, 5.2), 60.0, intro_eye=(-2.75, 1.65, -1.24), intro_target=(-0.4, 1.0, 3.0))
    band(s, items)
    later(s, lambda: s.prop("Extension Reel", items, "Assets/Hideout/Models/ExtensionReel.obj", (-H + 0.39, 0.25, 4.69), yaw=12))
    later(s, lambda: collection(s, items))
    # The records station: the camera on the crates and the plank from the room, aimed at the
    # storage's back end so the run of it sits right of the panel; the tag just over the crates.
    later(s, lambda: records_station(s, stations, (3.4, 0.5, 5.6), (-2.3, 0.75, -0.5), 55.0, label_at=(3.45, 0.95, 5.35)))
    # The story's keepsakes (Tools/Hideout/story_items.py): the basement's (the crate by the house
    # door, the transfer and the tip on the gig board, the brushes on the bench), the bar's rug under
    # the kit with the garage key on the door track, the cousins' photo on the sheet, the mirror ball.
    later(s, lambda: place_all(s, items, {
        "milk-crate": ((-3.3, 0.0, -0.2), -90.0),
        "drilled-loonie": ((-H + 0.031, 1.875, 2.04), -90.0),
        "espresso-tin": ((-H + 0.4, 0.92, 3.6), 30.0),
        "bar-rug": ((0.0, 0.02, 4.75), 0.0, {"key": (1.79, 1.33, D - 0.06)}),
        "family-photo": ((0.95, 1.68, D - 0.253), 0.0),
        "mirror-ball": ((-1.2, TOP, 3.2), 0.0),
    }))
    # The starter kit's place: the drummer's kit, which the room builds as it loads (a marker with
    # nothing under it, for the new items' tour and the wishlist's SHOW ME).
    later(s, lambda: slot(s, items, "Starter Kit", "Kit", (0.0, 0.75, 4.65), view=(0.3, 0.6, -2.3)))
    # DRUM ROLL, the slot machine: against the back wall in the left corner, past the tool chest,
    # under the neon's place, turned a little to the room; its station in the stations group.
    later(s, lambda: slot_machine(s, stations, SLOTS, yaw=SLOTS_YAW, glow=1.0, station_parent=stations,
                                 label_at=(SLOTS[0], 2.05, SLOTS[2] - 0.1)))
    # The front-end menu's parts of the room (DRU-118): the mic stand for VOCAL TEST, the band's
    # stations and a view for each category.
    later(s, lambda: arcade_and_band(s, items, stations, marks))
    later(s, lambda: auto_shop(s, items))
    later(s, lambda: gig_souvenirs(s, items))
    later(s, lambda: arrivals(s, items))
    later(s, lambda: tour_passes(s, items, pass_row, -90))
    return s
