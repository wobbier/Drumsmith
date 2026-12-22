"""Build the hideout's small props in scene metres. Run with Python 3."""
import math
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Venues"))
from set_pieces import cabinet, door_panel, opener, organ, pa_top, pail, rotary_cabinet
from laundry import SHIRTS, clothesline, hanging_shirt
from basement_props import cafe_breakfast, floor_heater, furnace, home_video, mini_fridge, practice_leads, service_runs, water_heater
from garage_props import bench_vise, garage_details, portable_tv, portastudio, push_mower, sleeping_tabby, ten_speed
from rehearsal_props import count_in_lamp, room_14_props, signed_head_hoop, tape_reel, tour_road_case
from studio_props import canopy, curtain, induction_ring, mic_loom, scarf_and_mug
from story_afterlife_mesh import Mesh, palette_png, write_mtl

FOLDER = Path(__file__).resolve().parents[2] / "Assets/Hideout/Models"


def milk_crate(name, plastic):
    # The pivot is at the centre so the same crate can stand open or be flipped for a table.
    mesh = Mesh(name)
    mesh.box((0, -0.152, 0), (0.323, 0.018, 0.323), plastic)
    for yaw in range(0, 360, 90):
        side = Mesh("side")
        for y, height in ((-0.142, 0.034), (0.046, 0.021), (0.146, 0.035)):
            side.box((0, y, 0.162), (0.34, height, 0.016), plastic)
        for x in (-0.151, 0.151):
            side.box((x, 0, 0.159), (0.022, 0.31, 0.018), plastic)
        # Side webs below the grip. The opening above them fits a whole hand.
        for x in (-0.105, 0, 0.105):
            for dx in (-0.049, 0.049):
                side.tube([(x + dx, -0.135, 0.16), (x - dx, 0.044, 0.16)], 0.007, plastic, sides=5)
        for x in (-0.106, 0.106):
            side.box((x, 0.096, 0.161), (0.064, 0.084, 0.016), plastic)
        mesh.merge(side, euler=(0, yaw, 0))
    return mesh


def laptop():
    mesh = Mesh("LaptopDeck")
    # Rounded metal stamping, tapered leading edge, black chiclet keys and a recessed trackpad.
    rings = []
    for y, inset in ((-0.01, 0.005), (-0.005, 0), (0.006, 0), (0.009, 0.003)):
        ring = []
        for angle in (0, 90, 180, 270):
            a = math.radians(angle + 45)
            x = math.copysign(0.16 - inset, math.cos(a))
            z = math.copysign(0.11 - inset, math.sin(a))
            for step in range(4):
                t = math.radians(angle + 30 * step)
                ring.append((x + 0.01 * math.cos(t), y, z + 0.01 * math.sin(t)))
        rings.append(list(reversed(ring)))
    mesh.loft(rings, "rail", cap_start=True, cap_end=True)
    mesh.box((0, 0.0095, 0.027), (0.305, 0.001, 0.116), "steel_dark")
    for row in range(5):
        for key in range(14):
            if row == 0 and 4 <= key <= 9:
                continue
            mesh.box(((key - 6.5) * 0.021, 0.011, -0.018 + 0.022 * row),
                     (0.018, 0.004, 0.017), "amp", taper=0.93)
    mesh.box((0, 0.011, -0.018), (0.12, 0.004, 0.017), "amp")
    mesh.box((0, 0.0095, -0.073), (0.09, 0.001, 0.052), "steel")
    for x in (-0.117, 0.117):
        mesh.tube([(x - 0.022, 0.012, 0.11), (x + 0.022, 0.012, 0.11)], 0.009, "steel_dark")
    return mesh


