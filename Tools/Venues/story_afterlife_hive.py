"""The hive in StoryHell. Its eye wakes with Satan's heart. The broods take flight
as the ice breaks, first over the terraces, then in the fire above the island.
"""
import math
import random

import story_afterlife_art as A
import story_afterlife_people as P
from story_afterlife_mesh import Mesh, add


def _polar(deg, r, z=0):
    a = math.radians(deg)
    return (r * math.sin(a), r * math.cos(a), z)


def _crown(m):
    """Nine hooked pairs of horns, one for each circle, growing out of a vertebral ring."""
    for i in range(9):
        deg = 40 * i
        m.tube([_polar(deg + d, 12.4, -0.35) for d in range(-20, 21, 5)], 0.72, 'iron', 7, caps=False)
        for side in (-1, 1):
            spine = [_polar(deg + side * a, r, z) for a, r, z in (
                (18, 12.4, -0.4), (13, 12.9, 0), (10, 14.2, 0.6), (10, 16.1, 1.3), (14, 18, 2.3))]
            m.tube(spine, [0.56, 0.94, 0.78, 0.44, 0], 'bone_dark', 6, caps=False)
            m.tube([spine[1], _polar(deg + side * 7, 12.5, 0.55), _polar(deg, 11.9, 1.5)],
                   [0.54, 0.36, 0], 'bone', 5, caps=False)
            m.tube([spine[2], _polar(deg + side * 6, 15.2, 1), _polar(deg + side * 5, 16.8, 1.8)],
                   [0.48, 0.28, 0], 'horn', 5, caps=False)


def _corona(m):
    """A broken double halo with a burning diamond in each of the nine sockets."""
    for i in range(9):
        deg = 40 * i
        for radius, width, span in ((11.46, 0.15, 18), (13.45, 0.09, 16)):
            m.tube([_polar(deg + span * k / 4, radius, 0.62) for k in range(-4, 5)], width, 'white', 5)
        m.tube([_polar(deg, 12, 1), _polar(deg, 13.48, 1.2), _polar(deg, 15.8, 1.5)],
               [0, 0.52, 0], 'white', 4, caps=False)
        for side in (-1, 1):
            for k in range(3):
                a = deg + side * (7 + k * 4)
                m.tube([_polar(a, 11.1, 0.5), _polar(a, 10.2 + 0.22 * k, 0.8)], [0.13, 0], 'white', 4, caps=False)


def _eye(m):
    """Convex, pointed at the corners, with a fluted iris around a black vertical pupil."""
    rng = random.Random(666)
    rings = []
    for w, h, depth, pointed in ((7.5, 3.2, 0, True), (6.9, 2.85, 0.25, True), (6.4, 2.5, 0.42, True),
                                  (2.35, 2.12, 0.85, False), (2.0, 1.97, 1, False), (1.62, 1.7, 1.1, False),
                                  (0.78, 1.65, 1.22, True), (0.56, 1.56, 1.25, True)):
        ring = []
        for k in range(64):
            a = math.tau * k / 64
            x, y = math.cos(a), math.sin(a)
            if pointed:
                if w > h:
                    y *= abs(y)
                else:
                    x *= abs(x)
            ring.append((w * x, h * y, depth))
        rings.append(ring)
    for outer, inner, inks in zip(rings, rings[1:], (
            ('black',), ('gold',), ('crimson', 'blood', 'horn'), ('pupil',),
            ('ember', 'gold', 'fire'), ('amb_red', 'ember', 'fire'), ('lamp',))):
        for k in range(64):
            m.face([outer[k - 1], outer[k], inner[k], inner[k - 1]], rng.choice(inks))
    m.face(rings[-1], 'pupil')
    m.blob((-0.8, 0.86, 1.29), 0.23, 'white', 1)


def _watcher(s, hell, frost, fire, V, feet):
    centre = add(feet, (0, 13.4, -2.9))
    shell = A.mat(V, glow=(0.66, 0.35, 0.28), power=0.42, rough=0.4)
    A.model(s, hell, 'The nine horns', A.prop(V, 'HiveCrown', _crown), centre, material=shell, shadows=False)
    halo = A.prop(V, 'HiveCorona', _corona)
    for parent, colour, power in ((frost, (0.14, 0.55, 1), 1.9), (fire, (1, 0.23, 0.035), 5.0)):
        light = A.mat(V, None, (0, 0, 0), glow=colour, power=power)
        A.model(s, parent, 'Nine seals', halo, centre, material=light, shadows=False)

    # The upper seal splits open: first a slit, then a couple of false starts before it sees.
    eye = add(centre, (0, 10.2, 2.9))
    wake = P.clip(V, 'HiveAwakens', 150, [P.track('Scale', [
        (0, (0.62, 0.025, 0.5)), (24, (0.84, 0.24, 0.8)), (45, (0.9, 0.08, 0.9)),
        (81, (1, 0.85, 1)), (96, (1, 0.16, 1)), (150, (1, 1, 1))], 'SmoothStep')])
    opening = P.play(s, hell, 'The eye opens', 'thaw_1', wake, eye, (22, 0, 0))
    iris = A.model(s, opening, 'Eye of the hive', A.prop(V, 'HiveEye', _eye),
                   material=A.mat(V, color=(0.15, 0.08, 0.05), glow=(1, 0.87, 0.48), power=2.55), shadows=False)
    iris.add({'Type': 'VenueBeat', 'Trigger': 'Accent', 'Offset': [0, 0, 0.75], 'Turn': [-7, 0, 0]})
    return eye


