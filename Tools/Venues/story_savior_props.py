"""Props for the close shots at the 504 stop and the bar. All dimensions in metres."""
from math import cos, pi, sin, tau

from story_afterlife_mesh import Mesh, write_mtl
from venuegen import venue_folder

FOLDER = venue_folder("StorySavior")
BASE = "Assets/Venues/StorySavior/"


def parasol(name, cloth, trim):
    """Pivot on the hand. The two sides of the fabric are separate from the ribs."""
    m = Mesh(name)
    # Local vertical through the grip, brass collar and crook.
    m.lathe((0, 0, 0), [(.013, .03), (.011, .995), (.024, 1.014), (.012, 1.083)], "steel")
    m.lathe((0, 0, 0), [(.025, .624), (.032, .648), (.032, .693)], "iron")
    m.tube([(.056 * (1 - cos(i * pi / 8)), -.122 - .056 * sin(i * pi / 8), 0)
            for i in range(8, -1, -1)] + [(0, .070, 0)], .019, "wood", sides=8)
    for y in (.056, .668, 1.012):
        m.lathe((0, y, 0), [(.024, -.009), (.024, .009)], "brass")
    # Faceted gores. Each scallop rises between the rib tips. Set the lining
    # in from the shell; the contrast binding turns under around the edge.
    for k in range(10):
        def panel(j, r, lining=0):
            theta = tau * (k + j / 4) / 10
            scallop = sin(pi * j / 4)
            radius = r * (.642 - .026 * r * scallop)
            y = 1.008 - .315 * r ** 2 + .044 * scallop * r ** 3 - lining
            return radius * cos(theta), y, radius * sin(theta)

        spans = (.024, .26, .52, .72, .87, .94, .975, 1)
        for j in range(4):
            for a, b in zip(spans, spans[1:]):
                for dy, out in ((0, 1), (.007, -1)):
                    ink = trim if a >= .975 else cloth[k % 2] if a < .94 else "iron"
                    m.face([panel(j, a, dy), panel(j + 1, a, dy), panel(j + 1, b, dy), panel(j, b, dy)],
                           ink, outward=(0, out, 0))
            m.face([panel(j, 1), panel(j, 1, .007), panel(j + 1, 1, .007), panel(j + 1, 1)],
                   trim, outward=panel(j, 1))
        m.tube([panel(0, r, .012) for r in spans], .006, "steel_dark", sides=5)
        m.tube([(0, .68, 0), panel(0, .52, .012)], .005, "steel", sides=5)
        m.blob(panel(0, 1, .006), .012, "chrome", detail=0)
    return m


def grille():
    m = Mesh("Grate")
    m.box((0, .003, 0), (.61, .006, .32), "soot")
    for side in (-1, 1):
        m.box((0, .007, side * .145), (.61, .009, .026), "steel_dark")
    for i in range(-8, 9):
        m.box((i * .036, .007, 0), (.018, .007, .27), "steel")
    return m


def stanchion():
    m = Mesh("Post")
    m.lathe((0, 0, 0), [(.17, 0), (.17, .024), (.13, .038), (.046, .07), (.034, .11),
                         (.025, .14), (.025, .84), (.04, .85), (.04, .89)], "brass")
    m.blob((0, .92, 0), .06, "gold", detail=1)
    m.tube([(0, .875 - .83 * u * (1-u), u * 1.7) for u in (i / 12 for i in range(13))], .031, "velvet")
    return m


def pint():
    m = Mesh("Pint")
    m.lathe((0, 0, 0), [(.032, 0), (.032, .009), (.035, .016)], "marble_shade")
    m.lathe((0, 0, 0), [(.035, .016), (.044, .108), (.045, .135)], "gold_dark", sides=16)
    m.lathe((0, 0, 0), [(.045, .135), (.047, .155), (.04, .159)], "paper", sides=16)
    m.lathe((0, 0, 0), [(.0475, .152), (.0475, .157), (.045, .157)], "chrome", sides=16)
    return m


def pumps():
    m = Mesh("Taps")
    for x in (-.26, .26):
        m.lathe((x, 0, 0), [(.084, 0), (.084, .024), (.044, .04), (.044, .43)], "brass")
    m.lathe((0, .385, 0), [(.05, -.34), (.05, .34)], "brass", axis="x")
    for i, ink in enumerate(("navy", "paper", "wood", "cab_red")):
        x = (i - 1.5) * .126
        m.tube([(x, .387, 0), (x, .387, .13), (x, .31, .16)], .018, "chrome")
        m.tube([(x, .38, .086), (x, .485, .102), (x, .591, .11)], [.011, .022, .026], ink)
        m.blob((x, .54, .118), .012, "gold", detail=1, scale=(1, 1.65, 1))
    return m


def build():
    write_mtl(FOLDER, "KingWest", "../StoryHighway/Textures/AL_Palette.png")
    for m in (parasol("Blue", ("sky", "iris"), "cloud"), parasol("Cherry", ("cab_red", "crimson"), "paper"),
              grille(), stanchion(), pint(), pumps()):
        m.write(FOLDER, "KingWest")