def cassette_radio(name, shell):
    mesh = Mesh(name)
    # Extrude the chamfered face along the depth. The live cones and display sit on its -X face.
    outline = [(-0.30, -0.13), (0.30, -0.13), (0.33, -0.10), (0.33, 0.094),
               (0.294, 0.13), (-0.294, 0.13), (-0.33, 0.094), (-0.33, -0.10)]
    rings = [[(x, y * scale, z * scale) for z, y in outline]
             for x, scale in ((0.11, 0.91), (0.098, 1), (-0.102, 1), (-0.11, 0.975))]
    # The YZ outline faces -X, the direction in which the rings advance.
    mesh.loft(rings, shell, cap_start=True, cap_end=True)
    for side in (-1, 1):
        z = side * 0.20
        # A stamped surround frames the live speaker cone without covering its travel.
        circle = [(-0.113, -0.012 + 0.095 * math.cos(math.tau * k / 32),
                   z + 0.095 * math.sin(math.tau * k / 32)) for k in range(33)]
        mesh.tube(circle, 0.004, "rail", sides=6, caps=False)
        for y in (-0.085, 0.06):
            mesh.lathe((-0.112, y, side * 0.299), [(0.004, -0.002), (0.004, 0)], "steel", sides=8, axis="x")
        mesh.tube([(0, 0.125, side * 0.235), (0, 0.159, side * 0.235),
                   (0, 0.17, side * 0.22)], 0.009, "steel_dark")
    mesh.box((-0.112, 0.034, 0), (0.003, 0.014, 0.15), "glass")
    for tick in range(13):
        mesh.box((-0.115, 0.034, (tick - 6) * 0.01), (0.001, 0.004 if tick % 3 else 0.009, 0.001), "paper")
    mesh.box((-0.116, 0.034, -0.024), (0.001, 0.013, 0.0025), "cone")
    mesh.box((-0.111, -0.025, 0), (0.004, 0.091, 0.157), "amp")
    mesh.box((-0.114, -0.014, 0), (0.003, 0.038, 0.108), "glass")
    for z in (-0.033, 0.033):
        mesh.lathe((-0.117, -0.014, z), [(0.011, -0.001), (0.011, 0.001)], "rail", axis="x")
    for key in range(6):
        mesh.box((-0.053, 0.132, (key - 2.5) * 0.024), (0.046, 0.014, 0.019),
                 "cab_red" if key == 5 else "rail", taper=0.89)
    for z in (-0.266, 0.266):
        mesh.lathe((0.024, 0.127, z), [(0.021, 0), (0.021, 0.014), (0.017, 0.017)], "steel_dark")
    mesh.tube([(0.076, 0.115, -0.258), (0.076, 0.252, 0.212)], [0.005, 0.003], "chrome")
    return mesh


def beanbag():
    mesh = Mesh("Beanbag", smooth=True)
    # Sewn gores bulge at the floor and sink towards the off-centre seat.
    profile = [(0.28, 0.018), (0.40, 0.072), (0.435, 0.17), (0.39, 0.29),
               (0.295, 0.36), (0.205, 0.31), (0.105, 0.235), (0.012, 0.215)]
    rings = []
    for radius, height in profile:
        ring = []
        for i in range(48):
            a = -math.tau * i / 48
            r = radius * (1 - 0.04 * math.cos(8 * a))
            ring.append((r * math.cos(a) + 0.04 * height, height + height**2 * math.sin(a) * 0.87,
                         r * math.sin(a) * 0.92 + 0.025 * math.cos(2 * a)))
        rings.append(ring)
    mesh.loft(rings, "velvet", cap_start=True, cap_end=True)
    for i in range(0, 48, 6):
        mesh.tube([ring[i] for ring in rings[:-1]], 0.003, "cab_dark", sides=5)
    return mesh


