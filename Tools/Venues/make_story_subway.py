#!/usr/bin/env python3
"""Builds Mods/Campaign/Assets/Venues/StorySubway/: story set 02, "The Last Train Busking Pitch" (s02-busking).

    python3 Tools/Venues/make_story_subway.py

Bellwoods station around midnight, on a tiled platform between the turnstiles (crowd's left) and the
stairs up to the street (crowd's right), a pillar with the licensed busking-pitch plate, the
departure board, and two tracks behind the drummer where two lit trains wait and leave. The
drummer busks alone on the kit with an orange bucket and a practice pad on upturned crates and an
open case for tips. The campaign flags come from Mods/Campaign/Assets/Progression/Story.json.

  commuter_at_pillar  the mustard-scarf commuter stops under the board, mug in hand
  first_train_gone    Harbour on the near track pulls out into the right tunnel, board 1 -> 2
  family_at_pitch     two kids dance by the bucket while their mum watches from the stairs
  second_train_gone   Westway on the far track leaves to the left, the BELLWOODS wall shows,
                      the signal turns red, board 2 -> 3, mum comes down to clap by the bucket
  tip_in_case         the drilled loonie and the cafe transfer in the case, in a warm pool of light

Deterministic: rerunning gives the same bytes (textures need ImageMagick 7; without it the PNGs
on disk are kept).
"""
import json
import math
import os
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(__file__))
from venuegen import Scene, look_rotation, venue_folder, write_venue_json, vec, _r  # noqa: E402
import story_subway_textures as textures  # noqa: E402
import story_subway_people as people  # noqa: E402

import story_subway_ironwork as iron  # noqa: E402
from story_subway_cameras import cameras  # noqa: E402
from story_subway_concourse import concourse  # noqa: E402
from story_subway_trains import carriage  # noqa: E402

ID = "StorySubway"
TEX = "Assets/Venues/StorySubway/Textures/"

# Palette
CEIL = (0.048, 0.070, 0.099)
STEEL = (0.5, 0.52, 0.55)
DARK = (0.03, 0.03, 0.035)
TEAL = (0.06, 0.3, 0.3)
MUSTARD = (0.85, 0.58, 0.08)
FLUO = (0.79, 0.94, 1.0)
SODIUM = (1.0, 0.57, 0.26)
WARM = (1.0, 0.86, 0.62)

# Plan (venue metres). Platform floor y 0 from z -13 to the edge at z 4.6; tracks beyond.
X0, X1 = -11.0, 11.0
ZBACK, ZEDGE, ZFAR = -13.0, 4.6, 14.0
CEIL_Y = 4.6
BED_Y = -1.3
NEAR_Z, FAR_Z = 6.5, 10.7         # track centres
STAIR_Z0, STAIR_Z1 = -3.6, -0.4   # the stair's width (along z)
STAIR_X0, STEP_RUN, STEP_RISE, STEPS = 4.6, 0.31, 0.18, 21


# ---- helpers ---------------------------------------------------------------------------------

def material(e):
    for comp in e.components:
        if comp.get("Type") == "Mesh":
            return comp["Material"]
    raise ValueError(e.name)


def textured(e, name, tile=(1.0, 1.0), emissive=None, emissive_intensity=1.0, tint=(1, 1, 1), glow_map=None):
    m = material(e)
    m["DiffuseColor"] = vec(tint)
    m["Textures"] = {"Diffuse": {"Path": TEX + name + ".png"}}
    if emissive is not None:
        m["Textures"]["Emissive"] = {"Path": TEX + (glow_map or name) + ".png"}
        m["EmissiveColor"] = vec(emissive)
        m["EmissiveIntensity"] = _r(emissive_intensity)
    m["Tiling"] = [_r(tile[0]), _r(-tile[1])]
    m["Offset"] = [0.0, _r(tile[1])]
    return e


def panel(s, parent, name, tex, center, width, height, facing="-z", thick=0.02, glow=None, glow_i=1.0, tilt=0.0,
          glow_map=None, rough=0.8):
    """A flat picture: facing is the way it looks ('-z' toward the crowd, '+x' off the left wall)."""
    if facing in ("+x", "-x"):
        size, rot = (thick, height, width), (tilt, 0, 0)
    else:
        size, rot = (width, height, thick), (0, 0, tilt)
    e = s.box(name, parent, center, size, (1, 1, 1), rot=rot, rough=rough, shadows=False)
    return textured(e, tex, emissive=glow, emissive_intensity=glow_i, glow_map=glow_map)


def glow_box(s, parent, name, center, size, color, power, rot=(0, 0, 0)):
    return s.box(name, parent, center, size, color, rot=rot, emissive=color, emissive_intensity=power, shadows=False, rough=0.6)


def plain_light(s, parent, name, pos, color, power, reach, kind="Point", rot=(0, 0, 0), inner=30, outer=60, **extra):
    e = s.light(name, parent, pos, kind, color, power, reach, rot=rot, inner=inner, outer=outer)
    e.components[-1].update({k: _r(v) for k, v in extra.items()})
    return e


