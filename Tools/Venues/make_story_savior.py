#!/usr/bin/env python3
"""Build the upstairs club and the street below it for Savior, booking 08B.

Run with ImageMagick 7, or pass --no-art to keep the existing neon sign.
"""
import os
import random
import subprocess
import sys

from story_afterlife_mesh import rot
from story_afterlife_people import actor, arm, clip, ftrack
import story_savior_props as props
from venuegen import Scene, look_rotation, repo_root, venue_folder, write_venue_json

ID = "StorySavior"
FOLDER = venue_folder(ID)
PINK = (1, .055, .26)
ICE = (.025, .65, 1)
HONEY = (1, .49, .17)
INK = (.045, .032, .058)
STEEL = (.13, .13, .16)
WHITE = (1, 1, 1)


def sign():
    """Draw the same split heart as the souvenir on the corkboard."""
    font = os.path.join(repo_root(), "Assets", "Fonts", "PermanentMarker-Regular.ttf")
    subprocess.run([
        "magick", "-size", "1280x384", "xc:#100c1d", "-font", font,
        "-stroke", "#ff457d", "-strokewidth", "12", "-fill", "none",
        "-draw", "path 'M197,299 L65,152 C3,30 151,13 197,104 C260,7 395,46 333,152 L197,299'",
        "-stroke", "#85ebff", "-draw", "polyline 220,49 156,189 222,173 171,315",
        "-strokewidth", "0", "-fill", "#ff568f", "-pointsize", "234",
        "-annotate", "-4x-4+370+253", "SAVIOR",
        "-fill", "#8aecff", "-pointsize", "54", "-kerning", "13", "-annotate", "+578+327", "EMO NIGHT",
        "-draw", "rectangle 386,300 544,306 rectangle 1032,300 1210,306",
        "-strip", "-depth", "8", "PNG24:" + os.path.join(FOLDER, "Marquee.png")
    ], check=True)


def car_signs():
    font = os.path.join(repo_root(), "Engine", "Assets", "Fonts", "Inter-Bold.ttf")
    for name, art in (
            ("TTC", ["-size", "384x192", "xc:#f7ede5", "-fill", "#ce1424", "-draw",
                     "polygon 6,36 109,36 132,10 252,10 275,36 378,36 325,127 267,127 240,180 144,180 117,127 59,127",
                     "-fill", "white", "-draw",
                     "rectangle 28,53 83,63 rectangle 301,53 356,63 rectangle 45,78 83,88 rectangle 301,78 339,88",
                     "-pointsize", "100", "-gravity", "center", "-annotate", "+0-5", "TTC"]),
            ("King", ["-size", "768x128", "xc:#100e13", "-fill", "#ffaf36", "-pointsize", "113",
                      "-kerning", "10", "-gravity", "center", "-annotate", "+0+0", "504 KING"])):
        subprocess.run(["magick", "-font", font, *art, "-strip", "-depth", "8",
                        "PNG24:" + os.path.join(FOLDER, name + ".png")], check=True)


def surface(s, parent, name, at, size, texture, tile=(1, 1), yaw=0, glow=0, rough=.85):
    local = texture in ("Marquee", "King", "TTC")
    path = ("Assets/Venues/StorySavior/" if local else "Assets/Hideout/Textures/") + texture + ".png"
    part = s.box(name, parent, at, size, WHITE, (0, yaw, 0), shadows=False, rough=rough,
                 emissive=WHITE if glow else None, emissive_intensity=glow)
    mat = part.components[-1]["Material"]
    mat["Textures"] = {"Diffuse": {"Path": path}}
    if glow:
        mat["Textures"]["Emissive"] = {"Path": path}
    mat["Tiling"] = [tile[0], -tile[1]]
    mat["Offset"] = [0, 1]
    return part


def neon(s, parent, at, size, color, strength=2, shape="Cube"):
    s.box("Tube" if shape == "Cube" else "Lamp", parent, at, size, color, emissive=color,
          emissive_intensity=strength, shadows=False, shape=shape)


def prop(s, parent, asset, at, yaw=180, scale=1):
    s.prop(asset, parent, "Assets/Models/Venue/" + asset + ".obj", at, yaw, scale)


