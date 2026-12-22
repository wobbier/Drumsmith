"""Garage-specific meshes in scene metres, using the shared hideout palette."""
import math
import random

from story_afterlife_mesh import Mesh


def ten_speed():
    mesh = Mesh("TenSpeed")
    crank = (0.02, 0.32, 0)
    seat = (0.18, 0.80, 0)
    head = (-0.35, 0.76, 0)
    for x in (-0.52, 0.52):
        hub = (x, 0.34, 0)
        for radius, section, ink in ((0.324, 0.016, "rubber"), (0.302, 0.008, "rail")):
            rim = [(x + radius * math.cos(i * math.tau / 40),
                    hub[1] + radius * math.sin(i * math.tau / 40), 0) for i in range(41)]
            mesh.tube(rim, section, ink, caps=False)
        for i in range(20):
            a = math.tau * i / 20
            mesh.tube([(x, hub[1], 0.025 * (-1)**i),
                       (x + 0.30 * math.cos(a), hub[1] + 0.30 * math.sin(a), 0)], 0.0025, "rail", sides=4)
        for z in (-0.045, 0.045):
            mesh.tube([(x, hub[1], z), head if x < 0 else seat], 0.014, "cab_red")
            if x > 0:
                mesh.tube([(x, hub[1], z), crank], 0.012, "cab_red")
    mesh.tube([head, crank, seat, head], 0.021, "cab_red")
    mesh.tube([seat, (0.21, 0.91, 0)], 0.013, "chrome")
    mesh.blob((0.22, 0.92, 0), 1, "rubber", detail=1, scale=(0.12, 0.032, 0.075))
    mesh.tube([head, (-0.32, 0.89, 0), (-0.41, 0.91, 0)], 0.014, "chrome")
    for side in (-1, 1):
        mesh.tube([(-0.41, 0.91, 0), (-0.41, 0.91, side * 0.17), (-0.48, 0.88, side * 0.19),
                   (-0.47, 0.79, side * 0.19), (-0.40, 0.78, side * 0.19)], 0.015, "bone")
        mesh.tube([(0.02, 0.32, side * 0.05), (0.02 + side * 0.12, 0.32, side * 0.05)], 0.012, "chrome")
        mesh.box((0.02 + side * 0.12, 0.32, side * 0.095), (0.052, 0.021, 0.09), "rubber")
    mesh.lathe((0.02, 0.32, 0.045), [(0.085, 0), (0.085, 0.008)], "steel", axis="z")
    mesh.tube([(0.02, 0.404, 0.052), (0.52, 0.37, 0.052), (0.55, 0.34, 0.052),
               (0.52, 0.31, 0.052), (0.02, 0.236, 0.052)], 0.005, "steel_dark")
    return mesh


def push_mower():
    mesh = Mesh("PushMower")
    mesh.lathe((0, 0, 0), [(0.255, 0.08), (0.27, 0.095), (0.27, 0.155), (0.235, 0.195)],
               "sign_green", sides=24)
    mesh.box((0, 0.146, 0.18), (0.48, 0.09, 0.29), "sign_green", taper=0.88)
    for side in (-1, 1):
        for z in (-0.235, 0.235):
            mesh.lathe((side * 0.235, 0.102, z), [(0.084, -0.024), (0.102, -0.016),
                       (0.102, 0.016), (0.084, 0.024)], "rubber", sides=18, axis="x")
            mesh.lathe((side * 0.262, 0.102, z), [(0.063, -0.003), (0.063, 0.003)], "bone", axis="x")
        mesh.tube([(side * 0.2, 0.14, 0.20), (side * 0.23, 0.55, 0.44),
                   (side * 0.21, 0.98, 0.67)], 0.014, "rail")
    mesh.tube([(-0.21, 0.98, 0.67), (0.21, 0.98, 0.67)], 0.022, "rubber")
    mesh.lathe((0, 0.19, 0), [(0.115, 0), (0.12, 0.10), (0.148, 0.12), (0.14, 0.19),
                               (0.11, 0.21)], "cab_red", sides=18)
    for i in range(-3, 4):
        mesh.box((i * 0.025, 0.402, 0), (0.012, 0.005, 0.105 - abs(i)*0.015), "soot")
    mesh.tube([(0.12, 0.3, 0.04), (0.23, 0.48, 0.37), (0.19, 0.94, 0.64)], 0.006, "rubber")
    return mesh