def tiled_wall(s, parent, name, x0, x1, y0, y1, z0, z1, axis):
    """A wall faced in cream tile (1.2 m repeat) with the teal band at dado height."""
    e = s.slab(name, parent, x0, x1, y0, y1, z0, z1, (1, 1, 1), rough=0.35, shadows=False)
    along = (z1 - z0) if axis == "x" else (x1 - x0)
    textured(e, "WallTile", (along / 1.2, (y1 - y0) / 1.2))
    return e


# ---- the room --------------------------------------------------------------------------------

def station(s, root):
    g = s.group("Bellwoods station", root)
    floor = s.slab("Platform floor", g, X0, X1, -0.3, 0.0, ZBACK, ZEDGE, (1, 1, 1), rough=0.28, shadows=False)
    textured(floor, "Floor", ((X1 - X0) / 2, (ZEDGE - ZBACK) / 2))
    edge = s.slab("Tactile edge", g, X0, X1, 0.0, 0.012, ZEDGE - 0.62, ZEDGE - 0.02, (1, 1, 1), rough=0.6, shadows=False)
    textured(edge, "EdgeStrip", ((X1 - X0) / 0.5, 1.2))
    s.slab("Edge coping", g, X0, X1, -0.06, 0.016, ZEDGE - 0.02, ZEDGE + 0.12, (0.6, 0.58, 0.52), rough=0.5)
    s.slab("Platform face", g, X0, X1, BED_Y, -0.06, ZEDGE + 0.02, ZEDGE + 0.12, (0.09, 0.09, 0.09), shadows=False)

    # Track bed, rails and sleepers.
    bed = s.slab("Track bed", g, X0 - 3, X1 + 3, BED_Y - 0.2, BED_Y, ZEDGE, ZFAR, (0.5, 0.5, 0.5), shadows=False)
    textured(bed, "Tunnel", (14, 5))
    for tz in (NEAR_Z, FAR_Z):
        for side in (-0.72, 0.72):
            s.slab("Rail", g, X0 - 3, X1 + 3, BED_Y + 0.1, BED_Y + 0.24, tz + side - 0.04, tz + side + 0.04, (0.42, 0.4, 0.38),
                   metallic=0.8, rough=0.35, shadows=False)
        s.slab("Third rail cover", g, X0 - 3, X1 + 3, BED_Y, BED_Y + 0.34, tz + 1.28, tz + 1.5, (0.62, 0.5, 0.12), shadows=False)
        x = X0 - 2.6
        while x < X1 + 3:
            s.slab("Sleeper", g, x, x + 0.24, BED_Y, BED_Y + 0.1, tz - 1.25, tz + 1.25, (0.13, 0.11, 0.1), shadows=False)
            x += 0.75

    # The two trains uncover the skyline a little at a time.
    panel(s, g, "Bellwoods mosaic", "NameWall", (0, 2.48, ZFAR), 24, 6,
          glow=(1, .95, .83), glow_i=.65, thick=.12, rough=.64)
    s.slab("Mural plinth", g, -12, 12, BED_Y, -.52, ZFAR-.1, ZFAR+.2, DARK)
    s.slab("Mural header", g, -12, 12, 5.48, 6.4, ZFAR-.1, ZFAR+.2, CEIL)
    for y in (-.53, 5.49):
        s.box("Bronze frame", g, (0, y, ZFAR-.11), (24, .083, .11), MUSTARD, metallic=.56)
    # Vault over the tracks.
    s.slab("Track vault", g, X0 - 3, X1 + 3, 6.4, 6.7, ZEDGE, ZFAR + 0.3, CEIL, shadows=False)
    s.slab("Vault lip", g, X0, X1, CEIL_Y - 0.5, 6.4, ZEDGE - 0.1, ZEDGE + 0.25, (0.16, 0.16, 0.17), shadows=False)
    sign = s.box("Lip band", g, (0, CEIL_Y - 0.25, ZEDGE - 0.12), (X1 - X0, 0.42, 0.02), (1, 1, 1), shadows=False, rough=0.35)
    textured(sign, "BandTile", ((X1 - X0) / 1.2, 1))

    # Side walls: tiled, with the tunnel portals over the tracks.
    for sx, side in ((X0, -1), (X1, 1)):
        xa, xb = (sx - 0.3, sx) if side < 0 else (sx, sx + 0.3)
        tiled_wall(s, g, "Side wall", xa, xb, 0, CEIL_Y, ZBACK, ZEDGE, "x")
        b = s.slab("Side band", g, xa - 0.02 * side, xb - 0.02 * side, 1.05, 1.47, ZBACK, ZEDGE, (1, 1, 1), shadows=False, rough=0.35)
        textured(b, "BandTile", ((ZEDGE - ZBACK) / 1.2, 1))
        # Portal: a lintel over the tracks, a pier between them, and the tunnel's dark beyond.
        lx = (sx, sx + 0.3) if side > 0 else (sx - 0.3, sx)
        s.slab("Portal lintel", g, lx[0], lx[1], 3.7, 6.4, ZEDGE, ZFAR, (0.14, 0.14, 0.15), shadows=False)
        s.slab("Portal pier", g, lx[0], lx[1], BED_Y, 3.7, (NEAR_Z + FAR_Z) / 2 - 0.3, (NEAR_Z + FAR_Z) / 2 + 0.3,
               (0.16, 0.16, 0.17), shadows=False)
        tx = (sx, sx + 4.2) if side > 0 else (sx - 4.2, sx)
        s.slab("Tunnel roof", g, tx[0], tx[1], 3.7, 3.9, ZEDGE, ZFAR, DARK, shadows=False)
        cap = (sx + 4.0, sx + 4.3) if side > 0 else (sx - 4.3, sx - 4.0)
        s.slab("Tunnel dark", g, cap[0], cap[1], BED_Y - 0.2, 3.9, ZEDGE, ZFAR, DARK, shadows=False)
        s.slab("Tunnel wall", g, tx[0], tx[1], BED_Y - 0.2, 3.9, ZEDGE - 0.3, ZEDGE, DARK, shadows=False)
    tiled_wall(s, g, "Back wall", X0, X1, 0, CEIL_Y, ZBACK - 0.3, ZBACK, "z")

    # Ceiling, open over the stairwell.
    sx0 = STAIR_X0 + 9 * STEP_RUN
    s.slab("Ceiling", g, X0, X1, CEIL_Y, CEIL_Y + 0.25, ZBACK, STAIR_Z0, CEIL, shadows=False)
    s.slab("Ceiling", g, X0, X1, CEIL_Y, CEIL_Y + 0.25, STAIR_Z1, ZEDGE, CEIL, shadows=False)
    s.slab("Ceiling", g, X0, sx0, CEIL_Y, CEIL_Y + 0.25, STAIR_Z0, STAIR_Z1, CEIL, shadows=False)
    for z in (-10.5, -6.5, -2.5, 1.5):
        end = sx0 if z == -2.5 else X1
        s.slab("Ceiling beam", g, X0, end, CEIL_Y-.28, CEIL_Y, z-.18, z+.18, CEIL, shadows=False)
    # Half-height wall under the posters on the unpaid side.
    s.box("Back wall dado", g, (0, .62, ZBACK+.03), (22, 1.24, .05), TEAL)
    s.box("Dado edge", g, (0, 1.24, ZBACK+.04), (22, .04, .07), MUSTARD)
    for x, art, w, h in [(-6,"AdNightLine",1.28,1.92),(-3.1,"LineMap",3.2,1.2),
                         (6,"AdGig",1.28,1.92),(8.2,"AdNightLine",1.28,1.92)]:
        frame = s.entity("Illuminated poster", g, (x,2.40,ZBACK+.11), (0,180,0))
        s.box("Trim", frame, (0,0,.05), (w+.11,h+.11,.08), DARK)
        panel(s, frame, art, art, (0,0,0), w, h, glow=WARM, glow_i=.67)
    return g


