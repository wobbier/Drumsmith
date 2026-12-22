"""Studio installation and souvenirs in metres. Built by Tools/Hideout/make_props.py."""
import math

from story_afterlife_mesh import Mesh

CANOPIES = ((-1.6, 2.4, 2.2, 1.6), (1.8, 2.6, 2.2, 1.6), (0.3, 5.6, 3.2, 2.0))


def canopy():
    """A curved underside on the three hanging diffusers, dark reveals and inset brass rails."""
    m = Mesh("StudioCanopy")
    for x, z, width, depth in CANOPIES:
        for side in (-1, 1):
            for y, h, trim, surface in ((3.115, 0.15, 0.046, "deck_dark"), (3.067, 0.014, 0.05, "brass")):
                m.box((x + side * width / 2, y, z), (trim, h, depth + 0.042), surface)
                m.box((x, y, z + side * depth / 2), (width, h, trim), surface)
        count = round(width / 0.14)
        for i in range(count):
            t = (i + 0.5) / count - 0.5
            h = 0.048 + 0.092 * math.cos(t * math.pi)
            m.box((x + t * width, 3.12 - h / 2, z), (width / count * 0.72, h, depth - 0.12),
                  ("deck", "wood", "deck", "deck_dark", "wood")[i % 5], taper=0.91)
    # The perimeter over the glass and the record wall. A channel below holds the light strip.
    for side in (-1, 1):
        m.box((4.42 * side, 3.44, 3.3), (0.36, 0.32, 9.8), "deck_dark")
        m.box((4.236 * side, 3.34, 3.3), (0.015, 0.014, 9.8), "brass")
        m.box((4.39 * side, 3.28, 3.3), (0.14, 0.028, 9.8), "amp")
        for i in range(12):
            m.box((4.215 * side, 3.44, -1.2 + i * 0.8), (0.067, 0.3, 0.055), "wood")
    return m


def curtain():
    """Heavy velvet on a rail, gathered at a rope. Viewed from -Z, the knot is to the left."""
    m = Mesh("drape")
    # Profile from the hem up. The free pleats bunch into the tie and relax again above it.
    folds = []
    for y, centre, width, wave in ((0.07, -0.05, 1.04, 0.081), (0.18, -0.06, 1.01, 0.08),
                                   (0.68, -0.18, 0.71, 0.067), (1.03, -0.24, 0.54, 0.05),
                                   (1.23, -0.27, 0.38, 0.026), (1.41, -0.25, 0.49, 0.042),
                                   (1.98, -0.165, 0.75, 0.063), (2.43, -0.08, 0.97, 0.085),
                                   (2.99, 0, 1.22, 0.1), (3.34, 0, 1.28, 0.084)):
        row = []
        for i in range(49):
            t = i / 48
            a = math.tau * (6 * t + 0.03 * math.sin(3 * y + t * 8))
            row.append((centre + width * (t - 0.5), y - 0.014 * math.sin(1.5 * a), wave * math.cos(a)))
        folds.append(row)
    for i in range(48):
        for j, (lo, hi) in enumerate(zip(folds, folds[1:])):
            ink = "gold_dark" if i == 47 or j == 0 else ("velvet", "horn", "cab_red", "drum_red", "drum_red", "cab_red", "horn", "velvet")[i % 8]
            m.face((lo[i], hi[i], hi[i + 1], lo[i + 1]), ink)
    m.tube([(-0.68, 3.39, 0), (0.68, 3.39, 0)], 0.024, "brass")
    for x in (-0.55, 0.55):
        m.tube([(x, 3.39, 0), (x, 3.39, 0.18)], 0.017, "deck")
    for i in range(7):
        x = -0.64 + i * 1.28 / 6
        m.tube([(x, 3.31, 0.075), (x, 3.415, 0.031), (x, 3.425, -0.02), (x, 3.316, -0.06)], 0.01, "gold")
    for lift in (0, 0.038):
        m.tube([(-0.49, 1.25 + lift, 0.06), (-0.445, 1.21 + lift, -0.073), (-0.25, 1.19 + lift, -0.091),
                (-0.064, 1.225 + lift, -0.07), (-0.05, 1.27 + lift, 0.083)], 0.021, "gold")
    m.tube([(-0.43, 1.23, -0.09), (-0.475, 1.14, -0.111), (-0.46, 1.03, -0.117)], 0.012, "gold")
    m.lathe((-0.46, 1.03, -0.117), [(0.035, -0.14), (0.021, -0.016), (0.031, 0), (0.019, 0.02)], "brass")
    pair = Mesh("StudioDrape")
    for side in (-1, 1):
        pair.merge(m, pos=(side * 2.18, 0, 0), scale=(-side, 1, 1))
    return pair


