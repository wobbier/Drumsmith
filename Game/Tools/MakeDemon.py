"""Builds the demon: a goth succubus made from the Town character Mother_02, on the same Rigify
skeleton as the rest of Assets/Models/People, so a Performer poses her like any of them (a
VenueFigure names her model and palette; Docs/Venue-and-Band.md -> The cast).

She is modelled the way the Synty characters are: flat faces, every colour a swatch of a small
palette texture, the details as geometry rather than paint. From the source figure she keeps the
body, the long hair with its fringe and the skeleton's weights; the script reshapes her (waist,
hips, bust, a shorter hem, pointed ears, fuller lips), cuts the striped dress into a bustier and a
low skirt, and adds horns, bat wings, a spaded tail, a studded choker, arm warmers, a belt and
over-the-knee boots. What it adds follows the nearest bone (horns the head, wings the chest, the
tail the hips), so nothing needs a bone the others don't have.

Writes, under Assets/Models/People/Demons (a folder of its own: Game/Tools/MakeCrowdPieces.py
casts every rigged FBX directly in People as a band and crowd character in Town clothes, and her
UVs index her own palette, not the Town atlases):

    BodyType1_Demon_01.fbx          the rigged character, exported as the others were
    BodyType1_Demon_01_A/B/C.png    her palette: pale goth, crimson skin, ash blue
    BodyType1_Demon_01.blend        the scene it was exported from, to look at or rework

Run from the repository root with Blender (it reads the Town figures and their skeleton from
Assets/Models/People/BodyType1_Variants.blend, the scene the other characters were exported from):

    blender -b --python Game/Tools/MakeDemon.py
"""
import math
import os
import struct
import sys
import zlib

import bmesh
import bpy
import numpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Tools"))
import content_paths  # noqa: E402

PEOPLE = "Assets/Models/People"
SOURCE = PEOPLE + "/BodyType1_Variants.blend"
SOURCE_BODY = "SK_Character_Mother_02"
OUT = content_paths.physical(PEOPLE + "/Demons")
NAME = "BodyType1_Demon_01"
MESH_NAME = "SK_Character_Demon_01"

# The palette: a grid of flat swatches, one per part. A face's UVs all sit on its swatch's centre.
GRID = 8
CELL = 32
PARTS = ("skin", "lips", "eye", "liner", "brow", "hair", "horn", "horn_tip", "top", "skirt", "trim", "belt",
         "metal", "boot", "sole", "glove", "nail", "membrane", "wing_bone", "choker", "spade")
PALETTES = {
    # Pale: the goth, deathly pale with wine accents.
    "A": {
        "skin": (206, 194, 218), "lips": (88, 14, 40), "eye": (232, 40, 60), "liner": (44, 30, 56), "brow": (26, 22, 32),
        "hair": (30, 26, 40), "horn": (38, 32, 42), "horn_tip": (158, 24, 54),
        "top": (36, 31, 46), "skirt": (30, 28, 36), "trim": (158, 24, 54), "belt": (54, 48, 62), "metal": (182, 186, 198),
        "boot": (29, 27, 33), "sole": (62, 58, 68), "glove": (36, 31, 46), "nail": (22, 18, 26),
        "membrane": (104, 18, 42), "wing_bone": (38, 32, 42), "choker": (26, 24, 30), "spade": (158, 24, 54),
    },
    # Crimson: the demon of the posters.
    "B": {
        "skin": (190, 54, 58), "lips": (66, 12, 26), "eye": (255, 212, 70), "liner": (40, 10, 22), "brow": (26, 22, 32),
        "hair": (30, 26, 40), "horn": (38, 32, 42), "horn_tip": (222, 208, 186),
        "top": (36, 31, 46), "skirt": (30, 28, 36), "trim": (128, 66, 196), "belt": (54, 48, 62), "metal": (182, 186, 198),
        "boot": (29, 27, 33), "sole": (62, 58, 68), "glove": (36, 31, 46), "nail": (22, 18, 26),
        "membrane": (92, 20, 38), "wing_bone": (38, 32, 42), "choker": (26, 24, 30), "spade": (132, 30, 40),
    },
    # Ash: blue-grey skin, cold light, magenta accents.
    "C": {
        "skin": (122, 140, 182), "lips": (48, 22, 70), "eye": (255, 120, 220), "liner": (30, 26, 52), "brow": (26, 22, 32),
        "hair": (236, 232, 244), "horn": (38, 32, 42), "horn_tip": (214, 60, 170),
        "top": (36, 31, 46), "skirt": (30, 28, 36), "trim": (214, 60, 170), "belt": (54, 48, 62), "metal": (182, 186, 198),
        "boot": (29, 27, 33), "sole": (62, 58, 68), "glove": (36, 31, 46), "nail": (22, 18, 26),
        "membrane": (62, 44, 110), "wing_bone": (38, 32, 42), "choker": (26, 24, 30), "spade": (70, 84, 128),
    },
}

