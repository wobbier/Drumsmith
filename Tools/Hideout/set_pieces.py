"""Room furniture and stage hardware. Floor pivots, fronts toward -Z."""
import math

from story_afterlife_mesh import Mesh


def pail():
    m = Mesh("PracticePail")
    m.lathe((0, 0, 0), [(.157, 0), (.16, .018), (.15, .025), (.132, .373),
                         (.126, .38), (.115, .38), (.11, .374)], "cone", 24)
    for y in (.045, .063, .081):
        m.lathe((0, y, 0), [(.154, 0), (.154, .007)], "ember", 24)
    m.lathe((0, .135, 0), [(.146, 0), (.142, .08)], "bone", 24)
    m.lathe((0, .15, 0), [(.146, 0), (.145, .02)], "navy", 24)
    m.tube([(-.145, .106, 0), (-.16, .106, 0), (-.142, .168, -.09),
            (-.065, .201, -.154), (.065, .201, -.154), (.142, .168, -.09),
            (.16, .106, 0), (.145, .106, 0)], .0035, "chrome")
    m.tube([(-.064, .201, -.154), (.064, .201, -.154)], .011, "paper")
    for angle in (-18, 72):
        m.box((0, .375 if angle < 0 else .376, 0), (.14, .001, .029), "steel_dark", (0, angle, 0))
    return m


def driver(m, x, y, z, r):
    # Stepped surround, paper cone and dust cap. Separate the rings by colour.
    for ink, profile in (
        ("steel_dark", [(1, -.06), (.96, -.12), (.91, -.12)]),
        ("rubber", [(.91, -.12), (.85, -.16), (.78, -.11)]),
        ("grille", [(.78, -.11), (.36, .07)]),
        ("amp", [(.36, .07), (.29, -.025), (.17, -.065), (0, -.08)]),
    ):
        # Build open rings so the cone remains visible behind the lip.
        rings = []
        for radius, depth in profile:
            rings.append([(x + r * radius * math.cos(i * math.pi / 12),
                           y + r * radius * math.sin(i * math.pi / 12), z + depth * r)
                          for i in range(24)])
        m.loft(rings, ink, inward=True)


def cabinet(name, w, h, d, rows, trim):
    m = Mesh(name)
    front = -d / 2
    combo = rows == 1
    top = h - (.14 if combo else .04)
    m.box((0, (h + .02)/2, .02), (w, h - .02, d - .04), "amp")
    m.box((0, (top + .05)/2, front + .033), (w - .04, top - .05, .018), "black")
    for side in (-1, 1):
        x = side * (w/2 - .02)
        m.box((x, h/2, front + .02), (.04, h - .04, .045), "amp")
        m.box((x - side*.018, (top + .05)/2, front - .004), (.007, top - .05, .008), trim)
        for y in (.045, h - .025):
            m.box((x, y, front + .028), (.045, .053, .07), "post")
            m.lathe((x, y, front - .01), [(.005, 0), (.005, .005)], "chrome", axis="z")
        for z in (-d*.32, d*.32):
            m.box((side*(w/2 - .056), .012, z), (.065, .024, .054), "rubber")
        if not combo:
            m.box((side*w/2, h*.62, 0), (.009, .155, .18), "steel_dark")
            m.box((side*(w/2+.006), h*.62, 0), (.006, .114, .142), "black")
            m.tube([(side*(w/2+.013), h*.62, z) for z in (-.078, .078)], .014, "post")
    for y in (.04, top + .01):
        m.box((0, y, front + .019), (w - .08, .04, .044), "amp")
        m.box((0, y, front - .004), (w - .08, .007, .008), trim)
    cols = 1 if combo else 2
    dx, dy = (w - .08)/cols, (top - .07)/rows
    for i in range(cols):
        for j in range(rows):
            driver(m, (i - (cols-1)/2)*dx, .06 + (j+.5)*dy, front + .006, .47*min(dx, dy))
    if combo:
        m.box((0, .57, -.15), (.55, .085, .032), "brass")
        for i in range(7):
            x = -.223 + .057*i
            m.lathe((x, .57, -.188), [(.015, 0), (.019, .019), (.019, .024)], "amp", axis="z")
            m.box((x, .578, -.189), (.003, .012, .002), "bone", (0, 0, i*17-45))
        m.tube([(-.109, h, 0), (-.085, h+.038, 0), (.085, h+.038, 0), (.109, h, 0)], .016, "deck_dark")
        for x in (-.11, .11):
            m.box((x, h+.005, 0), (.05, .014, .045), "brass")
    else:
        m.box((0, top/2+.026, front-.016), (.115, .034, .012), trim)
        for i in range(5):
            m.box(((i-2)*.017, top/2+.026, front-.023), (.009, .022, .003), "amp", (0, 0, -20))
    return m


