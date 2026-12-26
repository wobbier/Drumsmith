"""Dress the Legion and the two flashback sets. Keep the band and all gameplay markers in the hall."""

import math
import random

from story_legion_mesh import LOCAL
from story_legion_people import place
from story_legion_cast import aisle_seat, pay_respects
from venuegen import look_rotation

CANDLE = (1, 0.41, 0.115)
MOON = (0.32, 0.53, 1)
CHAPEL = 80
YARD = -100


def prop(s, parent, name, x=0, y=0, z=0, yaw=0, scale=1):
    return s.prop(name, parent, LOCAL + name + '.obj', (x, y, z), yaw, scale)


def reception(s, stage, hall, tables):
    # Leave a pool of colour on the musicians when the show rig goes dark.
    for x in (-2.64, 0, 2.64):
        pos = (x * 0.72, 4.55, 1.75)
        aim = (x, 1.6, 4.32 if x else 6.52)
        s.light(
            'Stage key',
            stage,
            pos,
            'Spot',
            (1, 0.71, 0.56),
            67 if x else 144,
            8,
            rot=look_rotation(pos, aim),
            inner=12,
            outer=29,
            fog=0.29,
        )
    for z in (-10.6, -5.5, -0.52):
        s.light('Spill over the floor', hall, (0, 4.32, z), 'Point', (0.54, 0.58, 0.86), 44, 7, fog=0.13)
    prop(s, stage, 'Pall')
    prop(s, stage, 'VelvetSwags')
    for side in (-1, 1):
        prop(s, stage, 'Wreath', side * 4, 0.4, 5.7, side * 24, 1.27)
        prop(s, stage, 'Wreath', side * 2.19, 0.4, 7.74, side * 15)
        prop(s, stage, 'Candelabrum', side * 3.69, 0.4, 4.28, side * 18, 1.35)
        prop(s, stage, 'Candelabrum', side * 1.28, 0.65, 7.52, side * 15, 1.16)
        for x in (0.97, 1.91, 3.42):
            prop(s, stage, 'Votives', side * x, 0.4, 2.87)
        for x in (1.18, 2.19, 3.03):
            prop(s, stage, 'RoseSpray', side * x, 0.01, 2.46)
        for z in (-2.8, -7.8, -12.3):
            x = side * 4.42
            prop(s, hall, 'CandleWheel', x, 3.78, z)
            s.light('Candle wheel', hall, (x, 3.67, z), 'Point', CANDLE, 11, 3.9, fog=0.22)
        s.light('Footlights', stage, (side * 1.8, 0.79, 2.99), 'Point', CANDLE, 4, 2.8, fog=0.12)
        s.light(
            'Velvet uplight',
            stage,
            (side * 2.8, 0.81, 7.6),
            'Spot',
            (1, 0.018, 0.047),
            86,
            5,
            rot=(-76, 0, 0),
            inner=19,
            outer=37,
            fog=0.24,
        )
    for z in (-13.95, -10, -5.35, -0.77, 1.44):
        prop(s, hall, 'RibbonCanopy', z=z)
    for x, z, _ in tables:
        prop(s, hall, 'Votives', x, 0.79, z, 23, 0.63)
    prop(s, hall, 'Wreath', -8.08, 0, 2.91, -43)
    prop(s, hall, 'Wreath', 6.64, 0, 3.75, 28)
    prop(s, hall, 'RoseSpray', 7.48, 1.32, 2.71, 45, 0.63)


def casket(s, parent, height):
    prop(s, parent, 'Casket', y=height)
    prop(s, parent, 'RoseSpray', 0, height + 0.662, 0.33, 90, 1.37)