# Where the outfit's edges are, metres (the figure is 1.81 tall, T-posed, facing -y, +x her left).
HEM = 0.70              # how much of the skirt below the hips is kept
BUST = 0.05             # how far the bust comes forward of the source's
HIPS = 0.12             # how much wider the hips are than the source's (and deeper, behind)
BOOT_TOP = 0.535
GLOVE_TOP = 0.46        # along the arm, from the centre line
WRIST = 0.765
WING_SCALE = 0.8


def write_png(path, pixels):
    """An 8-bit RGB PNG of pixels (rows from the top)."""
    height, width, _ = pixels.shape
    raw = numpy.zeros((height, width * 3 + 1), dtype=numpy.uint8)
    raw[:, 1:] = pixels.reshape(height, width * 3)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        out.write(chunk(b"sRGB", b"\x00"))
        out.write(chunk(b"IDAT", zlib.compress(raw.tobytes(), 9)))
        out.write(chunk(b"IEND", b""))


def write_palettes():
    for letter, colours in PALETTES.items():
        pixels = numpy.zeros((GRID * CELL, GRID * CELL, 3), dtype=numpy.uint8)
        pixels[:, :] = colours["skin"]      # unused cells: so a mip never bleeds in something loud
        for index, part in enumerate(PARTS):
            column, row = index % GRID, index // GRID
            pixels[row * CELL:(row + 1) * CELL, column * CELL:(column + 1) * CELL] = colours[part]
        write_png(os.path.join(OUT, "%s_%s.png" % (NAME, letter)), pixels)