def pillar(s, parent, name, x, z, sign=None):
    g = s.group(name, parent, (x, 0, z))
    e = s.slab("Pillar tile", g, -0.38, 0.38, 0, CEIL_Y, -0.38, 0.38, (1, 1, 1), rough=0.32)
    textured(e, "WallTile", (0.65, CEIL_Y / 1.2))
    b = s.slab("Pillar band", g, -0.4, 0.4, 1.05, 1.47, -0.4, 0.4, (1, 1, 1), rough=0.35, shadows=False)
    textured(b, "BandTile", (0.7, 1))
    s.slab("Pillar foot", g, -0.41, 0.41, 0, 0.14, -0.41, 0.41, (0.1, 0.1, 0.1))
    for side in (-1,1):
        panel(s, g, "Station plate", "Enamel", (side*.392,2.59,0), .72, .16, facing="+x", glow=WARM, glow_i=.36)
    if sign:
        panel(s, g, "Pitch plate", sign, (0, 2.05, -0.395), 0.56, 0.56, rough=0.3)
    return g


def stairs(s, parent):
    """Twenty-one steps from the platform up to the street, rising toward the crowd's right."""
    g = s.group("Stairs to the street", parent)
    for i in range(STEPS):
        x0 = STAIR_X0 + i * STEP_RUN
        top = (i + 1) * STEP_RISE
        s.slab(f"Step {i + 1}", g, x0, x0+STEP_RUN, 0, top, STAIR_Z0, STAIR_Z1, (0.36, 0.35, 0.33), rough=0.7, shadows=False)
        s.slab("Nosing", g, x0, x0 + 0.05, top - 0.01, top + 0.006, STAIR_Z0, STAIR_Z1, (0.82, 0.62, 0.1), shadows=False)
    # Stringer wall on the crowd side, tiled, and the steel handrail on posts.
    top_x = STAIR_X0 + STEPS * STEP_RUN
    for i in range(0, STEPS + 1, 4):
        x = STAIR_X0 + i * STEP_RUN + 0.1
        y = (i + 1) * STEP_RISE
        s.box("Rail post", g, (x, y + 0.45, STAIR_Z0 + 0.06), (0.05, 0.9, 0.05), STEEL, metallic=0.8, rough=0.3)
    run = STEPS * STEP_RUN
    rise = STEPS * STEP_RISE
    length = math.hypot(run, rise)
    ang = math.degrees(math.atan2(rise, run))
    s.box("Handrail bar", g, (STAIR_X0 + run / 2 + 0.1, rise / 2 + 1.05, STAIR_Z0 + 0.06), (length, 0.06, 0.06), STEEL,
          rot=(0, 0, ang), metallic=0.8, rough=0.3)
    side = s.slab("Stair side wall", g, STAIR_X0 + 2.6, X1, CEIL_Y - 0.9, CEIL_Y, STAIR_Z0 - 0.02, STAIR_Z0 + 0.02, (1, 1, 1),
                  shadows=False, rough=0.35)
    textured(side, "BandTile", (5, 1))
    # The stairwell above: walls up to the street, lit sodium orange.
    sx0 = STAIR_X0 + 9 * STEP_RUN
    s.slab("Stairwell wall", g, sx0, X1 + 2.5, CEIL_Y, 9.5, STAIR_Z0 - 0.3, STAIR_Z0, (0.3, 0.28, 0.25), shadows=False)
    s.slab("Stairwell wall", g, sx0, X1 + 2.5, CEIL_Y, 9.5, STAIR_Z1, STAIR_Z1 + 0.3, (0.3, 0.28, 0.25), shadows=False)
    s.slab("Stairwell head", g, sx0 - 0.3, sx0, CEIL_Y, 9.5, STAIR_Z0, STAIR_Z1, (0.3, 0.28, 0.25), shadows=False)
    s.slab("Upper steps", g, top_x, X1 + 2.5, 0, rise + 0.9, STAIR_Z0, STAIR_Z1, (0.3, 0.29, 0.27), shadows=False)
    s.slab("Street landing", g, top_x, X1 + 2.5, rise + 0.9, rise + 1.0, STAIR_Z0, STAIR_Z1, (0.24, 0.23, 0.22), shadows=False)
    s.slab("Stairwell roof", g, sx0 - 0.3, X1 + 2.5, 9.5, 9.7, STAIR_Z0 - 0.3, STAIR_Z1 + 0.3, (0.05, 0.05, 0.06), shadows=False)
    glow_box(s, g, "Street lamp glass", (X1 + 0.6, 7.6, (STAIR_Z0 + STAIR_Z1) / 2), (0.5, 0.18, 0.5), SODIUM, 5.0)
    for i in range(2, STEPS, 4):
        glow_box(s, g, "Riser lamp", (STAIR_X0+i*STEP_RUN-.004, (i+.5)*STEP_RISE, STAIR_Z0+.21),
                 (.012,.04,.21), SODIUM, 1.2)
    return g


