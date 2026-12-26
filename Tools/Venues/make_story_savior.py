#!/usr/bin/env python3
"""Build the upstairs club and the street below it for Savior, booking 08B.

Run with ImageMagick 7, or pass --no-art to keep the existing neon sign.
"""
import os
import random
import subprocess
import sys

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
        s.light("Balcony wash", live, (5*side, 4, -4), "Point", tint, 80, 11, show="Wash", group=i)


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
    for z, until in ((-2.47, "daybreak"), (-2.96, "last_glass")):
        drink = s.story("Drink", g, "two_drinks", fade=.18, pos=(-6.55, 1.18, z), unless=until)
        prop(s, drink, "BeerCup", (0, 0, 0))


def street(s, root):
    # A second set below the club. The waiting and closing shots share the same curb.
    g = s.group("Streetcar stop", root, pos=(0, -5, -12))
    facade = [surface(s, g, "Facade", (0, 2.4, .72), (22, 5.2, .28), "BasementBrick", (8, 2))]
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
    doors = len(s.entities)
    s.box("Doors", g, (0, 1.38, .5), (2.9, 2.76, .22), INK)
    for side in (-1, 1):
        neon(s, g, (side*.67, 1.58, .37), (1.16, 1.5, .05), HONEY, .28)
        s.box("Push bar", g, (side*.67, 1.09, .29), (1.23, .06, .1), STEEL)
        surface(s, g, "Poster", (side*1.8, 1.6, .47), (.59, .92, .04), "PosterGhostNotes")
    facade.extend(s.entities[doors:])
    s.box("Canopy", g, (0, 3.04, -.5), (5, .18, 2.2), INK)
    prop(s, g, "PlatformBench", (-3.4, 0, -.1))
    s.box("Stop pole", g, (2.38, 1.62, -2.6), (.08, 3.24, .08), STEEL)
    s.box("Stop flag", g, (2.38, 2.93, -2.68), (.47, .72, .04), (.9, .05, .025))
    neon(s, g, (2.38, 3.05, -2.71), (.42, .18, .02), WHITE, .6)
    night = s.story("Last service", g, "daybreak", False, fade=0)
    surface(s, night, "Marquee", (0, 3.72, -1.59), (4.6, 1.38, .15), "Marquee", glow=1.8)
    s.light("Neon spill", night, (0, 2.72, -2), "Point", PINK, 26, 7)
    s.light("Street light", night, (-3, 3.9, -4.25), "Point", ICE, 48, 11)
    morning = s.story("First car", g, "daybreak", fade=.15)
    s.light("First light", morning, (4, 3.3, -4.3), "Point", (1, .58, .32), 168, 16)
    s.light("Sky fill", morning, (-3.6, 4.4, -2.8), "Point", (.4, .65, 1), 96, 14)
    # The streaks and pools vanish together once the shower passes.
    rain = s.entity("Drizzle", night, (0, 4.7, -3.6), (0, 0, 175))
    rain.add({"Type": "ParticleSystem", "Simulation": "CPU", "SimulationSpace": "World",
              "Looping": True, "Shape": "Box", "BoxSize": [12, .25, 4], "Lifetime": [.44, .59],
              "Speed": [9, 11], "Size": [.008, .019], "StartColor": [.42, .68, 1],
              "EndColor": [.19, .24, .46], "Intensity": 1.2, "Gravity": 0, "Drag": 0,
              "Blend": "Additive", "EmissionRate": 620, "MaxParticles": 400,
              "Alignment": "Stretched", "StretchFactor": .025, "FadeIn": .04})
    rng = random.Random(84)
    for x, col in ((-3, ICE), (-.7, PINK), (.7, PINK), (2.44, HONEY)):
        for i in range(18):
            neon(s, night, (x+rng.uniform(-.3, .3), -.167, -3.23-i*.126),
                 (rng.uniform(.16, .92), .009, rng.uniform(.035, .11)), col, rng.uniform(.07, .34), "Sphere")

    for flag, x, yaw, character, tint in (
            (None, -.55, 122, "Rigged", ICE), ("two_umbrellas", .62, -126, "Daughter_01", PINK)):
        pair = s.story("At the stop", g, flag or "two_drinks", bool(flag), fade=.12,
                       pos=(x, 0, -2.17), unless="two_drinks" if flag else None)
        facade.append(pair)
        figure = s.entity("Waiting", pair, rot=(0, yaw, 0))
        side = -1 if flag else 1
        arm = "LeftArm" if flag else "RightArm"
        figure.add({"Type": "VenueFigure", "Character": "Assets/Models/People/BodyType1_"+character+".fbx",
                    "Atlas": "Assets/Models/Venue/PolygonTown_01_A.png", "Nod": 4, "As": "Own" if flag else "Vocals",
                    arm: {"Reach": True, "Hand": [side*.2, 1.2, .23]}})
        h = 1.93 if flag else 2.09
        s.box("Handle", pair, (side*.08, (1.1+h)/2, -.29), (.025, h-1.1, .025), STEEL)
        s.box("Umbrella", pair, (side*.08, h, -.15), (1.18, .25, 1.18), tint, shape="Sphere", rough=.26)
    return g, facade