def swatch(part):
    index = PARTS.index(part)
    return Vector(((index % GRID + 0.5) / GRID, 1.0 - (index // GRID + 0.5) / GRID))


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3.0 - 2.0 * t)


def bump(x, centre, width):
    t = (x - centre) / width
    return math.exp(-t * t)


# ---------------------------------------------------------------------------------------------
# The source figure.

os.makedirs(OUT, exist_ok=True)
write_palettes()
bpy.ops.wm.open_mainfile(filepath=SOURCE)
armature = bpy.data.objects["BodyType1"]
body = bpy.data.objects[SOURCE_BODY]
for other in [o for o in bpy.data.objects if o.type == "MESH" and o is not body]:
    bpy.data.objects.remove(other, do_unlink=True)
for mesh in [m for m in bpy.data.meshes if m.users == 0]:
    bpy.data.meshes.remove(mesh)
body.name = MESH_NAME
body.data.name = MESH_NAME
body.hide_set(False)
armature.hide_set(False)
armature.data.pose_position = "REST"

bm = bmesh.new()
bm.from_mesh(body.data)
uv_layer = bm.loops.layers.uv["map1"]
deform = bm.verts.layers.deform.verify()
part_layer = bm.faces.layers.int.new("part")
island_layer = bm.faces.layers.int.new("island")
pick_layer = bm.faces.layers.int.new("pick")
MAIN, LEG_L, LEG_R, BROWS, EYES = range(5)


def bone(name):
    return armature.data.bones[name].head_local.copy()


def group(name):
    return body.vertex_groups[name].index


def rigid(name):
    return {group(name): 1.0}


def set_part(face, part):
    face[part_layer] = PARTS.index(part)


def is_part(face, *parts):
    return PARTS[face[part_layer]] in parts


def faces_of(*islands):
    return [f for f in bm.faces if f[island_layer] in islands]


# What each face was, from the Town atlas cell (16 px of 2048) its UVs sit in.
def town_cell(face):
    u = sum(loop[uv_layer].uv.x for loop in face.loops) / len(face.loops)
    v = sum(loop[uv_layer].uv.y for loop in face.loops) / len(face.loops)
    return int(u * 2048) // 16, int(v * 2048) // 16


dress_row = {}
bm.faces.ensure_lookup_table()
for face in bm.faces:
    cell = town_cell(face)
    if cell[0] == 34:
        dress_row[face.index] = cell[1]
        set_part(face, "top")
    elif cell == (47, 15):
        set_part(face, "hair")
    elif cell == (47, 19):
        set_part(face, "boot")
    elif cell == (47, 17):
        set_part(face, "trim")
    elif cell == (2, 27):
        set_part(face, "lips")
    elif cell == (1, 0):
        set_part(face, "eye")
    elif cell == (63, 87):
        set_part(face, "brow")
    else:
        set_part(face, "skin")

# The islands: the body (with the head, hair, dress and arms), a leg each side, the brows, the eyes.
seen = set()
for start in bm.faces:
    if start in seen:
        continue
    island = [start]
    seen.add(start)
    for face in island:
        for edge in face.edges:
            for linked in edge.link_faces:
                if linked not in seen:
                    seen.add(linked)
                    island.append(linked)
    centre = sum((f.calc_center_median() for f in island), Vector()) / len(island)
    if len(island) > 400:
        kind = MAIN
    elif centre.z < 1.0:
        kind = LEG_L if centre.x > 0 else LEG_R
    elif any(is_part(f, "eye") for f in island):
        kind = EYES
    else:
        kind = BROWS
    for face in island:
        face[island_layer] = kind
        if kind == BROWS:
            set_part(face, "brow")


def verts_of(faces):
    return list({v for f in faces for v in f.verts})


def hair_only(vert):
    return all(is_part(f, "hair") for f in vert.link_faces)


# ---------------------------------------------------------------------------------------------
# Her shape: a narrower waist, fuller hips and bust, a shorter hem.

for vert in verts_of(faces_of(MAIN)):
    if hair_only(vert) or abs(vert.co.x) > 0.24:
        continue
    fall = smoothstep(0.24, 0.16, abs(vert.co.x))
    waist = bump(vert.co.z, 1.12, 0.075)
    hips = bump(vert.co.z, 0.89, 0.09 if vert.co.z > 0.89 else 0.15)     # carried down the skirt
    centre_y = 0.012
    wide = 1.0 - 0.12 * waist + HIPS * hips
    deep = 1.0 - 0.08 * waist + (HIPS * hips if vert.co.y > centre_y else 0.0)
    vert.co.x *= 1.0 + (wide - 1.0) * fall
    vert.co.y = centre_y + (vert.co.y - centre_y) * (1.0 + (deep - 1.0) * fall)
    if vert.co.y < -0.035 and 0.01 < abs(vert.co.x) < 0.19:
        full = BUST * bump(vert.co.z, 1.325, 0.058) * bump(abs(vert.co.x), 0.088, 0.065)
        vert.co.y -= full
        vert.co.x += math.copysign(full * 0.22, vert.co.x)
        vert.co.z -= full * 0.12
    if vert.co.z < 0.80:
        vert.co.z = 0.80 - (0.80 - vert.co.z) * HEM

# ---------------------------------------------------------------------------------------------
# The outfit, cut from the dress along its stripes: a bustier, a bare midriff, a low skirt.

for face in faces_of(MAIN):
    centre = face.calc_center_median()
    row = dress_row.get(face.index)
    if row is not None:
        set_part(face, "top" if row >= 14 else "skin" if row >= 10 else "skirt")
    elif is_part(face, "trim"):
        # The dress's piping stays piping at the neck, the bracelets become steel, and what
        # showed under the hem goes dark with the skirt.
        set_part(face, "metal" if abs(centre.x) > 0.6 else "trim" if centre.z > 1.2 else "skirt")


def bisect(faces, co, normal):
    geom = verts_of(faces) + list({e for f in faces for e in f.edges}) + list(faces)
    bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-5, plane_co=co, plane_no=normal)


# Boots to over the knee.
for leg in (LEG_L, LEG_R):
    bisect(faces_of(leg), Vector((0, 0, BOOT_TOP)), Vector((0, 0, 1)))
    for face in faces_of(leg):
        if face.calc_center_median().z < BOOT_TOP:
            set_part(face, "sole" if is_part(face, "boot") and face.calc_center_median().z < 0.022 else "boot")

# Arm warmers from above the elbow to the wrist; dark nails.
for side in (1, -1):
    arm = [f for f in faces_of(MAIN) if side * f.calc_center_median().x > 0.3]
    bisect(arm, Vector((side * GLOVE_TOP, 0, 0)), Vector((1, 0, 0)))
for face in faces_of(MAIN):
    x = abs(face.calc_center_median().x)
    if is_part(face, "skin"):
        if GLOVE_TOP < x < WRIST:
            set_part(face, "glove")
        elif all(abs(v.co.x) > 0.975 for v in face.verts):
            set_part(face, "nail")

# ---------------------------------------------------------------------------------------------
# Building blocks for what is added. Everything new is flat-shaded and takes its weights either
# from the skin it sits on or from one bone.

def snapshot(faces):
    """A lookup of the weights of the surface these faces make, by position."""
    verts = verts_of(faces)
    tree = KDTree(len(verts))
    for index, vert in enumerate(verts):
        tree.insert(vert.co, index)
    tree.balance()
    weights = [dict(vert[deform].items()) for vert in verts]
    return lambda co: weights[tree.find(co)[1]]


def bvh_of(faces):
    verts = verts_of(faces)
    index = {vert: i for i, vert in enumerate(verts)}
    return BVHTree.FromPolygons([vert.co.copy() for vert in verts], [[index[v] for v in face.verts] for face in faces])


def new_vert(co, weights):
    vert = bm.verts.new(co)
    for key, value in (weights(co) if callable(weights) else weights).items():
        vert[deform][key] = value
    return vert


def new_face(verts, part, outward=None, about=None):
    """A flat face; turned to face along outward, or away from the point about."""
    face = bm.faces.new(verts)
    face.smooth = False
    set_part(face, part)
    face.normal_update()
    if about is not None:
        outward = face.calc_center_median() - about
    if outward is not None and face.normal.dot(outward) < 0.0:
        face.normal_flip()
    for edge in face.edges:
        edge.smooth = False
    return face


def frame(axis):
    axis = axis.normalized()
    side = axis.cross(Vector((0, 0, 1)) if abs(axis.z) < 0.9 else Vector((0, 1, 0))).normalized()
    return axis, side, axis.cross(side)


def tube(path, radii, sides, parts, weights, squash=1.0, turn=0.0, closed=False):
    """A tapered tube along path; a radius of 0 ends it in a point. parts: one, or one a segment."""
    path = [Vector(p) for p in path]
    count = len(path)
    rings = []
    _, u, _ = frame(path[1] - path[0])
    for i, point in enumerate(path):
        tangent = (path[min(i + 1, count - 1)] - path[max(i - 1, 0)]).normalized()
        u = (u - tangent * u.dot(tangent)).normalized()
        v = tangent.cross(u)
        if radii[i] <= 1e-6:
            rings.append([new_vert(point, weights)])
        else:
            rings.append([new_vert(point + (u * math.cos(turn + 2 * math.pi * k / sides) + v * squash * math.sin(turn + 2 * math.pi * k / sides)) * radii[i], weights)
                          for k in range(sides)])
    for i in range(count - 1):
        part = parts if isinstance(parts, str) else parts[i]
        low, high = rings[i], rings[i + 1]
        about = (path[i] + path[i + 1]) / 2
        for k in range(sides):
            j = (k + 1) % sides
            if len(low) == 1 and len(high) == 1:
                continue
            if len(high) == 1:
                new_face([low[k], low[j], high[0]], part, about=about)
            elif len(low) == 1:
                new_face([low[0], high[j], high[k]], part, about=about)
            else:
                new_face([low[k], low[j], high[j], high[k]], part, about=about)
    if closed and len(rings[0]) > 1:
        new_face(rings[0], parts if isinstance(parts, str) else parts[0], outward=path[0] - path[1])
    return rings


def strap(faces, centre, axis, half, lift, part, reach=None):
    """A strap round a limb, the neck or the waist, made of the surface itself: faces is cut along
    two planes across axis, half either side of centre, and what lies between is copied and stood
    lift off the skin, its edges closed down to it. So it fits whatever is under it, facet for
    facet, and carries the same weights. reach keeps it to what is that near the axis. Returns
    the strap's outer faces."""
    axis = axis.normalized()
    for face in faces:
        face[pick_layer] = 1
    for sign in (-1, 1):
        bisect([f for f in bm.faces if f[pick_layer]], centre + axis * (sign * half), axis)
    strip = []
    for face in bm.faces:
        if not face[pick_layer]:
            continue
        face[pick_layer] = 0
        offset = face.calc_center_median() - centre
        along = offset.dot(axis)
        if abs(along) < half and (reach is None or (offset - axis * along).length < reach):
            face.normal_update()
            strip.append(face)
    if not strip:
        raise SystemExit("MakeDemon: a strap at %s found no surface" % (tuple(centre),))
    inside = set(strip)
    lifted = {}
    for vert in verts_of(strip):
        out = sum((f.normal for f in vert.link_faces if f in inside), Vector())
        out -= axis * out.dot(axis)
        radial = vert.co - centre
        radial -= axis * radial.dot(axis)
        if out.length < 1e-6 or out.dot(radial) < 0.0:
            out = radial
        lifted[vert] = new_vert(vert.co + out.normalized() * lift, dict(vert[deform].items()))
    outer = [new_face([lifted[v] for v in face.verts], part, outward=face.normal) for face in strip]
    for edge in {e for f in strip for e in f.edges}:
        if sum(1 for f in edge.link_faces if f in inside) == 1:
            a, b = edge.verts
            side = ((a.co + b.co) / 2 - centre).dot(axis)
            new_face([a, b, lifted[b], lifted[a]], part, outward=axis * (1.0 if side > 0.0 else -1.0))
    return outer


def studs(outer, centre, axis, count, radius, length, weights, keep=lambda out: True, turn=0.0):
    """Studs round a strap, standing on its outer faces."""
    axis, u, v = frame(axis)
    surface = bvh_of(outer)
    for k in range(count):
        angle = turn + 2 * math.pi * k / count
        out = u * math.cos(angle) + v * math.sin(angle)
        hit = surface.ray_cast(centre, out)[0]
        if hit is not None and keep(out):
            spike(hit, out, radius, length, "metal", weights, turn=math.pi / 4)


def spike(base, direction, radius, length, part, weights, sides=4, turn=0.0):
    """A stud: a small pyramid standing on base."""
    direction = Vector(direction).normalized()
    tube([base - direction * radius * 0.5, base, base + direction * length], [radius, radius, 0.0], sides, part, weights, turn=turn)


def box(centre, size, part, weights, facing=Vector((0, -1, 0))):
    """A plate: size is (across, up, deep), deep along facing."""
    out, side, up = frame(facing)
    corners = [new_vert(centre + side * (sx * size[0] / 2) + up * (sz * size[1] / 2) + out * (sy * size[2] / 2), weights)
               for sx in (-1, 1) for sz in (-1, 1) for sy in (-1, 1)]
    for quad in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)):
        new_face([corners[i] for i in quad], part, about=centre)