def blade(s, parent, art, x, z, width, yaw=0):
    g = s.entity(art, parent, (x,3.31,z), (0,yaw,0))
    height = width/6.4
    for side in (-1,1):
        s.box("Hanger", g, (side*width*.39,.73,0), (.036,1.1,.047), STEEL, metallic=.61)
    s.box("Frame", g, (0,0,0), (width+.10,height+.10,.15), DARK)
    panel(s, g, art+" face", art, (0,0,-.08), width, height, glow=(1,1,1), glow_i=1.08)
    back = s.entity("Reverse", g, (0,0,.08), (0,180,0))
    panel(s, back, "Station name", "Enamel", (0,0,0), width, height, glow=(1,1,1), glow_i=.83)


def dressing(s, parent):
    g = s.group("Enamel signs and signals", parent)
    blade(s, g, "WayOut", 5.9, .51, 3.47)
    blade(s, g, "Flats", -7.18, -4.21, 3.48, 180)
    blade(s, g, "Route", -.58, -9.57, 3.88)
    blade(s, g, "Route", -7.09, 2.86, 3.07)
    # Side-wall posters.
    panel(s, g, "Poster gig", "AdGig", (X0 + 0.02, 2.1, -3.2), 1.0, 1.5, facing="+x")
    panel(s, g, "Poster night line", "AdNightLine", (X0 + 0.02, 2.1, 0.8), 1.0, 1.5, facing="+x")
    panel(s, g, "Line map", "LineMap", (X1 - 0.02, 2.4, 2.4), 2.4, 0.9, facing="-x")
    # The hands follow the departure board through midnight.
    clock = s.group("Station clock", g, (3.48,3.40,.5))
    s.prop("Bronze bezel", clock, iron.timepiece(), (0,0,0))
    s.box("Opal dial", clock, (0,0,-.055), (.753,.035,.753), (.48,.41,.30), shape="Cylinder",
          rot=(90,0,0), emissive=WARM, emissive_intensity=.63, shadows=False)
    for minute, flag, on, until in [(-8,"first_train_gone",False,None),
                                    (7,"first_train_gone",True,"second_train_gone"),
                                    (31,"second_train_gone",True,None)]:
        hands = s.story("Time on the board", clock, flag, on, fade=0, unless=until)
        for angle, length, width, z in [(minute*6,.30,.022,-.101),(minute*.5,.214,.037,-.087)]:
            a = math.radians(angle)
            s.box("Clock hand", hands, (.45*length*math.sin(a),.45*length*math.cos(a),z),
                  (width,length,.009), DARK, rot=(0,0,-angle), shadows=False)
    # Signal heads at the tunnel mouths (the right one changes, below).
    s.box("Signal head", g, (X0 - 0.6, 3.1, NEAR_Z - 1.55), (0.3, 0.75, 0.25), (0.04, 0.04, 0.04))
    glow_box(s, g, "Left signal red", (X0 - 0.6, 3.25, NEAR_Z - 1.69), (0.12, 0.12, 0.02), (1.0, 0.08, 0.05), 4.0)
    s.box("Signal head", g, (X1 + 0.6, 3.1, NEAR_Z - 1.55), (0.3, 0.75, 0.25), (0.04, 0.04, 0.04))
    return g


