"""Build the funeral sets in Blender. Run via make_story_legion.py, or after it with
blender -b -t 4 --factory-startup --python-exit-code 1 -P Tools/Venues/blender_story_legion.py -- --save
to also write the assembled, editable Blender scene under Art/Venues/StoryLegion.
"""

import json
import random
import sys
from math import cos, pi, radians, sin, tau
from pathlib import Path

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from story_legion_mesh import INKS, ROOT, VENUE, Mesh, ink_uv

assets = {}


class Model(Mesh):
    """Use the hall's construction primitives in metres. Keep the inks separate in Blender."""

    def __init__(self, name, bevel=0):
        super().__init__(name, '')
        assets[name] = self
        self.bevel = bevel

    def face(self, pts, ink='white', uvs=None, mat=None):
        self.faces.append(([self._apply(p) for p in pts], ink))

    def build(self):
        coords, faces, inks = {}, [], {}
        for pts, ink in self.faces:
            # Venue X, Z span Blender's ground plane. The swap reverses winding.
            ids = [coords.setdefault((x, z, y), len(coords)) for x, y, z in reversed(pts)]
            faces.append(ids)
            inks.setdefault(ink, len(inks))
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(list(coords), [], faces)
        for ink in inks:
            mat = bpy.data.materials.get(ink)
            if not mat:
                mat = bpy.data.materials.new(ink)
                rgb = bytes.fromhex(INKS[ink.split('@')[0]][1:])
                mat.diffuse_color = (*[(n / 255) ** 2.2 for n in rgb], 1)
            mesh.materials.append(mat)
        mesh.polygons.foreach_set('material_index', [inks[ink] for _, ink in self.faces])
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.remove_doubles(bm, verts=list(bm.verts), dist=0.00001)
        if self.bevel:
            edges = [e for e in bm.edges if e.is_manifold and e.calc_face_angle() > 0.6]
            bmesh.ops.bevel(bm, geom=edges, offset=self.bevel, segments=1, affect='EDGES', clamp_overlap=True)
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        self.mesh = mesh
        output = Mesh(self.name, 'Blender | ' + self.name)
        verts = [(v.co.x, v.co.z, v.co.y) for v in mesh.vertices]
        for face in mesh.polygons:
            ink, _, glow = mesh.materials[face.material_index].name.partition('@')
            ring = [verts[i] for i in reversed(face.vertices)]
            # BMesh can return bevel faces in a different order on each run.
            first = ring.index(min(ring))
            output.face(ring[first:] + ring[:first], mat=glow or 'Palette', uvs=[ink_uv(ink)] * len(ring))
        output.faces.sort()
        output.write()


def cross(m, x, y, z, h, ink):
    m.box((x, y, z), (0.14 * h, h, 0.1 * h), ink)
    m.box((x, y + 0.17 * h, z), (0.6 * h, 0.14 * h, 0.101 * h), ink)


def candle(m, x, y, z, h, r=0.048):
    m.cyl((x, y, z), r * 1.3, 0.026, 'brass', 8)
    m.cyl((x, y + 0.02, z), r, h, 'candle', 8)
    m.sphere((x, y + h + 0.075, z), 0.022, 'honey@Fire', 5, 3, 2.4)