def on_line(a, b, axis, value):
    """The point of the line through a and b whose coordinate along axis is value."""
    t = (value - a[axis]) / (b[axis] - a[axis])
    return a + (b - a) * t


def trunk():
    return [f for f in faces_of(MAIN) if not is_part(f, "hair") and abs(f.calc_center_median().x) < 0.3]


def skin():
    return [f for f in faces_of(MAIN) if is_part(f, "skin", "lips")]


# ---------------------------------------------------------------------------------------------
# The outfit's edges and hardware.

# The belt, with its buckle.
belt_centre = Vector((0, 0.012, 0.992))
belt = strap(trunk(), belt_centre, Vector((0, 0, 1)), 0.024, 0.01, "belt")
trunk_weights = snapshot(trunk())
front = bvh_of(belt).ray_cast(belt_centre, Vector((0, -1, 0)))[0]
box(front + Vector((0, -0.004, 0)), (0.062, 0.052, 0.014), "metal", trunk_weights)
box(front + Vector((0, -0.012, 0)), (0.034, 0.026, 0.006), "belt", trunk_weights)

# The choker: a collar with a ring of studs and a drop at the throat.
neck = Vector((0, 0.018, 1.503))
collar = strap(skin(), neck, Vector((0, 0, 1)), 0.016, 0.007, "choker", reach=0.1)
skin_weights = snapshot(skin())
studs(collar, neck, Vector((0, 0, 1)), 8, 0.008, 0.02, skin_weights, keep=lambda out: out.y < 0.5, turn=math.pi / 8)
throat = bvh_of(collar).ray_cast(neck + Vector((0, 0, -0.012)), Vector((0, -1, 0)))[0]
tube([throat + Vector((0, 0.002, 0.0)), throat + Vector((0, -0.004, -0.018)), throat + Vector((0, 0.0, -0.042))],
     [0.006, 0.013, 0.0], 4, "metal", skin_weights, squash=0.5, turn=math.pi / 4)