def room(s, root):
    g = s.group("Upstairs", root)
    surface(s, g, "Floorboards", (0, -.1, -1.5), (18, .2, 19), "OakFloor", (6, 7), rough=.42)
    surface(s, g, "Brick", (0, 2.9, 8), (18, 5.8, .2), "BasementBrick", (7, 2))
    surface(s, g, "Street wall", (0, 2.9, -11), (18, 5.8, .2), "BasementBrick", (7, 2))
    s.slab("Ceiling", g, -9, 9, 5.8, 6, -11, 8, INK, shadows=False)
    for z in range(-10, 8, 3):
        s.box("Joist", g, (0, 5.63, z), (18, .3, .19), STEEL, shadows=False)
    for side in (-1, 1):
        surface(s, g, "Side wall", (9*side, 2.9, -1.5), (19, 5.8, .2), "BasementBrick", (7, 2), 90*side)
        for i, poster in enumerate(("DeathSquad", "GhostNotes", "KickDrumKids", "Rudiments", "Metronomes")):
            surface(s, g, "Flyer", (8.85*side, 2.1, -8 + i*3.1), (1.24, 1.8, .04),
                    "Poster" + poster, yaw=90*side, glow=.23)
        for z in (-9, -5, -1, 3, 7):
            s.box("Column", g, (8.66*side, 2.9, z), (.4, 5.8, .38), STEEL)
            neon(s, g, (8.43*side, 2.55, z), (.04, 3.3, .055), ICE if side == 1 else PINK)
        for j in range(19):
            u = j/18
            neon(s, g, (side*(1.8+6*u), 5.3-3*u*(1-u), -.45), (.09, .09, .09), HONEY, 3, "Sphere")
    stage = s.group("Backline", g)
    surface(s, stage, "Stage", (0, .25, 4), (13, .5, 8), "WoodDark", (6, 4))
    s.slab("Riser", stage, -2, 2, .5, .82, 3.85, 7.25, INK)
    neon(s, stage, (0, .74, 3.84), (4, .028, .03), ICE)
    neon(s, stage, (0, .38, -.015), (12.8, .032, .03), PINK)
    prop(s, stage, "DrumRug", (0, .83, 5.55), 0, .95)
    for side in (-1, 1):
        for z in (1, 5.3):
            prop(s, stage, "SpeakerTall", (5.92*side, .5, z), 180 + 12*side)
        prop(s, stage, "TourGuitarCab", (3.9*side, .5, 5.65))
        prop(s, stage, "TourAmpHead", (3.9*side, 1.25, 5.65))
        prop(s, stage, "RoadCase", (5*side, .5, 4.6), 180 + side*9)
        prop(s, stage, "CableCoil", (4.1*side, .51, 4))
        for x in (1.34, 3.9):
            prop(s, stage, "FloorMonitor", (side*x, .5, .56), 180+side*18)
        for j in range(4):
            x = side*(4.14+j*.53)
            neon(s, stage, (x, 2.86, 7.64), (.065, 4.13-j*.59, .08), PINK if j%2 else ICE, 2.25)
    surface(s, stage, "House sign", (0, 3.85, 7.63), (6.8, 2.04, .12), "Marquee", glow=2.35)
    stage_details(s, stage)
    back_wall(s, g)
    s.light("Sign spill", g, (0, 3.7, 7.2), "Point", PINK, 42, 6)
    s.light("Skylight", g, (0, 8, -6), "Directional", (1, .82, .71), .38,
            rot=(52, 18, 0), shadows=True, show="Static")
    s.light("Front fill", g, (0, 4.2, -.6), "Point", (1, .76, .61), 55, 12, show="Static")
    # During the letter the floor goes dark. The kick brings its colour back.
    live = s.story("Band lighting", g, "message", False, fade=.4, unless="full_volume")
    solo = s.story("Alone at the mic", g, "message", fade=.4, unless="full_volume")
    s.light("Pinspot", solo, (0, 5.2, -1), "Spot", (1, .83, .64), 310, 9,
            rot=look_rotation((0, 5.2, -1), (0, 1.8, 1.65)), inner=11, outer=21)
    for i, side in enumerate((-1, 1)):
        tint = (PINK, ICE)[i]
        for kind, eye, target, power, cone in (
                ("Wash", (3.6*side, 5.3, .7), (2.8*side, 1.2, 3.7), 670, 44),
                ("Beam", (4.2*side, 4.8, 6), (1.9*side, .5, -4), 1050, 10),
                ("Spot", (1.6*side, 5.2, .7), (0, 1.6, 5.45), 480, 20)):
            s.box("Can", g, eye, (.26, .22, .3), STEEL, rot=look_rotation(eye, target))
            s.light(kind, live, eye, "Spot", tint if kind != "Spot" else (1, .85, .69), power, 16,
                    rot=look_rotation(eye, target), inner=cone*.55, outer=cone, show=kind, group=i)
        s.light("Rail spill", live, (side*2.73, 2.95, .06), "Point", tint, 15, 4.86, fog=.12)
        s.light("Balcony wash", live, (5*side, 4, -4), "Point", tint, 80, 11, show="Wash", group=i)


def stage_details(s, stage):
    # Frame the backline with gathered velvet and a pipe rig under the joists.
    for side in (-1, 1):
        for i in range(9):
            surface(s, stage, "Velvet fold", (side*(6.4+i*.29), 2.84, 7.5-(i%2)*.1),
                    (.35, 5.5, .14), "FabricRust", (1, 4), side*(26 if i%2 else -26))
        for z in (.71, 5.97):
            s.box("Lighting pipe", stage, (side*3.43, 5.5, z), (6.8, .062, .07), STEEL, metallic=.6)
            for x in (1.6, 3.6, 4.2, 6.05):
                s.box("Clamp", stage, (side*x, 5.32 if z < 1 else 5.15, z),
                      (.048, .39 if z < 1 else .76, .044), STEEL)
        prop(s, stage, "StageFan", (4.85*side, .5, .68), side*21)
        prop(s, stage, "CableA", (side*3.63, .51, 3.78), side*7)
        prop(s, stage, "Bottle", (side*1.31, .82, 4.4), side*19)
        # PA patch, song order and the corners of the guitar marks.
        for x, z in ((2.87, 1.83), (1.48, 3.99)):
            surface(s, stage, "Taped setlist", (side*x, .513 if z < 2 else .837, z),
                    (.32, .008, .43), "Setlist", yaw=side*5)
        for dx in (-.18, .18):
            s.box("Gaffer", stage, (side*(3+dx), .509, 2.37), (.16, .008, .045), (.95, .75, .2))
        for x in (5.41, 6.71):
            prop(s, stage, "RoadCase", (side*x, 0, -8.9), 15*side, .78)
    s.box("Cable tray", stage, (0, 5.36, 7.38), (13.51, .13, .23), INK)


def back_wall(s, room):
    # The view over the kit. Keep the far wall on the dark side, with
    # reflected street colour and practicals above the side booths.
    for side, colour in ((-1, PINK), (1, ICE)):
        for x in (2.52, 4.01, 5.5):
            surface(s, room, "Street below", (side*x, 2.73, -10.82), (1.3, 2.13, .04),
                    "WindowNight", yaw=180, glow=.45)
            for y in (1.61, 2.57, 3.85):
                s.box("Sash", room, (side*x, y, -10.74), (1.47, .087, .18), STEEL)
            s.box("Transom", room, (side*x, 2.74, -10.76), (.06, 2.12, .071), STEEL)
        for y in (1.43, 4.04):
            neon(s, room, (side*4.03, y, -10.61), (4.52, .043, .043), colour, 1.28)
        s.light("City glow", room, (side*3.87, 3.37, -9.74), "Point", colour, 31, 5.97, fog=.14)
        s.box("Stairwell door", room, (side*.645, 1.27, -10.81), (1.25, 2.54, .15), INK)
        s.box("Panic bar", room, (side*.65, 1.11, -10.68), (1.1, .085, .14), STEEL)
        neon(s, room, (side*.68, 1.9, -10.717), (.78, .45, .021), HONEY, .31)
    surface(s, room, "Stairs", (0, 3.28, -10.78), (2.41, .72, .15), "Marquee", yaw=180, glow=1.27)