def engineer_chair():
    mesh = Mesh("EngineerChair", smooth=True)
    for leg in range(5):
        a = leg * 72
        spoke = Mesh("spoke")
        spoke.tube([(0, 0.17, 0), (0.18, 0.11, 0), (0.285, 0.075, 0)], [0.034, 0.024, 0.017], "steel_dark")
        spoke.lathe((0.28, 0.045, 0), [(0.035, -0.025), (0.043, -0.016), (0.043, 0.016), (0.035, 0.025)], "rubber", axis="z")
        mesh.merge(spoke, euler=(0, a, 0))
    mesh.lathe((0, 0, 0), [(0.055, 0.12), (0.046, 0.29), (0.028, 0.30), (0.028, 0.45)], "steel")
    mesh.blob((0, 0.475, 0), 1, "navy", scale=(0.267, 0.073, 0.25))
    mesh.tube([(0.12, 0.425, 0), (0.23, 0.45, 0), (0.26, 0.73, 0)], 0.024, "steel_dark")
    mesh.blob((0.232, 0.79, 0), 1, "navy", scale=(0.061, 0.25, 0.228))
    for z in (-0.242, 0.242):
        mesh.tube([(0.02, 0.44, z * 0.85), (0.05, 0.63, z), (-0.06, 0.63, z)], 0.016, "steel")
        mesh.blob((-0.015, 0.647, z), 1, "rubber", scale=(0.115, 0.021, 0.03))
    return mesh


def headphones():
    mesh = Mesh("Headphones", smooth=True)
    band = []
    for i in range(17):
        a = math.pi * i / 16
        band.append((0.091 * math.cos(a), -0.067 + 0.083 * math.sin(a), 0))
    mesh.tube(band, 0.011, "steel_dark", sides=8, squash=1.5)
    mesh.tube(band[3:-3], 0.015, "rubber", sides=8, squash=1.4)
    for sign in (-1, 1):
        for x, size, ink in ((0.091, 0.016, "steel"), (0.073, 0.016, "amp")):
            mesh.blob((sign * x, -0.079, 0), 1, ink, scale=(size, 0.048, 0.037))
    mesh.tube([(-0.09, -0.113, 0), (-0.102, -0.18, 0.017), (-0.076, -0.24, 0.028),
               (-0.027, -0.25, 0.021), (-0.012, -0.21, 0.004), (-0.012, -0.145, 0)], 0.002, "rubber", sides=6)
    return mesh


def demo_tapes():
    mesh = Mesh("DemoTapes")
    for i, (yaw, stripe) in enumerate(((-6, "cab_red"), (4, "iris"), (-2, "brass"))):
        tape = Mesh("tape")
        tape.box((0, 0.006, 0), (0.11, 0.012, 0.071), "steel_dark")
        tape.box((0, 0.006, -0.036), (0.103, 0.009, 0.002), "paper")
        tape.box((-0.031, 0.006, -0.0375), (0.028, 0.007, 0.001), stripe)
        tape.box((0, 0.0125, 0.005), (0.092, 0.001, 0.043), "bone")
        for x in (-0.023, 0.023):
            tape.lathe((x, 0.013, 0), [(0.008, 0), (0.008, 0.001)], "amp", sides=8)
        mesh.merge(tape, pos=(0.003 * i, 0.014 * i, 0), euler=(0, yaw, 0))
    return mesh


def extension_reel():
    mesh = Mesh("ExtensionReel")
    for x in (-0.09, 0.09):
        mesh.tube([(x, 0.195, 0), (x, 0.018, -0.105), (x, 0.012, 0.105),
                   (x, 0.195, 0)], 0.012, "steel_dark", sides=6)
        mesh.lathe((x, 0.19, 0), [(0.148, -0.008), (0.148, 0.008)], "cab_red", axis="x", sides=16)
    for i in range(7):
        mesh.lathe((-0.072 + i * 0.024, 0.19, 0), [(0.118, -0.012), (0.127, 0), (0.118, 0.012)],
                   "cone", axis="x", sides=16)
    mesh.lathe((0.10, 0.19, 0), [(0.047, -0.003), (0.041, 0.014)], "steel_dark", axis="x")
    mesh.tube([(0.10, 0.19, 0.087), (0.135, 0.19, 0.087)], 0.014, "rubber", sides=8)
    mesh.tube([(-0.09, 0.23, 0), (-0.09, 0.36, 0), (0.09, 0.36, 0),
               (0.09, 0.23, 0)], 0.012, "steel_dark", sides=6)
    return mesh


