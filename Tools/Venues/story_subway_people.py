"""The family, the commuter with the mustard scarf and the people working late at Bellwoods.

The family and platform listeners use skinned loops. Rigid pieces keep the scarf,
headphones and uniform attached to their original pivots. The walk down the stairs uses the skinned character
with a target for each hand and foot (story_subway_steps).
"""
import json
import math
import os
import sys

from story_room_people import regular
import story_subway_bags as bags
import story_subway_steps as steps
from story_legion_people import _bend_arm, _seat_legs
from story_afterlife_art import mat, model

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import content_paths  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
VENUE = content_paths.assets("Venues", "StorySubway")
MODELS = os.path.join(VENUE, "Models")
MOTION = os.path.join(VENUE, "Motion")
LOCAL = "Assets/Venues/StorySubway/Models/"
CROWD = os.path.join(ROOT, "Assets", "Models", "People", "Crowd")
# Linear values at the sleeve swatches of the Town clothes atlases.
SLEEVES = {"Mother_01": (.085, .311, .32), "Mother_02": (.058, .316, .431),
           "Rigged": (.223, .339, .092), "Daughter_01": (.198, .19, .068),
           "Son_01": (.316, .03, .015), "ShopKeeper_01": (.036, .094, .043),
           "04_A": (.056, .056, .056), "03_B": (.056, .056, .056)}
JOINTS = ("Spine", "Head", "Left", "Right")

# The musicians' clock samples the complete pose. The clips are also timed
# at 120 BPM so the same gestures can be rehearsed in a standalone editor.
BEATS = {"MugBob": (2, .0), "HandsUp": (8, .0), "HandsUpLate": (8, .24), "Clap": (2, .0)}

