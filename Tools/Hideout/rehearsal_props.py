"""Fixed hardware for Room 14 and the rehearsal room's story rewards, in local metres."""
import math

from story_afterlife_mesh import Mesh


def room_14_props():
    return lighting_bridge(), skate_deck(), drive_in_strip(), floor_loom(), dee_lamp(), otto_scarf(), guitar_stand()


def guitar_stand():
    m = Mesh("Room14Stand")
    for side in (-1, 1):
        x = side * 0.113
        m.tube([(x, 0.014, -0.122), (x, 0.014, 0.172)], 0.012, "steel_dark")
        m.tube([(x, 0.014, 0.162), (x, 0.013, 0.065), (0, 0.428, 0.058)],
               0.012, "steel_dark")
        m.tube([(x * 0.73, 0.135, 0.067), (x * 0.73, 0.12, 0.028), (x * 0.73, 0.12, -0.058),
                (x * 0.73, 0.166, -0.084)], 0.015, "rubber")
        for z in (-0.11, 0.16):
            m.lathe((x, 0.014, z), [(0.015, -0.022), (0.015, 0.022)], "amp", sides=8, axis="z")
    m.tube([(-0.07, 0.43, 0.04), (0.07, 0.43, 0.04)], 0.016, "rubber")
    return m


def dee_lamp():
    """Dee's blue gooseneck light, sharing the MiniKeys pivot."""
    m = Mesh("DeeLamp")
    m.lathe((-0.232, 0.05, 0.059), [(0.031, 0), (0.029, 0.014), (0.019, 0.021)], "navy")
    m.tube([(-0.232, 0.07, 0.059), (-0.239, 0.185, 0.069), (-0.231, 0.31, 0.063),
            (-0.209, 0.369, 0.038), (-0.176, 0.396, 0.013), (-0.139, 0.391, -0.004),
            (-0.115, 0.36, -0.016)], 0.008, "steel")
    m.lathe((-0.115, 0, -0.016), [(0.046, 0.306), (0.046, 0.316), (0.024, 0.35),
                                    (0.024, 0.36), (0.014, 0.365)], "iris", sides=16)
    m.lathe((-0.115, 0, -0.016), [(0.036, 0.302), (0.036, 0.306)], "sky", sides=16)
    return m


def otto_scarf():
    """Gold and burgundy knit flowing over both ends of the organ stool, in TonewheelOrgan space."""
    m = Mesh("OttoScarf")
    top = [(-0.39 + 0.13 * i, 0.537) for i in range(7)]
    hem = [(0.425, 0.532), (0.456, 0.51), (0.46, 0.46), (0.46, 0.43), (0.462, 0.405),
           (0.464, 0.35), (0.47, 0.315), (0.474, 0.295), (0.481, 0.265)]
    sections = [(-x, y + 0.05 * i / 8) for i, (x, y) in reversed(list(enumerate(hem)))] + top + hem
    rows = [[(x + max(0, 0.5-y) * 0.036 * math.sin(2.2 * j), y + 0.004 * math.sin(j * 2 + x * 4),
              -0.75 + (j - 4) * 0.027 + 0.02 * math.sin(5 * x)) for j in range(9)] for x, y in sections]
    for i, (a, b) in enumerate(zip(rows, rows[1:])):
        idx = min(i, len(rows) - 2 - i)
        ink = "gold" if idx in (1, 4) else "cab_red" if idx in (2, 5) else "velvet"
        for j in range(8):
            m.face((a[j], a[j + 1], b[j + 1], b[j]), ink, both=True)
    for end in (rows[0], rows[-1]):
        for i, (x, y, z) in enumerate(end):
            m.tube([(x, y, z), (x + 0.005, y - 0.017, z), (x - 0.005, y - 0.039 + 0.009 * (i % 2), z - 0.006)],
                   0.004, "gold", sides=4)
    return m


