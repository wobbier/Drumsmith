"""Build the rigid fox frames. From the repository root run
    blender -b --python Game/Tools/MakeFursuitGlasses.py
Dimensions follow MakeFursuit.py in mm. The outlines use height above the eyes.
"""
from math import cos, pi, sin
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector


OUT = Path("Assets/Models/People/Fursuits")
EYES = 1712
FRONT = -200  # One flat plane across both eyes, just clear of the muzzle.


def sweep(sections, closed=False):
    """Join cross sections, capping the ends of bridges and arms."""
    rows = [[mesh.verts.new(p) for p in section] for section in sections]
    if closed:
        rows.append(rows[0])
    else:
        mesh.faces.new(rows[0])
        mesh.faces.new(rows[-1])
    for a, b in zip(rows, rows[1:]):
        for i in range(len(a)):
            mesh.faces.new((a[i-1], a[i], b[i], b[i-1]))


def rim(outer, inner):
    """Matching outside and inside contours. Chamfer the front of both edges."""
    assert len(outer) == len(inner)
    for side in (-1, 1):
        sections = []
        for (x, h), (u, v) in zip(outer, inner):
            def point(t, inset):
                a, b = x + (u-x)*t, h + (v-h)*t
                return (side*a, FRONT + inset, EYES + b)

            sections.append([point(0, 11), point(0, 2), point(.15, 0),
                             point(.85, 0), point(1, 2), point(1, 11)])
        sweep(sections, closed=True)


def front_bar(stations):
    # Stand 1 mm proud of the rims to avoid coplanar faces at the joints.
    sweep([[(x, FRONT+d, EYES+h) for h, d in
            ((lo, 10), (lo, 2), (lo+2, -1), (hi-2, -1), (hi, 2), (hi, 10))]
           for x, lo, hi in stations])


def bridge(half):
    # Each station gives the distance from the centre, bottom and top.
    front_bar([(-x, lo, hi) for x, lo, hi in half[:0:-1]] + half)


def temples(start, height):
    # Square endpieces. The arms run straight back from the hinges, then
    # turn into the fur behind each ear.
    for side in (-1, 1):
        front_bar([(side*start, height-12, height+12),
                   (side*179, height-10, height+10),
                   (side*200, height-10, height+10)])
        rows = []
        for x, y, dx, dy, h, half in [
                (194, FRONT+8, 5, 0, height, 9), (194, 4, 5, 0, height, 8),
                (185, 50, 5, -2, 12, 8), (152, 81, 3, -4, -9, 6)]:
            rows.append([(side*(x+dx*t), y-dy*t, EYES+h+z) for t, z in
                         ((-1, -half), (.7, -half), (1, 2-half), (1, half-2), (.7, half), (-1, half))])
        sweep(rows)


def flat():
    rim([(12, 57), (18, 62), (87, 62), (157, 62), (174, 60), (174, 40),
         (170, -40), (166, -54), (157, -60), (83, -60), (64, -57),
         (50, -48), (30, -19), (16, 13), (12, 33)],
        [(28, 42), (33, 46), (87, 46), (143, 46), (153, 41), (157, 32),
         (156, -36), (153, -44), (146, -48), (84, -48), (69, -45),
         (58, -37), (42, -12), (31, 16), (28, 32)])
    bridge([(0, 30, 62), (9, 28, 62), (16, 21, 62), (24, 6, 62)])
    temples(164, 45)


def round_frame():
    def circle(r):
        return [(89+r*cos(i*pi/14), 4+r*sin(i*pi/14)) for i in range(28)]
    rim(circle(70), circle(57))
    bridge([(0, 28, 42), (13, 26, 40), (24, 22, 36), (36, 14, 29)])
    temples(154, 4)


def browline():
    # A heavy brow and a narrow wire under each eye.
    rim([(17, 15), (22, 36), (36, 52), (60, 63), (90, 68), (121, 67),
         (147, 60), (161, 46), (172, 41), (172, 19), (161, 9), (155, -22),
         (149, -25), (136, -43), (117, -56), (95, -62), (73, -60),
         (53, -52), (37, -38), (26, -19), (21, -16)],
        [(30, 13), (35, 31), (45, 41), (64, 49), (90, 53), (116, 52),
         (132, 47), (139, 39), (143, 33), (145, 19), (145, 7), (141, -16),
         (145, -23), (133, -40), (115, -52), (95, -57), (74, -55),
         (55, -48), (40, -35), (30, -17), (32, -12)])
    bridge([(0, 10, 27), (12, 8, 26), (25, -1, 20)])
    temples(163, 30)


def aviator():
    rim([(14, 37), (20, 49), (43, 61), (78, 64), (119, 64),
         (140, 59), (157, 46), (168, 28), (172, 4), (169, -22),
         (160, -45), (146, -59), (127, -66), (105, -65), (80, -60),
         (55, -47), (34, -26), (20, 1), (15, 22)],
        [(28, 35), (33, 41), (49, 47), (78, 49), (115, 49),
         (134, 45), (147, 35), (155, 21), (158, 2), (155, -19),
         (148, -37), (138, -47), (124, -52), (107, -51), (86, -47),
         (64, -36), (46, -17), (34, 7), (29, 26)])
    bridge([(0, 35, 45), (10, 33, 43), (21, 24, 37)])
    bridge([(0, 59, 65), (29, 59, 65), (55, 57, 65)])
    temples(163, 18)


def rectangle():
    def box(left, right, top, bottom, r):
        return [(left+r, top), (94, top), (right-r, top), (right, top-r),
                (right, bottom+r), (right-r, bottom), (94, bottom), (left+r, bottom),
                (left, bottom+r), (left, top-r)]
    rim(box(29, 162, 45, -50, 4), box(40, 151, 34, -39, 2))
    bridge([(0, 28, 41), (15, 26, 41), (27, 20, 41), (34, 9, 41)])
    temples(156, 30)


def write(name, pivot):
    bmesh.ops.recalc_face_normals(mesh, faces=list(mesh.faces))
    bmesh.ops.triangulate(mesh, faces=list(mesh.faces))
    mesh.normal_update()
    mesh.verts.index_update()
    assert all(e.is_manifold for e in mesh.edges)
    assert all(f.calc_area() > .01 for f in mesh.faces)
    path = OUT / f"Glasses{name}.obj"
    with path.open("w", encoding="utf-8") as out:
        print("# Generated by Game/Tools/MakeFursuitGlasses.py", file=out)
        print("mtllib Glasses.mtl\nusemtl Frames\nvt 0 0", file=out)
        # Same axes as MakeCrowdPieces.py. The importer flips Z to face forward.
        for vert in mesh.verts:
            p = vert.co / 1000 - pivot
            print("v %.6f %.6f %.6f" % (-p.x, p.z, p.y), file=out)
        for i, face in enumerate(mesh.faces, 1):
            n = face.normal
            print("vn %.5f %.5f %.5f" % (-n.x, n.z, n.y), file=out)
            print("f", *(f"{v.index+1}/1/{i}" for v in face.verts), file=out)
    print(path, len(mesh.faces), "triangles")


with bpy.data.libraries.load(str(OUT / "BodyType1_Fursuit_01.blend")) as (_, source):
    source.objects = ["BodyType1"]
rig = source.objects[0]
head = rig.matrix_world @ rig.data.bones["spine.006"].head_local
for name, build in [("Flat", flat), ("Round", round_frame), ("Browline", browline),
                    ("Aviator", aviator), ("Rectangle", rectangle)]:
    mesh = bmesh.new()
    build()
    write(name, head)
    mesh.free()