# The boots' cuffs and straps.
for leg, side in ((LEG_L, 1), (LEG_R, -1)):
    thigh, shin, foot = bone("thigh.L" if side > 0 else "thigh.R"), bone("shin.L" if side > 0 else "shin.R"), bone("foot.L" if side > 0 else "foot.R")
    strap(faces_of(leg), on_line(thigh, shin, 2, BOOT_TOP - 0.02), Vector((0, 0, 1)), 0.02, 0.011, "boot")
    for height in (0.36, 0.2):
        centre = on_line(shin, foot, 2, height)
        buckled = strap([f for f in faces_of(leg) if is_part(f, "boot")], centre, Vector((0, 0, 1)), 0.013, 0.007, "belt")
        outward = Vector((side, -0.35, 0)).normalized()
        outer = bvh_of(buckled).ray_cast(centre, outward)[0]
        box(outer + outward * 0.003, (0.03, 0.034, 0.01), "metal", snapshot(faces_of(leg)), facing=outward)

# The arm warmers' cuffs, and a studded band on her left arm.
for side in (1, -1):
    def arm():
        return [f for f in faces_of(MAIN) if side * f.calc_center_median().x > 0.25 and is_part(f, "skin", "glove")]

    upper, fore = (bone(name + (".L" if side > 0 else ".R")) for name in ("upper_arm", "forearm"))
    strap(arm(), on_line(upper, fore, 0, side * (GLOVE_TOP + 0.018)), Vector((side, 0, 0)), 0.018, 0.008, "glove")
    if side > 0:
        centre = on_line(upper, fore, 0, 0.335)
        ring = strap(arm(), centre, Vector((1, 0, 0)), 0.02, 0.008, "belt")
        studs(ring, centre, Vector((1, 0, 0)), 6, 0.009, 0.022, snapshot(arm()), turn=math.pi / 6)