def pa_top():
    m = Mesh("RoadPA")
    m.box((0, 0, .017), (.46, .75, .38), "amp")
    driver(m, 0, -.125, -.207, .19)
    for side in (-1, 1):
        m.box((side*.217, 0, -.192), (.026, .744, .044), "rubber")
        m.box((0, side*.36, -.192), (.41, .03, .044), "rubber")
        m.box((side*.16, .057, -.196), (.072, .027, .048), "black")
    m.box((0, .219, -.18), (.384, .21, .024), "black")
    for side in (-1, 1):
        m.box((0, .219 + side*.075, -.204), (.38, .012, .084), "steel_dark", (side*32, 0, 0))
        m.box((side*.162, .219, -.203), (.012, .182, .095), "steel_dark", (0, -side*35, 0))
    m.box((0, .219, -.211), (.126, .019, .04), "post")
    m.box((0, -.375, 0), (.1, .052, .1), "rubber")
    return m


def door_panel():
    # One 3.5 m section, scaled vertically for the partial section at the lintel.
    m = Mesh("RollUpSection")
    m.box((0, .24, .047), (3.5, .477, .026), "marble_shade")
    for x in (-1.31, -.437, .437, 1.31):
        m.box((x, .24, .026), (.759, .337, .021), "rail")
        m.box((x, .24, .014), (.72, .296, .018), "marble")
        m.box((x, .24, .004), (.62, .203, .008), "marble_shade")
    for y in (.019, .461):
        m.box((0, y, .018), (3.5, .035, .04), "chrome")
    for x in (-1.716, -.874, 0, .874, 1.716):
        m.box((x, .24, .015), (.062, .474, .039), "chrome")
        for y in (.059, .421):
            m.box((x, y, -.009), (.052, .115, .012), "steel")
            for dy in (-.027, .027):
                m.lathe((x, y+dy, -.021), [(.009, 0), (.009, .009)], "steel_dark", 6, "z")
        m.lathe((x, .015, -.017), [(.015, -.038), (.015, .038)], "post", axis="x")
    return m


def opener():
    m = Mesh("ChainDrive")
    m.box((0, 0, 0), (.42, .155, .55), "cab_red", taper=.94)
    m.box((0, .076, 0), (.428, .023, .556), "steel_dark")
    m.box((0, -.085, 0), (.396, .019, .51), "rubber")
    m.box((0, -.092, 0), (.32, .019, .23), "paper")
    m.box((0, 0, -.273), (.35, .092, .012), "cab_dark")
    for i in range(12):
        m.box((-.145+i*.018, 0, -.281), (.009, .064, .006), "amp")
    for side in (-1, 1):
        x = side*.17
        m.box((x, .14, 0), (.034, .12, .03), "post")
        m.tube([(x, .1, .02), (x, .2, .21)], .012, "steel")
        for i in range(2):
            m.box((x, .13+.042*i, -.016), (.014, .019, .004), "iron")
    m.tube([(0, .08, .38), (.02, -.105, .38), (.015, -.32, .36)], .004, "bone")
    m.box((.015, -.33, .36), (.085, .026, .025), "amb_red")
    return m


