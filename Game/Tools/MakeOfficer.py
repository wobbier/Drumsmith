"""Build the highway patrol officer from the project's POLYGON Town variants.
Run from the repository root with blender -b -P Game/Tools/MakeOfficer.py.
Keep the custom palette and FBX outside the automatic Town crowd pool.
"""

import math
import os

import bmesh
import bpy
import numpy
from mathutils import Vector

PEOPLE = "Assets/Models/People"
OUT = PEOPLE + "/Patrol"
NAME = "BodyType1_Officer_01"
COLOURS = {
    "skin": "e39a69",
    "shadow": "be704e",
    "hair": "422728",
    "lens": "172339",
    "glint": "7595ab",
    "shirt": "53759b",
    "flap": "405e84",
    "navy": "233551",
    "trim": "344969",
    "black": "161b29",
    "leather": "292e3b",
    "brass": "efb84e",
    "light": "ffe49a",
    "steel": "bccad7",
    "red": "d44d43",
}
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=PEOPLE + "/BodyType1_Variants.blend")
armature = bpy.data.objects["BodyType1"]
armature.data.pose_position = "REST"
body = bpy.data.objects["SK_Character_Son_01"]
body.hide_set(False)
armature.hide_set(False)
bm = bmesh.new()
bm.from_mesh(body.data)
uv = bm.loops.layers.uv["map1"]
deform = bm.verts.layers.deform.verify()


def cell(face, layer):
    return tuple(int(sum(l[layer].uv[i] for l in face.loops) * 128 / len(face.loops)) for i in range(2))


def paint(face, colour):
    i = list(COLOURS).index(colour)
    for loop in face.loops:
        loop[uv].uv = ((i % 4 + 0.5) / 4, (i // 4 + 0.5) / 4)
    face.smooth = False


def weight(name):
    return {body.vertex_groups[name].index: 1.0}


def vertex(p, weights):
    v = bm.verts.new(Vector(p) * 0.001)
    for k, w in weights.items():
        v[deform][k] = w
    return v


def face(vs, colour, outward):
    f = bm.faces.new(vs)
    f.normal_update()
    if f.normal.dot(Vector(outward)) < 0:
        f.normal_flip()
    paint(f, colour)


# Keep the trousers and shoes with their original leg weights. Extend the
# waistband hidden by the source jacket up to the bottom of the duty belt.
hips = weight("spine")
chest = weight("spine.003")
head = weight("spine.006")
for f in list(bm.faces):
    if max(v.co.z for v in f.verts) > 0.92:
        bm.faces.remove(f)
    else:
        paint(f, "navy" if cell(f, uv) == (40, 15) else "black" if cell(f, uv) == (53, 0) else "leather")
for v in list(bm.verts):
    if not v.link_faces:
        bm.verts.remove(v)
rim = [e for e in bm.edges if e.is_boundary and min(v.co.z for v in e.verts) > 0.84]
top = {
    v: vertex((v.co.x * 1000, v.co.y * 1000, 990), hips)
    for v in sorted({v for e in rim for v in e.verts}, key=lambda v: v.index)
}
for e in rim:
    a, b = e.verts
    face([a, b, top[b], top[a]], "navy", (a.co.x, a.co.y, 0))

# Copy the shopkeeper's face, ears, neck and arms, remapping groups by name.
source = bpy.data.objects["SK_Character_ShopKeeper_01"]
src = bmesh.new()
src.from_mesh(source.data)
layer = src.loops.layers.uv["map1"]
skin = src.verts.layers.deform.active
copied = {}
for f in src.faces:
    key = cell(f, layer)
    if key not in {(2, 23), (3, 24), (2, 21), (3, 21), (2, 24), (14, 1), (1, 1)}:
        continue
    for v in f.verts:
        if v not in copied:
            weights = {body.vertex_groups[source.vertex_groups[k].name].index: w for k, w in v[skin].items()}
            copied[v] = vertex(v.co * 1000, weights)
    colour = {(1, 1): "black", (14, 1): "leather", (2, 21): "shadow", (2, 24): "shadow"}.get(key, "skin")
    paint(bm.faces.new([copied[v] for v in f.verts]), colour)
src.free()
for other in list(bpy.data.objects):
    if other.type == "MESH" and other != body:
        bpy.data.objects.remove(other, do_unlink=True)
body.name = body.data.name = "SK_Character_Officer_01"


# Cross sections in millimetres. Join successive rings with flat panels.
def loft(rows, colours, axis=(0, 0, 1)):
    rings = [[vertex(p, w) for p in points] for points, w in rows]
    face(rings[0], colours[0], -Vector(axis))
    face(rings[-1], colours[-1], axis)
    for a, b, colour in zip(rings, rings[1:], colours):
        centre = sum((v.co for v in a + b), Vector()) / (2 * len(a))
        for i in range(len(a)):
            quad = [a[i - 1], a[i], b[i], b[i - 1]]
            face(quad, colour, sum((v.co for v in quad), Vector()) / 4 - centre)


def oval(z, rx, ry, y=0, tilt=0, n=12):
    return [
        (rx * math.sin(t), y - ry * math.cos(t), z + tilt * math.cos(t)) for t in (math.tau * i / n for i in range(n))
    ]


def plate(points, y, depth, colour, w=chest):
    loft([([(x, yy, z) for x, z in points], w) for yy in (y, y - depth)], [colour], (0, -1, 0))


def block(x, y, z, width, depth, height, colour, w=chest):
    plate(
        [(x + i * width / 2, z + j * height / 2) for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))],
        y + depth / 2,
        depth,
        colour,
        w,
    )


