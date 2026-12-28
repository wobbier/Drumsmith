"""The café regulars use rigged bodies. The barista keeps the guitar and jug pivots.
Writes to StoryCoffeeShop/Models/People and Motion. Reads the shared crowd pieces in place.

A figure at yaw 0 faces +z (toward the band from the crowd side); its left arm is on -x. On an arm,
negative X rotation lifts it forward and +Z swings the left arm in (the right arm out); on the spine
or head, positive X leans or looks down.
"""
import json
import math
import os
import sys

from story_afterlife_people import actor, arm, leg, to_figure
from story_room_people import play

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import content_paths  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
VENUE = "Assets/Venues/StoryCoffeeShop"
PEOPLE_DIR = content_paths.physical(VENUE, "Models", "People")
MOTION_DIR = content_paths.physical(VENUE, "Motion")
CROWD = os.path.join(ROOT, "Assets", "Models", "People", "Crowd")

HIP_STAND, HIP_SEAT = 0.8763, 0.57
JOINTS = ("Spine", "Head", "Left", "Right")


def _save(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    data = text.encode()
    if os.path.exists(path) and open(path, "rb").read() == data:
        return
    with open(path, "wb") as f:
        f.write(data)
    twin = path + ".assbin"
    if os.path.exists(twin):
        os.remove(twin)


def _skin_mtl(skin):
    name = f"Skin_{skin}"
    _save(os.path.join(PEOPLE_DIR, name + ".mtl"),
          f"newmtl {name}\nKd 1 1 1\nKs 0 0 0\nNs 0\nillum 1\nmap_Kd Assets/Models/Venue/PolygonTown_{skin}.png\n")
    return name


def _smooth(v):
    v = max(0.0, min(1.0, v))
    return v * v * (3 - 2 * v)


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def piece(who, part, skin="01_A", bend=0):
    """A crowd piece in this skin; Legs with bend > 0 sit (thighs forward), an arm with bend > 0
    folds its forearm forward by that many degrees. Returns the project path."""
    mtl = _skin_mtl(skin)
    name = f"{who}_{part}_{bend}_{skin}"
    path = os.path.join(PEOPLE_DIR, name + ".obj")
    src = os.path.join(CROWD, who, part + ".obj")
    verts, uvs, faces = [], [], []
    elbow, hip, knee = -0.323, 0.8763, 0.46
    for line in open(src):
        if line.startswith("v "):
            x, y, nz = map(float, line.split()[1:4])
            z = -nz
            ty, tz = y, z
            if bend and part == "Legs":
                ang = math.radians(bend)
                y1 = 0.57 + (y - hip) * math.cos(ang) + z * math.sin(ang)
                z1 = -(y - hip) * math.sin(ang) + z * math.cos(ang)
                w = _smooth((y - 0.37) / 0.19)
                ty = (0.49 + y - knee) * (1 - w) + y1 * w
                tz = (0.405 + z) * (1 - w) + z1 * w
                w = _smooth((y - 0.81) / 0.10)
                ty = ty * (1 - w) + (y - hip + 0.57) * w
                tz = tz * (1 - w) + z * w
            elif bend:
                ang = math.radians(bend)
                w = _smooth((-0.23 - y) / 0.17)
                ty = y * (1 - w) + (elbow + (y - elbow) * math.cos(ang) + z * math.sin(ang)) * w
                tz = z * (1 - w) + (-(y - elbow) * math.sin(ang) + z * math.cos(ang)) * w
            verts.append((x, ty, -tz))
        elif line.startswith("vt "):
            uvs.append(line.strip())
        elif line.startswith("f "):
            faces.append([tuple(int(i) for i in c.split("/")) for c in line.split()[1:]])
    lines = [f"# Posed from Assets/Models/People/Crowd/{who}/{part}.obj (bend {bend}) for the coffee shop",
             f"mtllib {mtl}.mtl", "o " + name, "s off", f"usemtl {mtl}"]
    lines += ["v %.5f %.5f %.5f" % v for v in verts] + uvs
    for i, face in enumerate(faces, 1):
        a, b, c = (verts[f[0] - 1] for f in face[:3])
        n = _cross(_sub(b, a), _sub(c, a))
        ln = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2)
        n = (n[0] / ln, n[1] / ln, n[2] / ln) if ln > 1e-12 else (0.0, 1.0, 0.0)
        lines.append("vn %.5f %.5f %.5f" % n)
        lines.append("f " + " ".join(f"{v}/{t}/{i}" for v, t, _ in face))
    _save(path, "\n".join(lines) + "\n")
    return f"{VENUE}/Models/People/{name}.obj"