def lights():
    m = Model('Votives')
    for i, h in enumerate((0.14, 0.25, 0.31, 0.21, 0.19, 0.115, 0.27)):
        candle(m, (i - 3) * 0.117, 0, 0.052 * (-1) ** i, h)
    m = Model('Candelabrum')
    for h, r, rt, ink in [
        (0.0, 0.27, 0.2, 'iron'),
        (0.08, 0.19, 0.15, 'brass'),
        (0.16, 0.12, 0.04, 'iron'),
        (1.05, 0.09, 0.075, 'brass'),
        (1.14, 0.06, 0.04, 'iron'),
    ]:
        m.cyl((0, h, 0), r, 0.89 if h == 0.16 else 0.28 if h == 1.14 else 0.09, ink, 8, radius_top=rt)
    for i in range(-2, 3):
        x, y = 0.225 * i, 1.44 - abs(i) * 0.132
        m.tube((0, 0.86, 0), (x, y - 0.17, 0), 0.027, 'brass')
        m.cyl((x, y - 0.17, 0), 0.025, 0.13, 'iron')
        m.cyl((x, y - 0.04, 0), 0.035, 0.04, 'gold', radius_top=0.094)
        candle(m, x, y, 0, 0.27)
    m = Model('CandleWheel')
    m.cyl((0, 0, 0), 0.045, 1.12, 'iron')
    for i in range(12):
        a, b = tau * i / 12, tau * (i + 1) / 12
        x, z = 0.72 * cos(a), 0.72 * sin(a)
        for y, r, ink in [(0, 0.049, 'iron'), (0.069, 0.018, 'brass')]:
            m.tube((x, y, z), (0.72 * cos(b), y, 0.72 * sin(b)), r, ink)
        if i % 3 == 0:
            m.tube((x, 0, z), (0, 0.86, 0), 0.018, 'brass')
        candle(m, x, 0.07, z, 0.185)
    m.sphere((0, -0.03, 0), 0.13, 'gold', 8, 4, 1.7)
    m = Model('VigilLantern')
    for y, r, rt, h, ink in [
        (0, 0.17, 0.14, 0.08, 'iron'),
        (0.08, 0.128, 0.15, 0.29, 'honey@Glass'),
        (0.37, 0.21, 0.06, 0.14, 'iron'),
        (0.51, 0.06, 0.02, 0.08, 'brass'),
    ]:
        m.cyl((0, y, 0), r, h, ink, 6, radius_top=rt)
    for i in range(6):
        a = i * tau / 6
        m.cyl((0.14 * cos(a), 0.05, 0.14 * sin(a)), 0.016, 0.33, 'iron', 4)


def rose(m, at, r, ink):
    m.push(at)
    m.sphere((0, 0, 0), r, ink, 6, 3, 0.94)
    for i in range(5):
        a = tau * i / 5
        m.push((0.69 * r * cos(a), 0.69 * r * sin(a), -0.23 * r), roll=72 * i)
        m.cyl((0, -0.33 * r, 0), 0.51 * r, 0.65 * r, ink, 5, radius_top=0.26 * r)
        m.pop()
    m.sphere((0, 0, -0.81 * r), 0.4 * r, 'gold' if ink == 'flower_white' else 'wine', 5, 3)
    m.pop()


def flowers():
    m = Model('Wreath')
    for x, z in [(-0.41, -0.08), (0.41, -0.08), (0, 0.44)]:
        m.tube((x, 0, z), (0, 1.68, 0), 0.028, 'wood_mid')
    m.tube((-0.28, 0.58, -0.06), (0.28, 0.58, -0.06), 0.02, 'brass')
    for i in range(32):
        a = tau * i / 32
        x, y = cos(a), sin(a)
        m.sphere((0.42 * x, 1.25 + 0.49 * y, -0.11), 0.15, 'cedar' if i % 2 else 'leaf', 5, 3)
        if i % 2 == 0:
            rose(m, (0.42 * x, 1.25 + 0.49 * y, -0.23), 0.103, 'flower_white' if i % 6 else 'ruby')
    for s in (-1, 1):
        m.push((s * 0.11, 0.59, -0.33), roll=s * 16)
        m.box((0, 0, 0), (0.14, 0.57, 0.025), 'velvet')
        m.box((0, -0.225, 0), (0.145, 0.018, 0.03), 'gold')
        m.pop()
    m = Model('RoseSpray')
    rng = random.Random(51)
    for i in range(23):
        a = tau * i / 23
        m.push((0.34 * cos(a), 0.045, 0.13 * sin(a)), yaw=90 - 360 * i / 23, pitch=-12)
        m.cyl((0, 0, 0), 0.085, 0.06, 'leaf' if i % 3 else 'cedar', 4, radius_top=0.012)
        m.tube((0, 0, 0), (0, 0.03, 0.18), 0.037, 'cedar', 4)
        m.pop()
    for i in range(-4, 5):
        for j in (-1, 1):
            m.push((0.096 * i, 0.16 - 0.022 * abs(i), j * 0.078), pitch=60 + rng.randrange(-25, 25))
            rose(m, (0, 0, 0), 0.09, 'flower_white' if (i + j) % 4 == 0 else 'flower_red')
            m.pop()