def _locust():
    """Looking along +z. Keep all four wing roots on y=0, the flock's common hinge."""
    body, wings = Mesh('Carapace'), Mesh('Wings')
    body.tube([(0, -0.26, -0.98), (0, -0.08, -0.62), (0, 0, -0.26), (0, 0, 0.22), (0, -0.04, 0.52)],
              [0, 0.17, 0.12, 0.24, 0], 'pupil', 5, caps=False)
    body.tube([(0, -0.08, -0.7), (0, -0.05, -0.46), (0, 0, -0.25)], [0.16, 0.22, 0.13], 'lamp', 5, caps=False)
    for side in (-1, 1):
        body.tube([(0.12 * side, 0, 0.14), (0.26 * side, -0.23, 0.37), (0.15 * side, -0.26, 0.68)],
                  [0.085, 0.06, 0], 'bone_dark', 3, caps=False)
        root = (0, 0, 0.23)
        tip = (side * 1.26, 0.83, -0.34)
        joint = (side * 0.57, 0.49, 0.36)
        waist = (side * 0.46, 0.34, -0.12)
        wings.tri(root, joint, tip, 'bone')
        wings.tri(root, tip, waist, 'wing_dark')
        wings.tri(root, waist, (0, 0, -0.12), 'horn')
        wings.tri((0, 0, -0.12), waist, (side * 0.87, 0.38, -0.85), 'crimson')
    return body, wings


def _brood(m, locust):
    """Two ragged, tapering streams. Scatter and size are shared by the body and wing meshes."""
    rng = random.Random(616)
    for start in (0, 180):
        for i in range(21):
            u = i / 20
            angle = start - 118 * u + rng.uniform(-3, 3)
            radius = 17 + 2.5 * math.sin(8 * u) + rng.uniform(-2.7, 2.7)
            a = math.radians(angle)
            pos = (radius * math.sin(a), 0, radius * math.cos(a))
            m.merge(locust, pos, (0, angle + 90 + rng.uniform(-15, 15), 0), rng.uniform(0.48, 0.95) * (1.3 - 0.65 * u))


def _swarm(s, hell, V, centre, origins, spin, flap):
    body, wing = _locust()
    bodies = A.prop(V, 'HiveLocusts', lambda m: _brood(m, body))
    wings = A.prop(V, 'HiveWings', lambda m: _brood(m, wing))
    carapace = A.mat(V, color=(0.35, 0.22, 0.3), glow=(1, 0.44, 0.05), power=2.6, rough=0.35)
    membrane = A.mat(V, color=(0.3, 0.25, 0.35), glow=(0.95, 0.09, 0.66), power=1.25, both=True)

    # The first brood comes from across the pit in thaw_3's shot. Keep it high over
    # that camera and inside the lake crane's orbit. The last dives from the eye.
    for i, (flag, side, height, size, tilt, speed) in enumerate((
            ('thaw_3', 1, 22, 1.0, 10, 1.42),
            ('thaw_4', -1, 16, 0.87, -14, 1.92),
            ('thawed', 0, 11, 0.61, 12, 2.54))):
        gate = s.story(f'Brood {i + 1}', hell, flag, True, 0, cull=True)
        launch = P.clip(V, f'HiveFlight{i + 1}', 120, [
            P.track('Position', [(0, origins[side]), (40, (side * 15, 24, -18)),
                                 (84, (side * 4, height + 2, -3)), (120, add(centre, (0, height, 0)))], 'SmoothStep'),
            P.track('Scale', [(0, (0.01,) * 3), (47, (0.32 * size,) * 3), (120, (size,) * 3)], 'SmoothStep')])
        flight = P.play(s, gate, 'Hatching', flag, launch)
        # Rotate each stream in its tilted plane. On misses they pursue the band faster.
        orbit = P.looping(s, flight, 'The hunt', spin, rot=(tilt, 40 * i, tilt * 0.45), speed=speed)
        orbit.parent.add({'Type': 'VenueMood', 'Speed': 1.65, 'Seconds': 1.4})
        for j in range(2):
            layer = s.entity('Locusts', orbit, (0, j * 1.15, 0), (-4 + 8 * j, 32 * j, 0))
            layer.add({'Type': 'VenueBeat', 'Offset': [0, 0.9, 0], 'Every': 2.0, 'Phase': float(j), 'Sway': True, 'Calm': 0.28})
            A.model(s, layer, 'Stingers', bodies, material=carapace, shadows=False)
            beat = P.looping(s, layer, 'Wingbeat', flap, speed=1.23 + 0.13 * i + 0.27 * j)
            A.model(s, beat, 'Scythes', wings, material=membrane, shadows=False)