# ---- motions -------------------------------------------------------------------------------------

def quat(rot):
    x, y, z = [math.radians(a) / 2 for a in rot]
    a, b = math.sin(x), math.cos(x)
    c, d = math.sin(y), math.cos(y)
    e, f = math.sin(z), math.cos(z)
    return [round(v, 7) for v in (a * d * f - b * c * e, b * c * f + a * d * e, b * d * e - a * c * f, b * d * f + a * c * e)]


# name: (seconds, [(t, spine, head, left arm, right arm), ...]); the first key is the rest pose and
# the clip loops back to it.
CLIPS = {
    # Steaming milk: the jug arm jiggles under the wand, eyes on the jug.
    "Steam": (0.9, [
        (0.00, (8, 0, 0), (22, -10, 0), (-46, 0, 16), (-40, 0, -6)),
        (0.50, (8, 0, 0), (22, -10, 0), (-50, 0, 14), (-44, 0, -8))]),
    # Clapping over the counter.
    "Clap": (0.5, [
        (0.00, (-2, 0, 0), (-6, 0, 0), (-74, 0, -12), (-74, 0, 12)),
        (0.50, (-2, 0, 0), (-6, 0, 0), (-72, 0, 14), (-72, 0, -14))]),
    # Strumming the opener on a stool.
    "Strum": (0.52, [
        (0.00, (8, 0, 0), (18, -14, 0), (-56, 0, 22), (-30, 0, -26)),
        (0.50, (8, 0, 0), (18, -14, 0), (-56, 0, 22), (-38, 0, -16))]),
}


def clips():
    for name, (seconds, keys) in CLIPS.items():
        end = round(seconds * 30)
        tracks = []
        for i, joint in enumerate(JOINTS, 1):
            ks = [{"Frame": round(k[0] * end), "Value": quat(k[i]), "Interpolation": "SmoothStep"} for k in keys]
            ks.append(dict(ks[0], Frame=end))
            tracks.append({"Binding": joint, "Component": "Transform", "Property": "Rotation", "Keys": ks})
        clip = {"Version": 1, "Name": name, "FrameRate": 30, "DurationFrames": end, "Tracks": tracks}
        _save(os.path.join(MOTION_DIR, name + ".sequence"), json.dumps(clip, indent=1) + "\n")


# ---- placing a person ----------------------------------------------------------------------------

# The hip joint sits about 10 cm above the contact patch on the Town rig.
CHAIR, BENCH, STOOL = .43, .55, .70