def club_cast(s, parent):
    # These patrons are in the shots at the bar and on the front rail. Keep
    # the centre aisle clear of the singer's low camera during the shuffle.
    cast = s.story("Last call crowd", parent, "crowd_gone", False, fade=0, unless="crowd_back")
    talk = clip(ID, "AtTheBar", 156, [
        ftrack("Nod", [(0, 6), (18, 14), (41, 1), (87, -4), (119, 8), (156, 6)], "SmoothStep"),
        ftrack("Mouth", [(0, 0), (10, .45), (19, .1), (28, .64), (36, 0), (156, 0)], "SmoothStep"),
        ftrack("HeadTurn", [(0, -5), (43, -18), (99, 22), (138, 16), (156, -5)], "SmoothStep")])
    actor(s, cast, "Pulling a pint", "ShopKeeper_01", "03_B", (-7.635, 0, -3.73), 74,
          motion=talk, Lean=8, LeftArm=arm(hand=(-.22, 1.54, .52)), RightArm=arm(hand=(.24, 1.2, .45)))
    for i, (body, atlas, z) in enumerate((("Mother_02", "04_A", -6.5), ("Son_01", "01_C", -5.2),
                                         ("Rigged", "02_A", -3.9))):
        actor(s, cast, "At the bar", body, atlas, (-5.72, 0, z), -64 if i != 1 else -114,
              "Seated", SeatHeight=.81, TuckTail=True, motion=talk, speed=.72+i*.26,
              LeftArm=arm(31, 19, 61), RightArm=arm(22, 23, 95), Lean=6)
    # Two separate gestures so the foreground doesn't become one line of
    # identical loops. Their timing drifts as the show continues.
    for side, bodies in (
            (-1, (("Mother_02", "02_B"), ("Daughter_01", "01_C"), ("Son_01", "03_A"), ("Rigged", "04_B"))),
            (1, (("ShopKeeper_01", "01_C"), ("Daughter_01", "03_B"), ("Mother_01", "02_C"), ("Son_01", "04_A")))):
        reach = "LeftArm" if side == 1 else "RightArm"
        cheer = clip(ID, "Front"+reach, 84, [
            ftrack(reach+".Raise", [(0, 70), (17, 123), (28, 91), (42, 148), (54, 134), (84, 70)], "SmoothStep"),
            ftrack("Crouch", [(0, .08), (19, .01), (32, .09), (43, 0), (57, .052), (84, .08)], "SmoothStep"),
            ftrack("Nod", [(0, 14), (21, -16), (31, 9), (44, -19), (84, 14)], "SmoothStep"),
            ftrack("Mouth", [(0, 0), (34, .15), (45, .68), (61, .38), (84, 0)], "SmoothStep")])
        steps = (cheer, talk) if side < 0 else (talk, cheer)
        for i, (body, atlas) in enumerate(bodies):
            x = side*(1.32+i*1.045)
            actor(s, cast, "On the rail", body, atlas, (x, 0, -.67-.14*(i%2)), -side*(8+i*3),
                  motion=steps[i%2], speed=.88+.11*i+.045*side,
                  Lean=3, HeadTilt=side*6, LeftArm=arm(27+i*17, 7, 48), RightArm=arm(68-i*10, 13, 31))


def pub_details(s, g):
    s.prop("Draught", g, props.BASE+"Taps.obj", (-7.125, 1.182, -3.84), -90)
    prop(s, g, "CounterTill", (-6.87, 1.18, -6.91), 115, .88)
    for i in range(3):
        prop(s, g, "Keg", (-7.45, 0, -8.12-i*.61))
    for i in range(6):
        prop(s, g, "Bottle", (-7.067, 1.18, -4.49-.175*i), 13*i, .83+.1*(i%3))
    for z in (-5.1, -3.84):
        s.prop("House pint", g, props.BASE+"Pint.obj", (-6.45, 1.183, z), 0)
    for z in (-2.47, -2.96):
        s.box("Paper coaster", g, (-6.55, 1.185, z), (.168, .007, .168), (.82, .68, .51),
              (0, z*21, 0), shape="Cylinder")
    surface(s, g, "Rubber mat", (-6.91, 1.19, -2.67), (.29, .018, .92), "RugBar")
    surface(s, g, "Their ticket", (-6.535, 1.188, -2.7), (.15, .006, .074), "HeadlineTicket", yaw=23)
    s.box("Napkin stack", g, (-6.98, 1.216, -2.05), (.16, .072, .16), (.92, .87, .76), (0, 17, 0))
    s.light("Amber on the glasses", g, (-6.79, 1.72, -2.73), "Point", (1, .67, .42), 1.7, 1.32, fog=0)
    for x, z, yaw in ((6.97, -2.18, 19), (7.1, -5.4, -12), (6.9, -8.3, 44)):
        table = s.entity("Two top", g, (x, 0, z), (0, yaw, 0))
        for y, width, h in ((.038, .52, .07), (.54, .085, 1.01), (1.063, .83, .068)):
            s.box("Pub table", table, (0, y, 0), (width, h, width), STEEL, shape="Cylinder")
        for sign in (-1, 1):
            prop(s, table, "Stool", (0, 0, sign*.69))
            s.prop("Pint", table, props.BASE+"Pint.obj", (.11*sign, 1.097, sign*.18))
        prop(s, table, "Bottle", (0, 1.097, 0))
        s.box("Pendant cable", g, (x, 4.35, z), (.022, 2.89, .022), STEEL)
        prop(s, g, "MillPendant", (x, 2.8, z), 0, .46)
        s.light("Table lamp", g, (x, 2.58, z), "Point", HONEY, 12, 3.75, fog=.12)