def streetcar(s, hall):
    # The King car is stopped on the curbside rails, seen broadside through the doors.
    car = s.group("TTC 504 King", hall, pos=(0, -.17, -6.84))
    red = (.89, .025, .045)
    glass = (.13, .19, .24)
    for x in (-6, 0, 6):
        s.box("Skirt", car, (x, .51, 0), (5.66, .79, 2.47), red, emissive=red, emissive_intensity=.28)
        s.box("Waist", car, (x, 1.08, 0), (5.66, .41, 2.46), WHITE, emissive=WHITE, emissive_intensity=.31)
        s.box("Window band", car, (x, 2, 0), (5.66, 1.5, 2.42), INK)
        s.box("Roof", car, (x, 2.9, 0), (5.66, .37, 2.4), red, emissive=red, emissive_intensity=.36)
        for side in (-1, 1):
            s.box("Bogie", car, (x+side*1.61, .23, 0), (.46, .46, 1.71), INK,
                  shape="Cylinder", rot=(90, 0, 0), shadows=False)
            for pane in (0, 1):
                u = x + side*(.68+1.35*pane)
                door = pane and x == 0
                if door:
                    s.box("Door", car, (u, 1.45, 1.24), (1.38, 2.64, .08), INK)
                    s.box("Door trim", car, (u, 1.4, 1.29), (1.30, 2.44, .03), red)
                neon(s, car, (u, 1.56 if door else 1.96, 1.315),
                     (1.15, 1.99 if door else 1.21, .035), glass, 1.7)
                neon(s, car, (u, 2.48, 1.34), (1.12, .045, .025), (1, .83, .58), 1.4)
                s.box("Stanchion", car, (u, 1.62, 1.35), (.045, 1.94 if door else 1.18, .03),
                      INK if door else HONEY)
    for x in (-3, 3):
        s.box("Bellows", car, (x, 1.51, 0), (.43, 2.78, 2.26), STEEL)
    surface(s, car, "Route display", (0, 2.75, 1.39), (2.49, .41, .04), "King", yaw=180, glow=1.2)
    surface(s, car, "TTC", (1.62, 2.75, 1.39), (.74, .37, .04), "TTC", yaw=180, glow=1)
    for x in (-.82, .82):
        surface(s, car, "TTC crest", (x, 1.08, 1.27), (.72, .36, .04), "TTC", yaw=180, glow=.85)
    s.light("Doors open", car, (0, 2.1, 2.3), "Point", (.6, .81, 1), 34, 5, fog=0)