def organ():
    m = Mesh("TonewheelOrgan")
    # Open console, matching bench and radiating pedalboard.
    for side in (-1, 1):
        x = side*.56
        m.box((x, .045, 0), (.114, .09, .61), "deck_dark")
        m.box((x, .41, .12), (.079, .7, .32), "deck")
        m.lathe((x, 0, -.224), [(.05, .08), (.05, .12), (.033, .15), (.041, .59),
                                 (.053, .63), (.049, .72)], "wood")
        m.box((side*.605, .873, 0), (.055, .304, .6), "deck")
        m.box((side*.605, .924, .119), (.055, .37, .36), "deck")
        for z in (-.878, -.622):
            m.box((side*.394, .218, z), (.065, .436, .061), "deck", taper=1.25)
        m.box((side*.394, .14, -.75), (.045, .056, .265), "wood")
    m.box((0, .14, -.75), (.79, .061, .044), "deck")
    m.box((0, .45, -.75), (.9, .061, .35), "wood")
    m.box((0, .503, -.75), (.88, .055, .337), "deck_dark", taper=.96)
    m.box((0, .434, .22), (1.1, .62, .09), "deck_dark")
    m.box((0, .058, -.025), (.974, .068, .45), "deck")
    for i in range(15):
        m.box(((i-7)*.063, .102, -.071), (.052, .03, .433), "wood", (0, (7-i)*.52, 0))
        if i % 7 not in (2, 6) and i < 14:
            m.box(((i-6.5)*.063, .135, .04), (.034, .045, .235), "amp")
    m.box((0, .754, 0), (1.2, .094, .603), "wood")
    m.box((0, .938, .204), (1.19, .32, .18), "deck")
    for k in range(2):
        y, z = .827 + k*.088, -.21 + k*.143
        m.box((0, y-.026, z+.06), (1.16, .05, .32), "deck_dark")
        for i in range(36):
            x = (i-17.5)*.031
            m.box((x, y+.012, z), (.029, .035, .171), "paper")
            if i % 7 not in (2, 6) and i < 35:
                m.box((x+.0155, y+.043, z+.034), (.017, .03, .102), "rubber")
    m.box((0, 1.003, .08), (1.18, .103, .153), "amp")
    for side in (-1, 1):
        for i, length in enumerate((6, 4, 8, 2, 1, 4, 3, 2, 1)):
            x = side*.187 + (i-4)*.03
            z = -.012 - length*.011
            m.box((x, 1.011, z/2), (.017, .014, .018-z), "rail")
            ink = ("wood", "wood", "bone", "black", "bone", "bone", "black", "black", "bone")[i]
            m.box((x, 1.012, z), (.028, .033, .022), ink)
        for i in range(4):
            m.box((side*(.394+i*.04), 1.01, -.011), (.034, .05, .031),
                  "cone" if i == 0 else "bone", (18, 0, 0))
    m.box((0, 1.106, .132), (1.28, .038, .377), "wood")
    m.box((0, 1.084, -.041), (1.21, .008, .029), "brass")
    return m


def rotary_cabinet():
    m = Mesh("RotaryCabinet")
    m.box((0, .589, .249), (.6, 1.16, .05), "deck_dark")
    for x in (-.28, .28):
        m.box((x, .6, 0), (.04, 1.18, .55), "deck")
        m.box((x, .6, -.277), (.032, 1.17, .012), "wood")
    for y in (.03, .78, 1.18):
        m.box((0, y, 0), (.604, .04, .56), "wood")
    m.box((0, .405, 0), (.531, .708, .468), "deck_dark")
    m.box((0, .525, -.25), (.521, .462, .039), "deck")
    m.box((0, .539, -.273), (.124, .038, .009), "brass")
    # Keep the top cavity open so the rotating horn shows between the slats.
    for y in (.087, .143, .199, .255, .83, .895, .96, 1.025, 1.09, 1.155):
        m.box((0, y, -.254), (.527, .027, .049), "wood", (-19, 0, 0))
    return m