def fixtures(s, parent):
    """Fluorescent tube fittings in rows along the platform ceiling."""
    g = s.group("Fluorescent fittings", parent)
    for z in (-10.5, -6.5, -2.5, 1.5, 3.7):
        for x in (-8.5, -4.25, 0, 4.25, 8.5):
            if z == 3.7 and abs(x) > 8:
                continue
            if x > 4 and -4.0 < z < 0 and z != 1.5:
                continue
            y = CEIL_Y - (0.423 if z != 3.7 else 0.55)
            s.box("Fitting", g, (x, y, z), (1.4, 0.07, 0.24), (0.32, 0.33, 0.33), shadows=False, metallic=0.4)
            # One tube is out near the turnstiles.
            dead = (x, z) == (-8.5, -6.5)
            for dz in (-0.05, 0.05):
                if dead and dz > 0:
                    s.box("Dead tube", g, (x, y - 0.05, z + dz), (1.3, 0.04, 0.04), (0.3, 0.3, 0.28), shape="Cylinder",
                          rot=(0, 0, 90), shadows=False)
                    continue
                glow_box(s, g, "Tube", (x, y - 0.05, z + dz), (1.3, 0.04, 0.04), FLUO, 2.7 if (x, z) != (4.25, -6.5) else 1.0,
                         rot=(0, 0, 0))
    return g


def board_states(s, parent):
    """The departure board over the pillar side: three faces for the night's three states."""
    g = s.group("Departure board", parent, (-3.12, 3.32, 0.01))
    s.box("Board housing", g, (0, 0, 0.06), (2.96, 1.00, 0.18), (0.06, 0.06, 0.07), rough=0.5)
    for dx in (-1.0, 1.0):
        s.box("Hanger", g, (dx, 0.86, 0.06), (0.04, 0.8, 0.04), STEEL, metallic=0.8)
    plain_light(s, g, "Board glow", (0, -0.4, -0.5), (1.0, 0.6, 0.2), 6.0, 3.0)
    one = s.story("Board: trains due", g, "first_train_gone", when_set=False, fade=0)
    panel(s, one, "Board face 1", "Board1", (0, 0, -0.04), 2.80, .875, glow=(1, 1, 1), glow_i=2.7)
    mid = s.story("Board: one more train", g, "first_train_gone", fade=0, unless="second_train_gone")
    panel(s, mid, "Board face 2", "Board2", (0, 0, -0.04), 2.80, .875, glow=(1, 1, 1), glow_i=2.7)
    three = s.story("Board: service ended", g, "second_train_gone", when_set=True, fade=0)
    panel(s, three, "Board face 3", "Board3", (0, 0, -0.04), 2.80, .875, glow=(1, 1, 1), glow_i=2.7)
    return g