def entrance(s, street, exterior):
    # Open the actual double doors only for the reverse angle. Keep the outside
    # shots, the ordinary show and the accessible cover on the closed facade.
    tape = "finale/tape/doorway"
    closed = s.story("Closed doors", street, tape, False, fade=0, cull=True)
    for part in exterior:
        part.parent = closed
    surface(s, closed, "TTC stop", (2.38, 3.05, -2.74), (.42, .23, .018), "TTC", glow=.72)
    hall = s.story("Inside the entrance", street, tape, fade=0, cull=True)
    s.camera_spot("Doorway origin", street, (0, 0, 0), (0, 0, 1), "Custom", 60, "finale/entrance")
    s.camera_spot("Last streetcar", street, (-2.2, 1.42, -8.5), (0, 1.94, -1.75), "Custom", 39, "finale/streetcar")
    s.camera_spot("Morning", street, (-1.35, 1.34, -8.65), (0, 1.91, -1.14), "Custom", 38, "finale/dawn")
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
        actor = s.entity(name, hall, (x, 0, z), (0, yaw, 0))
        actor.add({"Type": "VenueFigure", "As": role, "Character": "Assets/Models/People/BodyType1_"+body+".fbx",
                   "Atlas": "Assets/Models/Venue/PolygonTown_01_A.png"})
    streetcar(s, hall)


def build():
    s = Scene(seed=808)
    root = s.group("Savior")
    room(s, root)
    bar(s, root)
    curb, exterior = street(s, root)
    m = s.group("Show", root)
    s.info(m, "Savior", "Drumsmith", room_back=-10.6, room_ceiling=5.6, half_width=8.7, desk_z=-9,
           ambient=(.031, .022, .04), fog_color=(.035, .02, .05), haze=.7, quiet_look=False)
    s.spot(m, "Drummer", (0, .82, 5.5))
    s.spot(m, "Guitar", (-3, .5, 2.6))
    s.spot(m, "Bass", (3, .5, 2.6))
    s.spot(m, "Vocals", (0, .5, 1.65))
    s.crowd("Dance floor", m, (0, 0, -4.45), 10, 7, 65, posed_rows=1)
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
            ("story/two_umbrellas/5/leadl", (1.24, -3.64, -18.7), (0, -3.64, -14.15), 33),
            ("story/two_umbrellas/end", (.18, -3.68, -17.32), (0, -3.64, -14.15), 31),
            ("story/two_drinks/4/leadr", (-5.3, 1.7, -1.7), (-6.55, 1.29, -2.7), 28),
            ("story/last_glass/4/leadr", (-5.3, 1.7, -1.7), (-6.55, 1.29, -2.7), 28),
            ("story/message/13/calm", (-1.56, 2.18, -1.65), (0, 1.99, 1.65), 31),
            ("story/message/end", (.54, 2.18, -.78), (0, 1.99, 1.65), 27),
            ("story/empty_floor/8/calm", (3.2, 3.1, -7), (0, 1.8, 1.65), 39),
            ("story/count_in/8", (1.25, 2.55, 7.27), (0, 1.72, 5.26), 56),
            ("story/full_volume/4", (0, 2.76, -6.8), (0, 2, 3.3), 45),
            ("story/daybreak/8/calm", (.1, -4.47, -17.16), (0, -4.36, -14.2), 38),
            ("story/daybreak/end", (-1.45, -3.48, -21), (0, -3.14, -13.55), 42)):
        s.camera_spot(tag, m, eye, target, "Custom", fov, tag)
    entrance(s, curb, exterior)
    return s


if __name__ == "__main__":
    os.makedirs(FOLDER, exist_ok=True)
    if "--no-art" not in sys.argv:
        sign()
        car_signs()
    build().write(os.path.join(FOLDER, ID + ".lvl"))
    preview = "Preview.jpg" if os.path.exists(os.path.join(FOLDER, "Preview.jpg")) else None
    write_venue_json(FOLDER, "Savior", ID + ".lvl", preview=preview, ambience="Assets/Sounds/crowd.mp3")