# ---------------------------------------------------------------------------------------------
# The face: smoky eyes with a flick, burning irises, fuller dark lips, pointed ears.

head = rigid("spine.006")
face_surface = bvh_of(skin())
for face in faces_of(EYES):
    for vert in face.verts:
        vert.tag = True
for vert in bm.verts:
    if vert.tag:
        vert.co.y -= 0.004
        vert.tag = False
for side in (1, -1):
    outline = [(0.021, 1.645), (0.060, 1.644), (0.089, 1.676), (0.067, 1.6745), (0.024, 1.6725)]
    plate = []
    for x, z in outline:
        hit = face_surface.ray_cast(Vector((side * x, -0.4, z)), Vector((0, 1, 0)))[0]
        plate.append(new_vert(hit + Vector((0, -0.0025, 0)), head))
    new_face(plate, "liner", outward=Vector((0, -1, 0)))

# The mouth is a flat hexagon on the source; each of its points (|x|, z) moves to make lips of it:
# a bow on top, the corners out and up, a full lower lip.
LIPS = {(0.0, 1.596): (0.0, 1.5935), (0.016, 1.593): (0.012, 1.598), (0.018, 1.586): (0.018, 1.587),
        (0.025, 1.586): (0.031, 1.589), (0.024, 1.579): (0.018, 1.5745), (0.0, 1.576): (0.0, 1.5705)}