def bar(s, root):
    g = s.group("Last call", root)
    surface(s, g, "Counter", (-6.85, .55, -3.9), (1.05, 1.1, 7), "WoodDark", (1, 4))
    surface(s, g, "Bartop", (-6.85, 1.14, -3.9), (1.25, .08, 7.2), "OakFloor", (1, 3), rough=.22)
    neon(s, g, (-6.29, 1.04, -3.9), (.06, .045, 7), PINK)
    for z in (-6.5, -5.2, -3.9, -2.6, -1.3):
        prop(s, g, "Stool", (-5.77, 0, z))
        s.box("Cord", g, (-6.8, 4.3, z), (.022, 2.8, .022), INK)
        neon(s, g, (-6.8, 2.9, z), (.2, .25, .2), HONEY, 3, "Sphere")
        s.light("Pendant", g, (-6.8, 2.65, z), "Point", HONEY, 6, 3, fog=0)
    for y in (1.25, 2):
        s.box("Shelf", g, (-8.18, y, -4), (.54, .08, 6.4), STEEL)
        neon(s, g, (-8.34, y+.18, -4), (.05, .08, 6.4), ICE)
        for i in range(22):
            prop(s, g, "Bottle", (-8.1, y+.04, -6.9+i*.27), i*60, .95+.12*(i%3))
    pub_details(s, g)
    club_cast(s, g)
    for z, until in ((-2.47, "daybreak"), (-2.96, "last_glass")):
        drink = s.story("Drink", g, "two_drinks", fade=.18, pos=(-6.55, 1.189, z), unless=until)
        s.prop("Amber pint", drink, props.BASE+"Pint.obj", (0, 0, 0), 0, 1.12)


def storefront(s, closed, night, morning):
    # The coach lights and the mirrored glass in the doors stay on the closed
    # facade. The open-door reverse has its own jambs and no glass over the cast.
    for side, colour, poster in ((-1, ICE, "GhostNotes"), (1, PINK, "DeathSquad")):
        x = side*1.82
        surface(s, closed, "Paste-up", (x, 1.57, .456), (.64, .98, .035), "Poster"+poster, glow=.28)
        for i, handbill in enumerate(("KickDrumKids", "Metronomes", "Rudiments")):
            part = surface(s, closed, "Stapled bill", (x+side*(i-1)*.208, .87, .44-.012*i),
                           (.23, .33, .012), "Poster"+handbill, glow=.2)
            part.components[0]["Rotation"][2] = (9, -3, -11)[i]
        for u in (.044, 1.27, 2.21, 4.61, 7.28):
            s.box("Cast iron trim", closed, (side*u, 1.44, .314), (.066, 2.88, .129), STEEL, metallic=.47)
        for y in (.28, 2.61):
            s.box("Copper kick plate", closed, (side*.672, y, .344), (1.15, .27, .068),
                  (.32, .146, .052), rough=.34, metallic=.68)
        s.box("Window muntin", closed, (side*.67, 1.59, .32), (.037, 1.48, .062), STEEL)
        for y in (1.48, 1.96):
            s.box("Glazing bar", closed, (side*.67, y, .31), (1.15, .038, .057), STEEL)
        s.box("Light box", closed, (x, 2.44, .35), (.29, .39, .32), STEEL)
        neon(s, closed, (x, 2.43, .18), (.24, .29, .04), HONEY, 1.3)
        for i in range(6):
            s.box("Venetian blind", closed, (side*3.4, 2.62-.11*i, .4), (2.16, .083, .043), STEEL, (20, 0, 0))
        surface(s, closed, "Concert news", (side*3.77, 1.65, .426), (.57, .79, .012),
                "PosterMagazine", glow=.24)
        s.box("Plinth", closed, (side*4.76, .29, .313), (5.15, .58, .29), STEEL)
        for u in (2.22, 4.58):
            s.box("Downspout", closed, (side*u, 1.48, .232), (.088, 2.96, .088), STEEL, shape="Cylinder")
        for i in range(7):
            neon(s, night, (side*(.175 + .354*i), 2.919, -1.47), (.108, .108, .108), HONEY, 2.1, "Sphere")
        for i in range(3):
            s.box("Awning rib", closed, (side*(.45 + i*.91), 2.92, -.474), (.04, .072, 1.92), STEEL)
        s.light("Window spill", night, (side*3.72, 2.04, -1.22), "Point", colour, 18, 5, fog=.05)
        s.light("Door light", closed, (side*1.7, 2.26, -.54), "Point", HONEY, 5.7, 3.65, fog=.05)
    surface(s, closed, "Admission runner", (0, .014, -.18), (2.83, .024, .85), "RugRed", (2, 1))
    unlit = surface(s, morning, "Lights out", (0, 3.72, -1.59), (4.6, 1.38, .15), "Marquee")
    unlit.components[-1]["Material"]["DiffuseColor"] = [.18, .18, .18]
    surface(s, closed, "Route plate", (2.38, 2.34, -2.69), (.72, .135, .039), "King", glow=.86)
    prop(s, closed, "WheelieBin", (3.33, .004, -.084), -12, .8)
    surface(s, closed, "Left on the seat", (-3.88, .49, -.12), (.36, .018, .29), "PosterMagazine", yaw=12)
    # Warm metal edge, drain, and the grooved paving on the streetcar platform.
    for x in (-4.45, -.63, 3.1):
        s.prop("Storm drain", closed, props.BASE+"Grate.obj", (x, -.174, -3.328))
    for i in range(-6, 7):
        s.box("Paving seam", closed, (i*.91, .001, -1.68), (.015, .004, 2.43), STEEL, shadows=False)
    for i in range(3):
        s.box("Warning strip", closed, (0, .005, -2.94+i*.055), (18, .009, .032), (.86, .46, .082))
    for x in (-6, -2.6, 1.6, 6.25):
        s.box("Lane dash", closed, (x, -.17, -4.47), (1.84, .006, .098), (.74, .73, .62), shadows=False)


