"""Basement laundry geometry, measured from the left end of the line in metres."""
import math

from story_afterlife_mesh import Mesh

SPAN = 2.04
SHIRTS = (("RingerTee", 0.19, "bone", "cab_dark"), ("BandTee", 0.50, "amp", "grille"),
          ("BlueTee", 0.81, "iris", "navy"))


def line_height(t):
    return -0.28 * t * (1 - t)


def clothesline():
    mesh = Mesh("Clothesline")
    mesh.tube([(SPAN * i / 24, line_height(i / 24), 0) for i in range(25)], 0.004, "bone", sides=8)
    mesh.tube([(0, 0.11, 0), (0, 0.012, 0), (0.01, -0.005, 0), (0.025, 0.004, 0)],
              0.007, "steel")
    mesh.lathe((SPAN, 0, 0), [(0.022, -0.01), (0.022, 0)], "steel_dark", axis="x")
    return mesh


def hanging_shirt(name, t, fabric, trim):
    mesh = Mesh(name)
    # Each column hangs from a point on the shoulder, collar or sleeve. The outside
    # columns stop at the cuffs, leaving a straight side seam below each armpit.
    shoulder = 0.145
    hem = -0.50 if name == "RingerTee" else -0.55
    def top(x):
        return line_height(t + x / SPAN) - line_height(t)

    def panel(columns, cuff):
        rows = []
        for v in (0, 0.06, 0.32, 0.66, 0.96, 1):
            row = []
            for x, high, low in columns:
                y = top(x) + high * (1 - v) + low * v
                z = (0.008 + 0.014 * v) * math.sin(31 * x + v + t * 4)
                row.append((x + 0.013 * v**2, y, z))
            rows.append(row)
        for j, (upper, lower) in enumerate(zip(rows, rows[1:])):
            for i in range(len(columns) - 1):
                collar = j == 0 and abs(columns[i][0] + columns[i+1][0]) < 0.15
                ink = trim if collar or (cuff and j == 4) else fabric
                mesh.face([upper[i], lower[i], lower[i+1], upper[i+1]], ink, both=True)

    xs = [-0.17, -shoulder, -0.074, -0.037, 0, 0.037, 0.074, shoulder, 0.17]
    panel([(x, -0.044 * max(0, 1 - (x / 0.075)**2), hem + 0.009 * math.cos(26*x)) for x in xs], False)
    for side in (-1, 1):
        panel([(side * 0.17, 0, -0.18), (side * 0.23, -0.04, -0.19),
               (side * 0.29, -0.078, -0.157)], True)
        x = side * shoulder
        y = top(x)
        for z in (-0.009, 0.009):
            mesh.box((x, y + 0.008, z), (0.014, 0.061, 0.009), "wood", euler=(z * 600, 0, 0))
        mesh.lathe((x, y + 0.009, 0), [(0.006, -0.009), (0.006, 0.009)], "steel", axis="x")
    return mesh
