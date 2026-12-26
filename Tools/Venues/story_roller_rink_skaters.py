"""Skinned rink cast. Sequences drive the lap pivot and the skeleton independently."""
import json
import math
import os
from story_afterlife_people import actor, arm, leg, ftrack

from story_roller_rink_meshes import LOCAL, MODELS, VENUE, Mesh, save

CROWD = "Assets/Models/People/Crowd"
MOTION = os.path.join(VENUE, "Motion")
MOTION_LOCAL = "Assets/Venues/StoryRollerRink/Motion/"
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FPS = 30
SKATE_LIFT = 0.075


def quat(rot):
    """Euler degrees (x, y, z) to (x, y, z, w), as the Backyard's clips do."""
    x, y, z = [math.radians(a) / 2 for a in rot]
    a, b = math.sin(x), math.cos(x)
    c, d = math.sin(y), math.cos(y)
    e, f = math.sin(z), math.cos(z)
    return [round(v, 6) for v in (a * d * f - b * c * e, b * c * f + a * d * e, b * d * e - a * c * f, b * d * f + a * c * e)]


def _key(frame, value, interp="Linear"):
    return {"Frame": int(frame), "Value": [round(v, 5) for v in value], "Interpolation": interp}


def write_clip(name, frames, tracks):
    os.makedirs(MOTION, exist_ok=True)
    clip = {"Version": 1, "Name": name, "FrameRate": FPS, "DurationFrames": int(frames), "Tracks": tracks}
    save(os.path.join(MOTION, name + ".sequence"), json.dumps(clip, indent=1) + "\n")
    return MOTION_LOCAL + name + ".sequence"


# ---- clothes ------------------------------------------------------------------------------------
def _uv_points(path):
    pts = {}
    vts = []
    for line in open(path):
        if line.startswith("vt "):
            vts.append(tuple(float(v) for v in line.split()[1:3]))
        elif line.startswith("f "):
            for corner in line.split()[1:]:
                t = vts[int(corner.split("/")[1]) - 1]
                pts[t] = pts.get(t, 0) + 1
    return pts


def dress(label, person, atlas, jacket=None):
    """For a silver jacket repaint only the cloth swatches in the full-body atlas."""
    texture = "Assets/Models/Venue/" + atlas + ".png"
    if jacket:
        folder = os.path.join(MODELS, "Cast", label)
        os.makedirs(folder, exist_ok=True)
        src = os.path.join(ROOT, CROWD, person)
        from story_roller_rink_textures import MAGICK, magick
        skin = _uv_points(os.path.join(src, "Head.obj"))
        legs = _uv_points(os.path.join(src, "Legs.obj"))
        cloth = {}
        for part in ("Torso", "ArmL", "ArmR"):
            for t, n in _uv_points(os.path.join(src, part + ".obj")).items():
                if t not in skin and t not in legs:
                    cloth[t] = cloth.get(t, 0) + n
        texture = LOCAL + "Cast/" + label + "/Jacket.png"
        if MAGICK:
            draws = []
            for (u, v), _ in sorted(cloth.items()):
                x, y = u * 2048, (1 - v) * 2048
                draws += ["-draw", f"circle {x:.1f},{y:.1f} {x + 9:.1f},{y:.1f}"]
            tex = os.path.join(folder, "Jacket.png")
            magick(os.path.join(ROOT, "Assets/Models/Venue", atlas + ".png"), "-fill", jacket, *draws,
                   "-strip", "-define", "png:exclude-chunks=date,time", tex)
    return "Assets/Models/People/BodyType1_" + person + ".fbx", texture


# ---- skates -------------------------------------------------------------------------------------
def skates(name, boot, plate="steel", wheel="cream", stripe=None):
    m = Mesh(name, "A pair of quad roller skates around a figure's shoes (pivot at the floor, 0.075 m under the soles).")
    for side in (-1, 1):
        x = side * 0.118
        m.box((x, SKATE_LIFT + 0.075, 0.0), (0.12, 0.15, 0.27), boot)
        m.box((x, SKATE_LIFT + 0.165, -0.04), (0.125, 0.06, 0.14), stripe or boot)
        m.box((x, SKATE_LIFT - 0.008, 0.0), (0.085, 0.022, 0.25), plate)
        for z in (-0.085, 0.085):
            for dx in (-0.05, 0.05):
                m.tube((x + dx - 0.016, 0.03, z), (x + dx + 0.016, 0.03, z), 0.03, 0.03, wheel, sides=8)
        m.box((x, 0.03, 0.15), (0.05, 0.05, 0.04), "rubber")
    return m.write()


# ---- figures ------------------------------------------------------------------------------------
def figure(s, parent, label, pieces, pos=(0, 0, 0), yaw=0.0, skate=None, arms=(0, 0), arm_roll=(0, 0),
           lean=0.0, lifted=True):
    root = s.entity(label, parent, pos, (0, yaw, 0))
    lift = SKATE_LIFT if skate and lifted else 0
    if skate:
        s.prop("Skates", root, skate, (0, 0, 0))
    # Plant the soles on the wheel plates. Flex the knees instead of lifting the wheels.
    body = actor(s, root, "Skater" if skate else "Attendant", None, None, (0, lift, 0), look=pieces,
                 LeftLeg=leg(foot=(-.118, 0, 0)), RightLeg=leg(foot=(.118, 0, 0)),
                 LeftArm=arm(-arms[0], 10 + arm_roll[0], 21), RightArm=arm(-arms[1], 10 + arm_roll[1], 18),
                 Bow=lean, Nod=-lean * .5)
    if label != "Lap":
        body.add({"Type": "VenueBeat", "Nod": 6, "Offset": [0, 0, 0], "Phase": round(abs(yaw / 360), 3)})
    return root, body