def shower(s, night):
    # Leave a dry strip behind the awning and under the pair. The road takes
    # the heavy spray, a second curtain stops at the top of their canopies.
    for z, depth, rate, bottom in ((-4.28, 2.72, 2850, 0), (-2.19, 1.42, 1030, 2.11)):
        rain = s.entity("Rain on King", night, (.57, 5.25, z), (0, 0, 174))
        duration = (5.25-bottom)/11
        rain.add({"Type": "ParticleSystem", "Simulation": "GPU", "SimulationSpace": "World",
                  "Looping": True, "Shape": "Box", "BoxSize": [11, .08, depth], "Lifetime": [duration]*2,
                  "Speed": [11, 11], "Size": [.011, .021], "StartColor": [.53, .74, 1],
                  "EndColor": [.44, .66, .84], "Intensity": 1.06, "Gravity": 0, "Drag": 0,
                  "Blend": "Additive", "EmissionRate": rate, "MaxParticles": int(rate*.57),
                  "StartAlpha": .57, "EndAlpha": .23, "CameraFadeDistance": 2.1,
                  "Alignment": "Stretched", "StretchFactor": .028, "FadeIn": .04})
    rng = random.Random(84)
    for x, col in ((-3, ICE), (-.7, PINK), (.7, PINK), (2.44, HONEY)):
        for i in range(18):
            neon(s, night, (x+rng.uniform(-.3, .3), -.167, -3.23-i*.126),
                 (rng.uniform(.16, .92), .009, rng.uniform(.035, .11)), col, rng.uniform(.07, .34), "Sphere")
    for x, z, width, depth in ((1.17, -3.97, 1.83, .91), (-2.21, -3.57, 1.83, .74), (.021, -2.33, .92, .52)):
        h = -.163 if z < -3 else .008
        s.box("Puddle", night, (x, h, z), (width, .011, depth), (.092, .137, .2),
              rough=.25, metallic=.26, shape="Sphere", shadows=False,
              emissive=(.23, .15, .34), emissive_intensity=.081)
        ripple = s.entity("Ripples", night, (x, h+.009, z))
        ripple.add({"Type": "ParticleSystem", "SimulationSpace": "World", "Looping": True, "Gravity": 0,
                    "Shape": "Box", "BoxSize": [width*.7, .001, depth*.62], "Alignment": "Horizontal",
                    "Lifetime": [.24, .42], "Size": [.036, .058], "Speed": [0, 0], "EndSize": 4.6,
                    "StartColor": [.44, .66, .91], "StartAlpha": .75, "EndAlpha": 0, "Intensity": 1.54,
                    "Blend": "Additive", "EmissionRate": 33, "MaxParticles": 24,
                    "Texture": "Assets/Venues/StoryLegion/Textures/Ripple.png"})


def umbrellas(s, closed):
    # The film jumps from two_umbrellas straight to daybreak. At the actual
    # gig they leave much earlier, when the camera finds the pair of drinks.
    waiting = s.story("Before sunrise", closed, "daybreak", False, fade=0)
    for side, x, body, parasol, grip in ((1, -.58, "Rigged", "Blue", 1.29),
                                        (-1, .58, "Daughter_01", "Cherry", 1.206)):
        flag = "two_umbrellas" if side < 0 else "two_drinks"
        pair = s.story("At the stop", waiting, flag, side < 0, fade=0,
                       pos=(x, 0, -2.17), unless="two_drinks" if side < 0 else None)
        # Their near hands carry the umbrellas. Pitch the shaft so each canopy
        # clears both faces and moves away from its neighbour at the crown.
        yaw = side*111
        hand = (side*.263, grip, .199)
        arm_name = "RightArm" if side > 0 else "LeftArm"
        glance = clip(ID, "Glance"+parasol, 139, [
            ftrack("HeadTurn", [(0, -side*8), (32, -side*23), (97, -side*19), (139, -side*8)], "SmoothStep"),
            ftrack("Nod", [(0, 7), (45, 1), (77, 4), (89, 0), (139, 7)], "SmoothStep"),
            ftrack("Lean", [(0, 1), (58, 6), (101, 4), (139, 1)], "SmoothStep")])
        actor(s, pair, "Waiting", body, "01_A", (0, 0, 0), yaw, dress="Vocals" if side > 0 else "Own",
              motion=glance, speed=1 if side > 0 else 1.23, HeadTilt=side*5,
              **{arm_name: arm(hand=hand, pole=(side*.49, -1, 0), fingers=(0, .12, 1),
                               palm=(-side, 0, 0), grip=.84)})
        held = s.entity(parasol+" umbrella", pair, rot(hand, (0, yaw, 0)), (7, 0, side*13))
        held.add({"Type": "Model", "ModelPath": props.BASE+parasol+".obj"})
        runoff = s.entity("Drips at the rim", held, (0, .696, 0))
        runoff.add({"Type": "ParticleSystem", "SimulationSpace": "World", "Looping": True,
                    "Shape": "Cone", "ShapeRadius": .629, "EmitFromShell": True, "ConeAngle": 81,
                    "EmissionRate": 125, "MaxParticles": 69, "Lifetime": [.18, .46], "Gravity": 1,
                    "Speed": [.16, .41], "Size": [.009, .018], "EndSize": .63, "Intensity": 1.17,
                    "StartColor": [.59, .83, 1], "StartAlpha": .63, "EndAlpha": 0, "Blend": "Additive",
                    "Alignment": "Stretched", "StretchFactor": .027})