def departure(s, parent, near):
    """One root for both cars, their lamps and the reflection on the platform.

    A short brake release, then accelerate up to line speed. Keep running
    until even the last lamp's radius is entirely past the tunnel cap.
    """
    name, flag, z, sign = (("Harbour", "first_train_gone", NEAR_Z, 1) if near else
                            ("Westway", "second_train_gone", FAR_Z, -1))
    cue = s.story(name + " departure", parent, flag, fade=0)
    cue.components[-1]["Mode"] = "Play"
    body = s.group("Rolling stock", cue)
    carriage(s, body, z, near)
    colour = (1,.73,.47) if near else (.65,.86,1)
    for side in (-1,1):
        for x in (2.15,6.87,9.65):
            lamp = s.light("Window spill", body, (side*x,1.53,z-1.68), "Bar", colour,
                           4.5 if near else 8, 6 if near else 8, fog=0)
            lamp.components[-1].update(Length=1.42, Radius=.08)
        # Break the reflected windows along the seams in the glossy terrazzo.
        for x in (2.15,4.93,6.87,9.65):
            panel_z = 3.06 if near else 3.59
            e = s.box("Window reflection", body, (x*side,.007 if near else .011,panel_z),
                      (1.22,.001,1.82 if near else .80), DARK, shadows=False)
            textured(e, "Glint", emissive=colour, emissive_intensity=.22, tint=(0,0,0))
            material(e).update(RenderMode=1, BlendMode=2, Opacity=.35)
    s.light("Tail lamp spill", body, (-11.82*sign,.89,z-1.11), "Point", (1,.012,.003), 6, 3, fog=.15)
    # Linear segments of a quadratic ease-in followed by constant velocity.
    keys = []
    for frame in range(0, 181, 5):
        t = max(0, (frame-10)/30)
        metres = 1.52 * t*t if t < 3 else 9.12*(t-1.5)
        keys.append({"Frame":frame, "Value":[_r(metres*sign),0,0,0], "Interpolation":"Linear"})
    clip = {"Version":1, "Name":name, "FrameRate":30, "DurationFrames":keys[-1]["Frame"],
            "Tracks":[{"Binding":"Train", "Component":"Transform", "Property":"Position", "Keys":keys}]}
    people.save(venue_folder(ID, "Motion", name+".sequence"), json.dumps(clip, indent=1)+"\n")
    cue.add({"Type":"Sequence", "Clip":f"Assets/Venues/{ID}/Motion/{name}.sequence",
             "Loop":False, "PlayOnStart":False, "Bindings":[{"Slot":"Train","Target":body.guid}]})


def trains(s, parent):
    g = s.group("Trains", parent)
    departure(s, g, near=True)
    departure(s, g, near=False)
    # The right signal: green while trains are due, red once the last one has gone.
    go = s.story("Signal green", g, "second_train_gone", when_set=False, fade=0.3, pos=(X1 + 0.6, 2.95, NEAR_Z - 1.69))
    glow_box(s, go, "Signal green lamp", (0, 0, 0), (0.12, 0.12, 0.02), (0.1, 1.0, 0.35), 5.0)
    plain_light(s, go, "Signal green spill", (0, 0, -0.3), (0.1, 1.0, 0.35), 3.0, 2.5)
    stop = s.story("Signal red", g, "second_train_gone", when_set=True, fade=0.3, pos=(X1 + 0.6, 3.25, NEAR_Z - 1.69))
    glow_box(s, stop, "Signal red lamp", (0, 0, 0), (0.12, 0.12, 0.02), (1.0, 0.08, 0.05), 5.0)
    plain_light(s, stop, "Signal red spill", (0, 0, -0.3), (1.0, 0.1, 0.05), 3.0, 2.5)
    return g