def pedalboard():
    mesh = Mesh("Pedalboard")
    mesh.box((0, 0.018, 0), (0.51, 0.036, 0.245), "amp")
    for z in (-0.117, 0.117):
        mesh.box((0, 0.028, z), (0.51, 0.021, 0.012), "rail")
    for i, colour in enumerate(("cab_red", "brass", "iris")):
        x = (i - 1) * 0.157
        mesh.box((x, 0.061, 0), (0.112, 0.05, 0.17), colour, taper=0.92)
        mesh.box((x, 0.09, -0.035), (0.086, 0.013, 0.065), "rubber")
        for dx in (-0.026, 0.026):
            mesh.lathe((x + dx, 0.086, 0.047), [(0.012, 0), (0.01, 0.015)], "steel_dark", sides=8)
        if i < 2:
            mesh.tube([(x + 0.052, 0.062, 0.025), (x + 0.068, 0.058, 0.045),
                       (x + 0.09, 0.058, 0.045), (x + 0.105, 0.062, 0.025)], 0.005, "rubber", sides=6)
    return mesh


def tape_deck():
    mesh = Mesh("ReelToReel")
    mesh.box((0, 0.155, 0), (0.40, 0.31, 0.18), "deck")
    mesh.box((0, 0.155, -0.091), (0.378, 0.295, 0.008), "rail")
    for x, radius in ((-0.093, 0.076), (0.093, 0.049)):
        mesh.lathe((x, 0.216, -0.10), [(radius, -0.012), (radius, 0.003)], "deck_dark", axis="z", sides=16)
        for angle in (0, 60, 120):
            mesh.box((x, 0.216, -0.115), (0.167, 0.015, 0.006), "chrome", euler=(0, 0, angle))
        rim = [(x + 0.082 * math.cos(i * math.tau / 16), 0.216 + 0.082 * math.sin(i * math.tau / 16),
                -0.115) for i in range(17)]
        mesh.tube(rim, 0.004, "chrome", sides=5, caps=False)
        mesh.lathe((x, 0.216, -0.119), [(0.014, -0.004), (0.017, 0.003)], "amp", axis="z", sides=8)
    mesh.tube([(-0.146, 0.163, -0.105), (-0.069, 0.102, -0.105), (0.059, 0.102, -0.105),
               (0.134, 0.19, -0.105)], 0.003, "deck_dark", sides=4)
    mesh.box((0, 0.109, -0.107), (0.085, 0.034, 0.028), "steel_dark")
    mesh.box((-0.099, 0.053, -0.097), (0.092, 0.043, 0.008), "paper")
    mesh.box((-0.104, 0.052, -0.102), (0.004, 0.03, 0.002), "cab_red", euler=(0, 0, -24))
    for i in range(5):
        mesh.box((0.016 + 0.03 * i, 0.049, -0.104), (0.024, 0.026, 0.02), "cab_red" if i == 4 else "amp")
    return mesh


def band_ring(mesh, outer, inner, bottom, top, ink, sides):
    # Hollow section with a continuous outer wall, lip, inner wall and underside.
    rings = []
    for radius, y in ((outer, bottom), (outer, top), (inner, top), (inner, bottom)):
        rings.append([(radius * math.cos(-i * math.tau / sides), y, radius * math.sin(-i * math.tau / sides))
                      for i in range(sides)])
    mesh.loft(rings + rings[:1], ink)


def tambourine():
    mesh = Mesh("Tambourine")
    for y in (0, 0.036):
        band_ring(mesh, 0.122, 0.113, y, y + 0.009, "wood", 24)
    for i in range(8):
        segment = Mesh("jingles")
        segment.box((0.109, 0.023, 0.044), (0.009, 0.03, 0.033), "wood", euler=(0, -22.5, 0))
        segment.lathe((0.116, 0, 0), [(0.002, 0.008), (0.002, 0.037)], "steel", sides=6)
        for y in (0.017, 0.028):
            segment.lathe((0.116, y, 0), [(0.007, -0.003), (0.023, 0), (0.01, 0.002)], "brass", sides=10)
        mesh.merge(segment, euler=(0, 45 * i, 0))
    return mesh


