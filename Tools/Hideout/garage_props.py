"""Garage-specific meshes in scene metres, using the shared hideout palette."""
import math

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