def hall():
    m = Model('VelvetSwags')
    # Full pleats down the rear wall, framing the crest. Gold cords follow the scalloped hem.
    for side in (-1, 1):
        for i in range(44):
            x = side * (0.77 + i * 0.105)
            z = 8.32 + 0.09 * cos(i * pi / 2)
            m.quad(
                (x, 0.4, z),
                (x, 4.9, z),
                (x + side * 0.105, 4.9, 8.32 + 0.09 * cos((i + 1) * pi / 2)),
                (x + side * 0.105, 0.4, 8.32 + 0.09 * cos((i + 1) * pi / 2)),
                'velvet' if i % 4 < 2 else 'wine',
                both=True,
            )
    for bay in (-1, 0, 1):
        for i in range(32):

            def point(k, bay=bay):
                u = k / 32
                return ((bay + u - 0.5) * 3.6, 4.59 - 0.61 * sin(pi * u), 2.57 + 0.06 * cos(k * pi / 2))

            a, b = point(i), point(i + 1)
            m.quad(a, b, (b[0], 4.89, b[2]), (a[0], 4.89, a[2]), 'midnight' if i % 4 < 2 else 'basalt', both=True)
            m.tube(a, b, 0.024, 'gold')
    for x in (-5.4, -1.8, 1.8, 5.4):
        m.cyl((x, 4.14, 2.53), 0.075, 0.44, 'brass', radius_top=0.02)
        m.sphere((x, 4.57, 2.53), 0.105, 'gold')
    m = Model('RibbonCanopy')
    for s in (-1, 1):
        for i in range(24):

            def loop(k, s=s):
                t = k / 24
                return (s * t * 8.96, 4.79 - 0.94 * sin(t * pi), 0)

            a, b = loop(i), loop(i + 1)
            m.tube(a, b, 0.011, 'iron', 4)
            m.sphere(a, 0.043, 'honey@Glass', 5, 3, 1.4)
            m.quad(
                (a[0], a[1] + 0.06, 0.04),
                (b[0], b[1] + 0.06, 0.04),
                (b[0], b[1] + 0.15, 0.43),
                (a[0], a[1] + 0.15, 0.43),
                'wine',
                both=True,
            )
    m = Model('Pall')
    for i in range(60):
        x = i / 6 - 5
        m.box((x + 0.083, 0.19, 2.647), (0.167, 0.38, 0.069 + 0.045 * (i % 2)), 'wine' if i % 2 else 'curtain_dark')
    m.box((0, 0.37, 2.58), (10, 0.039, 0.045), 'brass')
    for x in (-4, 4):
        for y, z in [(0.07, 2.03), (0.14, 2.32)]:
            m.box((x, y, z), (1.22, 2 * y, 0.31), 'piano_edge', top='wood_mid')
            m.box((x, 2 * y, z - 0.14), (1.23, 0.018, 0.044), 'brass')


def arch(m, width, spring, rise, r, ink):
    for side in (-1, 1):
        last = (side * width, 0, 0)
        for i in range(10):
            t = i / 9
            p = (side * width * (1 - t * t), spring + rise * t, 0)
            m.tube(last, p, r, ink, 8)
            last = p