def portastudio():
    mesh = Mesh("Portastudio")
    mesh.box((0, 0.047, 0), (0.72, 0.094, 0.39), "steel_dark", taper=0.96)
    for x in (-0.35, 0.35):
        mesh.box((x, 0.06, 0), (0.026, 0.103, 0.39), "wood")
    for i, level in enumerate((0.04, -0.028, 0.023, -0.054, 0.013, -0.007)):
        x = -0.292 + i * 0.057
        mesh.box((x, 0.095, -0.075), (0.011, 0.005, 0.15), "black")
        mesh.box((x, 0.103, -0.075 + level), (0.032, 0.018, 0.018), "paper")
        for j, ink in enumerate(("iris", "steel", "cab_red")):
            mesh.lathe((x, 0.096, 0.029 + j * 0.054), [(0.014, 0), (0.012, 0.023)], ink)
    mesh.box((0.175, 0.097, 0.048), (0.243, 0.009, 0.17), "amp")
    mesh.box((0.175, 0.104, 0.052), (0.16, 0.006, 0.073), "glass")
    for x in (0.135, 0.215):
        mesh.lathe((x, 0.108, 0.052), [(0.017, 0), (0.017, 0.002)], "bone")
    for i in range(5):
        mesh.box((0.085 + 0.045 * i, 0.106, -0.105), (0.038, 0.018, 0.045), "cab_red" if i == 0 else "rail")
    return mesh


def portable_tv():
    mesh = Mesh("PortableCRT")
    # Taper from the neck of the tube to the moulded front bezel. The screen is live in the level.
    rings = []
    for z, width, height in ((-0.22, 0.28, 0.24), (-0.17, 0.34, 0.30),
                             (0.10, 0.52, 0.42), (0.21, 0.52, 0.42), (0.23, 0.505, 0.41)):
        x, y, r = width / 2, height / 2, 0.022
        rings.append([(dx, dy, z) for dx, dy in ((-x+r, -y), (x-r, -y), (x, -y+r), (x, y-r),
                                                  (x-r, y), (-x+r, y), (-x, y-r), (-x, -y+r))])
    mesh.loft(rings[:3], "deck_dark", cap_start=True)
    mesh.loft(rings[2:4], "wood")
    mesh.loft(rings[3:], "bone", cap_end=True)
    mesh.box((0, 0.012, 0.232), (0.452, 0.346, 0.014), "deck_dark")
    # Brushed metal control strip under the glass, with a perforated grille and two
    # fluted tuning wheels. The index marks are readable from the couch.
    mesh.box((0, -0.178, 0.233), (0.466, 0.049, 0.008), "grille")
    for row in range(3):
        for col in range(17):
            mesh.box((-0.211 + col * 0.014, -0.187 + row * 0.009, 0.238),
                     (0.009, 0.004, 0.003), "black")
    for x, angle in ((0.122, -32), (0.189, 54)):
        mesh.lathe((x, -0.177, 0.237), [(0.021, 0), (0.021, 0.004), (0.016, 0.006),
                                         (0.016, 0.017)], "rail", axis="z", sides=16)
        mesh.box((x, -0.177, 0.255), (0.003, 0.024, 0.002), "deck_dark", euler=(0, 0, angle))
    mesh.box((0.063, -0.178, 0.239), (0.012, 0.005, 0.003), "amb_red")
    for x in (-0.16, 0.16):
        mesh.box((x, -0.213, 0.105), (0.07, 0.017, 0.09), "rubber")
    for i in range(12):
        mesh.box(((i - 5.5) * 0.021, 0.211, 0.144), (0.012, 0.003, 0.051), "soot")
    return mesh