def _nest(m):
    """A rib reaching in from the cavern wall, curled into a cage around the egg."""
    m.tube([(0, -30, 12), (0, -14, 11), (0, -3, 9), (0, 3, 6), (0, 6, 1), (0, 6, -4), (0, 3, -8)],
           [4.2, 3.5, 2.6, 2.3, 1.7, 1, 0], 'stone_red', 7)
    for side in (-1, 1):
        for k in range(5):
            y = -19 + 4 * k
            m.tube([(0, y, 11), (side * 3, y + 1, 9), (side * 4, y + 3, 7), (side * 4.8, y + 8, 6)],
                   [2.7, 1.8, 0.9, 0], 'bone_dark', 5)
        m.tube([(side * 2, 1, 7), (side * 3, 5, 3), (side * 2.5, 6, -1), (side * 3.5, 4, -5),
                (side * 5, 0, -8)], [1.4, 1.2, 1, 0.7, 0], 'bone', 6)
    # The ribs of the egg taper to hooked tips below it, leaving the sides open to the light.
    for i in range(7):
        a = i * math.tau / 7
        path = [(r * math.sin(a), y, r * math.cos(a)) for r, y in ((0, 6), (1.4, 3), (2.1, 1), (1.6, -2), (0.5, -5))]
        m.tube(path, [0.8, 0.55, 0.38, 0.22, 0], 'horn', 5)


def _egg(m):
    m.lathe((0, 0, 0), [(0, -4.5), (1.42, -1.4), (1.79, 0.7), (1.2, 2.5), (0, 3.8)], 'white', 10)
    for side in (-1, 1):
        m.tube([(0, 3, 0), (side * 2.45, 5, 0), (side * 3.4, 3, -4.7), (side * 4.8, 0.5, -7.7)],
               [0.15, 0.24, 0.16, 0], 'white', 4)
        for k in range(5):
            y = -19 + 4 * k
            m.tube([(0, y, 7), (side * 2.9, y + 2, 7), (side * 4.3, y + 5, 5.8)],
                   [0.06, 0.21, 0], 'white', 4)


def _nests(s, hell, frost, fire, V, centre):
    origins = {}
    shell = A.prop(V, 'HiveRib', _nest)
    egg = A.prop(V, 'HiveEgg', _egg)
    bone = A.mat(V, glow=(0.68, 0.24, 0.5), power=0.52, rough=0.45)
    ice = A.mat(V, None, (0.18, 0.45, 0.7), glow=(0.09, 0.52, 1), power=1.8)
    hot = A.mat(V, None, (0.2, 0.02, 0.05), glow=(1, 0.035, 0.24), power=3.2)
    for side in (-1, 1):
        for i, (angle, radius, height) in enumerate(((150, 39.5, 26), (122, 38, 22), (96, 36, 26),
                                                      (70, 36, 24), (44, 35, 22), (17, 37, 19))):
            yaw = side * angle
            x, z, _ = _polar(yaw, radius)
            at = add(centre, (x, height, z))
            if i == 0:
                origins[side] = at
            A.model(s, hell, 'Rib', shell, at, (0, yaw, 0), material=bone, shadows=False)
            A.model(s, frost, 'Dormant', egg, at, (0, yaw, 0), material=ice, shadows=False)
            live = A.model(s, fire, 'Incubating', egg, at, (0, yaw, 0), material=hot, shadows=False)
            live.add({'Type': 'VenueBeat', 'Offset': [0, -0.58, 0], 'Every': 2.0, 'Phase': 0.32 * i, 'Calm': 0.3})
    return origins


def build(s, hell, frost, fire, V, feet, centre, spin, flap):
    eye = _watcher(s, hell, frost, fire, V, feet)
    origins = _nests(s, hell, frost, fire, V, centre)
    origins[0] = eye
    _swarm(s, hell, V, centre, origins, spin, flap)