def glass():
    m = Model('RoseWindow')
    m.push(pitch=-90)
    for r, y, ink in [(1.92, 0, 'basalt'), (1.81, 0.06, 'gold'), (1.77, 0.08, 'midnight')]:
        m.cyl((0, y, 0), r, 0.05, ink, 48)
    m.pop()
    for i in range(16):
        m.push((0, 0, -0.15), roll=i * 22.5)
        for y, w, h, ink in [
            (0.66, 0.15, 0.36, 'ruby'),
            (1.32, 0.21, 0.38, 'aqua' if i % 2 else 'sapphire'),
            (1.34, 0.099, 0.22, 'indigo'),
            (1.04, 0.082, 0.11, 'honey'),
        ]:
            m.quad((0, y - h, 0), (-w, y, 0), (0, y + h, 0), (w, y, 0), ink + '@Glass', both=True)
            m.push((0, 0, -0.007))
        for _ in range(4):
            m.pop()
        m.push(roll=11.25)
        m.sphere((0, 1.6, 0), 0.099, 'ruby@Glass', 6, 4)
        m.tube((0, 0.29, 0), (0, 1.69, 0), 0.022, 'brass')
        m.pop()
        m.pop()
    m.push((0, 0, -0.17), pitch=-90)
    m.cyl((0, 0, 0), 0.37, 0.05, 'honey@Glass', 16)
    m.pop()
    cross(m, 0, 0, -0.27, 0.6, 'wine')
    m = Model('Lancet')
    arch(m, 0.75, 3.1, 1.4, 0.105, 'granite')
    m.box((0, 1.53, 0), (1.36, 3.1, 0.06), 'iron')
    m.box((0, 0, 0), (1.83, 0.16, 0.34), 'granite')
    for i in range(-2, 3):
        x = i * 0.26
        for j in range(8 - abs(i)):
            y = 0.31 + 0.48 * j + 0.24 * (abs(i) % 2)
            ink = ('sapphire', 'indigo', 'ruby', 'aqua')[(j + abs(i)) % 4]
            m.quad(
                (x - 0.119, y, -0.05),
                (x, y + 0.225, -0.05),
                (x + 0.119, y, -0.05),
                (x, y - 0.225, -0.05),
                ink + '@Glass',
                both=True,
            )
        m.cyl((x + 0.13, 0, -0.07), 0.018, 3.81 - 0.3 * abs(i), 'brass', 4)
    m.sphere((0, 4, -0.05), 0.175, 'honey@Glass', 8, 4)