def street(s, root):
    # A second set below the club. The waiting and closing shots share the same curb.
    g = s.group("Streetcar stop", root, pos=(0, -5, -12))
    closed = s.story("Closed doors", g, "finale/tape/doorway", False, fade=0, cull=True)
    surface(s, closed, "Facade", (0, 2.4, .72), (22, 5.2, .28), "BasementBrick", (8, 2))
    surface(s, g, "Sidewalk", (0, -.1, -1.22), (22, .2, 3.6), "ConcreteFloor", (7, 1), rough=.28)
    surface(s, g, "Wet road", (0, -.3, -7), (22, .25, 8), "ConcreteFloor", (6, 3), rough=.09)
    for x in range(-10, 11):
        s.box("Kerb", g, (x, -.11, -3), (.984, .2, .27), (.48, .45, .51))
    for z in (-6.1, -7.58):
        s.box("Streetcar rail", g, (0, -.168, z), (22, .02, .1), STEEL, rough=.18, metallic=.86)
    for x in (-6, -3.4, 3.4, 6):
        s.box("Window", g, (x, 1.6, .54), (2.3, 2.6, .1), INK)
        for u in (-.53, .53):
            neon(s, g, (x+u, 1.65, .47), (1, 2.35, .03), (.13, .061, .11), .7)
        for y in (.35, 1.1, 2.8):
            s.box("Frame", g, (x, y, .38), (2.5, .08, .16), STEEL)
    s.box("Doors", closed, (0, 1.38, .5), (2.9, 2.76, .22), INK)
    panes = s.story("Lobby through glass", closed, "daybreak", False, fade=0)
    for side in (-1, 1):
        s.box("Door glass", closed, (side*.67, 1.58, .374), (1.16, 1.5, .039), (.067, .115, .14), rough=.21)
        neon(s, panes, (side*.67, 1.58, .345), (1.16, 1.5, .012), HONEY, .24)
        s.box("Push bar", closed, (side*.67, 1.09, .29), (1.23, .06, .1), STEEL)
    s.box("Canopy", g, (0, 3.04, -.5), (5, .18, 2.2), INK)
    prop(s, g, "PlatformBench", (-3.4, 0, -.1), yaw=0)
    s.box("Stop pole", g, (2.38, 1.62, -2.6), (.08, 3.24, .08), STEEL)
    s.box("Stop flag", g, (2.38, 2.93, -2.68), (.47, .72, .04), (.9, .05, .025))
    neon(s, g, (2.38, 3.05, -2.71), (.42, .18, .02), WHITE, .6)
    night = s.story("Last service", g, "daybreak", False, fade=0)
    surface(s, night, "Marquee", (0, 3.72, -1.59), (4.6, 1.38, .15), "Marquee", glow=1.8)
    s.light("Neon spill", night, (0, 2.72, -2), "Point", PINK, 26, 7)
    s.light("Street light", night, (-3, 3.9, -4.25), "Point", ICE, 48, 11)
    morning = s.story("First car", g, "daybreak", fade=.15)
    s.light("First light", morning, (6, 2.77, -5.3), "Point", (1, .69, .38), 880, 19, fog=.31)
    s.light("Dawn across the bench", morning, (1.8, 2.98, -3.1), "Spot", (1, .77, .61), 615, 13,
            rot=look_rotation((1.8, 2.98, -3.1), (-3.82, .49, -.89)), inner=13, outer=33, fog=.73)
    s.light("Sky fill", morning, (-3.6, 4.4, -2.8), "Point", (.66, .81, 1), 248, 14)
    s.light("Curb fill", night, (.18, 2.34, -4.23), "Point", (.83, .83, 1), 16, 5.4, fog=.05)
    storefront(s, closed, night, morning)
    shower(s, night)
    umbrellas(s, closed)
    return g, closed


def streetcar(s, hall):
    # The King car is stopped on the curbside rails, seen broadside through the doors.
    car = s.group("TTC 504 King", hall, pos=(0, -.17, -6.84))
    red = (.89, .025, .045)
    glass = (.08, .16, .21)
    for x in (-6, 0, 6):
        s.box("Skirt", car, (x, .51, 0), (5.66, .79, 2.47), red, emissive=red, emissive_intensity=.28)
        s.box("Waist", car, (x, 1.08, 0), (5.66, .41, 2.46), WHITE, emissive=WHITE, emissive_intensity=.31)
        s.box("Far windows", car, (x, 2, -1.16), (5.66, 1.5, .09), glass, emissive=glass, emissive_intensity=.53)
        s.box("Skirt stripe", car, (x, .37, 1.25), (5.66, .08, .045), STEEL)
        s.box("Sill", car, (x, 1.3, 1.25), (5.66, .08, .045), STEEL)
        s.box("Upper rail", car, (x, 2.64, 1.23), (5.66, .19, .066), INK)
        s.box("Light strip", car, (x, 2.53, 1.24), (5.66, .028, .044), HONEY, emissive=HONEY, emissive_intensity=.34)
        s.box("Roof", car, (x, 2.9, 0), (5.66, .37, 2.4), red, emissive=red, emissive_intensity=.36)
        for side in (-1, 1):
            s.box("Bogie", car, (x+side*1.61, .23, 0), (.46, .46, 1.71), INK,
                  shape="Cylinder", rot=(90, 0, 0), shadows=False)
            for pane in (0, 1):
                u = x + side*(.68+1.35*pane)
                door = pane and x == 0
                s.box("Pillar", car, (u-.63*side, 1.94, 1.208), (.169, 1.27, .18), INK)
                if door:
                    s.box("Door", car, (u, 1.45, 1.24), (1.38, 2.64, .08), INK)
                    s.box("Door trim", car, (u, 1.4, 1.29), (1.30, 2.44, .03), red)
                    neon(s, car, (u, 1.56, 1.333), (1.15, 1.99, .035), glass, .57)
                    s.box("Door threshold", car, (u, .285, 1.34), (1.22, .079, .086), STEEL)
                else:
                    # A warm bench and passengers behind tinted glazing. The
                    # silhouettes read either side of the two faces in the cut.
                    s.box("Seat back", car, (u, 1.43, -.29), (1.25, .62, .14), red)
                    if (x, side, pane) in ((0, -1, 0), (6, -1, 1), (-6, 1, 1)):
                        model = {0:"Neighbour", 6:"OldLegionfriend", -6:"Familyfriend"}[x]
                        s.prop("Commuter", car, "Assets/Venues/StoryLegion/Models/People/Seated_"+model+".obj",
                               (u+.24*side, .944, .08), side*56, .92)
                    pane_mat = s.box("Rain glass", car, (u, 1.94, 1.304), (1.21, 1.21, .023), glass,
                                     emissive=glass, emissive_intensity=.64, shadows=False, rough=.29)
                    pane_mat.components[-1]["Material"].update(RenderMode=1, Opacity=.36, BlendMode=0)
                neon(s, car, (u, 2.48, 1.34), (1.12, .045, .025), (1, .83, .58), 1.4)
                s.box("Stanchion", car, (u, 1.56 if door else 1.93, 1.373), (.045, 1.99 if door else 1.18, .03),
                      INK if door else HONEY)
    for x in (-3, 3):
        s.box("Bellows", car, (x, 1.51, 0), (.43, 2.78, 2.26), STEEL)
    surface(s, car, "Route display", (0, 2.75, 1.39), (2.49, .41, .04), "King", yaw=180, glow=1.2)
    surface(s, car, "TTC", (1.62, 2.75, 1.39), (.74, .37, .04), "TTC", yaw=180, glow=1)
    for x in (-.82, .82):
        surface(s, car, "TTC crest", (x, 1.08, 1.27), (.72, .36, .04), "TTC", yaw=180, glow=.85)
    s.light("Interior", car, (0, 2.37, .93), "Point", (1, .74, .42), 5, 3, fog=0)
    s.light("Doors open", car, (0, 2.1, 2.3), "Point", (.6, .81, 1), 13, 5, fog=0)