def lighting_bridge():
    """Shallow triangular ladder truss. Bottom chord is the lighting bar, 23 cm under the ceiling."""
    m = Mesh("Room14Bridge")
    for y, z in ((0, 0), (0.155, -0.095), (0.155, 0.095)):
        m.tube([(-3, y, z), (3, y, z)], 0.021, "steel_dark")
    for z in (-0.095, 0.095):
        for i in range(24):
            x = -3 + i * 0.25
            a, b = (0.155, z), (0, 0)
            if i % 2:
                a, b = b, a
            m.tube([(x, *a), (x + 0.25, *b)], 0.012, "steel", sides=6, caps=False)
    for x in (-2.94, -0.54, 0.54, 2.94):
        m.box((x, 0.215, 0), (0.10, 0.03, 0.29), "steel_dark")
        for z in (-0.095, 0.095):
            m.box((x, 0.175, z), (0.055, 0.1, 0.056), "steel")
    # Cable tails drooping between ties. The last one feeds back into the left wall conduit.
    m.tube([(-3.9, 0.03, 0), (-3.54, -0.076, 0.018), (-3.32, -0.089, 0.028),
            (-3.0, 0.022, 0)], 0.017, "rubber")
    for i in range(5):
        x = -3 + 1.2 * i
        sag = (0.17, 0.09, 0.045, 0.08, 0.105)[i]
        m.tube([(x + 1.2 * j / 10, 0.015 - sag * math.sin(j * math.pi / 10), 0.028)
                for j in range(11)], 0.012, "rubber", sides=6)
        m.lathe((x + 0.02, 0.003, 0.009), [(0.033, -0.018), (0.033, 0.018)], "amp", axis="x")
    return m


def skate_deck():
    """The mall shop's display board. Nose and tail kick back, trucks face the room (-Z)."""
    m = Mesh("DropInDeck")
    profile = [(0.0, 0.103, 0.0), (0.26, 0.104, 0.0), (0.31, 0.099, 0.012),
               (0.35, 0.090, 0.029), (0.38, 0.071, 0.043), (0.399, 0.044, 0.05),
               (0.406, 0.019, 0.053)]
    sections = [(-y, w, z) for y, w, z in reversed(profile[1:])] + profile
    m.loft([[(w, y, z), (-w, y, z), (-w, y, z + 0.012), (w, y, z + 0.012)]
            for y, w, z in sections], "wood", cap_start=True, cap_end=True)
    for (a, wa, za), (b, wb, zb) in zip(sections, sections[1:]):
        for dz, ink in ((-0.001, "hivis"), (0.013, "soot")):
            m.face([(wa, a, za + dz), (-wa, a, za + dz), (-wb, b, zb + dz), (wb, b, zb + dz)],
                   ink, outward=(0, 0, dz))
    for i in range(6):
        for j in range(2):
            for side in (-1, 1):
                m.box(((i - 2.5) * 0.034, side * (0.09 + 0.034 * j), -0.002),
                      (0.034, 0.034, 0.001), "paper" if (i + j) % 2 else "rubber")
    for y in (-0.22, 0.22):
        m.box((0, y, -0.009), (0.055, 0.075, 0.015), "steel_dark")
        m.tube([(0, y, -0.013), (0, y, -0.05)], [0.025, 0.012], "chrome")
        m.lathe((0, y, -0.05), [(0.007, -0.099), (0.012, 0), (0.007, 0.099)], "rail", axis="x")
        for x in (-0.08, 0.08):
            m.lathe((x, y, -0.05), [(0.021, -0.017), (0.027, -0.013),
                                     (0.027, 0.013), (0.021, 0.017)], "paper", axis="x")
    return m