def egg_shaker():
    mesh = Mesh("EggShaker")
    mesh.lathe((0, 0.026, 0), [(0.009, -0.038), (0.022, -0.026), (0.026, -0.01),
                                (0.024, 0.01), (0.017, 0.03), (0.006, 0.039)], "cab_red", axis="z")
    mesh.lathe((0, 0.026, 0), [(0.026, -0.008), (0.0258, -0.004)], "bone", axis="z")
    return mesh


def booth_mic():
    mesh = Mesh("RibbonMic")
    mesh.tube([(0, 0, 0), (0, 0.027, 0)], 0.012, "steel_dark", sides=8)
    mesh.tube([(-0.036, 0.095, 0), (-0.036, 0.038, 0), (-0.023, 0.025, 0),
               (0.023, 0.025, 0), (0.036, 0.038, 0), (0.036, 0.095, 0)], 0.005, "rail", sides=6)
    mesh.lathe((0, 0, 0), [(0.016, 0.047), (0.028, 0.059), (0.028, 0.151), (0.022, 0.167)],
               "grille", sides=12)
    for i in range(6):
        mesh.lathe((0, 0, 0), [(0.029, 0.086 + i * 0.012), (0.029, 0.09 + i * 0.012)], "rail")
    mesh.tube([(-0.039, 0.095, 0), (0.039, 0.095, 0)], 0.007, "brass", sides=8)
    return mesh


def mini_keys():
    mesh = Mesh("MiniKeys")
    mesh.box((0, 0.025, 0), (0.54, 0.05, 0.19), "steel_dark", taper=0.98)
    for i in range(15):
        x = -0.161 + 0.029 * i
        mesh.box((x, 0.053, -0.028), (0.027, 0.012, 0.107), "drum_skin")
        if i < 14 and i % 7 in (0, 1, 3, 4, 5):
            mesh.box((x + 0.0145, 0.065, -0.006), (0.015, 0.014, 0.067), "amp")
    for i in range(6):
        mesh.box((-0.222, 0.051, -0.055 + 0.018 * i), (0.05, 0.003, 0.006), "black")
    for i in range(4):
        mesh.box((-0.149 + 0.027 * i, 0.052, 0.057), (0.019, 0.006, 0.014), "cab_red")
    mesh.box((0.058, 0.051, 0.057), (0.072, 0.004, 0.026), "glass")
    return mesh


def snare_case():
    mesh = Mesh("SnareCase")
    mesh.lathe((0, 0, 0), [(0.181, 0), (0.20, 0.016), (0.201, 0.184),
                            (0.209, 0.188), (0.209, 0.223), (0.193, 0.232)], "navy", sides=16)
    for x in (-0.097, 0.097):
        mesh.box((x, 0.185, -0.172), (0.026, 0.048, 0.017), "rail", euler=(0, -30 if x < 0 else 30, 0))
    mesh.tube([(-0.051, 0.126, -0.19), (-0.047, 0.11, -0.222), (0.047, 0.11, -0.222),
               (0.051, 0.126, -0.19)], 0.009, "rubber", sides=6)
    return mesh


def gaffer_roll():
    mesh = Mesh("GafferRoll")
    band_ring(mesh, 0.051, 0.038, 0, 0.046, "soot", 16)
    band_ring(mesh, 0.038, 0.035, 0, 0.046, "bone", 16)
    mesh.box((0.047, 0.001, -0.036), (0.048, 0.002, 0.022), "soot", euler=(0, 33, 0))
    return mesh


def drum_key():
    mesh = Mesh("DrumKey")
    mesh.tube([(-0.024, 0.006, 0.017), (0.024, 0.006, 0.017)], 0.005, "chrome", sides=8)
    mesh.tube([(0, 0.006, 0.017), (0, 0.007, -0.025)], [0.004, 0.007], "rail", sides=8)
    return mesh