def church(s, root, motion):
    nave = s.group('The service', root, (CHAPEL, 0, 0))
    prop(s, nave, 'Nave')
    prop(s, nave, 'RoseWindow', 0, 7.12, 7.72, scale=1.16)
    prop(s, nave, 'Bier', z=1.08)
    casket(s, s.group('In the aisle', nave, (0, 0, 1.08)), 0.72)
    for z in (-12, -8, -4, 0, 4, 7.1):
        prop(s, nave, 'RibVault', z=z)
    rng = random.Random(150)
    for side in (-1, 1):
        for x in (3.07, 4.28):
            prop(s, nave, 'Lancet', side * x, 1.52, 7.6, scale=0.77)
        for z in (-10, -6, -2, 2, 5.6):
            prop(s, nave, 'Lancet', side * 5.19, 2.26, z, 90 * side)
        prop(s, nave, 'Wreath', side * 1.62, 0, 2.52, side * 15, 1.19)
        prop(s, nave, 'Candelabrum', side * 2.71, 0.57, 4.78, side * 12, 1.33)
        prop(s, nave, 'Candelabrum', side * 0.93, 0, 1.12, side * 45, 0.96)
        prop(s, nave, 'Votives', side * 0.87, 1.62, 5.33)
        prop(s, nave, 'RoseSpray', side * 1.05, 0.01, -0.03, side * 36)
        for j in range(8):
            z = -1.71 - 1.29 * j
            prop(s, nave, 'Pew', side * 3, 0, z)
            prop(s, nave, 'VigilLantern', side * 1.49, 0.94, z, scale=0.68)
            for i in range(3):
                if i == 0 and 1 <= j <= 4:
                    aisle_seat(s, nave, side, j, z)
                    continue
                if rng.random() < 0.41:
                    continue
                relative = rng.choice(
                    [
                        'Grandmother',
                        'Auntwiththecardigan',
                        'Neighbour',
                        'Greatuncle',
                        'Cousininlaw',
                        'Theminister',
                        'OldLegionfriend',
                    ]
                )
                place(
                    s,
                    nave,
                    'Mourner',
                    LOCAL + 'People/Seated_' + relative + '.obj',
                    (side * (2.02 + 0.79 * i), 0, z - 0.113),
                    -side * 5,
                    motion['Breathe'],
                    rng.uniform(0.62, 0.95),
                )
        for z in (-8, -3, 2):
            prop(s, nave, 'CandleWheel', side * 2.6, 4.77, z)
            s.box('Suspension', nave, (side * 2.6, 7.14, z), (0.026, 4.77, 0.026), (0.05, 0.04, 0.03))
            s.light('Chandelier', nave, (side * 2.6, 3.86, z), 'Point', (1, 0.6, 0.37), 52, 5.1, fog=0.36)
        s.light(
            'Through the lancets',
            nave,
            (side * 4.95, 5, 0.64),
            'Spot',
            MOON,
            350,
            10,
            rot=(41, -side * 90, 0),
            inner=12,
            outer=28,
        )
        s.light('Flames beside the bier', nave, (side * 0.98, 1.56, 0.86), 'Point', CANDLE, 7, 2.7, fog=0.32)
    s.light('Reflected skylight', nave, (0, 5.8, -3.25), 'Point', (0.54, 0.66, 1), 183, 12, fog=0.08)
    s.light('Altar', nave, (0, 4.75, 3), 'Spot', CANDLE, 81, 8, rot=(28, 0, 0), inner=18, outer=42)
    s.light(
        'Through the rose', nave, (0, 6.8, 6.96), 'Spot', (0.35, 0.39, 1), 570, 13, rot=(39, 180, 0), inner=12, outer=29
    )