# name: (seconds, elbow bends, keys of (time fraction, spine, head, armL, armR) in Euler degrees)
POSES = {
    # Two soft nods, then the mug tips up a little on the clap.
    "MugBob": (1., (0, 96), [
        (.00, (3, 0, 1), (7, -7, 0), (-5, 0, -5), (-17, -6, 4)),
        (.13, (0, 1, 0), (-1, -6, 0), (-4, 0, -5), (-14, -6, 4)),
        (.25, (3, 0, 0), (6, -6, 0), (-4, 0, -5), (-17, -6, 4)),
        (.38, (0, -1, 0), (-1, -7, 0), (-4, 0, -5), (-14, -6, 4)),
        (.50, (2, 0, 1), (4, -8, 1), (-6, 0, -6), (-20, -6, 4)),
        (.74, (-1, 2, 0), (-2, -7, -1), (-5, 0, -5), (-15, -6, 4))]),
    # The first child sways from the hips. Once every two bars the hands
    # come up together, just to waist height, for the Paper Planes hook.
    "HandsUp": (4., (0, 0), [
        (.00, (2, 0, 2), (3, 2, -1), (-9, 0, -6), (-8, 0, 7)),
        (.13, (0, 5, 4), (-2, -6, -2), (-5, 0, -7), (-12, 0, 6)),
        (.25, (3, 1, 1), (5, -3, 0), (-11, 0, -6), (-10, 0, 6)),
        (.38, (0, -4, -3), (-2, 5, 3), (-14, 0, -4), (-6, 0, 8)),
        (.50, (2, -1, 0), (5, 2, 1), (-7, 0, -6), (-9, 0, 6)),
        (.63, (1, 3, 3), (0, -3, -2), (-6, 0, -7), (-13, 0, 5)),
        (.70, (4, 2, 2), (6, -3, 0), (-4, 0, -8), (-4, 0, 8)),
        (.76, (-2, 0, 0), (-4, 1, 1), (-44, 5, -6), (-41, -4, 7)),
        (.85, (2, -3, -3), (2, 5, 3), (-22, 3, -4), (-17, -2, 7)),
        (.94, (0, -1, -1), (0, 3, 1), (-6, 0, -6), (-6, 0, 8))]),
    # The second child taps a thigh, looks across and copies the gesture
    # a fraction late. Keep their feet planted beside the scooter.
    "HandsUpLate": (4., (0, 0), [
        (.00, (5, 0, 0), (3, 5, 0), (-5, 0, -6), (-3, 0, 3)),
        (.13, (3, 1, -1), (-1, 3, 1), (-6, 0, -6), (-14, 0, 8)),
        (.25, (5, 0, 0), (3, 4, 0), (-6, 0, -6), (-3, 0, 3)),
        (.38, (3, 2, 1), (0, 9, -1), (-5, 0, -6), (-12, 0, 7)),
        (.50, (5, 5, 2), (3, 21, -3), (-7, 0, -6), (-4, 0, 4)),
        (.66, (3, 8, 2), (0, 27, -4), (-6, 0, -7), (-10, 0, 7)),
        (.76, (0, 5, 1), (-3, 18, -1), (-31, 2, -4), (-39, -5, 7)),
        (.85, (3, 2, -1), (2, 5, 2), (-14, 0, -5), (-21, -2, 7)),
        (.94, (3, 0, 0), (0, 4, 1), (-5, 0, -6), (-9, 0, 6))]),
    # Contact on two and four. 16 degrees at the shoulders brings the
    # palms together with the elbows bent at 64 degrees.
    "Clap": (1., (64, 64), [
        (.00, (-1, -5, 1), (1, 5, -1), (-41, 1, -8), (-41, -1, 8)),
        (.21, (3, 0, 0), (6, 0, 0), (-35, 3, -3), (-35, -3, 3)),
        (.40, (-2, 4, -2), (-5, -5, 1), (-42, -4, -6), (-42, 4, 6)),
        (.50, (2, 3, -1), (6, -5, 0), (-40, 16, 0), (-40, -16, 0)),
        (.56, (3, 2, 0), (7, -4, 0), (-39, 16, 0), (-39, -16, 0)),
        (.70, (0, -2, 2), (-1, 2, -3), (-36, 7, -4), (-36, -7, 4))]),
    "Watch": (5., (104, 104), [
        (.00, (5, 9, 0), (15, 24, 0), (-4, 52, 0), (-20, -51, 0)),
        (.30, (4, 8, 2), (18, 33, -2), (-6, 51, 0), (-21, -52, 0)),
        (.54, (2, 13, 1), (6, 19, 0), (-5, 51, 0), (-20, -52, 0)),
        (.80, (4, 10, 0), (7, 18, 1), (-4, 52, 0), (-20, -51, 0))]),
    # A rider checks the departures, then lingers to listen to the kit.
    "Listen": (10.6, (0, 0), [
        (.00, (0, 1, -1), (-19, 5, 2), (-5, 0, -6), (-7, 0, 7)),
        (.15, (1, 1, -1), (-17, 7, 1), (-5, 0, -6), (-6, 0, 7)),
        (.23, (2, 6, -1), (1, 17, 0), (-8, 0, -5), (-4, 0, 8)),
        (.41, (3, 9, 2), (3, 14, -4), (-10, 0, -6), (-5, 0, 7)),
        (.56, (1, 8, 2), (-1, 16, -2), (-8, 0, -6), (-4, 0, 7)),
        (.74, (2, 6, 1), (2, 14, -1), (-7, 0, -6), (-6, 0, 6)),
        (.87, (3, 1, 0), (7, 10, 1), (-5, 0, -6), (-8, 0, 7))]),
    "LastOrder": (6.5, (0, 0), [
        (.00, (4, 9, 1), (14, 0, -3), (-72, -4, -8), (-78, -12, 4)),
        (.25, (7, -14, -3), (27, -8, 3), (-87, -9, -6), (-77, -5, 4)),
        (.48, (2, -10, -2), (-3, -1, -1), (-79, -6, -5), (-76, -14, 4)),
        (.64, (0, -6, 0), (-6, 8, 0), (-68, 0, -4), (-85, -8, 4)),
        (.87, (5, 9, 1), (17, 0, -4), (-72, 3, -4), (-80, -1, 6))]),
    "OutOfOrder": (6.1, (0, 0), [
        (.00, (1, 0, 2), (12, 19, -3), (-3, 2, -6), (-12, 3, 8)),
        (.19, (4, 1, 0), (8, 24, 0), (-7, 2, -4), (-79, 11, 4)),
        (.25, (0, 0, 0), (12, 21, -2), (-6, 2, -3), (-62, 12, 4)),
        (.31, (4, 1, 0), (10, 19, 1), (-7, 2, -4), (-79, 11, 4)),
        (.40, (-4, 1, 0), (27, 12, -4), (-5, 2, -6), (-39, 0, 9)),
        (.67, (19, -1, 0), (32, 0, 5), (-26, 2, -9), (-26, 0, 9)),
        (.80, (-6, 2, 2), (-22, -3, -4), (-46, -29, -27), (-45, 29, 27))]),
    "FortyWinks": (9.3, (0, 0), [
        (.00, (8, 0, 7), (21, 2, 12), (-28, 0, -11), (-29, 0, 11)),
        (.40, (13, 1, 9), (30, -6, 15), (-30, 0, -10), (-34, 0, 10)),
        (.57, (16, 3, 11), (38, -7, 15), (-35, 0, -7), (-39, 0, 10)),
        (.63, (-3, 0, 4), (-9, 18, -2), (-21, -4, -14), (-20, 1, 14)),
        (.80, (1, 0, 1), (4, 24, -1), (-23, 0, -12), (-24, 1, 14))]),
    # Hands stay around the crossbar as the cleaner looks up at the solo.
    "PunchOut": (4.9, (0, 0), [
        (.00, (6, 0, 0), (15, 9, 3), (-48, 2, 0), (-48, -2, 0)),
        (.27, (8, 1, 0), (18, 15, 1), (-50, 1, 0), (-50, -3, 0)),
        (.44, (6, 0, 0), (-5, -34, -3), (-48, 2, 0), (-48, -2, 0)),
        (.80, (4, -1, 0), (-2, -46, -4), (-46, 3, 0), (-46, -1, 0))]),
    "MissedIt": (7.8, (0, 0), [
        (.00, (1, 1, 1), (-21, -28, -2), (-4, 1, -6), (-7, 1, 8)),
        (.21, (2, 5, 1), (-13, -21, -5), (-4, 1, -5), (-9, 1, 7)),
        (.39, (4, 12, -3), (2, 17, 3), (-4, 1, -6), (-15, 4, 8)),
        (.72, (2, -7, 1), (-12, -13, -4), (-5, 2, -5), (-6, 2, 8)),
        (.86, (10, 0, 1), (19, 0, 2), (-14, 1, -7), (-15, 1, 8))])
}