for vert in verts_of([f for f in bm.faces if is_part(f, "lips")]):
    was = min(LIPS, key=lambda k: (k[0] - abs(vert.co.x)) ** 2 + (k[1] - vert.co.z) ** 2)
    if abs(was[0] - abs(vert.co.x)) > 0.002 or abs(was[1] - vert.co.z) > 0.002:
        raise SystemExit("MakeDemon: the mouth isn't where it was")
    vert.co.x = math.copysign(LIPS[was][0], vert.co.x)
    vert.co.z = LIPS[was][1]
    vert.co.y -= 0.003

for side in (1, -1):
    ear = [v for v in verts_of(skin()) if side * v.co.x > 0.126 and 1.58 < v.co.z < 1.70 and 0.0 < v.co.y < 0.08]
    ear.sort(key=lambda v: v.co.z)
    if len(ear) < 2:
        raise SystemExit("MakeDemon: the ears aren't where they were")
    ear[-1].co = Vector((side * 0.158, 0.07, 1.735))       # the tip, up and back through the hair
    ear[-2].co += Vector((side * 0.006, 0.01, 0.012))

# ---------------------------------------------------------------------------------------------
# Horns, tail, wings.

for side in (1, -1):
    path = [(side * 0.058, -0.035, 1.735), (side * 0.092, -0.048, 1.815), (side * 0.135, -0.04, 1.885), (side * 0.162, -0.008, 1.955),
            (side * 0.158, 0.03, 2.015), (side * 0.128, 0.052, 2.06)]
    tube(path, [0.04, 0.038, 0.032, 0.024, 0.014, 0.0], 5, ["horn", "horn", "horn", "horn_tip", "horn_tip"], head)

hips = rigid("spine")
tail = [(0, 0.085, 0.93), (0, 0.2, 0.86), (0.02, 0.33, 0.7), (0.07, 0.43, 0.56), (0.16, 0.49, 0.5), (0.25, 0.5, 0.56), (0.3, 0.47, 0.68), (0.31, 0.43, 0.8)]
tube(tail, [0.036, 0.034, 0.03, 0.026, 0.022, 0.018, 0.015, 0.012], 5, "skin", hips)
# The spade on its end: a flat arrowhead.
end, along = Vector(tail[-1]), (Vector(tail[-1]) - Vector(tail[-2])).normalized()
_, across, flat = frame(along)
tip = end + along * 0.17
barbs = [end + along * 0.035 + across * (s * 0.075) for s in (1, -1)]
neck_of_spade = end - along * 0.01
for s in (1, -1):
    ridge = new_vert(end + along * 0.055 + flat * (s * 0.02), hips)
    ring = [new_vert(p, hips) for p in (tip, barbs[0], neck_of_spade, barbs[1])]
    for k in range(4):
        new_face([ring[k], ring[(k + 1) % 4], ridge], "spade", outward=flat * s)