def burial(s, yard, motion):
    lowering = s.entity('The committal', yard, (0, 0.23, 0))
    coffin = s.entity('On the straps', lowering)
    lowering.add(
        {
            'Type': 'Sequence',
            'Clip': motion['Lower'],
            'PlayOnStart': False,
            'Loop': False,
            'Bindings': [{'Slot': 'Body', 'Target': coffin.guid}],
        }
    )
    lowering.add({'Type': 'VenueStory', 'Flag': 'committal', 'Mode': 'Play', 'FadeSeconds': 0})
    casket(s, coffin, 0)
    for z in (-0.64, 0.64):
        for side in (-1, 1):
            s.box('Lowering strap', coffin, (side * 0.461, 0.015, z), (0.21, 0.025, 0.086), (0.08, 0.055, 0.043))
            s.box('Strap down the grave', yard, (side * 0.546, -0.78, z), (0.023, 2.03, 0.086), (0.08, 0.055, 0.043))
    for x, z, yaw in [(-.66, 2.56, -16), (1.28, 2.36, 28)]:
        prop(s, yard, 'Wreath', x, 0, z, yaw)
    prop(s, yard, 'RoseSpray', 0.18, 0.04, -1.66, 17)
    # A bowed head and a bent right arm, the umbrella rooted at the hand.
    family = [
        ('Daughter', 'Daughter_01', '01_C'),
        ('Uncle', 'ShopKeeper_01', '03_A'),
        ('Friend', 'Mother_01', '01_B'),
        ('Wife', 'Mother_02', '02_C'),
    ]
    for i, (name, body, atlas) in enumerate(family):
        x, z, yaw = [(1.36, -0.52, -73), (2.92, 0.61, -109), (-1.41, -0.31, 92), (-2.45, 1.19, 113)][i]
        person = s.entity(name, yard, (x, 0, z), (0, yaw, 0))
        hand = pay_respects(s, person, body, atlas, i)
        umbrella = prop(s, person, 'Umbrella', hand[0], 1.97 + 0.09 * (i % 2), hand[2], i * 19, 1.09)
        # The shell follows the Blender canopy's rim at local y=0.
        umbrella.add({
            'Type': 'ParticleSystem', 'SimulationSpace': 'World', 'Shape': 'Cone',
            'ShapeRadius': 0.71, 'EmitFromShell': True, 'ConeAngle': 81,
            'EmissionRate': 86, 'MaxParticles': 48, 'Lifetime': [0.16, 0.41],
            'Speed': [0.17, 0.54], 'Gravity': 1, 'Size': [0.01, 0.018], 'EndSize': 0.7,
            'StartColor': [0.7, 0.82, 1], 'StartColor2': [0.51, 0.65, 0.88],
            'EndColor': [0.56, 0.72, 0.91], 'Intensity': 1.04, 'StartAlpha': 0.69,
            'EndAlpha': 0, 'Alignment': 'Stretched', 'StretchFactor': 0.028,
            'Blend': 'Additive', 'SoftParticleDistance': 0.035,
        })
    s.light('Light on the faces', yard, (.08, 1.97, -.82), 'Point', (.96, .77, .62), 3.42, 3.62, fog=.06)
    s.light(
        'Last light',
        yard,
        (0.72, 3.4, -2.25),
        'Spot',
        (0.96, 0.73, 0.57),
        69,
        6.5,
        rot=(49, -14, 0),
        inner=12,
        outer=32,
        fog=0.27,
    )


PUFF = 'Assets/Venues/StoryHighway/Textures/AL_Puff.png'


def mist(s, yard, pos, width, height, opacity, tint, yaw=0):
    # A few long, translucent banks remain at low quality when volumetric fog is off.
    mat = {
        'Type': 'StandardMaterial',
        'DiffuseColor': [0, 0, 0],
        'RenderMode': 1,
        'Opacity': opacity,
        'BlendMode': 0,
        'FaceMode': 2,
        'Textures': {'Diffuse': {'Path': PUFF}},
        'EmissiveColor': list(tint),
        'EmissiveIntensity': 1,
    }
    e = s.entity('Mist bank', yard, pos, (0, yaw, 0), (width, height, 1))
    e.add(
        {
            'Type': 'Model',
            'ModelPath': LOCAL + 'Mist.obj',
            'Compact': True,
            'Parts': {'Mist.obj#0/Mist#0/@#0': {'CastShadows': False, 'Material': mat}},
        }
    )