def chapel():
    m = Model('Nave')
    for x in (-5.5, 5.5):
        m.box((x, 3.9, -3), (0.34, 7.8, 22), 'slate')
        m.box((x, 1, -3), (0.47, 2, 22), 'wood_dark')
        for y in (0.23, 1.96, 6.98):
            m.box((x, y, -3), (0.63, 0.13, 22), 'brass')
        m.push((x * 0.5, 9.12, -3), roll=-30 if x > 0 else 30)
        m.box((0, 0, 0), (6.5, 0.28, 22), 'bark')
        m.pop()
    for z in (-14, 7.93):
        m.box((0, 5.48, z), (11, 11, 0.28), 'slate')
    for x in range(-6, 6):
        for z in range(-14, 8):
            m.box((x + 0.5, -0.053, z + 0.5), (0.994, 0.1, 0.994), 'ashlar' if (x + z) % 2 else 'basalt')
    m.box((0, 0.005, -4.5), (2.55, 0.02, 19), 'wine')
    for x in (-1.19, 1.19):
        m.box((x, 0.017, -4.5), (0.035, 0.01, 19), 'gold')
    for i in range(3):
        m.box(
            (0, 0.095 * (i + 1), 5.77 + i * 0.19),
            (9.8 - i * 0.44, 0.19 * (i + 1), 4 - 0.4 * i),
            'ashlar',
            top='granite',
        )
    m.box((0, 1.04, 5.34), (3, 0.95, 0.91), 'wood_dark')
    m.box((0, 1.55, 5.34), (3.28, 0.13, 1.16), 'cloth')
    m.box((0, 1.25, 4.85), (0.79, 0.75, 0.055), 'velvet')
    cross(m, 0, 1.23, 4.8, 0.52, 'gold')
    for x in (-1.45, 1.45):
        m.box((x, 2.8, 7.54), (1.16, 4.4, 0.07), 'velvet')
        m.box((x, 4.96, 7.47), (1.28, 0.075, 0.09), 'brass')
        cross(m, x, 3.79, 7.47, 0.91, 'gold')
    cross(m, 0, 3.03, 6.55, 3.73, 'wood_dark')
    cross(m, 0, 3.03, 6.33, 3.56, 'gold')
    m = Model('RibVault')
    arch(m, 4.86, 5.9, 4.35, 0.24, 'basalt')
    arch(m, 4.62, 5.86, 4.16, 0.05, 'brass')
    for x in (-4.86, 4.86):
        for y, h, r, ink in [
            (0, 0.32, 0.57, 'granite'),
            (0.32, 0.19, 0.48, 'basalt'),
            (0.51, 5.05, 0.35, 'ashlar'),
            (5.56, 0.14, 0.44, 'brass'),
            (5.7, 0.23, 0.52, 'granite'),
        ]:
            m.cyl((x, y, 0), r, h, ink, 8)
    m = Model('Pew', 0.014)
    m.box((0, 0.434, 0), (3.02, 0.1, 0.49), 'wood_mid', top='wine')
    m.box((0, 0.68, -0.246), (3.08, 0.57, 0.086), 'wood_red')
    m.box((0, 0.983, -0.25), (3.1, 0.08, 0.124), 'wood_light')
    for x in (-1.51, 1.51):
        m.box((x, 0.436, 0), (0.12, 0.872, 0.68), 'wood_dark')
        m.box((x, 0.895, 0), (0.155, 0.072, 0.71), 'wood_mid')
        m.box((x, 0.08, 0), (0.21, 0.16, 0.77), 'wood_mid')
        m.push((x * 1.044, 0.59, 0), yaw=-90 if x > 0 else 90)
        cross(m, 0, 0, 0, 0.38, 'brass')
        m.pop()
    m = Model('Bier', 0.015)
    m.box((0, 0.66, 0), (1.05, 0.12, 2.4), 'piano_edge')
    for x in (-0.39, 0.39):
        for z in (-0.97, 0.97):
            m.cyl((x, 0, z), 0.07, 0.63, 'wood_mid', 8)
            m.cyl((x, 0.08, z), 0.091, 0.062, 'gold', 8)
    m = Model('Casket', 0.012)
    for y, w, h, d, ink in [
        (0, 0.79, 0.057, 2.16, 'wood_dark'),
        (0.064, 0.78, 0.035, 2.15, 'gold'),
        (0.1, 0.7, 0.32, 2.07, 'wood_red'),
        (0.43, 0.79, 0.044, 2.16, 'brass'),
        (0.475, 0.81, 0.079, 2.19, 'wood_mid'),
        (0.554, 0.715, 0.068, 2.1, 'wood_red'),
        (0.622, 0.61, 0.048, 2.02, 'wood_mid'),
    ]:
        m.box((0, y + h / 2, 0), (w, h, d), ink)
    for x in (-0.412, 0.412):
        for z in (-0.73, 0, 0.73):
            for dz in (-0.18, 0.18):
                m.box((x * 0.92, 0.26, z + dz), (0.106, 0.132, 0.098), 'gold')
            m.tube((x, 0.25, z - 0.23), (x, 0.25, z + 0.23), 0.026, 'brass', 8)
    m.push((0, 0.68, -0.56), pitch=90)
    cross(m, 0, 0, 0, 0.56, 'gold')
    m.pop()