def shield(x, y, z, r, w):
    for scale, colour in ((1, "brass"), (0.74, "navy"), (0.55, "light")):
        points = [(-1, 0.85), (0, 1.15), (1, 0.85), (0.8, -0.45), (0, -1.2), (-0.8, -0.45)]
        plate([(x + a * r * scale, z + b * r * scale) for a, b in points], y, 4, colour, w)
        y -= 4


def section(z, x, front, back):
    return [
        (i * x, front if j == -1 else back if j == 1 else j * (back - front) / 2 + (back + front) / 2, z)
        for i, j in ((-0.69, -1), (0.69, -1), (1, -0.49), (1, 0.49), (0.69, 1), (-0.69, 1), (-1, 0.49), (-1, -0.49))
    ]


waist = weight("spine.001")
ribs = weight("spine.002")
loft(
    [
        (section(951, 171, -119, 144), hips),
        (section(1050, 167, -119, 133), waist),
        (section(1150, 175, -123, 139), ribs),
        (section(1235, 192, -133, 149), chest),
        (section(1365, 201, -133, 147), chest),
        (section(1430, 186, -80, 113), chest),
        (section(1460, 90, -50, 92), chest),
    ],
    ["shirt"] * 6,
)
loft([(section(z, 185, -131, 156), hips) for z in (933, 1003)], ["black"])
block(0, -137, 968, 83, 17, 54, "brass", hips)
block(0, -148, 968, 63, 7, 36, "leather", hips)
block(0, -153, 968, 32, 5, 7, "brass", hips)
loft([(oval(1420, 111, 103, 22), chest), (oval(1487, 101, 96, 20), chest)], ["flap"])
for s in (-1, 1):
    block(66 * s, -132, 968, 20, 16, 77, "leather", hips)
    block(109 * s, -127, 970, 52, 50, 91, "leather", hips)
    block(109 * s, -154, 994, 54, 10, 34, "black", hips)
    block(109 * s, -162, 989, 10, 6, 10, "brass", hips)
    block(182 * s, 32, 970, 61, 94, 109, "leather", hips)
    block(182 * s, 32, 1005, 67, 98, 43, "black", hips)
    arm = weight("upper_arm." + ("L" if s > 0 else "R"))
    rings = []
    for x, r, z, w in [(126, 78, 1367, chest), (205, 107, 1360, arm), (320, 84, 1354, arm), (342, 84, 1354, arm)]:
        rings.append(
            ([(s * x, 39 + r * math.sin(t), z + r * math.cos(t)) for t in (math.tau * i / 10 for i in range(10))], w)
        )
    loft(rings, ["shirt", "shirt", "navy"], (s, 0, 0))
    plate([(s * 90, 1450), (s * 195, 1419), (s * 195, 1442), (s * 90, 1470)], 60, 68, "navy")
    block(s * 109, 26, 1466, 15, 16, 9, "brass")
    # Wrap the patch over the outer side of the sleeve.
    for scale, h, colour in [(1, 0, "navy"), (0.86, 3, "brass"), (0.69, 6, "navy"), (0.4, 9, "light")]:
        patch = [(-1, 0.8), (0, 1.1), (1, 0.8), (0.85, -0.45), (0, -1.16), (-0.85, -0.45)]
        loft(
            [
                ([(s * (268 - b * 40 * scale), 39 + a * 36 * scale, 1453 + b * 10 * scale + d) for a, b in patch], arm)
                for d in (h - 12, h + 3)
            ],
            [colour],
        )
    x = s * 79
    block(x, -134, 1266, 101, 10, 102, "flap")
    block(x, -140, 1267, 16, 4, 96, "shirt")
    plate([(x - 53, 1320), (x + 53, 1320), (x + 53, 1298), (x, 1281), (x - 53, 1298)], -139, 6, "navy")
    block(x, -147, 1297, 11, 5, 11, "brass")
    plate([(s * 6, 1420), (s * 80, 1465), (s * 109, 1401), (s * 61, 1352)], -57, 79, "flap")