def pose_tracks(keys):
    return [ftrack(prop, [(f, values[i]) for f, *values in keys], "SmoothStep")
            for i, prop in enumerate(("Bow", "Side", "Crouch", "LeftArm.Raise", "RightArm.Raise", "Nod"))]


def lap_clip(name, a, b, seconds, phase=0.0, lateral=0.0, strides=12, sway=6.0, swing=24.0, lean=10.0,
             arms_up=False, keys=96):
    """A looping lap of the ellipse (a along x, b along z) counter-clockwise seen from above, the
    figure facing along the lane. Lap travels along the curve while Body drives the pose."""
    frames = round(seconds * FPS)
    pos, rot, poses = [], [], []
    prev = None
    for k in range(keys + 1):
        u = k / keys
        t = 2 * math.pi * (phase - u)        # decreasing angle: counter-clockwise from above (x right, z up the page)
        x, z = a * math.cos(t), b * math.sin(t)
        tx, tz = a * math.sin(t), -b * math.cos(t)   # d/du direction
        nx, nz = b * math.cos(t), a * math.sin(t)
        nl = math.hypot(nx, nz)
        x += lateral * nx / nl
        z += lateral * nz / nl
        yaw = math.degrees(math.atan2(tx, tz))
        q = quat((0, yaw, 0))
        if prev is not None and sum(p * c for p, c in zip(prev, q)) < 0:
            q = [-c for c in q]
        prev = q
        f = round(u * frames)
        pos.append(_key(f, (x, 0, z, 0)))
        rot.append(_key(f, q))
    stride_keys = strides * 4
    for k in range(stride_keys + 1):
        u = k / stride_keys
        ph = 2 * math.pi * strides * u
        f = round(u * frames)
        swing_at = (8 if arms_up else swing) * math.sin(ph)
        reach = 154 if arms_up else 10
        poses.append((f, lean, sway * math.sin(ph), .035 + .065 * math.sin(ph)**2,
                      reach + swing_at, reach - swing_at, -lean * .65 + 3 * math.cos(ph)))
    tracks = [
        {"Binding": "Lap", "Component": "Transform", "Property": "Position", "Keys": pos},
        {"Binding": "Lap", "Component": "Transform", "Property": "Rotation", "Keys": rot},
    ] + pose_tracks(poses)
    return write_clip(name, frames, tracks)


def lapping(s, parent, label, pieces, skate, clip, speed=1.0, light=None, pool=None):
    """A figure on a lap clip. light: (colour, intensity, range) for a plain point riding above it."""
    holder = s.entity(label, parent)
    root, body = figure(s, holder, "Lap", pieces, skate=skate)
    if light:
        s.light("Follow glow", root, (0, 3.2, 0), "Point", light[0], light[1], light[2])
    if pool:
        s.prop("Pool that follows", root, pool, (0, -0.02, 0))
    holder.add({"Type": "Sequence", "Clip": clip, "PlayOnStart": True, "Loop": True, "Speed": speed,
                "Bindings": [{"Slot": "Lap", "Target": root.guid}, {"Slot": "Body", "Target": body.guid}]})
    return root


def wobble_clip(name, seconds=2.6, arms_up=False, bounce=0.0):
    frames = round(seconds * FPS)
    poses = []
    for k in range(17):
        wave = math.sin(math.pi * k / 8)
        reach = 150 if arms_up else 62
        lean = -4 if arms_up else 14
        poses.append((round(k * frames / 16), lean + 4 * wave, 7 * wave, .02 + bounce * wave**2,
                      reach - 12 * wave, reach + 12 * wave, -lean + 6 * wave))
    return write_clip(name, frames, pose_tracks(poses))


def standing(s, parent, label, pieces, skate, clip, pos, yaw, speed=1.0):
    root, body = figure(s, parent, label, pieces, pos, yaw, skate)
    root.add({"Type": "Sequence", "Clip": clip, "PlayOnStart": True, "Loop": True, "Speed": speed,
              "Bindings": [{"Slot": "Body", "Target": body.guid}]})
    return root


def spin_clip(name, seconds, axis_tilt=0.0):
    """A full turn about y, looping (the mirror ball, its spangles and its spots)."""
    frames = round(seconds * FPS)
    keys = []
    prev = None
    for k in range(25):
        q = quat((axis_tilt, -360 * k / 24, 0))
        if prev is not None and sum(p * c for p, c in zip(prev, q)) < 0:
            q = [-c for c in q]
        prev = q
        keys.append(_key(round(k / 24 * frames), q))
    return write_clip(name, frames, [{"Binding": "Spin", "Component": "Transform", "Property": "Rotation", "Keys": keys}])