def mic_loom():
    """A single draw for the room pair and kick hardware. The three lines land in the patch box."""
    m = Mesh("StudioLoom")
    for x, z in ((-0.6, 4.3), (1.4, 4.3), (-0.9, 6.75), (1.7, 6.75)):
        m.lathe((x, 0, z), [(0.029, 0.155), (0.029, 0.222), (0.017, 0.243)], "steel_dark")
        m.lathe((x, 0, z), [(0.018, 0.87), (0.022, 0.88), (0.02, 0.94)], "post")
        for k in range(3):
            a = k * math.tau / 3
            dx, dz = 0.24 * math.cos(a), 0.24 * math.sin(a)
            m.tube([(x, 0.2, z), (x + dx, 0.035, z + dz)], 0.011, "steel_dark", sides=6)
            m.lathe((x + dx, 0, z + dz), [(0.021, 0.011), (0.021, 0.04)], "rubber", sides=6)
    # Suspensions, short strain relief loops and taped-down leads with a little slack.
    for side, ink in ((-1, "iris"), (1, "amb_red")):
        x = 0.4 + side
        for y in (1.56, 1.615):
            m.lathe((x, y, 4.3), [(0.041, 0), (0.041, 0.008)], "brass", sides=16)
        m.lathe((x, 1.505, 4.3), [(0.017, 0), (0.017, 0.018)], ink)
        cable = [(x, 1.558, 4.341), (x + 0.052, 1.49, 4.366), (x + 0.05, 1.419, 4.36), (x, 1.29, 4.316),
                 (x + 0.013, 0.69, 4.3), (x + 0.008, 0.25, 4.317), (x - 0.014, 0.098, 4.28),
                 (x - 0.016, 0.025, 4.19), (x - 0.04, 0.009, 4.08), (x - 0.11, 0.007, 3.99)]
        if side > 0:
            cable += [(0.99, 0.007, 3.83), (0.32, 0.007, 3.72), (-0.5, 0.007, 3.69)]
        cable += [(-0.92, 0.007, 3.76 - side * 0.08), (-1.16, 0.007, 3.83 - side * 0.08),
                  (-1.36, 0.014, 3.855 - side * 0.08), (-1.47, 0.056, 3.86 - side * 0.08)]
        m.tube(cable, 0.0065, "rubber", sides=6)
    m.lathe((0.45, 0, 5.088), [(0.084, 0.011), (0.084, 0.026), (0.034, 0.039)], "amp", sides=16)
    m.tube([(0.45, 0.03, 5.088), (0.45, 0.16, 5.088), (0.45, 0.22, 5.218)], 0.013, "post")
    m.tube([(0.45, 0.25, 5.14), (0.45, 0.205, 5.03), (0.35, 0.04, 5.012), (0.26, 0.019, 4.99),
            (0.1, 0.018, 5.03), (-0.48, 0.019, 4.98), (-0.88, 0.018, 4.71), (-1.01, 0.017, 4.46),
            (-1.17, 0.007, 4.14), (-1.31, 0.009, 4.01), (-1.47, 0.055, 4.02)], 0.007, "rubber", sides=6)
    m.box((-1.625, 0.052, 3.94), (0.28, 0.104, 0.38), "amp", taper=0.96)
    for i, ink in enumerate(("amb_red", "rail", "iris", "brass")):
        z = 3.78 + i * 0.08
        m.lathe((-1.49, 0.054, z), [(0.021, 0), (0.018, 0.045 if i != 1 else 0.008)], "post", axis="x")
        m.box((-1.53, 0.105, z), (0.04, 0.003, 0.044), ink)
    m.tube([(-1.741, 0.056, 3.911), (-1.94, 0.02, 3.956), (-2.46, 0.016, 4.26),
            (-3.04, 0.016, 4.44), (-4.6, 0.016, 4.58)], 0.016, "amp")
    for x, z in ((-3.62, 4.49), (-2.62, 4.32), (0.38, 3.73), (-1.187, 3.83)):
        m.box((x, 0.009, z), (0.06, 0.014, 0.274), "steel_dark", euler=(0, -11, 0))
    return m


def induction_ring():
    """One brass hoop. Five different diameters share this mesh and a common spindle."""
    m = Mesh("InductionRing")
    ring = [(0.52 * math.cos(i * math.tau / 64), 0.52 * math.sin(i * math.tau / 64), 0) for i in range(65)]
    m.tube(ring, 0.015, "gold", caps=False)
    for sign in (-1, 1):
        m.lathe((0, 0.52 * sign, 0), [(0.027, -0.032), (0.031, 0), (0.027, 0.032)], "brass")
        m.lathe((sign * 0.52, 0, 0), [(0.026, -0.014), (0.031, 0), (0.026, 0.014)], "gold_dark", axis="z")
    return m


def scarf_and_mug():
    """The commuter's dented travel mug and mustard scarf, folded over the edge of the case."""
    m = Mesh("StadiumScarf")
    for i in range(14):
        t = i / 14
        x = 0.16 * t - 0.08
        y = 0.016 + 0.005 * math.cos(3 * t * math.tau)
        m.tube([(x + 0.041, y + 0.004, 0.18), (x + 0.005, y, -0.15), (x, y, -0.255),
                (x, y - 0.031, -0.299), (x - 0.02, y - 0.152, -0.309), (x, y - 0.273, -0.324)],
               0.01, "gold_dark" if i in (1, 12) else "brass", sides=6)
        m.tube([(x, y - 0.27, -0.324), (x + 0.01 * math.sin(i), y - 0.322, -0.321)],
               0.003, "gold", sides=5)
    c = (-0.16, 0, 0.02)
    m.lathe(c, [(0.035, 0), (0.042, 0.016), (0.044, 0.054), (0.046, 0.17)], "chrome", sides=20)
    m.lathe(c, [(0.046, 0.089), (0.05, 0.094), (0.05, 0.14)], "navy", sides=20)
    m.lathe(c, [(0.048, 0.169), (0.049, 0.184), (0.041, 0.189)], "amp", sides=20)
    m.box((-0.17, 0.19, 0.03), (0.032, 0.007, 0.054), "post")
    return m