shield(78, -136, 1353, 29, chest)
block(-79, -136, 1341, 83, 10, 21, "brass")
block(-79, -142, 1341, 63, 4, 7, "black")
plate([(-26, 1409), (26, 1409), (16, 1368), (-16, 1368)], -82, 57, "black")
plate([(-14, 1370), (14, 1370), (28, 1222), (0, 1194), (-28, 1222)], -131, 10, "navy")
block(0, -144, 1274, 49, 5, 8, "brass")
for z in (1053, 1113, 1173):
    blend = min(1, (z - 1050) / 100)
    weights = {**{k: 1 - blend for k in waist}, **{k: blend for k in ribs}}
    block(0, -121 - (z - 1053) * 0.06, z, 12, 12, 12, "brass", weights)


# Close-cropped hair under the peaked service cap.
loft(
    [(oval(1640, 121, 85, 49), head), (oval(1695, 127, 113, 22), head), (oval(1747, 119, 125, 6), head)],
    ["hair", "hair"],
)
loft(
    [
        (oval(z, a, b, y, t), head)
        for z, a, b, y, t in [
            (1694, 137, 151, 5, 21),
            (1734, 141, 155, 5, 21),
            (1744, 142, 156, 5, 21),
            (1800, 167, 184, 0, 31),
            (1813, 165, 184, 0, 31),
            (1830, 133, 149, 0, 26),
        ]
    ],
    ["black", "brass", "navy", "trim", "navy"],
)
bill = [(-132, -49), (-130, -144), (-94, -201), (-49, -220), (49, -220), (94, -201), (130, -144), (132, -49)]
loft([([(x, y, z + 0.14 * (y + 140)) for x, y in bill], head) for z in (1706, 1719)], ["black"])
block(0, -168, 1795, 44, 35, 41, "navy", head)
shield(0, -186, 1795, 32, head)
for s in (-1, 1):
    # Gold-rimmed aviators with a sliver of reflected sky.
    for r, y, c in [(1, -136, "brass"), (0.89, -141, "lens")]:
        outline = [(-45, 25), (34, 25), (48, 12), (42, -21), (17, -37), (-16, -31), (-44, -6)]
        plate([(s * (53 + x * r), 1663 + z * r) for x, z in outline], y, 6, c, head)
    plate([(s * 19, 1680), (s * 83, 1680), (s * 90, 1674), (s * 26, 1667)], -148, 2, "glint", head)
    block(s * 103, -69, 1672, 8, 148, 9, "brass", head)
    plate(
        [(0, 1602), (s * 37, 1596), (s * 61, 1577), (s * 66, 1544), (s * 38, 1568), (0, 1577)], -117, 24, "hair", head
    )
block(0, -141, 1672, 25, 8, 8, "brass", head)

# One flat colour per UV swatch, shared by Blender and the game.
pixels = numpy.ones((4, 4, 4), dtype=numpy.float32)
for i, value in enumerate(COLOURS.values()):
    pixels[i // 4, i % 4, :3] = numpy.array(list(bytes.fromhex(value))) / 255
atlas = bpy.data.images.new(NAME, width=256, height=256, alpha=False)
atlas.pixels.foreach_set(pixels.repeat(64, 0).repeat(64, 1).ravel())
atlas.filepath_raw = os.path.abspath(os.path.join(OUT, NAME + ".png"))
atlas.file_format = "PNG"
atlas.save()
bm.normal_update()
unweighted = sum(1 for v in bm.verts if not v[deform].items())
if unweighted:
    raise SystemExit(f"MakeOfficer: {unweighted} vertices follow no bone")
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

# A material to look at him with in Blender (the game sets its own: Performer::Bind).
material = bpy.data.materials.new("Officer_01")
material.use_nodes = True
nodes = material.node_tree.nodes
shader = nodes["Principled BSDF"]
texture = nodes.new("ShaderNodeTexImage")
texture.image = bpy.data.images.load(os.path.abspath(os.path.join(OUT, NAME + ".png")))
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
bpy.ops.export_scene.fbx(
    filepath=os.path.join(OUT, NAME + ".fbx"),
    use_selection=True,
    path_mode="RELATIVE",
    object_types={"ARMATURE", "MESH"},
    apply_scale_options="FBX_SCALE_UNITS",
    use_armature_deform_only=True,
    add_leaf_bones=False,
    mesh_smooth_type="FACE",
    bake_anim=False,
    bake_space_transform=True,
)
armature.data.pose_position = "POSE"
texture.image.filepath = "//" + NAME + ".png"
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(os.path.join(OUT, NAME + ".blend")), relative_remap=False)
print("OFFICER", len(mesh.vertices), "vertices,", triangles, "triangles")