def the_pitch(s, parent):
    """The busker's things beside the fixed kit: crates, the orange bucket, the practice pad, the
    phone speaker, the cardboard sign and the open case (whose tip arrives at the end)."""
    g = s.group("The pitch", parent)
    def milk_crate(name, cx, cz, yaw=0):
        crate = s.entity(name, g, (cx, 0, cz), (0, yaw, 0))
        shell = s.entity("Crate shell", crate, (0, 0.15, 0), (180, 0, 0),
                         (0.46 / 0.34, 0.3 / 0.33, 1))
        shell.add({"Type": "Model", "ModelPath": "Assets/Hideout/Models/CrateBlue.obj"})
        return crate

    a = milk_crate("Upturned crate (bucket)", 1.95, 2.3, 8)
    s.prop("Orange bucket", a, "Assets/Hideout/Models/BuskingBucket.obj", (0, 0.3, 0))
    b = milk_crate("Upturned crate (pad)", 1.85, 1.55, -12)
    s.box("Practice pad", b, (0, 0.3 + 0.02, 0), (0.3, 0.03, 0.3), (0.1, 0.1, 0.1), shape="Cylinder", rough=0.6)
    s.box("Pad gum", b, (0, 0.3 + 0.04, 0), (0.24, 0.01, 0.24), (0.35, 0.36, 0.38), shape="Cylinder", rough=0.9)
    s.prop("Phone speaker", b, "Assets/Models/Venue/BuskingSpeaker.obj", (0.187, 0.3, 0.055), yaw=90)
    glow_box(s, b, "Speaker light", (0.151, 0.336, 0.055), (0.003, 0.006, 0.012), (0.2, 0.6, 1.0), 3.0)
    s.box("Phone", b, (-0.12, 0.3 + 0.03, 0.08), (0.075, 0.01, 0.15), (0.02, 0.02, 0.03), rot=(0, 20, 0))
    glow_box(s, b, "Phone screen", (-0.12, 0.3 + 0.036, 0.08), (0.065, 0.002, 0.135), (0.5, 0.7, 1.0), 1.4, rot=(0, 20, 0))
    s.prop("Stick bag", g, "Assets/Models/Venue/CanvasStickBag.obj", (2.3, 0, 1.95), yaw=18)
    sign = s.group("Cardboard sign", g, (2.69, 0, .81))
    sign.components[0]["Rotation"] = vec((14, 15, 0))
    panel(s, sign, "Sign face", "CardSign", (0, .253, 0), .666, .50, thick=0.008, rough=0.95)
    s.box("Folded cardboard support", sign, (0,.13,.113), (.44,.32,.01), (.28,.158,.052), rot=(-44,0,0))
    # The open case for tips, lid up behind it.
    c = s.group("Open case", g, (1.75, 0, 0.35))
    c.components[0]["Rotation"] = vec((0, -14, 0))
    s.prop("Handle and catches", c, iron.hardware(), (0,0,0))
    s.box("Case shell", c, (0, 0.06, 0), (0.95, 0.12, 0.42), (0.06, 0.06, 0.07), rough=0.5)
    lin = s.box("Case lining", c, (0, 0.121, 0), (0.88, 0.004, 0.36), (1, 1, 1), rough=1.0, shadows=False)
    textured(lin, "Lining", (2, 1))
    lid = s.group("Case lid", c, (0, 0.12, 0.21))
    lid.components[0]["Rotation"] = vec((-71, 0, 0))
    s.box("Lid shell", lid, (0, -0.03, 0.21), (0.95, 0.06, 0.42), (0.06, 0.06, 0.07), rough=0.5)
    lin2 = s.box("Lid lining", lid, (0, 0.002, 0.21), (0.88, 0.004, 0.36), (1, 1, 1), rough=1.0, shadows=False)
    textured(lin2, "Lining", (2, 1))
    s.box("Seed coin", c, (-0.3, 0.128, -0.06), (0.026, 0.004, 0.026), (0.72, 0.72, 0.74), shape="Cylinder", metallic=1, rough=0.3,
          emissive=(0.6, 0.6, 0.58), emissive_intensity=1.0)

    tip = s.story("The first tip", c, "tip_in_case", when_set=True, fade=0.6, pos=(0, 0.13, 0))
    coin = s.entity("Drilled loonie", tip, (.004, 0, -.028), (90, 12, 0), (2.2, 2.2, 2.2))
    coin.add({"Type": "Model", "ModelPath": "Assets/Hideout/Models/FirstTipCoin.obj"})
    xfer = s.box("Cafe transfer", tip, (-.112, .004, .015), (0.11, 0.003, 0.22), (1, 1, 1), rot=(0, 11, 0), rough=0.9, shadows=False)
    textured(xfer, "Transfer")
    for i, (x, z) in enumerate(((0.22, 0.08), (0.3, -0.07), (-0.34, 0.1), (0.16, -0.12))):
        s.box("Coin", tip, (x, 0.0, z), (0.026, 0.004, 0.026), (0.75, 0.74, 0.7) if i % 2 else (0.9, 0.64, 0.2), shape="Cylinder",
              metallic=1, rough=0.3, emissive=(0.7, 0.7, 0.66) if i % 2 else (0.9, 0.62, 0.2), emissive_intensity=1.2)
    plain_light(s, tip, "Tip glow", (0, 0.9, -0.5), (1.0, .77, .46), 1.25, 2.3, VolumetricMultiplier=0)
    return g


def lights(s, parent):
    g = s.group("Lights", parent)
    # The only shadowed light is the cool overhead key. The ceiling passes it through.
    s.light("Tube key", g, (0, 8, -2), "Directional", (.68,.78,.88), .51, rot=(72, 18, 0), shadows=True, show="Static")
    # Fluorescent rows: bar lights along the fittings, the room's light.
    for (x, z, p) in ((-4.25, -6.5, 34), (4.25, -6.5, 20), (-4.25, -2.5, 34), (0, -2.5, 40), (-4.25, 1.5, 40),
                      (4.25, 1.5, 36), (-8.5, 1.5, 30), (8.5, -10.5, 24), (-8.5, -10.5, 24), (0, -10.5, 28)):
        e = s.light("Tube row", g, (x, CEIL_Y - 0.45, z), "Bar", FLUO, p*.52, 8.0, show="Static", fog=.21)
        e.components[-2].update({"Length": 1.3, "Radius": 0.03})
    # Sodium from the street, down the stairs.
    s.light("Sodium down the stairwell", g, (X1 - 0.5, 7.2, -2.0), "Spot", SODIUM, 520.0, 16.0,
            rot=look_rotation((X1 - 0.5, 7.2, -2.0), (5.5, 0.0, -1.6)), inner=22, outer=48, show="Static")
    s.light("Sodium bounce", g, (7.5, 2.4, -2.0), "Point", SODIUM, 26.0, 6.0, show="Static")
    for x in (-7.2,0,7.2):
        s.light("Wall washer", g, (x,4.90,11.85), "Bar", (.63,.83,1), 20, 6, show="Static", fog=.14).components[-2].update(Length=4)
        glow_box(s, g, "Mosaic cove", (x,5.49,13.75), (6.79,.047,.09), FLUO, 1.8)
    s.light("Booth lamp", g, (-9.6, 2.0, -7.1), "Point", WARM, 13.0, 5.0, show="Static", fog=.15)
    s.light("Vending glow", g, (-9.7, 1.2, -1.8), "Point", (1.0, .62, .36), 8.0, 3.5, show="Static", fog=.07)
    for x in (-6.35,0,6.35):
        s.light("Maintenance strip", g, (x,.56,12.32), "Bar", (.52,.74,.83), 14, 5,
                show="Static", fog=0).components[-2].update(Length=5.6)
        glow_box(s, g, "Running light", (x,.21,13.8), (5.88,.046,.08), (.41,.80,1), 1.35)
    s.light("Reflected skylight", g, (.6,2.1,-1.6), "Bar", (.73,.86,1), 31, 6,
            show="Static", fog=0).components[-2].update(Length=3.65, Radius=.3)
    # Reflected light from the street and the platform ceiling stays steady through each song.
    for name, pos, target, colour, lumens in [
            ("Pitch key", (-1.4,3.87,.38), (0,.95,2.82), (1,.81,.61), 113),
            ("Street bounce", (2.39,3.90,-.44), (2,.19,1.54), (1,.71,.46), 86),
            ("Rim over the tracks", (1.82,3.8,4.27), (0,1.04,2.51), (.65,.82,1), 88)]:
        s.light(name, g, pos, "Spot", colour, lumens, 6, rot=look_rotation(pos,target),
                inner=15, outer=34, show="Static", fog=.07)
    # The pool over the kit comes from the same tubes as the rest of the platform.
    s.light("Tube over the pitch", g, (0.4, CEIL_Y - 0.4, 0.2), "Spot", FLUO, 92, 8,
            rot=look_rotation((0.4, CEIL_Y - 0.4, 0.2), (0, 1.1, 2.4)), inner=23, outer=44, show="Static", fog=.06)
    return g