def graveyard(s, root, motion):
    yard = s.group('The churchyard', root, (YARD, 0, 0))
    prop(s, yard, 'GravePlot')
    mist(s, yard, (0, 4, 58), 118, 72, 0.98, (0.3, 0.39, 0.48))
    mist(s, yard, (0, 2, 28), 57, 18, 0.84, (0.21, 0.31, 0.42))
    mist(s, yard, (0, 2.7, 12.4), 41, 12, 0.44, (0.29, 0.39, 0.47))
    for side in (-1, 1):
        mist(s, yard, (side * 15, 2, 3), 39, 11, 0.65, (0.25, 0.35, 0.4), 90)
        for i, z in enumerate((-4.7, -0.72, 3.8, 8.3)):
            mist(s, yard, (side * (8 - i), 0.47, z), 8 + i, 1.3 + 0.43 * i, 0.58, (0.29, 0.42, 0.5), side * 9)
    mist(s, yard, (0, 0.26, 2.93), 7, 1.44, 0.32, (0.38, 0.45, 0.52))
    s.light('Cold fill', yard, (0.45, 6, -4), 'Point', (0.58, 0.73, 0.91), 238, 15, fog=0.09)
    s.light('Stonework', yard, (5.7, 11, 7.28), 'Point', (0.56, 0.68, 1), 540, 18, fog=0.07)
    prop(s, yard, 'BellTower', z=16)
    prop(s, yard, 'RoseWindow', 0, 7.76, 14.59)
    for side in (-1, 1):
        prop(s, yard, 'Lancet', side * 4.79, 2.37, 15.8)
        prop(s, yard, 'VigilLantern', side * 2.06, 0.45, 13.97, scale=1.85)
        for x in (4, 8, 12, 16, 20, 24):
            prop(s, yard, 'ChurchyardRail', side * x, 0, 10.94)
        for z in (-14, -10, -6, -2, 2, 6, 10):
            prop(s, yard, 'ChurchyardRail', side * 18, 0, z, 90)
        for z in (4.24, 10.94):
            x = 1.83 * side
            prop(s, yard, 'VigilLantern', x, 0, z, scale=1.12)
            s.light('Path lantern', yard, (x, 0.56, z), 'Point', CANDLE, 5, 2.8)
        s.light('Porch light', yard, (side * 2.1, 1.55, 13.65), 'Point', CANDLE, 23, 5)
    rng = random.Random(1951)
    for side in (-1, 1):
        for row in range(6):
            for i in range(6):
                x = side * (3.35 + 2.43 * i + rng.uniform(-0.42, 0.42))
                z = -7.4 + 3.23 * row + rng.uniform(-0.49, 0.49)
                kind = rng.choice(['Headstone', 'Headstone', 'CelticCross', 'Ledger', 'Obelisk'])
                prop(s, yard, kind, x, -0.03, z, rng.uniform(-14, 14), rng.uniform(0.72, 1.33))
                prop(s, yard, 'Overgrowth', x, 0, z - 0.25, rng.uniform(-24, 24))
                if rng.random() < 0.15:
                    prop(s, yard, 'RoseSpray', x, 0.08, z - 0.39, 7, 0.63)
        for i in range(24):
            x = side * rng.uniform(7.2, 29)
            z = rng.uniform(12, 33)
            prop(s, yard, 'Yew', x, 0, z, rng.randrange(360), rng.uniform(0.9, 2.24))
        for x, z, k in [
            (6.54, 5.32, 1.11),
            (8.2, -2.6, 0.97),
            (11, 11, 1.67),
            (17, 4, 1.16),
            (13.9, -9, 1.51),
            (23, -3, 1.6),
            (26, 14, 1.73),
            (10, -14, 1.25),
        ]:
            prop(s, yard, 'WinterOak', x * side, -0.03, z, rng.randrange(360), k)
    # Long sight lines into blue-grey distance fog, with colder banks moving between the stones.
    for i, (z, width, height) in enumerate([(7, 29, 0.38), (-2, 22, 0.22), (16, 55, 1.1)]):
        bank = s.entity('Drifting mist', yard, (0, height, z))
        bank.add(
            {
                'Type': 'ParticleSystem',
                'Simulation': 'CPU',
                'SimulationSpace': 'World',
                'Looping': True,
                'Shape': 'Box',
                'BoxSize': [width, 0.48, 6],
                'Lifetime': [8, 14],
                'Speed': [0.03, 0.18],
                'Size': [2.8, 5.4],
                'EndSize': 1.55,
                'Gravity': 0,
                'NoiseStrength': 0.19,
                'NoiseFrequency': 0.23,
                'AngularVelocity': [-7, 7],
                'StartColor': [0.24, 0.36, 0.5],
                'StartColor2': [0.17, 0.26, 0.42],
                'EndColor': [0.18, 0.28, 0.4],
                'StartAlpha': 0.112 if i != 1 else 0.043,
                'EndAlpha': 0,
                'FadeIn': 0.17,
                'SoftParticleDistance': 0.68,
                'Blend': 'Alpha',
                'Lit': False,
                'EmissionRate': 8,
                'MaxParticles': 116,
                'Texture': PUFF,
            }
        )
    # A low moon behind the spire. The sky stays out of the indoor venue's light rig.
    s.box(
        'Winter moon',
        yard,
        (-15, 21, 46),
        (9, 9, 9),
        MOON,
        shape='Sphere',
        emissive=(0.68, 0.83, 1),
        emissive_intensity=2.68,
        shadows=False,
    )
    s.light(
        'Moonlight',
        yard,
        (-5, 10, 8),
        'Spot',
        (0.5, 0.68, 0.95),
        1100,
        24,
        rot=look_rotation((-5, 10, 8), (0, 0, -0.4)),
        inner=18,
        outer=46,
    )
    burial(s, yard, motion)
    return yard