def guest(s, parent, label, who, skin, pos, yaw, role, speed=1., seat=CHAIR, phase=0., target=None):
    """Seated performance in metres from the floor. target is the prop in the seat parent's space."""
    anchor = s.entity(label, parent, pos, (0, yaw, 0))
    hip = seat + .10
    # On a stool one foot tucks under the seat, the other hangs a little lower.
    left, right = ((-.09, .30, .065), (.16, .14, .32)) if seat == STOOL else ((-.14, 0, .36), (.16, 0, .44))
    lap = hip + {CHAIR: .10, BENCH: .055, STOOL: -.015}[seat]
    l, r = (-.125, lap, .235), (.125, lap, .27)
    pose = dict(SeatHeight=hip, LeftLeg=leg(foot=left, knee=(-.12, 1, 1)), RightLeg=leg(foot=right, knee=(.14, 1, 1)))
    beat, props = None, []
    channels = {}

    if role == "Listen":
        end = 187
        channels = {
            "Bow": [(0, 7), (50, 11), (109, 5), (142, 6)],
            "Nod": [(0, -7), (36, -6), (49, 1), (61, -10), (78, -3), (88, -10), (136, -5)],
            "HeadTurn": [(0, -4), (97, 3), (116, 20), (148, 18), (161, -4)],
            "HeadTilt": [(0, -5), (65, 1), (114, 6), (154, 3)],
            "LeftArm.Hand": [(0, l), (74, l), (100, (-.06, lap+.05, .2)), (144, (-.06, lap+.05, .2))]}
    elif role == "Read":
        end = 255
        # Trace down the page, lose the line when the drummer catches her ear, start again.
        def page(z):
            return to_figure(pos, yaw, (target[0]+.035, target[1]+.035, target[2]+z))
        channels = {
            "Bow": [(0, 16), (92, 19), (121, 6), (194, 6), (225, 16)],
            "Nod": [(0, 24), (92, 28), (108, -11), (137, -6), (152, 2), (164, -6), (192, -6), (213, 23)],
            "HeadTurn": [(0, 13), (90, 17), (108, -5), (180, -3), (211, 14)],
            "RightArm.Hand": [(0, page(.025)), (43, page(-.01)), (87, page(-.05)), (191, page(-.05)),
                              (218, page(.025))]}
    elif role in ("Laptop", "Point"):
        # Only one person types. The neighbour points out a line above the keys.
        def key(x, z, lift=0.):
            return to_figure(pos, yaw, (target[0]+x, target[1]+.045+lift, target[2]+z))
        end = 210
        if role == "Laptop":
            channels = {
                "Bow": [(0, 17), (66, 14), (105, 18), (147, 19), (170, 15)],
                "Nod": [(0, 18), (42, 21), (59, 12), (99, 11), (126, 20), (177, 15)],
                "HeadTurn": [(0, -3), (44, 0), (67, -20), (88, -19), (103, -2)],
                "LeftArm.Hand": [(f, key(-.04, -.025, lift)) for f, lift in
                                 [(0, 0), (7, .027), (11, 0), (23, .02), (27, 0), (115, 0), (121, .025),
                                  (126, 0), (135, .022), (139, 0), (165, .018), (171, 0)]],
                "RightArm.Hand": [(f, key(-.065, -.13, lift)) for f, lift in
                                  [(0, .016), (4, 0), (15, .03), (19, 0), (31, .025), (36, 0), (124, 0),
                                   (131, .03), (134, 0), (147, .02), (151, 0), (184, 0)]]}
        else:
            rest = key(-.155, .18)
            channels = {
                "Bow": [(0, 10), (29, 12), (52, 20), (101, 18), (129, 9)],
                "Nod": [(0, 19), (35, 12), (71, 6), (104, 13), (158, 21)],
                "HeadTurn": [(0, 3), (50, 5), (65, 29), (100, 22), (115, 5)],
                "RightArm.Hand": [(0, rest), (27, rest), (48, key(-.07, .12, .11)), (63, key(.005, .06, .095)),
                                  (90, key(.005, .06, .095)), (108, key(-.05, .16, .09)), (127, rest)],
                "RightArm.Grip": [(0, .28), (32, .28), (52, .06), (96, .06), (121, .28)]}
    elif role in ("Tell", "Reply"):
        # Both halves share a clock. Leave space for the other person to answer.
        end = 222
        if role == "Tell":
            channels = {
                "Bow": [(0, 8), (27, 14), (82, 11), (112, 5), (174, 6)],
                "Nod": [(0, -5), (29, -13), (45, -5), (78, -12), (139, -5), (153, 3), (164, -6)],
                "RightArm.Hand": [(0, (.13, .79, .33)), (20, (.19, .97, .33)), (41, (.08, .9, .42)),
                                  (63, (.23, 1.04, .37)), (88, (.13, .79, .33))],
                "RightArm.Palm": [(0, (0, -1, 0)), (26, (-1, 0, 0)), (67, (-.8, .6, 0)), (91, (0, -1, 0))],
                "Mouth": [(0, 0), (19, .48), (28, .08), (39, .38), (54, .03), (68, .5), (79, 0)]}
        else:
            l = (-.13, .78, .32)
            channels = {
                "Bow": [(0, 10), (68, 8), (94, 3), (117, 13), (168, 11)],
                "HeadTilt": [(0, 4), (59, -9), (112, 0), (155, 6)],
                "Nod": [(0, -9), (45, -7), (56, 2), (66, -6), (95, -14), (120, -6), (144, -13), (175, -6)],
                "LeftArm.Hand": [(0, l), (105, l), (130, (-.04, .96, .36)), (149, (-.19, .9, .36)), (172, l)],
                "Mouth": [(0, 0), (104, 0), (115, .44), (129, .06), (144, .33), (158, 0)]}
    elif role == "Sway":
        end, beat = 60, (4, phase)
        channels = {
            "Side": [(0, -7), (14, 0), (30, 7), (43, 1)],
            "Turn": [(0, 1), (10, 6), (31, -2), (43, -6)],
            "HeadTilt": [(0, 6), (8, 7), (32, -6), (39, -7)],
            "Nod": [(0, 3), (9, -7), (16, 0), (25, -6), (31, 5), (42, -8), (46, -2), (55, -6)],
            "Bow": [(0, 6), (10, 3), (32, 8), (42, 3)],
            "LeftArm.Hand": [(0, l), (19, l), (26, (-.16, lap+.07, .23)), (30, l), (51, l)]}
    elif role == "KneeDrums":
        # Bass on the right knee, backbeat on the left, then a two-hand fill.
        end, beat = 120, (8, phase)
        def taps(rest, hits):
            x, y, z = rest
            keys = [(0, rest)]
            for hit, lift in hits:
                keys.extend([(hit-5, (x*1.15, y+lift, z+.045)), (hit, rest)])
                if hit < end-10:
                    keys.append((hit+2, (x, y+.025, z)))
            return keys
        channels = {
            "Bow": [(0, 10), (9, 4), (31, 9), (49, 3), (61, 11), (82, 4), (106, 13)],
            "Nod": [(0, -2), (8, -9), (16, 3), (24, -7), (32, 0), (40, -6), (48, 3),
                    (55, -9), (63, -3), (76, 3), (85, -7), (99, 13), (110, 11)],
            "Side": [(0, 4), (17, -5), (35, 3), (46, -6), (62, 4), (78, -5), (97, 2)],
            "HeadTurn": [(0, 0), (35, -2), (49, 23), (67, 18), (81, 0)],
            "LeftArm.Hand": taps(l, [(15, .16), (45, .13), (75, .17), (98, .11), (113, .14)]),
            "RightArm.Hand": taps(r, [(22, .09), (30, .16), (60, .14), (90, .15), (105, .12)]) +
                             [(116, (.16, lap+.16, .3))]}
    elif role == "Sip":
        # Different pauses keep the three cups from rising in unison.
        wait = {CHAIR: 0, STOOL: 86, BENCH: 163}[seat]
        end = 264 + wait
        # Animate the handle and the gripping palm from one path. Tilt around the grip.
        hold = (.19, hip+.40, .35)
        path = [(0, hold), (76, hold), (98, (.15, hip+.54, .32)), (116, (.085, hip+.65, .22)),
                (144, (.085, hip+.68, .20)), (157, (.10, hip+.60, .25)), (184, hold)]
        tilt = [(0, (0, 0, 0)), (115, (0, 0, 0)), (143, (-22, 0, 0)), (159, (0, 0, 0))]
        grip = s.entity("Cup handle", anchor, hold)
        s.prop("Cup", grip, f"{VENUE}/Models/CafeCup.fbx", (-.073, -.055, 0), 0, .7)
        pose["RightArm"] = arm(hand=hold, pole=(.6, -1, 0), fingers=(0, 0, 1), palm=(-1, 0, 0), grip=.77)
        channels = {
            "RightArm.Hand": path,
            "Bow": [(0, 5), (78, 3), (113, 6), (145, 2), (185, 5)],
            "Nod": [(0, -6), (64, -3), (84, 18), (117, 4), (145, -6), (164, 9), (184, -6)],
            "HeadTurn": [(0, -5), (45, 10), (86, 0), (175, 0), (225, -11)]}
        def delayed(keys):
            return [(f + wait if f else 0, value) for f, value in keys]

        channels = {k: delayed(v) for k, v in channels.items()}
        props = [("Handle", grip, {"Position": channels["RightArm.Hand"], "Rotation": delayed(tilt)})]
    else:
        raise ValueError(role)

    for side, key, rest in ((-1, "LeftArm", l), (1, "RightArm", r)):
        if key not in pose:
            hand = channels.get(key + ".Hand", [(0, rest)])[0][1]
            pose[key] = arm(hand=hand, pole=(side*.45, -1, -.35), fingers=(-side*.18, -.12, 1),
                            palm=(0, -1, 0), grip=.14)
    name = "LiveSeat" + role
    # Targets vary with the furniture. Keep distinct clip paths for each seat height.
    if seat != CHAIR:
        name += "Window" if seat == STOOL else "Bench"
    figure = actor(s, anchor, name, who, skin, (0, 0, 0), stance="Seated", **pose)
    play(anchor, figure, "StoryCoffeeShop", name, end, channels, speed, beat, props)
    return anchor