def sleeping_tabby():
    mesh = Mesh("SleepingTabby", smooth=True)
    mesh.blob((0.025, 0.08, -0.025), 1, "cone", scale=(0.16, 0.10, 0.18))
    for x in (-0.03, -0.09):
        mesh.blob((x, 0.032, 0.105), 1, "bone", detail=1, scale=(0.045, 0.027, 0.048))
    head = (-0.07, 0.102, 0.095)
    mesh.blob(head, 1, "cone", scale=(0.087, 0.073, 0.083))
    for side in (-1, 1):
        x = head[0] + side * 0.054
        mesh.loft([[(x-0.030, 0.139, 0.136), (x+0.030, 0.139, 0.136), (x, 0.14, 0.078)],
                   [(x + side*0.012, 0.202, 0.108)]*3], "cone")
        mesh.tube([(x - 0.012, 0.108, 0.162), (x, 0.104, 0.167), (x + 0.012, 0.11, 0.161)],
                  0.002, "deck_dark", sides=5)
    for z in (-0.083, -0.037, 0.012):
        mesh.tube([(0.156, 0.092, z), (0.139, 0.128, z+0.009), (0.094, 0.159, z+0.015),
                   (0.043, 0.177, z+0.008)], [0.003, 0.009, 0.010, 0.003], "wood")
    return mesh


def bench_vise():
    mesh = Mesh("BenchVise")
    mesh.lathe((0, 0, 0), [(0.088, 0), (0.088, 0.018), (0.06, 0.032)], "steel_dark")
    mesh.box((0, 0.068, 0), (0.145, 0.085, 0.105), "navy", taper=0.85)
    mesh.box((0.074, 0.081, 0), (0.17, 0.037, 0.044), "rail")
    for x in (0.012, 0.104):
        mesh.box((x, 0.109, 0), (0.045, 0.081, 0.093), "navy", taper=1.18)
        mesh.box((x, 0.152, 0), (0.049, 0.02, 0.12), "steel")
    mesh.lathe((0.15, 0.08, 0), [(0.024, 0), (0.022, 0.032)], "rail", axis="x")
    mesh.tube([(0.174, 0.008, 0), (0.174, 0.14, 0)], 0.006, "chrome")
    for y in (0.008, 0.14):
        mesh.blob((0.174, y, 0), 0.010, "steel", detail=1)
    return mesh


def oil_and_drips():
    """Older dry stain round a smaller spill. Keep the slab through the gaps."""
    m = Mesh("OilAndDrips")
    rand = random.Random(469)
    for x, z, r, y, ink in ((0, 0, .38, .001, "stone"), (-.05, .02, .26, .002, "iron"),
                            (.18, -.10, .09, .003, "soot"), (-.12, .05, .11, .004, "soot")):
        points = []
        for i in range(32):
            t = math.tau * i / 32
            radius = r * (rand.uniform(.92, 1.06) + .13 * math.cos(3*t) + .05 * math.sin(7*t))
            points.append((x + radius*math.sin(t), y, z + .72*radius*math.cos(t)))
        for i, p in enumerate(points):
            m.tri((x, y, z), points[i-1], p, ink)
    for i in range(19):
        t, r = rand.uniform(0, math.tau), rand.uniform(.42, .58)
        x, z = math.cos(t)*r, .72*math.sin(t)*r
        m.lathe((x, 0, z), [(rand.uniform(.008, .03), .001), (.003, .0018)], "iron", sides=6)
    return m


def floor_grate():
    m = Mesh("SlotDrain")
    m.lathe((0, 0, 0), [(.115, 0), (.11, .003)], "post", sides=24)
    m.lathe((0, 0, 0), [(.094, .003), (.094, .004)], "black", sides=24)
    for k in range(-4, 5):
        x = k * .021
        m.box((x, .004, 0), (.009, .004, 2*math.sqrt(.096**2-x*x)), "rail")
    for z in (-.102, .102):
        m.lathe((0, .003, z), [(.005, 0), (.005, .001)], "chrome", sides=6)
    return m