def downpour(s, yard):
    # The box rotates with the drops. Allow for its tilt when calculating the
    # longest fall, and start upwind so the streaks land over the target area.
    def curtain(name, x, z, width, depth, top, bottom, tilt, rate, size, alpha):
        slope = math.radians(tilt)
        half_rise = width * math.sin(slope) / 2
        fall = top - bottom
        # End the central strip at canopy height, with the runoff taking over.
        speed = [13, 13] if bottom else [12, 14]
        lifetime = (fall if bottom else fall + half_rise) / (speed[0] * math.cos(slope))
        pos = (x + fall * math.tan(slope), top, z)
        rain = s.entity(name, yard, pos, (0, 0, 180 - tilt))
        rain.add({
            'Type': 'ParticleSystem', 'Simulation': 'GPU', 'SimulationSpace': 'World',
            'Shape': 'Box', 'BoxSize': [width, 0.16, depth], 'Looping': True,
            'EmissionRate': rate, 'MaxParticles': math.ceil(rate * (lifetime + 0.1)),
            'Lifetime': [lifetime, lifetime], 'Speed': speed, 'Gravity': 0, 'Drag': 0,
            'NoiseStrength': 0.35, 'Size': size, 'EndSize': 0.88,
            'StartColor': [0.59, 0.73, 0.91], 'StartColor2': [0.39, 0.54, 0.75],
            'EndColor': [0.55, 0.69, 0.84], 'Intensity': 0.83,
            'StartAlpha': alpha, 'EndAlpha': alpha * 0.67, 'FadeIn': 0.09,
            'Alignment': 'Stretched', 'StretchFactor': 0.028, 'Blend': 'Additive',
            'CameraFadeDistance': 3.8, 'SoftParticleDistance': 0.12,
        })

    curtain('Rain over the path', 0, 8.2, 25, 12.4, 13, 0, 9, 6700, [0.015, 0.029], 0.38)
    curtain('Rain in the foreground', -1, -6.2, 17, 9.6, 7.5, 0, 11, 6900, [0.01, 0.018], 0.32)
    curtain('Rain over the umbrellas', 0, 0.3, 6, 3.4, 9, 2.08, 7, 890, [0.01, 0.02], 0.34)

    # A short, upward spray marks the ground, leaving the open grave clear.
    for side in (-1, 1):
        curtain('Rain over the stones', side * 6.5, 0.3, 7, 3.4, 9, 0, 10, 715, [0.01, 0.021], 0.3)
        spray = s.entity('Rain hitting the turf', yard, (side * 4.1, 0.025, -0.8))
        spray.add({
            'Type': 'ParticleSystem', 'Simulation': 'GPU', 'SimulationSpace': 'World',
            'Shape': 'Box', 'BoxSize': [6.9, 0.012, 13], 'Looping': True,
            'EmissionRate': 940, 'MaxParticles': 320, 'Lifetime': [0.11, 0.21],
            'Speed': [0.63, 1.32], 'Gravity': 1, 'Drag': 0.4,
            'Size': [0.023, 0.045], 'EndSize': 0.25, 'Alignment': 'Stretched', 'StretchFactor': 0.053,
            'StartColor': [0.68, 0.78, 0.93], 'StartColor2': [0.45, 0.61, 0.74],
            'EndColor': [0.48, 0.6, 0.77], 'Intensity': 1.2, 'StartAlpha': 0.66,
            'EndAlpha': 0, 'FadeIn': 0.02, 'SoftParticleDistance': 0.025, 'Blend': 'Additive',
        })

    # Shallow pools catch the moon and the amber light along the path.
    for x, z, width, depth, yaw in [
        (-1.73, -1.78, 1.65, 0.7, 21), (1.77, -1.4, 1.95, 0.86, -13),
        (-2.66, 2.61, 2.31, 1.28, -18), (2.14, 3.46, 1.63, 1.15, 26),
        (-1.55, -5.17, 2.61, 1.2, 12), (2.05, -4.46, 2.35, 1.28, -22),
    ]:
        pool = s.entity('Standing water', yard, (x, 0, z), (0, yaw, 0))
        # Break up the shoreline with shallower lobes on opposite banks.
        bank = 1 if yaw > 0 else -1
        for dx, dz, w, h, d in [(0, 0, 1, 0.018, 1), (-0.31, 0.22, 0.49, 0.013, 0.68),
                               (0.4, -0.12, 0.38, 0.011, 0.51)]:
            s.box('Wet ground', pool, (dx * width, 0, bank * dz * depth), (w * width, h, d * depth),
                  (0.26, 0.37, 0.355), rough=0.19, metallic=0.18, shadows=False, shape='Sphere')
        ripples = s.entity('Raindrop rings', pool, (0, 0.012, 0))
        ripples.add({
            'Type': 'ParticleSystem', 'SimulationSpace': 'World', 'Looping': True,
            'Shape': 'Box', 'BoxSize': [width * 0.67, 0.001, depth * 0.52],
            'EmissionRate': 24, 'MaxParticles': 16, 'Lifetime': [0.24, 0.48],
            'Size': [0.042, 0.067], 'EndSize': 5, 'Alignment': 'Horizontal',
            'Speed': [0, 0], 'Gravity': 0, 'NoiseStrength': 0, 'SoftParticleDistance': 0,
            'StartColor': [0.55, 0.73, 0.91], 'StartColor2': [0.38, 0.54, 0.76],
            'EndColor': [0.47, 0.6, 0.77], 'Intensity': 1.35, 'StartAlpha': 0.72,
            'EndAlpha': 0, 'Blend': 'Additive', 'Texture': 'Assets/Venues/StoryLegion/Textures/Ripple.png',
        })