def audio_interface():
    mesh = Mesh("AudioInterface")
    mesh.box((0, 0.027, 0), (0.175, 0.054, 0.115), "cab_dark")
    mesh.box((0, 0.026, -0.058), (0.168, 0.046, 0.004), "steel_dark")
    for x in (-0.061, -0.024):
        mesh.lathe((x, 0.027, -0.061), [(0.014, -0.002), (0.014, 0.001)], "rail", axis="z")
        mesh.lathe((x, 0.027, -0.064), [(0.009, -0.001), (0.009, 0.001)], "black", axis="z")
    mesh.lathe((0.054, 0.027, -0.062), [(0.016, -0.013), (0.017, 0.002)], "chrome", axis="z")
    for i in range(4):
        mesh.box((0.005 + i * 0.006, 0.032, -0.061), (0.003, 0.011, 0.003), "brass" if i == 3 else "sign_green")
    return mesh


def busking_bucket():
    mesh = Mesh("BuskingBucket")
    mesh.lathe((0, 0, 0), [(0.159, 0), (0.161, 0.007), (0.157, 0.017),
                            (0.151, 0.023), (0.121, 0.372), (0.117, 0.38)], "cone", sides=32)
    # The wire bail rests against the inverted pail.
    bail = [(0.15 * math.cos(t), 0.057 + 0.148 * math.sin(t), -0.15 * math.sin(t))
            for t in (math.pi * i / 24 for i in range(25))]
    mesh.tube(bail, 0.003, "rail")
    mesh.tube(bail[10:15], 0.007, "bone")
    mesh.box((0, 0.381, 0), (0.16, 0.002, 0.046), "soot", euler=(0, 30, 0))
    for start, end in (((-0.12, 0.388, -0.08), (0.14, 0.388, 0.06)),
                       ((-0.10, 0.394, -0.04), (0.13, 0.398, 0.10))):
        shaft = [tuple(a + (b - a) * t for a, b in zip(start, end))
                 for t in (0, 0.02, 0.70, 0.94, 0.97, 1)]
        mesh.tube(shaft, [0.005, 0.007, 0.007, 0.003, 0.005, 0.002], "bone")
    return mesh


def espresso_brush_tin():
    mesh = Mesh("EspressoBrushTin")
    band_ring(mesh, 0.042, 0.040, 0, 0.109, "cab_red", 32)
    mesh.lathe((0, 0, 0), [(0.041, 0), (0.041, 0.003)], "steel_dark", sides=32)
    for y in (0.003, 0.105):
        band_ring(mesh, 0.044, 0.039, y, y + 0.004, "rail", 32)
    band_ring(mesh, 0.0425, 0.042, 0.052, 0.085, "bone", 32)
    # A coffee bean and its curved crease on the paper band.
    mesh.blob((0, 0.069, -0.042), 1, "deck_dark", scale=(0.010, 0.013, 0.002))
    mesh.tube([(-0.003, 0.060, -0.044), (0.001, 0.069, -0.044),
               (0.003, 0.077, -0.044)], 0.001, "wood", sides=5)
    for x, z, tilt in ((-0.010, 0, 9), (0.013, 0.008, -11)):
        brush = Mesh("brush")
        brush.lathe((0, 0, 0), [(0.003, 0), (0.003, 0.17), (0.006, 0.178)], "chrome")
        brush.lathe((0, 0, 0), [(0.006, 0.17), (0.008, 0.177), (0.007, 0.30)], "rubber")
        brush.lathe((0, 0, 0), [(0.007, 0.30), (0.0075, 0.303), (0.005, 0.306)], "cab_red")
        mesh.merge(brush, pos=(x, 0.02, z), euler=(0, 0, tilt))
    return mesh


def first_tip_coin():
    mesh = Mesh("FirstTipCoin")
    # Eleven flats around a bevelled rim and a drilled hole above the bird.
    rings = []
    for radius, y, z in ((0.0128, 0, 0.0015), (0.01325, 0, 0.001),
                         (0.01325, 0, -0.001), (0.0128, 0, -0.0015),
                         (0.0016, 0.009, -0.0015), (0.0016, 0.009, 0.0015)):
        rings.append([(radius * math.cos(i * math.tau / 11), y + radius * math.sin(i * math.tau / 11), z)
                      for i in range(11)])
    mesh.loft(rings + rings[:1], "brass", inward=True)
    mesh.blob((0, -0.002, -0.0015), 1, "gold_dark", scale=(0.007, 0.0024, 0.0006))
    mesh.tube([(0.003, -0.002, -0.002), (0.005, 0.002, -0.002),
               (0.006, 0.0026, -0.002), (0.009, 0.0022, -0.002)],
              [0.0016, 0.0014, 0.0013, 0.00025], "gold_dark", sides=6)
    return mesh