def markers(s, parent):
    m = s.group("Venue markers", parent)
    s.info(m, "The Last Train Busking Pitch", "Drumsmith", room_back=ZBACK, room_ceiling=CEIL_Y, half_width=X1, desk_z=-11.6,
           ambient=(.024,.029,.035), fog_color=(.033,.041,.049), haze=.24, quiet_look=False)
    s.spot(m, "Drummer", (0, 0, 3.05))
    # Everyone here has a reason to be in the station. The listeners are
    # staged individually in people.cast so the first song starts alone.
    cameras(s, m)
    return m


def build():
    textures.make_all()
    people.clips()
    s = Scene(seed="story-subway-bellwoods-v2")
    root = s.group("Bellwoods: The Last Train Busking Pitch")
    station(s, root)
    pillars = s.group("Pillars", root)
    columns = [pillar(s, pillars, "Pitch pillar", -4.75, .9, sign="PitchSign")]
    for x, z in ((-9,.9), (9.6,.9), (-4.75,-7.6), (4.75,-7.6)):
        columns.append(pillar(s, pillars, "Pillar", x, z))
    iron.metalwork(s, root, columns)
    stairs(s, root)
    concourse(s, root)
    dressing(s, root)
    fixtures(s, root)
    board_states(s, root)
    trains(s, root)
    the_pitch(s, root)
    people.cast(s, root)
    lights(s, root)
    markers(s, root)
    return s


def ambience(folder):
    """Platform room tone: lowpassed brown noise, the tubes' 120 Hz hum, a train rumbling somewhere
    under the city halfway through the 40 s loop. Synthesised with ffmpeg (once; kept if present)."""
    path = os.path.join(folder, "Ambience.ogg")
    if os.path.exists(path) or not shutil.which("ffmpeg"):
        return
    graph = ("[0]lowpass=f=260,volume=0.9,volume='0.55+0.45*pow(sin(PI*t/40),6)':eval=frame[n];[1]volume=0.025[h];"
             "[2]volume=0.012[h2];[n][h][h2]amix=inputs=3:normalize=0,afade=t=in:d=1.5,afade=t=out:st=38.5:d=1.5")
    subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y",
                    "-f", "lavfi", "-i", "anoisesrc=color=brown:amplitude=0.5:seed=7:duration=40:sample_rate=44100",
                    "-f", "lavfi", "-i", "sine=frequency=120:duration=40:sample_rate=44100",
                    "-f", "lavfi", "-i", "sine=frequency=240:duration=40:sample_rate=44100",
                    "-filter_complex", graph, "-c:a", "libvorbis", "-q:a", "3", "-map_metadata", "-1",
                    "-fflags", "+bitexact", "-flags:a", "+bitexact", path], check=True)


def main():
    folder = venue_folder(ID)
    ambience(folder)
    scene = build()
    scene.write(os.path.join(folder, ID + ".lvl"))
    preview = "Preview.jpg" if os.path.exists(os.path.join(folder, "Preview.jpg")) else None
    sound = "Ambience.ogg" if os.path.exists(os.path.join(folder, "Ambience.ogg")) else None
    write_venue_json(folder, "The Last Train Busking Pitch", ID + ".lvl", preview=preview, version=2, ambience=sound)
    print(f"{len(scene.entities)} entities in {folder}")


if __name__ == "__main__":
    main()