BENDS = {"Steam": (70, 82), "Clap": (88, 88), "Strum": (70, 96)}


def person(s, parent, label, who, skin, pos, yaw, clip, speed=1.0, held=None):
    """Jules uses rigid attachments for the apron, jug and guitar."""
    seated = clip == "Strum"
    bl, br = BENDS[clip]
    rest = CLIPS[clip][1][0]
    root = s.entity(label, parent, pos, (0, yaw, 0), (1, 1, 1))

    def part(name, at, anchor, rot, path):
        e = s.entity(name, anchor, at, rot)
        e.add({"Type": "Model", "ModelPath": path})
        return e

    part("Legs", (0, 0, 0), root, (0, 0, 0), piece(who, "Legs", skin, 79 if seated else 0))
    spine = part("Torso", (0, HIP_SEAT if seated else HIP_STAND, 0), root, rest[1], piece(who, "Torso", skin))
    head = part("Head", (0, 0.5727, -0.0242), spine, rest[2], piece(who, "Head", skin))
    limbs = [spine, head]
    for i, (side, sx) in enumerate((("ArmL", -1), ("ArmR", 1))):
        bend = (bl, br)[i]
        arm = part(side, (sx * 0.191, 0.5141, -0.0484), spine, rest[3 + i], piece(who, side, skin, bend))
        limbs.append(arm)
        if held == "jug" and i == 1:
            a = math.radians(bend)
            palm = (0, -0.323 - 0.33 * math.cos(a), 0.33 * math.sin(a))
            hand = s.entity("In hand", arm, palm, (90 - bend, 0, 0))
            s.box("Milk jug", hand, (0, -0.04, 0.03), (0.08, 0.12, 0.08), (0.8, 0.8, 0.82), metallic=0.9, rough=0.25,
                  shape="Cylinder")
    root.add({"Type": "Sequence", "Clip": f"{VENUE}/Motion/{clip}.sequence", "PlayOnStart": True, "Loop": True,
              "Speed": speed, "Bindings": [{"Slot": j, "Target": p.guid} for j, p in zip(JOINTS, limbs)]})
    return root