chest = rigid("spine.003")
for side in (1, -1):
    def at(x, y, z, root=Vector((0.055, 0.07, 1.345))):
        p = root + (Vector((x, y, z)) - root) * WING_SCALE
        return Vector((side * p.x, p.y, p.z))

    root, joint, claw = at(0.055, 0.07, 1.345), at(0.31, 0.275, 1.76), at(0.3, 0.25, 1.9)
    tips = [at(0.8, 0.4, 1.93), at(0.86, 0.42, 1.5), at(0.6, 0.36, 1.12)]
    inner = at(0.1, 0.125, 1.1)
    between = lambda a, b, pull: (a + b) / 2 + (joint - (a + b) / 2) * pull
    edge = [tips[0], between(tips[0], tips[1], 0.24), tips[1], between(tips[1], tips[2], 0.24), tips[2], between(tips[2], inner, 0.3), inner]
    back = Vector((0.0, 1.0, 0.0))
    # The membrane, a skin each side so it shows from both.
    for face_side in (1, -1):
        offset = back * (0.003 * face_side)
        hub = new_vert(joint + offset, chest)
        rim = [new_vert(p + offset, chest) for p in edge]
        base = new_vert(root + offset, chest)
        for k in range(len(rim) - 1):
            new_face([hub, rim[k], rim[k + 1]], "membrane", outward=back * face_side)
        new_face([base, hub, rim[-1]], "membrane", outward=back * face_side)
    # Its bones: the arm, three fingers and the claw at the wrist.
    tube([root, joint], [0.026, 0.02], 4, "wing_bone", chest)
    for finger in tips:
        tube([joint, (joint + finger) / 2, finger], [0.016, 0.011, 0.0], 4, "wing_bone", chest)
    tube([joint - (claw - joint) * 0.15, joint, claw], [0.018, 0.018, 0.0], 4, "horn", chest)

# ---------------------------------------------------------------------------------------------
# Paint: every face's UVs onto its swatch.

for face in bm.faces:
    at_swatch = swatch(PARTS[face[part_layer]])
    for loop in face.loops:
        loop[uv_layer].uv = at_swatch

bm.normal_update()
unweighted = sum(1 for v in bm.verts if not v[deform].items())
if unweighted:
    raise SystemExit("MakeDemon: %d vertices follow no bone" % unweighted)
triangles = sum(len(f.verts) - 2 for f in bm.faces)
bm.to_mesh(body.data)
bm.free()

mesh = body.data
for layer in [l for l in mesh.uv_layers if l.name != "map1"]:
    mesh.uv_layers.remove(layer)
# The source's custom normals don't fit the reshaped body: the sharp edges alone give the facets.
if "custom_normal" in mesh.attributes:
    mesh.attributes.remove(mesh.attributes["custom_normal"])
mesh.update()

# A material to look at her with in Blender (the game sets its own: Performer::Bind).
material = bpy.data.materials.new("Demon_01")
material.use_nodes = True
nodes = material.node_tree.nodes
shader = nodes["Principled BSDF"]
texture = nodes.new("ShaderNodeTexImage")
texture.image = bpy.data.images.load(os.path.abspath(os.path.join(OUT, NAME + "_A.png")))
texture.interpolation = "Closest"
material.node_tree.links.new(texture.outputs["Color"], shader.inputs["Base Color"])
shader.inputs["Roughness"].default_value = 0.9
mesh.materials.clear()
mesh.materials.append(material)

# Exported as the other characters were (Blender's FBX, deform bones only, the space baked into
# the mesh: the engine's cook repairs the skin of exactly this layout).
bpy.ops.object.select_all(action="DESELECT")
for selected in (armature, body):
    selected.select_set(True)
bpy.context.view_layer.objects.active = armature
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, NAME + ".fbx"), use_selection=True, object_types={"ARMATURE", "MESH"},
                         apply_scale_options="FBX_SCALE_UNITS", use_armature_deform_only=True, add_leaf_bones=False,
                         mesh_smooth_type="FACE", bake_anim=False, bake_space_transform=True)
armature.data.pose_position = "POSE"
bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(os.path.join(OUT, NAME + ".blend")), relative_remap=True)
print("DEMON", len(mesh.vertices), "vertices,", triangles, "triangles")