def steeple():
    m = Model('BellTower')
    m.box((0, 4, 5), (13, 8, 9.8), 'ashlar')
    for s in (-1, 1):
        m.push((s * 3.28, 9.78, 5), roll=-s * 32)
        m.box((0, 0, 0), (8.16, 0.45, 11), 'iron')
        m.pop()
        for x in (3.27, 6.31):
            m.box((x * s, 4, 0), (0.62, 8.75, 1.3), 'granite')
            m.cyl((x * s, 8.4, 0), 0.69, 2.2, 'basalt', 4, radius_top=0)
        m.box((s * 4.8, 8, 0.08), (3.33, 1.6, 0.3), 'ashlar')
    m.box((0, 6.54, 1.23), (5.1, 13.1, 4.85), 'slate')
    for y in (0.32, 5.24, 10.3, 13.1):
        m.box((0, y, 1.23), (5.49, 0.35, 5.22), 'granite')
    for x in (-2.38, 2.38):
        m.box((x, 6.74, -1.23), (0.49, 13.5, 0.47), 'ashlar')
        m.cyl((x, 13.22, -1.23), 0.51, 2.05, 'iron', 4, radius_top=0)
    m.push((0, 13.15, 1.23), 45)
    m.cyl((0, 0, 0), 4.07, 1.2, 'iron', 4, radius_top=2.64)
    m.cyl((0, 1.19, 0), 2.65, 6.65, 'basalt', 4, radius_top=0.04)
    m.pop()
    cross(m, 0, 21.67, 1.23, 2.1, 'gold')
    m.push((0, 0.0, -1.41))
    arch(m, 1.52, 2.51, 2.15, 0.22, 'granite')
    m.box((0, 1.62, 0), (2.66, 3.24, 0.11), 'wood_dark')
    for s in (-1, 1):
        m.box((s * 0.65, 1.55, -0.07), (1.14, 2.97, 0.06), 'wood_red')
        for y in (0.48, 2.58):
            m.box((s * 0.68, y, -0.115), (1.18, 0.087, 0.054), 'iron')
        m.sphere((s * 0.21, 1.42, -0.18), 0.095, 'brass')
    for j in (-1, 0, 1):
        m.push((j * 1.19, 10.7, 0))
        arch(m, 0.46, 1.33, 0.75, 0.09, 'granite')
        m.box((0, 0.84, 0), (0.8, 1.68, 0.08), 'black')
        for i in range(6):
            m.box((0, 0.15 + i * 0.254, -0.1), (0.81, 0.079, 0.17), 'basalt')
        m.pop()
    m.pop()
    for i in range(3):
        m.box((0, 0.071 * (i + 1), -2.58 + i * 0.44), (5.72 - 0.43 * i, 0.142 * (i + 1), 1.3), 'granite')