def box_office(s, hall):
    # End the ropes before the drummer spins to face the lens.
    surface(s, hall, "Runner", (0, .009, 5.9), (2.58, .012, 10.95), "RugRed", (1, 4), rough=.62)
    for side in (-1, 1):
        for z in (3.12, 4.82, 6.52, 8.22):
            s.prop("Velvet rope", hall, props.BASE+"Post.obj", (side*1.494, 0, z))
        s.box("Finial post", hall, (side*1.494, .45, 9.92), (.065, .9, .065), (.73, .45, .18), shape="Cylinder")
        s.box("Finial", hall, (side*1.494, .92, 9.92), (.126, .126, .126), (.81, .55, .19), shape="Sphere")
        for y, height in ((.13, .26), (.91, .07), (2.56, .09), (3.04, .22)):
            s.box("Wall trim", hall, (side*2.23, y, 5.87), (.095, height, 10.95), STEEL)
        for i, z in enumerate((1.355, 2.83, 4.07, 5.53, 6.77, 8.23, 9.47)):
            for j in range(2):
                flyer = surface(s, hall, "Wheatpaste", (side*2.27, 1.31+j*.438, z), (.32, .4, .013),
                                "Poster"+("Metronomes", "KickDrumKids", "Magazine")[(i+j)%3],
                                yaw=90*side, glow=.14)
                flyer.components[0]["Rotation"][0] = (-1)**(i+j)*7
    s.prop("Coat check", hall, "Assets/Venues/StoryLegion/Models/CoatRack.obj", (-1.94, 0, 4.35), 90, .87)
    for z in (5.8, 6.73):
        prop(s, hall, "RoadCase", (-1.95, 0, z), 86, .78)
    surface(s, hall, "Tickets", (1.984, .557, 5.38), (.574, 1.114, 2.69), "WoodSlats")
    surface(s, hall, "Cash desk", (1.98, 1.14, 5.38), (.65, .064, 2.76), "WoodDark")
    prop(s, hall, "CounterTill", (1.915, 1.172, 5.04), -86, .8)
    for x, z in ((1.862, 5.5), (2.02, 5.88)):
        surface(s, hall, "Wristbands", (x, 1.203, z), (.15, .056, .34), "TourPasses", yaw=17)
    # Open door hardware and the turn on the inside face of the jamb.
    for side, name in ((-1, "GhostNotes"), (1, "KickDrumKids")):
        surface(s, hall, "Bill on the jamb", (side*1.828, 1.55, .856), (.63, .85, .018),
                "Poster"+name, yaw=180, glow=.19)
        surface(s, hall, "Stub", (side*1.83, .876, .852), (.5, .25, .02), "HeadlineTicket", yaw=180, glow=.11)