def legion_umbrella():
    """A wet umbrella put away in a hurry. Its lower folds still flare out."""
    m = Mesh("LegionUmbrella")
    m.lathe((0, 0, 0), [(.007, 0), (.01, .09), (.007, .82)], "rail")
    m.tube([(0, .79, 0)] + [(.059-.059*math.cos(a), .88+.059*math.sin(a), 0)
                           for a in (i*math.pi/12 for i in range(13))] + [(.118, .842, 0)], .014, "wood")
    for i in range(10):
        folds = []
        for y, r, twist in ((.07, .012, .42), (.38, .052, .24), (.53, .041, 0), (.73, .092, -.17)):
            folds.append([(r*f*math.cos(a), y + (.015*f if y > .6 else 0), r*f*math.sin(a))
                          for a, f in ((i*math.tau/10+twist, 1), ((i+.55)*math.tau/10+twist, .59),
                                       ((i+1)*math.tau/10+twist, 1))])
        m.loft(folds, "navy" if i % 4 == 0 else "amp", closed=False, inward=True)
        m.loft(folds[-2:], "black", closed=False)
    m.lathe((0, 0, 0), [(.047, .504), (.045, .54)], "rubber", sides=16)
    m.lathe((0, .52, -.045), [(.008, -.003), (.008, .003)], "brass", axis="z")
    return m


def orange_rental():
    """Quad skate, toe to -x. A leather boot on a cast plate with cream laces and a toe stop."""
    m = Mesh("OrangeRental")
    for x in (-.089, .087):
        m.tube([(x, .034, -.064), (x, .034, .064)], .008, "steel")
        m.box((x, .055, 0), (.033, .035, .039), "steel", taper=1.34)
        for side in (-1, 1):
            m.lathe((x, .034, side*.046), [(.029, -.014), (.034, -.01), (.034, .01), (.029, .014)],
                    "paper", sides=14, axis="z")
            m.lathe((x, .034, side*.06), [(.017, -.002), (.017, .002)], "navy", axis="z")
            m.lathe((x, .034, side*.064), [(.008, -.003), (.008, .003)], "steel", sides=6, axis="z")
    m.box((0, .072, 0), (.244, .009, .056), "chrome")
    m.tube([(-.11, .075, 0), (-.137, .033, 0)], [.014, .023], "cab_red")
    # Each outline has its own centre, so the toe can curve back into a high ankle.
    angles = [i*math.tau/16 for i in range(16)]
    rings = [[(x + rx*math.cos(t), y, -rz*math.sin(t)) for t in angles]
             for x, y, rx, rz in ((0, .076, .147, .061), (0, .091, .152, .065), (0, .12, .146, .062),
                                  (.013, .15, .121, .061), (.073, .194, .07, .056), (.072, .255, .066, .054),
                                  (.072, .278, .07, .057))]
    m.loft(rings[:2], "paper", cap_start=True)
    m.loft(rings[1:-1], "cone")
    m.loft(rings[-2:], "gold", cap_end=True)
    m.lathe((.072, .278, 0), [(.047, 0), (.047, .001)], "deck_dark")
    for side in (-1, 1):
        m.tube([(-.034, .127, side*.061), (.012, .123, side*.065),
                (.078, .16, side*.055), (.107, .19, side*.05)], .007, "paper", sides=5)
    for x, y in ((-.083, .148), (-.043, .163), (-.014, .183), (.005, .204), (.006, .229), (.005, .25)):
        m.tube([(x+.015, y-.007, -.035), (x-.007, y+.003, 0), (x+.015, y-.007, .035)], .004, "white", sides=5)
    return m