def drive_in_strip():
    """The power bar offered at the keys audition. A taped-up orange lead goes to the mixer case."""
    m = Mesh("DriveInStrip")
    m.box((0, 0.018, 0), (0.38, 0.036, 0.076), "bone", taper=0.98)
    m.box((0.149, 0.037, 0), (0.045, 0.005, 0.042), "amp")
    m.box((0.149, 0.04, 0), (0.036, 0.007, 0.028), "red_lamp", euler=(0, 0, -6))
    for i in range(6):
        x = 0.093 - i * 0.05
        m.lathe((x, 0.036, 0), [(0.021, 0), (0.021, 0.001)], "paper", sides=10)
        for dx in (-0.007, 0.007):
            m.box((x + dx, 0.038, 0.005), (0.003, 0.001, 0.009), "black")
        m.lathe((x, 0.038, -0.009), [(0.003, 0), (0.003, 0.001)], "black", sides=6)
    m.tube([(0.19, 0.018, 0), (0.26, 0.008, 0.01), (0.38, 0.007, 0.05), (0.47, 0.007, 0.06),
            (0.52, 0.007, 0.02), (0.54, 0.007, -0.09), (0.58, 0.007, -0.12),
            (0.67, 0.007, -0.1), (0.82, 0.007, 0.12), (0.83, 0.007, 0.32),
            (0.72, 0.007, 0.64), (0.75, 0.007, 0.88), (0.86, 0.007, 1.12)], 0.007, "cone")
    m.box((0.53, 0.01, -0.03), (0.16, 0.012, 0.044), "amp", euler=(0, -7, 0))
    return m


def floor_loom():
    """Low-profile XLR snake and the last bends of the patch cables, at the foot of the PA."""
    m = Mesh("Room14Loom")
    m.box((0, 0.039, 0), (0.31, 0.078, 0.14), "amp", taper=0.96)
    for i in range(6):
        x = (i - 2.5) * 0.045
        for z in (-0.026, 0.026):
            m.lathe((x, 0.078, z), [(0.016, 0), (0.016, 0.003)], "rail", sides=8)
            m.lathe((x, 0.081, z), [(0.012, 0), (0.012, 0.001)], "black", sides=8)
    for i, (x, ink) in enumerate(((-0.1125, "cab_red"), (-0.0675, "cone"), (0.0225, "iris"))):
        m.lathe((x, 0.082, -0.026), [(0.011, 0), (0.011, 0.022),
                                     (0.007, 0.026), (0.007, 0.04)], "steel")
        m.lathe((x, 0.11, -0.026), [(0.009, 0), (0.009, 0.008)], ink, sides=8)
        m.tube([(x, 0.12, -0.026), (x, 0.156, -0.042), (x, 0.161, -0.068),
                (x, 0.13, -0.11), (x, 0.036, -0.16), (x - 0.05, 0.005, -0.21),
                (x - 0.3, 0.005, -0.34), (x - 0.65, 0.005, -0.35 - i * 0.12),
                (x - 1.23, 0.005, -0.16 - i * 0.2)], 0.005, "rubber", sides=6)
    m.tube([(0.15, 0.035, 0), (0.31, 0.012, 0), (0.51, 0.012, -0.08),
            (0.66, 0.012, -0.068), (0.82, 0.012, 0.1), (0.92, 0.012, 0.31),
            (1.31, 0.012, 0.49)], 0.012, "black")
    return m


def tape_reel():
    mesh = Mesh("PledgeTapeReel")
    # The flanges have three open windows around a spindle and a short winding of tape.
    for z in (-0.006, 0.006):
        rim = [(0.048 * math.cos(t * math.tau / 48), 0.048 * math.sin(t * math.tau / 48), z)
               for t in range(49)]
        mesh.tube(rim, 0.0025, "rail", sides=8, caps=False)
        for i in range(3):
            a = i * math.tau / 3
            mesh.tube([(r * math.cos(a + offset), r * math.sin(a + offset), z)
                       for r, offset in ((0.01, 0), (0.028, 0.14), (0.048, 0.24))],
                      [0.006, 0.004, 0.003], "chrome", sides=6)
    mesh.lathe((0, 0, 0), [(0.023, -0.004), (0.023, 0.004)], "deck_dark", sides=32, axis="z")
    mesh.lathe((0, 0, 0), [(0.012, -0.008), (0.012, 0.008)], "rail", sides=16, axis="z")
    mesh.lathe((0, 0, 0), [(0.004, -0.0085), (0.004, -0.008)], "black", axis="z")
    return mesh