def cameras(s, parent):
    # Absolute venue positions keep the director independent of the sets' local origins.
    def shot(tag, origin, eye, aim, fov):
        def world(p):
            return (origin + p[0], p[1], p[2])

        s.camera_spot(tag, parent, world(eye), world(aim), 'Custom', fov, tag)

    aisle = ((0, 1.41, -9.5), (0, 3.32, 4.5), 48)
    tower = ((-1.65, 2.33, -10.61), (0, 7.81, 13), 65)
    flowers = ((-2.3, 1.51, -1.6), (0, 1.41, 1), 39)
    stones = ((-6.4, 1.17, -4.1), (-1, 1.48, 2.56), 45)
    for tag, x, framing in [
        ('nave', CHAPEL, aisle),
        ('bell-tower', YARD, tower),
        ('roses', CHAPEL, flowers),
        ('churchyard', YARD, stones),
    ]:
        shot('cutaway/' + tag, x, *framing)

    def move(flag, x, hold, start, end):
        shot(f'story/{flag}/{hold}/calm/lights', x, *start)
        shot(f'story/{flag}/end', x, *end)

    move('service', CHAPEL, '8/leadl', aisle, ((0, 1.96, -4.4), (0, 2.94, 4.48), 51))
    move('last_roses', CHAPEL, '6/leadl', flowers, ((-1.1, 1.96, -1.08), (0, 1.38, 0.94), 34))
    move('churchyard', YARD, '7/leadr', tower, ((1.28, 3.03, -7.52), (0, 3.52, 5.65), 54))
    move(
        'committal',
        YARD,
        '9/leadr',
        ((-1.78, 1.48, -4.36), (0.36, 0.93, 0.14), 42),
        ((-1.85, 1.53, -3.68), (0.83, 1.18, -0.18), 42),
    )
    move('back_to_kit', 0, '5', ((-1.33, 2.48, 7.57), (0.2, 1.18, 3.4), 58), ((-1.21, 2.04, 7.41), (0, 1.66, 6.1), 54))
    move('remembrance', CHAPEL, '6/leadl', ((2.38, 2.42, -2.55), (0, 4.17, 6), 57), aisle)
    move('winter_oaks', YARD, '6/leadr', ((-1.55, 1.59, -5.64), (0, 2.53, 6.79), 46), tower)