def instrument_rest():
    """Folding A-frame. The padded hooks catch the bottom of either instrument."""
    m = Mesh("InstrumentRest")
    for side in (-1, 1):
        x = side * .14
        m.tube([(x, .016, -.11), (x, .016, .17)], .015, "rubber")
        m.tube([(x, .023, .08), (side*.037, .48, .119)], .013, "steel_dark")
        m.tube([(side*.064, .24, .1), (side*.064, .072, .048),
                (side*.064, .072, -.11), (side*.064, .12, -.14)], .014, "rubber")
        m.tube([(side*.064, .096, -.129), (side*.064, .124, -.143)], .015, "cone")
    m.tube([(-.053, .472, .111), (.053, .472, .111)], .026, "rubber")
    m.tube([(-.103, .203, .097), (.103, .203, .097)], .012, "rail")
    return m


def birthday_flags():
    """Folded paper triangles on salvaged cord. The knots are 3.6 m apart."""
    m = Mesh("BirthdayFlags")
    def point(t):
        return (3.6*t, -1.0*t*(1-t), 0)

    m.tube([point(i/24) for i in range(25)], .006, "bone", sides=5)
    for i, ink in enumerate(("cab_red", "paper", "iris", "gold", "sign_green", "amb_red", "gold", "iris", "paper", "cab_red")):
        t = (i + .5)/10
        x, y, _ = point(t)
        tip = (x + .04*math.sin(4*i), y - .25 - .05*(i%3), .04*math.cos(i))
        crease = (x, y, .018)
        m.face([point(t-.043), crease, tip], ink, both=True)
        m.face([crease, point(t+.043), tip], ink, both=True)
    return m


def shift_apron():
    """Jules' café apron, strap folded over the amp. Origin at the top front edge."""
    m = Mesh("ShiftApron")
    m.tube([(-.048, .01, 0), (-.073, .01, .143), (0, .01, .158), (.068, .01, .131),
            (.043, .01, 0)], .011, "bone", squash=.3)
    rings = []
    for y, half in ((.011, .07), (-.08, .076), (-.16, .122), (-.49, .15)):
        rings.append([(i*half/5, y - .01*math.cos(i) if y < -.2 else y, -.026 + .011*math.sin(i*2.2))
                      for i in range(-5, 6)])
    m.loft(rings, "sign_green", closed=False)
    for side in (-1, 1):
        m.tube([(side*.12, -.16, -.037), (side*.137, -.255, -.044), (side*.15, -.37, -.032)],
               .007, "paper", squash=.4)
    m.box((0, -.284, -.042), (.135, .102, .005), "pine")
    m.box((0, -.231, -.045), (.135, .012, .007), "bone")
    return m


def frayed_strap():
    """Rory's webbing, one end still on the upper horn, the other trailing down to the floor."""
    m = Mesh("FrayedStrap")
    path = [(-.083, .508, .007), (-.139, .476, -.018), (-.18, .355, -.037), (-.19, .108, -.083),
            (-.183, .02, -.091), (-.18, .006, -.127), (-.155, .005, -.206), (-.197, .004, -.314)]
    for offset, width, ink in ((0, .018, "cab_dark"), (-.021, .003, "bone"), (.021, .003, "bone")):
        strip = [[(x+offset+dx, y, z) for dx in (-width, width)] for x, y, z in path]
        for a, b in zip(strip, strip[1:]):
            m.face([*a, *reversed(b)], ink, both=True)
    for i in range(-3, 4):
        m.tube([(-.197+.006*i, .004, -.314), (-.209+.005*i, .002, -.347+.013*math.sin(i))], .002, "bone", sides=4)
    m.box((-.185, .232, -.061), (.054, .02, .017), "brass")
    m.lathe(path[0], [(.009, -.004), (.009, .009)], "chrome", axis="z")
    return m


def garage_details():
    return (oil_and_drips(), floor_grate(), legion_umbrella(), orange_rental(), instrument_rest(),
            birthday_flags(), shift_apron(), frayed_strap())