def signed_head_hoop():
    mesh = Mesh("SignedHeadHoop")
    # Rolled black counterhoop with chrome claws around the signed membrane.
    for radius, z, thickness, ink in ((0.29, -0.014, 0.010, "amp"), (0.283, -0.023, 0.004, "rail")):
        ring = [(radius * math.cos(i * math.tau / 64), radius * math.sin(i * math.tau / 64), z)
                for i in range(65)]
        mesh.tube(ring, thickness, ink, sides=8, caps=False)
    for i in range(10):
        claw = Mesh("claw")
        claw.tube([(0, 0.276, -0.024), (0, 0.282, -0.030), (0, 0.298, -0.026),
                   (0, 0.303, -0.011)], 0.005, "chrome", sides=6)
        mesh.merge(claw, euler=(0, 0, 36 * i))
    return mesh


def count_in_lamp():
    mesh = Mesh("CountInLamp")
    for i in range(3):
        leg = Mesh("leg")
        leg.tube([(0, 0.32, 0), (0.20, 0.03, 0), (0.22, 0.009, 0)],
                 [0.013, 0.009, 0.008], "steel_dark")
        leg.tube([(0.049, 0.25, 0), (0, 0.18, 0)], 0.005, "rail")
        leg.blob((0.22, 0.009, 0), 1, "rubber", scale=(0.02, 0.009, 0.013))
        mesh.merge(leg, euler=(0, 120 * i + 30, 0))
    mesh.lathe((0, 0, 0), [(0.015, 0.16), (0.015, 0.85), (0.021, 0.853),
                           (0.021, 0.885), (0.010, 0.887), (0.010, 1.42)], "rail")
    mesh.box((0, 1.50, 0), (0.158, 0.166, 0.117), "steel_dark", taper=0.96)
    mesh.box((0, 1.409, -0.052), (0.128, 0.025, 0.016), "amp")
    # Raised bezel surrounds the independently pulsing lens.
    rim = [(0.071 * math.cos(i * math.tau / 40), 1.50 + 0.071 * math.sin(i * math.tau / 40), -0.061)
           for i in range(41)]
    mesh.tube(rim, 0.005, "rail", caps=False)
    mesh.box((0, 1.582, -0.066), (0.162, 0.007, 0.085), "amp", euler=(-12, 0, 0))
    mesh.tube([(0.10, 0.004, 0.08), (0.19, 0.004, 0.13), (0.25, 0.004, 0.3)], 0.004, "rubber")
    mesh.tube([(0, 1.46, 0.055), (0.012, 1.34, 0.065), (0.016, 0.32, 0.028),
               (0.10, 0.004, 0.08)], 0.004, "rubber")
    mesh.tube([(0.060, 1.442, -0.057), (0.060, 1.452, -0.073)], 0.004, "chrome")
    return mesh


def tour_road_case():
    mesh = Mesh("TourRoadCase")
    mesh.box((0, 0.31, 0), (0.90, 0.62, 0.56), "amp")
    for y in (0.014, 0.434, 0.606):
        for z in (-0.28, 0.28):
            mesh.box((0, y, z), (0.906, 0.026, 0.012), "rail")
        for x in (-0.45, 0.45):
            mesh.box((x, y, 0), (0.012, 0.026, 0.565), "rail")
    for x in (-0.45, 0.45):
        for z in (-0.28, 0.28):
            mesh.box((x, 0.31, z), (0.018, 0.59, 0.018), "rail")
            for y in (0.026, 0.594):
                mesh.blob((x, y, z), 1, "chrome", scale=(0.03, 0.026, 0.03))
        side = 1 if x > 0 else -1
        mesh.box((x, 0.32, 0), (0.012, 0.102, 0.205), "steel_dark")
        mesh.tube([(x + side * dx, y, z) for dx, y, z in
                   ((0.008, 0.35, -0.072), (0.027, 0.301, -0.072),
                    (0.027, 0.301, 0.072), (0.008, 0.35, 0.072))], 0.009, "rail")
    for x in (-0.225, 0.225):
        mesh.box((x, 0.432, -0.286), (0.080, 0.098, 0.012), "steel_dark")
        mesh.box((x, 0.433, -0.294), (0.034, 0.066, 0.008), "rail")
        mesh.box((x, 0.426, -0.300), (0.044, 0.012, 0.008), "chrome", euler=(0, 0, 15))
    return mesh