def lava_lamp_housing():
    mesh = Mesh("LavaLampHousing", smooth=True)
    # Spun aluminium hourglass pedestal, inset foot, brass bands and matching bottle cap.
    for ink, profile in (
        ("amp", [(0.057, 0), (0.058, 0.005)]),
        ("rail", [(0.059, 0.005), (0.062, 0.009), (0.061, 0.014), (0.036, 0.048),
                  (0.034, 0.055), (0.036, 0.062), (0.053, 0.099), (0.054, 0.108)]),
        ("brass", [(0.061, 0.011), (0.062, 0.013), (0.060, 0.016)]),
        ("brass", [(0.054, 0.103), (0.055, 0.105), (0.054, 0.109)]),
        ("rail", [(0.043, 0.328), (0.044, 0.332), (0.034, 0.366), (0.031, 0.369)]),
        ("brass", [(0.044, 0.329), (0.045, 0.331), (0.044, 0.334)]),
    ):
        mesh.lathe((0, 0, 0), profile, ink, sides=32)
    return mesh


def sampler():
    mesh = Mesh("BeatSampler")
    mesh.box((0, 0.024, 0), (0.27, 0.048, 0.178), "bone", taper=0.96)
    for row in range(4):
        for col in range(4):
            mesh.box((-0.102 + col * 0.032, 0.051, -0.052 + row * 0.034),
                     (0.027, 0.009, 0.028), "cab_red" if col == row == 0 else "steel_dark")
    mesh.box((0.071, 0.049, 0.046), (0.083, 0.004, 0.033), "glass")
    mesh.lathe((0.078, 0.049, -0.012), [(0.022, 0), (0.02, 0.015)], "amp")
    for i in range(3):
        mesh.box((0.044 + i * 0.027, 0.05, -0.058), (0.02, 0.006, 0.012), "steel")
    return mesh


if __name__ == "__main__":
    FOLDER.mkdir(exist_ok=True)
    palette_png(FOLDER / "PropPalette.png")
    write_mtl(FOLDER, "HideoutProps", "PropPalette.png")
    for prop in (pail(), door_panel(), opener(), organ(), rotary_cabinet(), pa_top(),
                 cabinet("PracticeCombo", .62, .64, .32, 1, "brass"),
                 cabinet("GuitarFour", .76, .78, .36, 2, "bone"),
                 cabinet("BassEight", .62, 1.32, .44, 4, "rail"),
                 milk_crate("CrateRed", "cab_red"), milk_crate("CrateBlue", "iris"),
                 cassette_radio("CassetteRadio", "steel_dark"), cassette_radio("ChromeRadio", "chrome"),
                 laptop(), beanbag(), engineer_chair(), headphones(), demo_tapes(), extension_reel(), pedalboard(), tape_deck(),
                 tambourine(), mini_keys(), snare_case(), gaffer_roll(), drum_key(), audio_interface(), sampler(),
                 busking_bucket(), espresso_brush_tin(), first_tip_coin(),
                 clothesline(), *(hanging_shirt(*shirt) for shirt in SHIRTS),
                 floor_heater(), furnace(), mini_fridge(), water_heater(),
                 service_runs(), practice_leads(), home_video(), cafe_breakfast(),
                 *garage_details(), *room_14_props(),
                 canopy(), curtain(), induction_ring(), mic_loom(), scarf_and_mug(),
                 tape_reel(), signed_head_hoop(), count_in_lamp(), tour_road_case(),
                 egg_shaker(), booth_mic(), lava_lamp_housing(), ten_speed(), push_mower(), portastudio(), portable_tv(), sleeping_tabby(), bench_vise()):
        prop.write(FOLDER, "HideoutProps")