def quat(rot):
    x, y, z = [math.radians(a) / 2 for a in rot]
    a, b = math.sin(x), math.cos(x)
    c, d = math.sin(y), math.cos(y)
    e, f = math.sin(z), math.cos(z)
    return [round(v, 7) for v in (a * d * f - b * c * e, b * c * f + a * d * e, b * d * e - a * c * f, b * d * f + a * c * e)]


def save(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = text.encode()
    if os.path.exists(path) and open(path, "rb").read() == data:
        return
    with open(path, "wb") as f:
        f.write(data)
    twin = path + ".assbin"
    if os.path.exists(twin):
        os.remove(twin)


RIGGED = {"Watch", "Clap", "HandsUp", "HandsUpLate", "LastOrder", "Listen", "MissedIt", "OutOfOrder"}


def clips():
    for name, (seconds, _, keys) in POSES.items():
        if name in RIGGED:
            continue
        end = max(2, round(seconds * 30))
        tracks = []
        for i, joint in enumerate(JOINTS, 1):
            ks = [{"Frame": round(k[0] * end), "Value": quat(k[i]), "Interpolation": "SmoothStep"} for k in keys]
            ks.append(dict(ks[0], Frame=end))
            tracks.append({"Binding": joint, "Component": "Transform", "Property": "Rotation", "Keys": ks})
        clip = {"Version": 1, "Name": name, "FrameRate": 30, "DurationFrames": end, "Tracks": tracks}
        save(os.path.join(MOTION, name + ".sequence"), json.dumps(clip, indent=1) + "\n")


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _unit(v):
    n = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return (0.0, 1.0, 0.0) if n < 1e-9 else (v[0] / n, v[1] / n, v[2] / n)


def piece(body, clothes, part, bend=0):
    """Copies one crowd piece with the clothes atlas; bend > 0 folds the forearm forward at the elbow."""
    if not clothes and not bend:
        return f"Assets/Models/People/Crowd/{body}/{part}.obj"
    clothes = clothes or "01_A"
    tag = f"{body}_{clothes}"
    name = f"{tag}_{part}" + (f"_{bend}" if bend else "")
    save(os.path.join(MODELS, tag + ".mtl"),
         f"newmtl Crowd\nKd 1 1 1\nKs 0 0 0\nmap_Kd Assets/Models/Venue/PolygonTown_{clothes}.png\n")
    src = os.path.join(CROWD, body, part + ".obj")
    lines = open(src).read().splitlines()
    if not bend:
        body_lines = [ln for ln in lines if ln.startswith(("v ", "vn ", "vt ", "f ", "s "))]
        text = [f"# Copied from Assets/Models/People/Crowd/{body}/{part}.obj with the PolygonTown_{clothes} atlas.",
                f"mtllib {tag}.mtl", f"o {name}", "usemtl Crowd"] + body_lines
        save(os.path.join(MODELS, name + ".obj"), "\n".join(text) + "\n")
        return LOCAL + name + ".obj"
    verts, uv, faces = [], [], []
    for ln in lines:
        if ln.startswith("v "):
            x, y, nz = map(float, ln.split()[1:])
            p = (x, y, -nz)
            x, ty, tz = _seat_legs(p) if part == "Legs" else _bend_arm(p, bend)
            verts.append((x, ty, -tz))
        elif ln.startswith("vt "):
            uv.append(ln)
        elif ln.startswith("f "):
            faces.append([tuple(map(int, c.split("/"))) for c in ln.split()[1:]])
    note = "seated" if part == "Legs" else f"elbow bent {bend} deg"
    out = [f"# Copied from Assets/Models/People/Crowd/{body}/{part}.obj with the PolygonTown_{clothes} atlas, {note}.",
           f"mtllib {tag}.mtl", f"o {name}", "s off", "usemtl Crowd"]
    out += ["v %.5f %.5f %.5f" % p for p in verts] + uv
    for i, face in enumerate(faces, 1):
        a, b, c = [verts[f[0] - 1] for f in face]
        n = _unit(_cross(_sub(b, a), _sub(c, a)))
        out += ["vn %.5f %.5f %.5f" % n, "f " + " ".join(f"{v}/{t}/{i}" for v, t, _ in face)]
    save(os.path.join(MODELS, name + ".obj"), "\n".join(out) + "\n")
    return LOCAL + name + ".obj"


def person(s, parent, label, body, clothes, role, pos, yaw, scale=1.0, scarf=None):
    """A posed, looping figure. The hands and scarf follow the shoulder keys."""
    seconds, bends, keys = POSES[role]
    if role in RIGGED:
        return regular(s, parent, "StorySubway", label, body, clothes or "01_A", pos, yaw, role,
                       seconds, keys, bends, height=scale, beat=BEATS.get(role))
    r = keys[0]
    root = s.entity(label, parent, pos, (0, yaw, 0), (scale,) * 3)

    def part(name, where, anchor, rot=(0, 0, 0), bend=0):
        n = s.entity(name, anchor, where, rot)
        n.add({"Type": "Model", "ModelPath": piece(body, clothes, name, bend)})
        return n

    seated = role == "FortyWinks"
    part("Legs", (0, 0, 0), root, bend=79 if seated else 0)
    spine = part("Torso", (0, .57 if seated else .8763, 0), root, r[1])
    head = part("Head", (0, 0.5727, -0.0242), spine, r[2])
    shade = SLEEVES.get(clothes, SLEEVES[body])
    model(s, spine, "Sleeve caps", LOCAL + "Sleeves.obj", material=mat("StorySubway", None, shade))
    if role == "PunchOut":
        s.prop("Reflective tabard", spine, LOCAL + "ShiftVest.obj", (0, 0, 0))
    limbs = [spine, head]
    for i, (name, side) in enumerate((("ArmL", -1), ("ArmR", 1))):
        arm = part(name, (side * 0.191, 0.5141, -0.0484), spine, r[3 + i], bends[i])
        limbs.append(arm)
        if role == "MugBob" and i == 1:
            a = math.radians(bends[i])
            palm = (0, -.323 - .35 * math.cos(a), .35 * math.sin(a))
            hand = s.entity("Steel travel mug", arm, palm, (15, 0, -4))
            s.box("Brushed steel", hand, (-.037, .024, .049), (.096, .204, .096), (.78, .8, .84),
                  rough=.21, metallic=.78, shape="Cylinder")
            s.box("Mug grip", hand, (-.037, .008, .049), (.099, .056, .099), (.1, .08, .06), shape="Cylinder")
            s.box("Mug lid", hand, (-.037, .14, .049), (.103, .029, .103), (.04, .05, .06), shape="Cylinder")
            s.box("Sip", hand, (-.037, .16, .024), (.035, .012, .024), (.18, .17, .16))
    if scarf:
        wrap = s.entity("Mustard scarf", spine, (0, .504, -.012))
        s.box("Knit", wrap, (0, 0, 0), (.349, .117, .304), scarf, shape="Cylinder", rot=(-5, 0, 7))
        s.box("Fold", wrap, (0, .042, .008), (.327, .05, .311), (1, .6, .038), shape="Cylinder", rot=(4, 0, -7))
        s.box("Knot", wrap, (.044, -.022, .145), (.126, .122, .072), scarf, rot=(0, 6, 18))
        tail = s.entity("Tassels", wrap, (.05, -.048, .15), (-5, 0, 6))
        s.box("Scarf tail", tail, (0, -.174, 0), (.111, .351, .032), scarf)
        for y in (-.278, -.309):
            s.box("Rib", tail, (0, y, 0), (.114, .013, .035), (.52, .205, .019))
        for i in range(5):
            s.box("Fringe", tail, ((i-2)*.022, -.365, 0), (.014, .048, .018), scarf, rot=(0, 0, (i-2)*3))
        tail.add({"Type": "VenueBeat", "Offset": [0, 0, 0], "Turn": [-2, 0, 1], "Every": 1, "Phase": .12})
    if seated:
        for d in (-1, 1):
            s.box("Headphones", head, (.139*d, .146, -.014), (.119, .051, .119), (.028, .04, .053),
                  rot=(0, 0, 90), shape="Cylinder")
            s.box("Rubber cap", head, (.168*d, .146, -.014), (.091, .016, .091), (.68, .111, .034),
                  rot=(0, 0, 90), shape="Cylinder")
    if role in BEATS:
        count, phase = BEATS[role]
        root.add({"Type": "VenueBeat", "Every": count, "Phase": phase, "Offset": [0, 0, 0], "SyncSequence": True})
    root.add({"Type": "Sequence", "Clip": f"Assets/Venues/StorySubway/Motion/{role}.sequence", "PlayOnStart": True,
              "Loop": True, "Speed": 0. if role in BEATS else 1., "Bindings": [{"Slot": j, "Target": p.guid} for j, p in zip(JOINTS, limbs)]})
    return root


def regulars(s, parent):
    g = s.group("Night shift", parent)
    person(s, g, "The last cup", "ShopKeeper_01", None, "LastOrder", (2, 0, -12.15), 0)
    person(s, g, "One more try", "Rigged", None, "OutOfOrder", (-9.21, 0, -1.6), -90)
    person(s, g, "Sleeping through the announcement", "Son_01", None, "FortyWinks", (7.325, 0, 2.74), 180)
    person(s, g, "Clocking out", "Rigged", None, "PunchOut", (-6.9, 0, -1.8), 114)
    s.prop("Mop cart", g, LOCAL + "LastShift.obj", (-6.18, 0, -2.12), -66)
    person(s, g, "Checking the board", "Mother_01", None, "MissedIt", (6.8, 0, -6.1), -36)
    s.prop("Airport connection", g, LOCAL + "RedCarryOn.obj", (7.17, 0, -5.68), -32)

    late = s.story("One last passenger", g, "first_train_gone", pos=(-4.2, 0, -2.2), fade=.45)
    person(s, late, "Pausing to listen", "Daughter_01", None, "Listen", (0, 0, 0), 17, .96)


def cast(s, parent):
    bags.build()
    regulars(s, parent)
    g = s.group("The regulars", parent)
    c = s.story("Commuter at the pillar", g, "commuter_at_pillar", fade=.45, pos=(-3.75, 0, .05))
    person(s, c, "Mustard-scarf commuter", "Mother_02", "02_B", "MugBob", (0, 0, 0), 67,
           scarf=(.94, .454, .022))
    s.prop("Commuter's tote", c, LOCAL + "NightBag.obj", (-.32, 0, .23), -34)
    s.light("Light catching the mug", c, (.5, 2.1, -.7), "Point", (1., .85, .64), 12., 3.5, fog=0)

    fam = s.story("Family at the pitch", g, "family_at_pitch", fade=.45, pos=(3.3, 0, .9))
    person(s, fam, "Kid in the yellow coat", "Daughter_01", "01_A", "HandsUp", (-.38, 0, .85), -72, .68)
    person(s, fam, "Kid with the scooter", "Son_01", "03_B", "HandsUpLate", (.05, 0, -.34), -63, .72)
    s.prop("Parked scooter", fam, LOCAL + "KickScooter.obj", (-.07, 0, -.92), -77)
    s.prop("Fox lunchbox", fam, LOCAL + "FoxLunchbox.obj", (.30, 0, -.71), -43)
    s.light("Patch of light", fam, (0., 3., -1.), "Point", (1., .84, .58), 12., 4., fog=.18)
    s.light("Bounce off the kit", fam, (-1.87, 1.96, .93), "Point", (1., .76, .52), 14., 3.75, fog=0)
    steps.join(s, g, person)
    return g
