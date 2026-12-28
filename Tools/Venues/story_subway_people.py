"""The family, the commuter with the mustard scarf and the people working late at Bellwoods.

The family and platform listeners use skinned loops. Rigid pieces keep the scarf,
headphones and uniform attached to their original pivots. The walk down the stairs uses the skinned character
with a target for each hand and foot (story_subway_steps).
"""
import json
import math
import os
import sys

from story_afterlife_people import actor, arm
from story_room_people import applause, play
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


def platform_actor(s, parent, label, body, clothes, role, pos, yaw, scale):
    pose = {}
    if role in ("HandsUp", "HandsUpLate"):
        # One child bounces into the gesture. The second looks across first and copies it.
        late = role == "HandsUpLate"
        end = 120
        channels = {
            "Crouch": [(0, .035), (8, 0), (29, .055), (39, 0), (60, .045), (70, 0), (82, .09),
                       (91, 0), (103, .05), (112, 0)],
            "Side": [(0, 5), (28, -6), (56, 4), (80, -4), (95, 1)],
            "Nod": [(0, 3), (15, -7), (32, 4), (49, -5), (62, 3), (81, 5), (92, -12), (108, 3)],
            "HeadTurn": [(0, 4), (47, -4), (63, 32 if late else -14), (79, 27 if late else -8), (93, 0)]}
        for side, key in ((-1, "LeftArm"), (1, "RightArm")):
            lead = (side == 1) != late
            pose[key] = arm(7, 9, 14, grip=.34)
            channels[key+".Raise"] = [(0, 8), (21, 3), (45, 16), (62, 5), (80, 1), (91, 83 if lead else 64),
                                      (97, 73 if lead else 55), (112, 9)]
            channels[key+".Elbow"] = [(0, 12), (46, 28), (73, 13), (86, 60), (93, 30), (103, 44), (114, 14)]
            channels[key+".Grip"] = [(0, .34), (80, .42), (89, .02), (101, .04), (112, .34)]
    elif role == "Clap":
        end = 30
        channels = {"Bow": [(0, 0), (9, -2), (16, 4), (25, 1)], "Nod": [(0, 0), (11, -6), (17, 6), (23, -2)]}
        applause(pose, channels, [(0, .13, 1.23, .48), (10, .23, 1.29, .42), (15, .023, 1.34, .44),
                                  (17, .023, 1.34, .44), (23, .18, 1.28, .46)])
    elif role == "Watch":
        # Match the folded arms at the beginning of the stair descent.
        end = 150
        pose.update(LeftArm=arm(hand=(.16, 1.16, .23), pole=(-1, -1, 0)),
                    RightArm=arm(hand=(-.14, 1.24, .24), pole=(1, -1, 0), grip=.75))
        channels = {"Bow": [(0, 0), (47, 6), (118, 2)], "Turn": [(0, 0), (77, 10), (110, 7)],
                    "HeadTurn": [(0, 31), (46, 32), (79, 12), (122, 17)], "Nod": [(0, 16), (39, 19), (80, 4), (117, 7)],
                    "RightArm.Grip": [(0, .75), (40, .4), (68, .69)]}
    elif role == "OutOfOrder":
        # Two presses on the keypad, check the return, shrug.
        end = 183
        press = (.383, 1.26, .59)
        rest = (.26, .90, .19)
        pose.update(RightArm=arm(hand=rest, pole=(.55, -1, 0), fingers=(0, .3, 1), grip=.25))
        channels = {
            "Bow": [(0, 1), (34, 14), (58, 13), (79, 2), (111, 26), (124, 24), (145, -5)],
            "Nod": [(0, 10), (49, 5), (78, 26), (114, 28), (146, -19), (162, -9)],
            "HeadTurn": [(0, 19), (62, 21), (95, -8), (120, -11), (149, 0)],
            "RightArm.Hand": [(0, rest), (24, (.35, 1.25, .43)), (33, press), (41, (.38, 1.26, .49)),
                              (49, press), (55, press), (82, rest), (116, (.16, .63, .53)),
                              (145, (.51, 1.13, .34)), (156, (.51, 1.13, .34))],
            "LeftArm.Raise": [(0, 4), (69, 9), (114, 11), (146, 28), (157, 28)],
            "LeftArm.Spread": [(0, 6), (121, 9), (147, 33), (156, 32)],
            "LeftArm.Elbow": [(0, 9), (99, 13), (142, 48), (157, 44)]}
    elif role == "LastOrder":
        end = 195
        # Slide a hand along the counter to steady the last cup, then turn to the till.
        rest = (.15, 1.04, .53)
        pose.update(LeftArm=arm(hand=(-.26, 1.04, .52), palm=(0, -1, 0), fingers=(0, 0, 1)),
                    RightArm=arm(hand=rest, palm=(1, 0, 0), grip=.25))
        cup = (.27, 1.09, .695)
        channels = {"Bow": [(0, 10), (32, 19), (64, 18), (89, 9), (159, 12)],
                    "Turn": [(0, 2), (26, 9), (64, 8), (108, -17), (144, -15)],
                    "Nod": [(0, 10), (25, 14), (58, 11), (86, -12), (145, -8), (166, 16)],
                    "HeadTurn": [(0, 8), (55, 6), (82, -28), (114, -19), (137, 7)],
                    "RightArm.Hand": [(0, rest), (17, (.21, 1.13, .58)), (32, cup), (65, cup), (93, rest)],
                    "RightArm.Grip": [(0, .25), (23, .05), (38, .55), (58, .55), (73, .12)]}
    elif role == "MissedIt":
        end = 234
        # Keep the suitcase hand on its telescoping handle through the double take.
        pose.update(RightArm=arm(hand=(.545, .99, .032), pole=(1, 0, -.5), grip=.74, palm=(0, -1, 0)))
        channels = {"HeadTurn": [(0, -28), (44, -21), (73, 22), (127, 19), (154, -22), (190, -19), (209, 0)],
                    "Nod": [(0, -22), (58, -17), (80, 1), (135, -3), (156, -20), (185, -17), (207, 20)],
                    "Side": [(0, 5), (81, 2), (155, 5), (209, 9)],
                    "LeftArm.Elbow": [(0, 13), (166, 8), (200, 65), (214, 67)]}
    elif role == "Listen":
        end = 318
        channels = {"HeadTurn": [(0, 5), (55, 7), (73, 23), (186, 19), (253, 15), (283, 5)],
                    "Nod": [(0, -19), (52, -17), (77, 1), (116, -5), (129, 6), (143, -4),
                            (166, 5), (182, -3), (237, 2), (272, 9)],
                    "Turn": [(0, 1), (60, 2), (96, 13), (211, 11), (281, 2)],
                    "Side": [(0, -4), (96, 5), (247, 3)], "RightArm.Elbow": [(0, 9), (104, 26), (221, 17)]}
    else:
        raise ValueError(role)
    anchor = s.entity(label, parent, pos, (0, yaw, 0), (scale,) * 3)
    figure = actor(s, anchor, role, body, clothes or "01_A", (0, 0, 0), **pose)
    play(anchor, figure, "StorySubway", role, end, channels, beat=BEATS.get(role))
    return anchor


def clips():
    for name, (seconds, _, keys) in POSES.items():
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
    if role not in POSES:
        return platform_actor(s, parent, label, body, clothes, role, pos, yaw, scale)
    seconds, bends, keys = POSES[role]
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
    person(s, g, "One more try", "Rigged", None, "OutOfOrder", (-9.34, 0, -1.6), -90)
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