def monuments():
    for style in ('Headstone', 'CelticCross', 'Obelisk', 'Ledger'):
        m = Model(style, 0.014)
        m.box((0, 0.075, 0), (0.99, 0.17, 0.51), 'ashlar')
        m.box((0, 0.207, 0), (0.81, 0.12, 0.4), 'granite')
        if style == 'CelticCross':
            cross(m, 0, 0.91, 0, 1.34, 'limestone')
            for i in range(16):
                a, b = tau * i / 16, tau * (i + 1) / 16
                m.tube(
                    (0.275 * cos(a), 1.14 + 0.275 * sin(a), 0),
                    (0.275 * cos(b), 1.14 + 0.275 * sin(b), 0),
                    0.044,
                    'granite',
                )
        elif style == 'Obelisk':
            m.box((0, 0.45, 0), (0.64, 0.38, 0.51), 'slate')
            m.box((0, 0.69, 0), (0.73, 0.112, 0.65), 'limestone')
            m.push((0, 0.73, 0), 45)
            m.cyl((0, 0, 0), 0.386, 1.23, 'ashlar', 4, radius_top=0.208)
            m.cyl((0, 1.23, 0), 0.208, 0.28, 'granite', 4, radius_top=0)
            m.pop()
        else:
            m.box((0, 0.637, 0), (0.69, 0.74, 0.235), 'granite')
            if style == 'Headstone':
                m.push((0, 1, 0.11), pitch=-90)
                m.cyl((0, 0, 0), 0.345, 0.22, 'granite', 16)
                m.pop()
                cross(m, 0, 1.057, -0.132, 0.38, 'limestone')
            else:
                m.box((0, 1, 0), (0.81, 0.16, 0.31), 'ashlar')
                m.box((0, 0.092, -0.94), (0.89, 0.18, 1.81), 'slate')
            for i, w in enumerate((0.38, 0.49, 0.27, 0.32)):
                m.box((0, 0.764 - i * 0.09, -0.121), (w, 0.026, 0.013), 'slate')
    m = Model('ChurchyardRail')
    for y in (0.24, 1.24, 1.39):
        m.box((0, y, 0), (4, 0.055, 0.062), 'iron')
    for i in range(20):
        x = i * 0.2 - 1.9
        m.cyl((x, 0, 0), 0.019, 1.5, 'iron', 5)
        m.cyl((x, 1.5, 0), 0.063, 0.19, 'iron', 4, radius_top=0)
    m.box((-2, 0.85, 0), (0.43, 1.7, 0.44), 'ashlar')
    m.box((-2, 1.73, 0), (0.55, 0.15, 0.56), 'granite')
    m.sphere((-2, 1.945, 0), 0.172, 'limestone')
    m = Model('Umbrella')
    m.cyl((0, -1, 0), 0.014, 1.31, 'iron', 6)
    for i in range(10):

        def tip(k, r, y):
            return (r * cos(k * tau / 10), y, r * sin(k * tau / 10))

        ink = ['iron', 'basalt', 'midnight'][i % 3]
        m.face([(0, 0.27, 0), tip(i + 1, 0.44, 0.17), tip(i, 0.44, 0.17)], ink)
        m.quad(tip(i, 0.44, 0.17), tip(i + 1, 0.44, 0.17), tip(i + 1, 0.71, 0), tip(i, 0.71, 0), ink, both=True)
        m.tube(tip(i, 0.44, 0.17), tip(i, 0.71, 0), 0.008, 'steel', 4)


def grounds():
    m = Model('Yew')
    m.cyl((0, 0, 0), 0.19, 2, 'bark', 7)
    for y, r in [(0.4, 1.15), (1.32, 1.04), (2.3, 0.9), (3.2, 0.69), (4.1, 0.44)]:
        m.cyl((0, y, 0), r, 2.24, 'cedar', 7, radius_top=0.035)
    m = Model('WinterOak')
    rng = random.Random(51)

    def branch(base, delta, r, level):
        end = base + delta
        # Build a tapered segment around its local Y axis.
        axis = delta.normalized()
        u = axis.orthogonal().normalized()
        v = axis.cross(u)

        def point(p, i, scale):
            return tuple(p + scale * (u * cos(i * tau / 6) + v * sin(i * tau / 6)))

        for i in range(6):
            m.quad(
                point(base, i, r), point(base, i + 1, r), point(end, i + 1, r * 0.64), point(end, i, r * 0.64), 'bark'
            )
        if level:
            for sign in (-1, 1):
                tilt = rng.uniform(0.36, 0.88) * sign
                d = axis + u * tilt + v * rng.uniform(-0.58, 0.58)
                d.y = max(d.y, -0.24)
                branch(end - 0.075 * delta, d.normalized() * delta.length * 0.78, r * 0.64, level - 1)

    branch(Vector((0, -0.2, 0)), Vector((0.15, 2.52, 0.14)), 0.46, 6)
    for side in (-1, 1):
        branch(Vector((0, 1.62, 0.06)), Vector((side * 1.78, 1.29, side * 0.7)), 0.224, 5)
    for i in range(7):
        a = i * tau / 7
        branch(Vector((0, 0.35, 0.08)), Vector((1.45 * cos(a), -0.48, 1.45 * sin(a))), 0.19, 0)
    m = Model('Overgrowth')
    for _ in range(47):
        x, z = rng.uniform(-0.67, 0.67), rng.uniform(-0.46, 0.46)
        m.push((x, -0.02, z), rng.randrange(360))
        m.face(
            [(-0.038, 0, 0), (0.038, 0, 0), (0.095, rng.uniform(0.09, 0.3), 0.11)],
            rng.choice(['grass', 'moss', 'cedar']),
        )
        m.pop()
    m = Model('GravePlot')
    # The opening is real. The coffin passes below ground on the song clock.
    for s in (-1, 1):
        m.box((s * 23.28, -1, 0), (45.44, 2, 94), 'peat', top='moss')
        m.box((0, -1, s * 24.1), (1.12, 2, 45.6), 'peat', top='moss')
        m.box((s * 0.6, 0.03, 0), (0.117, 0.07, 2.87), 'wood_dark')
        m.box((s * 0.584, 0.117, 0), (0.05, 0.1, 2.68), 'brass')
        for z in (-1.24, 1.24):
            m.cyl((s * 0.584, 0.05, z), 0.068, 0.21, 'gold', 8)
    m.box((0, -2, 0), (1.3, 0.11, 2.74), 'black')
    for i in range(13):
        m.box(
            (rng.uniform(-0.1, 0.1), 0.018, 2.25 + i * 0.85),
            (2.27, 0.04, 0.81),
            'slate' if i % 3 else 'ashlar',
            rng.uniform(-3, 3),
        )