def entrance(s, street, closed):
    # Open the actual double doors only for the reverse angle. Keep the outside
    # shots, the ordinary show and the accessible cover on the closed facade.
    tape = "finale/tape/doorway"
    surface(s, closed, "TTC stop", (2.38, 3.05, -2.74), (.42, .23, .018), "TTC", glow=.72)
    hall = s.story("Inside the entrance", street, tape, fade=0, cull=True)
    s.camera_spot("Doorway origin", street, (0, 0, 0), (0, 0, 1), "Custom", 60, "finale/entrance")
    s.camera_spot("Last streetcar", street, (-2.2, 1.42, -8.5), (0, 1.94, -1.75), "Custom", 39, "finale/streetcar")
    s.camera_spot("Morning", street, (-2.71, .94, -8.52), (-.97, 1.93, -.9), "Custom", 42, "finale/dawn")
    surface(s, hall, "Hall floor", (0, -.12, 5.88), (4.8, .24, 11), "OakFloor", (3, 8), rough=.32)
    s.box("Hall ceiling", hall, (0, 3.34, 5.8), (4.8, .26, 11), INK)
    surface(s, hall, "Savior", (0, 2.87, .85), (1.86, .56, .1), "Marquee", yaw=180, glow=1.7)
    s.box("Lintel", hall, (0, 3.04, .62), (4.8, 1.04, .37), INK)
    for side, color in ((-1, ICE), (1, PINK)):
        surface(s, hall, "Door jamb", (1.9*side, 1.3, .67), (1.17, 2.6, .32), "BasementBrick", yaw=180)
        surface(s, hall, "Hall wall", (side*2.4, 1.66, 5.9), (11, 3.32, .19), "BasementBrick", (5, 2), 90*side)
        neon(s, hall, (1.34*side, 1.32, .85), (.035, 2.5, .04), color, 2.4)
        door = s.entity("Open door", hall, (side*1.28, 0, .59), (0, -side*77, 0))
        for x in (0, -side*1.24):
            s.box("Stile", door, (x, 1.27, 0), (.09, 2.54, .11), STEEL)
        for y, height in ((.41, .82), (2.42, .21), (1.02, .065)):
            s.box("Rail", door, (-side*.62, y, 0), (1.26, height, .13), STEEL)
        for i, z in enumerate((2.1, 4.8, 7.5, 10.2)):
            surface(s, hall, "Show flyer", (side*2.27, 1.68, z), (1.02, 1.45, .04),
                    "Poster" + ("GhostNotes", "DeathSquad", "Rudiments", "Metronomes")[i], yaw=90*side, glow=.34)
            neon(s, hall, (side*2.22, 1.6, z+.96), (.06, 2.76, .06), color)
            s.light("Neon wash", hall, (side*1.94, 2.48, z), "Point", color, 16, 4, fog=0)
    for z in (4.5, 7.75, 10.5):
        neon(s, hall, (0, 3.18, z), (1.14, .07, .13), HONEY, 1.7)
        s.light("Hall lamp", hall, (0, 2.6, z), "Point", (1, .68, .46), 20, 4.5, fog=0)
    s.light("Front hall", hall, (0, 2.07, 3.27), "Point", (1, .82, .71), 14, 5, fog=0)
    s.light("Porch light", hall, (.1, 2.25, .12), "Point", (1, .85, .71), 20, 4, fog=0)
    s.light("Streetcar reflection", hall, (-.8, 2.12, -2.45), "Point", (.22, .63, 1), 14, 3.5, fog=0)
    for name, role, x, z, yaw in (
            ("Running to the doors", "Drummer", .615, 1.73, 0),
            ("Look outside", "Bass", -.76, 1.45, 49),
            ("Under the marquee", "Vocals", -.38, -1.28, 89),
            ("The girl from the stop", "Own", .38, -1.28, -89)):
        body = "Daughter_01" if role == "Own" else "Rigged"
        actor(s, hall, name, body, "01_A", (x, 0, z), yaw, dress=role)
    box_office(s, hall)
    streetcar(s, hall)


def build():
    props.build()
    s = Scene(seed=808)
    root = s.group("Savior")
    room(s, root)
    bar(s, root)
    curb, closed = street(s, root)
    m = s.group("Show", root)
    s.info(m, "Savior", "Drumsmith", room_back=-10.6, room_ceiling=5.6, half_width=8.7, desk_z=-9,
           ambient=(.031, .022, .04), fog_color=(.035, .02, .05), haze=.7, quiet_look=False)
    s.spot(m, "Drummer", (0, .82, 5.5))
    s.spot(m, "Guitar", (-3, .5, 2.6))
    s.spot(m, "Bass", (3, .5, 2.6))
    s.spot(m, "Vocals", (0, .5, 1.65))
    s.crowd("Dance floor", m, (0, 0, -4.76), 9.73, 6.29, 60, posed_rows=3)
    for role, eye, aim, fov in (
            ("Wide", (0, 2.72, -6.7), (0, 2.06, 3.6), 43),
            ("Crane", (-5, 5.12, -3.2), (0, 1.55, 3.1), 50),
            ("Desk", (0, 2.1, -9.6), (0, 2, 3.6), 38),
            ("Close", (1.22, 1.73, -.63), (0, 1.95, 1.63), 40)):
        s.camera_spot(role, m, eye, aim, role, fov, role.lower())
    for tag, eye, target, fov in (
            ("arrival/01", (0, -3.4, -21), (0, -2.9, -13.5), 40),
            ("arrival/02", (-5, 2.4, -1), (0, 2.25, 5.1), 55),
            ("story/waiting/5/leadl", (-2, -3.75, -18.7), (-.5, -3.63, -14.15), 34),
            ("story/two_umbrellas/5/leadl", (1.31, -3.33, -18.87), (0, -3.69, -14.15), 34),
            ("story/two_umbrellas/end", (.18, -3.49, -17.83), (0, -3.53, -14.15), 31),
            ("story/two_drinks/4/leadr", (-5.47, 1.54, -2.08), (-6.55, 1.31, -2.7), 26),
            ("story/last_glass/4/leadr", (-5.47, 1.54, -2.08), (-6.55, 1.31, -2.7), 26),
            ("story/message/13/calm", (-1.56, 2.18, -1.65), (0, 1.99, 1.65), 31),
            ("story/message/end", (.54, 2.18, -.78), (0, 1.99, 1.65), 27),
            ("story/empty_floor/8/calm", (3.2, 3.1, -7), (0, 1.8, 1.65), 39),
            ("story/count_in/8", (1.25, 2.55, 7.27), (0, 1.72, 5.26), 56),
            ("story/full_volume/4", (0, 2.76, -6.8), (0, 2, 3.3), 45),
            ("story/daybreak/8/calm", (.1, -4.47, -17.16), (0, -4.36, -14.2), 38),
            ("story/daybreak/end", (-1.45, -3.48, -21), (0, -3.14, -13.55), 42)):
        s.camera_spot(tag, m, eye, target, "Custom", fov, tag)
    entrance(s, curb, closed)
    return s


if __name__ == "__main__":
    os.makedirs(FOLDER, exist_ok=True)
    if "--no-art" not in sys.argv:
        sign()
        car_signs()
    build().write(os.path.join(FOLDER, ID + ".lvl"))
    preview = "Preview.jpg" if os.path.exists(os.path.join(FOLDER, "Preview.jpg")) else None
    write_venue_json(FOLDER, "Savior", ID + ".lvl", preview=preview, ambience="Assets/Sounds/crowd.mp3")