def assemble():
    """Linked copies, in the same positions as the generated level, grouped by set."""
    groups = {}
    matrices = {}
    swap = Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, 1, 0, 0), (0, 0, 0, 1)))
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.color_type = 'MATERIAL'
    scene.display.shading.show_cavity = True
    scene.display.shading.show_shadows = True
    cameras = bpy.data.collections.new('Framing')
    scene.collection.children.link(cameras)
    for entity in json.loads((VENUE / 'StoryLegion.lvl').read_text())['Entities']:
        tr = entity['Components'][0]
        local = Matrix.LocRotScale(
            Vector(tr['Position']), Euler(tuple(map(radians, tr['Rotation']))), Vector(tr['Scale'])
        )
        mat = matrices.get(entity.get('Parent'), Matrix.Identity(4)) @ local
        matrices[entity['GUID']] = mat
        for comp in entity['Components']:
            tag = comp.get('Tag')
            if tag in ('cutaway/bell-tower', 'cutaway/nave', 'hall-wide'):
                data = bpy.data.cameras.new(tag)
                data.sensor_fit = 'VERTICAL'
                data.angle_y = radians(comp['FieldOfView'])
                camera = bpy.data.objects.new(tag, data)
                cameras.objects.link(camera)
                camera.matrix_world = swap @ mat @ Matrix.Diagonal((1, 1, -1, 1))
                if tag == 'cutaway/bell-tower':
                    scene.camera = camera
            name = Path(comp.get('ModelPath', '')).stem
            if name not in assets:
                continue
            x = mat.translation.x
            group = 'Churchyard' if x < -45 else 'Chapel' if x > 45 else 'Legion'
            if group not in groups:
                groups[group] = bpy.data.collections.new(group)
                scene.collection.children.link(groups[group])
            obj = bpy.data.objects.new(name, assets[name].mesh)
            groups[group].objects.link(obj)
            obj.matrix_world = swap @ mat @ swap
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            view = area.spaces.active
            view.shading.color_type = 'MATERIAL'
            view.shading.show_cavity = True
            view.region_3d.view_location = (-100, 3, 3)
            view.region_3d.view_rotation = Euler((radians(71), 0, radians(16))).to_quaternion()
            view.region_3d.view_distance = 32
            view.overlay.show_overlays = False
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / 'Art/Venues/StoryLegion/Remembrance.blend'), compress=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
lights()
flowers()
hall()
glass()
chapel()
steeple()
monuments()
grounds()
for model in assets.values():
    model.build()
print(f'Blender exported {len(assets)} models')
if '--save' in sys.argv:
    assemble()
