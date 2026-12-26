#!/usr/bin/env python3
"""Writes Assets/Venues/StoryDriveIn/: story set 09, "Midnight at the FM Drive In".

    python3 -B Tools/Venues/make_story_drive_in.py [--textures]

A gravel lot terraced down toward a forty-foot screen at midnight. The band plays on a plywood
deck built against the projection booth in the middle of the lot: the drummer on a hybrid kit, the
festival's electronic artist at the Keys spot. The festival sends the set out over FM, so the
screen shows the station card until the last song puts the live kit feed up there.

Story flags (Design/Story-Mode-Setlists.json, s09-drive-in):
  headlights_on      every car's headlights, beams and tail lights come on together
  quilt_at_hatch     the pair under the quilt in the backwards hatchback; the pickup's cargo lamp, the thermos
  quilt_on_roof      the quilt moves to the hatchback's roof; the pair dance in the gravel and on the screen
  shadows_on_screen  a patch of dancers in the projector beam; their raised arms on the screen
  hands_on_screen    the station card cuts to the live kit feed; forty-foot sticks cross it

Deterministic: rerun = same bytes. Pictures: story_drive_in_textures.py (run with --textures).
Props: story_drive_in_meshes.py. Parked cars baked by blender_story_drive_in.py.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(__file__))
from venuegen import Scene, look_rotation, venue_folder, vec, _r, write_venue_json  # noqa: E402
from story_afterlife_people import actor, arm, leg, ftrack, track, clip  # noqa: E402
import story_drive_in_meshes as M  # noqa: E402

ID = 'StoryDriveIn'
TEX = 'Assets/Venues/StoryDriveIn/Textures/'
VM = 'Assets/Models/Venue/'
BY = 'Assets/Venues/Backyard/Models/'
MOTION = 'Assets/Venues/StoryDriveIn/Motion/'

AMBER = (1.0, .62, .25); WARM = (1.0, .78, .52); PINK = (1.0, .12, .55)
CYAN = (.1, .85, 1.0); VIOLET = (.55, .25, 1.0); RED = (1.0, .1, .06); HEAD = (1.0, .93, .78)

# Ground: terraces stepping down toward the screen (+z). (z_back, z_front, y)
TERRACES = [(-60, -33, 2.0), (-33, -24.5, 1.5), (-24.5, -16, 1.0), (-16, -7.5, .5), (-7.5, 11, 0.0),
            (11, 19, -.4), (19, 27, -.8), (27, 70, -1.2)]
SCREEN_Z = 40.0
SCREEN_W, SCREEN_H, SCREEN_BOTTOM = 46.0, 19.6, 6.0
SCREEN_C = (0.0, SCREEN_BOTTOM + SCREEN_H / 2, SCREEN_Z)
DECK_Y = 1.0
DRUMMER = (0.8, DECK_Y, 3.3)
KEYS = (-4.0, DECK_Y, 2.2)
PORT = (0.0, 3.35, 11.25)


def ground_y(z):
    for z0, z1, y in TERRACES:
        if z0 <= z < z1:
            return y
    return TERRACES[-1][2]


# ---- material helpers -------------------------------------------------------------------------

def mat(e):
    for c in e.components:
        if c.get('Type') == 'Mesh':
            return c['Material']


def textured(e, name, tile=(1, 1), glow=0.0):
    m = mat(e)
    m['DiffuseColor'] = [1.0, 1.0, 1.0]
    m['Textures'] = {'Diffuse': {'Path': TEX + name + '.png'}}
    if glow:
        m['Textures']['Emissive'] = {'Path': TEX + name + '.png'}
        m['EmissiveColor'] = [1.0, 1.0, 1.0]
        m['EmissiveIntensity'] = _r(glow)
    m['Tiling'] = [_r(tile[0]), _r(-tile[1])]
    m['Offset'] = [0.0, _r(tile[1])]
    return e


def glow(s, name, parent, pos, size, colour, power, shape='Cube', rot=(0, 0, 0)):
    return s.box(name, parent, pos, size, colour, rot=rot, emissive=colour, emissive_intensity=power, shadows=False, shape=shape)


def additive(s, name, parent, model, pos, rot, scale, colour, power):
    """A light shaft: the unit frustum with an additive, unlit, see-through material."""
    e = s.entity(name, parent, pos, rot, scale)
    part = {'CastShadows': False, 'Material': {'Type': 'StandardMaterial', 'RenderMode': 1, 'BlendMode': 2, 'FaceMode': 2,
            'DiffuseColor': [0.0, 0.0, 0.0], 'Roughness': 1.0, 'Opacity': 1.0,
            'EmissiveColor': vec(colour), 'EmissiveIntensity': _r(power)}}
    name_ = os.path.basename(model)
    e.add({'Type': 'Model', 'ModelPath': model, 'Compact': True,
           'Parts': {f'{name_}#0/{name_[:-4]}#0/@#0': part}})
    return e


def bar(s, name, parent, a, b, w, colour, **kw):
    L = math.dist(a, b)
    c = tuple((a[i] + b[i]) / 2 for i in range(3))
    return s.box(name, parent, c, (w, w, L), colour, rot=look_rotation(a, b), **kw)


def world(s, group, pivot):
    """A child of a story group that cancels its pivot, so props under it are placed in venue space."""
    return s.entity('(venue frame)', group, tuple(-v for v in pivot))


def seq(entity, clip, bindings, speed=1.0):
    entity.add({'Type': 'Sequence', 'Clip': MOTION + clip + '.sequence', 'PlayOnStart': True, 'Loop': True,
                'Speed': _r(speed), 'Bindings': [{'Slot': k, 'Target': v.guid} for k, v in bindings.items()]})


def write_clips():
    # Beats own the animation of the performers and their shadows. The two
    # different arm motions keep the neighbours from moving in unison.
    for name, side in [('Bounce', 'Left'), ('Pump', 'Right')]:
        other = 'Right' if side == 'Left' else 'Left'
        def movement(prop, a, b, c, d):
            return ftrack(prop, [(0, a), (11, b), (22, c), (33, d), (44, a)], 'SmoothStep')
        clip(ID, name, 44, [
            movement('Crouch', .02, .135, .045, .105),
            movement('Side', -9, -4, 9, 3), movement('Turn', 12, 0, -12, 0),
            movement(side+'Arm.Raise', 158, 109, 154, 92),
            movement(side+'Arm.Elbow', 14, 68, 26, 75),
            movement(other+'Arm.Raise', 44, 65, 110, 72),
            movement(other+'Arm.Elbow', 78, 90, 50, 68)])
    for name, sign in [('LookLeft', -1), ('LookRight', 1)]:
        clip(ID, name, 128, [ftrack('HeadTurn', [(0, 0), (41, 0), (55, sign*50),
                                                (91, sign*42), (105, 0), (128, 0)], 'SmoothStep'),
                            ftrack('HeadTilt', [(0, 0), (75, sign*8), (128, 0)], 'SmoothStep')])
    # Slightly out of phase with one another. Keep the bottoms behind the mask.
    clip(ID, 'ShadowBob', 28, [track('Position', [(0, (0, 0, 0)), (10, (0, .68, 0)),
                                                (19, (0, .09, 0)), (28, (0, 0, 0))], 'SmoothStep')])
    clip(ID, 'ShadowCross', 720, [track('Position', [(0, (-16, 0, 0)), (360, (16, 0, 0)),
                                                   (720, (-16, 0, 0))], 'SmoothStep')])
    clip(ID, 'Stroke', 28, [track('Rotation', [(0, (0, 0, 0)), (6, (0, 0, -6)),
                                               (22, (0, 0, 0)), (28, (0, 0, 0))], 'SmoothStep')])


CAST = [('Son_01', '01_B'), ('Daughter_01', '04_C'), ('Rigged', '03_A'), ('Mother_02', '02_C'),
        ('ShopKeeper_01', '03_B'), ('Mother_01', '01_A'), ('Son_01', '04_A'), ('Daughter_01', '02_B')]


def dancer(s, parent, label, index, pos, yaw, phase):
    figure = actor(s, parent, label, *CAST[index % len(CAST)], pos, yaw,
                   motion=MOTION + ('Bounce' if index % 2 else 'Pump') + '.sequence', speed=0,
                   Height=1 - .025 * (index % 4), LeftArm=arm(156, 21, grip=.83),
                   RightArm=arm(64, 16, grip=.6), LeftLeg=leg(12), RightLeg=leg(10),
                   Nod=-8, Mouth=.2 + .11 * (index % 3))
    figure.add({'Type': 'VenueBeat', 'SyncSequence': True, 'Offset': [0, 0, 0], 'Every': 2,
                'Phase': _r(phase), 'Nod': 11})


def silhouette(s, parent, label, pos, height, style, speed):
    root = s.entity(label, parent, pos)
    body = s.entity('Body', root)
    s.prop('Outline', body, M.shadow(style), (0, 0, 0), scale=height)
    seq(root, 'ShadowBob', {'Body': body}, speed)


# ---- the lot ----------------------------------------------------------------------------------

def build_ground(s, parent):
    for i, (z0, z1, y) in enumerate(TERRACES):
        if i:
            z0 += .65
        lower = i + 1 < len(TERRACES)
        zf = z1 - .65 if lower else z1
        e = s.slab(f'Gravel terrace {i + 1}', parent, -70, 70, y - 1.2, y, z0, zf, (.55, .52, .46), rough=1)
        textured(e, 'Gravel', ((140) / 6, (zf - z0) / 6))
        mat(e)['DiffuseColor'] = [.62, .6, .55]
        if lower:
            y2 = TERRACES[i + 1][2]
            drop = y - y2
            L = math.hypot(1.3, drop)
            ang = math.degrees(math.atan2(drop, 1.3))
            r = s.box(f'Ramp {i + 1}', parent, (0, (y + y2) / 2 - .5*1.3/L, z1-.5*drop/L), (140, 1.0, L), (.5, .48, .43), rot=(ang, 0, 0), rough=1)
            textured(r, 'Gravel', (140 / 6, .3))
            mat(r)['DiffuseColor'] = [.62, .6, .55]
    # Grass verges and the dark beyond the lot.
    s.slab('Field beyond', parent, -400, 400, -3.6, -1.6, -400, 400, (.03, .045, .03), rough=1)


def build_cars(s, parent, lamps, rng):
    """Leave the middle lane open for the crowd and an aisle behind each row.
    The light cue switches in place, so it cannot sweep lamps across the lot."""
    cars = []
    head = s.story('Headlights on', lamps, 'headlights_on', True, 0)
    for row, (label, z) in enumerate([('Row D', -37.1), ('Row C', -28.7), ('Row B', -20.1), ('Row A', -11.7),
                                     ('Front 1', 15), ('Front 2', 23), ('Front 3', 31)]):
        group = s.group(label, parent)
        y = ground_y(z)
        for i, x in enumerate([-19.8, -16, -12.2, -8.4, -4.6, 4.6, 8.4, 12.2, 16, 19.8]):
            if row == 6 and abs(x) > 18:
                continue
            kind = None
            yaw = rng.uniform(-4, 4)
            model = rng.choice([key for key in M.CARS if not cars or key != cars[-1]['model']])
            paint = rng.choice(M.CARS[model])
            if label == 'Row A' and x == -8.4:
                kind, model, paint, yaw = 'hatch', 'Civic', 'teal', 180
            elif label == 'Row A' and x == -12.2:
                kind, model, paint, yaw = 'pickup', 'C10', 'rust', 0
            elif label == 'Row A' and x == -4.6:
                model, paint = 'Civic', 'powder'
            pos = (x, y, z) if kind else (x + rng.uniform(-.16, .16), y, z + rng.uniform(-.12, .12))
            path = 'Assets/Venues/StoryDriveIn/Models/' + M.car_name(model, paint, kind == 'hatch') + '.obj'
            e = s.entity(f'{label} {paint} {model}', group, pos, (0, yaw, 0))
            e.add({'Type': 'Model', 'ModelPath': path, 'Compact': True})
            cars.append(dict(pos=pos, label=label, kind=kind, model=model))
            info = M.FLEET[model]
            hx, hy, hz = info['Headlamp']
            tx, ty, tz = info['TailLamp']
            g = s.entity(f'Lamps {label} {x:+.1f}', head, pos, (0, yaw, 0))
            for side in (-1, 1):
                glow(s, 'Sealed beam', g, (side * hx, hy, hz + .034), (.21, .19, .052), HEAD, 5.8, 'Sphere')
                glow(s, 'Tail lamp', g, (side * tx, ty, tz - .039), (.21, .104, .044), RED, 2.7)
            if (row + i) % 3 == 0 or kind:
                s.light('Headlight throw', g, (0, hy + .08, hz + .16), 'Spot', (1, .77, .42), 153, 10,
                        rot=look_rotation((0, hy, 0), (0, -.4, 6)), inner=18, outer=33, fog=.25)
    return cars


def build_posts(s, parent, cars):
    post = M.speaker_post()
    g = s.group('Speaker posts', parent)
    rows = {}
    for c in cars:
        rows.setdefault(c['label'], []).append(c)
    for label, cs in rows.items():
        cs.sort(key=lambda c: c['pos'][0])
        for a, b in zip(cs, cs[1:]):
            if b['pos'][0] - a['pos'][0] > 5 or a['kind'] == 'hatch':
                continue
            x = (a['pos'][0] + b['pos'][0]) / 2
            s.prop('Speaker post', g, post, (x, a['pos'][1], a['pos'][2] + .7), 0)


# ---- the booth and the deck --------------------------------------------------------------------

def board(s, label, parent, texture, pos, width, height, power=.7, yaw=0):
    sign = s.box(label, parent, pos, (width, height, .044), (1, 1, 1), rot=(0, yaw, 0), shadows=False)
    return textured(sign, texture, glow=power)


CREAM = (.79, .64, .43)
ENAMEL = (.64, .064, .025)
AQUA = (.04, .24, .24)
TUBE = (.12, .88, .7)


def sign_tower(s, parent, x, y, z, size, yaw=0):
    g = s.entity('Starlite neon', parent, (x, y, z), (0, yaw, 0), (size,)*3)
    if yaw:
        # Second face toward the lot, visible above the terraces.
        board(s, 'Starlite reverse', g, 'Marquee', (0, 2.81, .21), 9, 2.13, 1.4, 180)
        board(s, 'Tonight reverse', g, 'Letterboard', (0, 1.05, .19), 7.76, 1.065, .82, 180)
    for sx in (-1, 1):
        s.box('Galvanised leg', g, (sx * 2.75, .24, .0), (.12, .48, .12), (.2, .22, .24))
    s.box('Changeable copy case', g, (0, 1.05, 0), (7.94, 1.24, .32), ENAMEL)
    board(s, 'Tonight', g, 'Letterboard', (0, 1.05, -.19), 7.76, 1.065, .58)
    s.box('Neon case', g, (0, 2.81, 0), (9.15, 2.25, .36), AQUA)
    board(s, 'Starlite Drive-In', g, 'Marquee', (0, 2.81, -.21), 9, 2.13, 1.16)
    for h in (1.67, 3.96):
        s.box('Baked enamel rim', g, (0, h, 0), (9.36, .073, .56), ENAMEL)
        glow(s, 'Hot glass', g, (0, h, -.295), (9.27, .038, .032), (1, .16, .056), 2.4)
    for sx in (-1, 1):
        for i in range(8):
            glow(s, 'Marquee bulb', g, (sx*4.55, 1.84+i*.275, -.215), (.116, .116, .1), WARM, 3.5, 'Sphere')


def build_booth(s, parent):
    g = s.group('Projection booth', parent)
    # Walls stop at the reveals. Behind the performers the room, projectionist
    # and reels are visible through actual windows in the building.
    def wall(label, x0, x1, y0, y1, z0, z1):
        e = s.slab(label, g, x0, x1, y0, y1, z0, z1, CREAM)
        textured(e, 'Block', (max(x1 - x0, z1 - z0) / 2.6, (y1 - y0) / 2.6))
    for a, b in [(-6.5, -5.9), (-2.9, 1.94), (5.9, 6.5)]:
        wall('Pier', a, b, 1.0, 4.2, 4.5, 4.75)
    for a, b in [(-5.9, -2.9), (1.94, 5.9)]:
        wall('Apron', a, b, 1, 2.0, 4.5, 4.75)
        wall('Lintel', a, b, 3.35, 4.2, 4.5, 4.75)
        s.slab('Terrazzo sill', g, a-.04, b+.04, 1.97, 2.04, 4.27, 4.49, CREAM)
        for i in range(5):
            s.box('Brass window frame', g, (a+(b-a)*i/4, 2.68, 4.6), (.054, 1.36, .12), AQUA)
        glow(s, 'Fluorescent bar', g, ((a+b)/2, 3.38, 5.4), (b-a-.2, .06, .1), WARM, 2.2)
    for x in (-6.36, 6.36):
        wall('Side wall', x-.14, x+.14, 0, 4.2, 4.75, 10.72)
    wall('Port wall', -6.5, 6.5, 0, 4.2, 10.72, 11)
    s.slab('Projection floor', g, -6.22, 6.22, 0, 1, 4.75, 10.72, AQUA)
    s.slab('Roof', g, -6.9, 6.9, 4.2, 4.45, 3.97, 11.4, AQUA)
    for z in (3.95, 11.42):
        s.box('Streamlined fascia', g, (0, 4.29, z), (14.2, .4, .27), ENAMEL)
        glow(s, 'Turquoise rim', g, (0, 4.23, z + (-.15 if z < 5 else .15)), (14.12, .065, .044), TUBE, 1.8)
    for h in (1.19, 1.4, 3.56, 3.71):
        s.box('Glazed tile band', g, (0, h, 4.47), (13.05, .105, .035), AQUA if h < 3 else ENAMEL)
    # A real door, with a round porthole and a brass kick plate.
    s.box('Jamb', g, (-1.72, 2.2, 4.41), (1.27, 2.4, .15), AQUA)
    s.box('Fire door', g, (-1.72, 2.16, 4.29), (1.06, 2.32, .075), ENAMEL)
    s.box('Kick plate', g, (-1.72, 1.22, 4.23), (.99, .36, .01), CREAM, metallic=.45)
    s.box('Pull handle', g, (-1.33, 2.08, 4.165), (.04, .36, .09), CREAM, metallic=.65)
    s.box('Porthole rim', g, (-1.72, 2.72, 4.215), (.59, .59, .065), CREAM, shape='Sphere')
    glow(s, 'Fire glass', g, (-1.72, 2.72, 4.187), (.49, .49, .059), WARM, 1, 'Sphere')
    for x in (-4.85, 3.9):
        s.light('Booth practical', g, (x, 3.45, 6.75), 'Point', (1, .62, .28), 56, 5, fog=.15)
        s.prop('Projector', g, M.booth_details(), (x, 1, 5.42), 90)
        actor(s, g, 'Crew on the late shift', 'Mother_01' if x < 0 else 'Rigged', '02_A',
              (x+.87, 1, 5.52), -122, LeftArm=arm(32, 12, 67), RightArm=arm(62, 12, 33),
              HeadTurn=27, Nod=6).add({'Type': 'VenueBeat', 'Offset': [0, 0, 0], 'Nod': 9, 'Every': 2})
        s.prop('Film shipping case', g, VM+'RoadCase.obj', (x-.48, 1, 7.1), 19)
    for x in (0, 1.2):
        s.box('Projection port hood', g, (x, PORT[1], 11.1), (.74, .62, .18), AQUA)
        glow(s, 'Carbon arc', g, (x, PORT[1], 11.21), (.45, .37, .09), HEAD, 4, 'Sphere')
    sign_tower(s, g, 0, 4.45, 4.85, .94)
    s.light('Marquee spill', g, (0, 5.9, 3.4), 'Point', (1, .5, .22), 38, 7, fog=.15)
    # Offset mast keeps the centre of the movie screen clear.
    s.prop('FM mast', g, M.fm_mast(15), (18.5, 0, 6), 30)
    glow(s, 'Mast beacon', g, (18.5, 16.2, 6), (.28, .28, .28), RED, 5, 'Sphere')
    s.prop('Uplink dish', g, VM+'UplinkDish.obj', (-4.6, 4.45, 9.6), 160)
    s.prop('Roof AC unit', g, VM+'RooftopCondenser.obj', (-2.8, 4.45, 9.7), 90)


def build_deck(s, parent):
    g = s.group('The deck (where the band plays)', parent)
    PLY = (.62, .46, .3)
    s.slab('Deck top', g, -7.2, 7.2, DECK_Y - .12, DECK_Y, -1.6, 4.5, PLY, rough=.9)
    s.slab('Deck skirt', g, -7.2, 7.2, 0, DECK_Y - .12, -1.6, -1.5, (.03, .03, .035))
    for x in (-7.15, 7.15):
        s.slab('Deck skirt side', g, x - .05, x + .05, 0, DECK_Y - .12, -1.5, 4.5, (.03, .03, .035))
    glow(s, 'LED edge', g, (0, DECK_Y - .02, -1.62), (14.4, .05, .04), CYAN, 3.0)
    s.slab('Stair', g, 6.0, 7.0, 0, .33, -2.2, -1.9, (.45, .34, .24))
    s.slab('Stair', g, 6.0, 7.0, 0, .66, -1.9, -1.6, (.45, .34, .24))
    # PA stacks either side.
    for x in (-8.3, 8.3):
        for h in (0, 1.6, 3.2):
            s.prop('PA cabinet', g, VM + 'TourBassBin.obj', (x, h, -.6), 180, 1.6)
    s.prop('Rug under the kit', g, VM + 'DrumRug.obj', (DRUMMER[0], DECK_Y-.013, 2.3), 0, 1.0)
    # The hybrid kit's electronics: a sample pad on a stand, the laptop on a flight case, trigger
    # module, the kit-cam on its tripod that ends up on the screen.
    dx, _, dz = DRUMMER
    s.box('Pad stand', g, (dx - 1.65, DECK_Y + .45, dz - .7), (.04, .9, .04), (.2, .2, .22))
    pads = s.entity('Trigger module', g, (dx-1.65, DECK_Y+.95, dz-.7), (-18, 20, 0))
    s.box('Sample pad', pads, (0, 0, 0), (.42, .06, .32), (.08, .08, .09))
    for i in range(3):
        for j in range(3):
            glow(s, 'Pad', pads, ((i-1)*.13, .039, (j-1)*.09), (.1, .012, .07),
                 (CYAN, PINK, AMBER)[(i + j) % 3], 1.6)
    s.prop('Laptop case', g, VM + 'FlightCaseWide.obj', (dx - 2.0, DECK_Y, dz + .1), 70, 1.0)
    s.box('Laptop base', g, (dx - 2, DECK_Y + .62, dz + .1), (.36, .025, .26), (.12, .12, .13), rot=(0, 70, 0))
    glow(s, 'Laptop screen', g, (dx - 1.88, DECK_Y + .76, dz + .13), (.34, .22, .015), (.45, .7, 1.0), 1.2, rot=(-10, 70 + 90, 0))
    s.prop('Kit-cam tripod', g, VM + 'CameraTripod.obj', (dx + 2.3, DECK_Y, dz - 1.6), -55, 1.0)
    glow(s, 'Tally light (live)', g, (dx + 2.3, DECK_Y + 1.62, dz - 1.6), (.06, .06, .06), RED, 6.0, 'Sphere')
    s.prop('Cable coil', g, VM + 'CableCoil.obj', (dx + 1.6, DECK_Y, dz + .8), 30)
    s.prop('Power distro', g, VM + 'PowerDistro.obj', (5.9, DECK_Y, 3.9), -90, .8)
    # The electronic artist's rig at the Keys spot: a folding table of boxes and a rack behind.
    kx, _, kz = KEYS
    s.slab('Gear table', g, kx - 2.2, kx - 1.2, DECK_Y + .78, DECK_Y + .82, kz - .6, kz + .6, (.1, .1, .11))
    for x in (kx - 2.15, kx - 1.25):
        for z in (kz - .55, kz + .55):
            s.box('Table leg', g, (x, DECK_Y + .39, z), (.03, .78, .03), (.3, .3, .32))
    for i, col in enumerate((PINK, CYAN, VIOLET)):
        s.box('Drum machine', g, (kx - 1.7, DECK_Y + .86, kz - .35 + i * .35), (.36, .06, .28), (.1, .1, .11))
        for j in range(4):
            glow(s, 'Step', g, (kx - 1.82 + j * .08, DECK_Y + .895, kz - .42 + i * .35), (.05, .01, .04), col, 2.5)
    s.prop('Synth rack', g, VM + 'RoadRack.obj', (kx - .3, DECK_Y, kz + 1.6), 0, 1.0)
    glow(s, 'Rack LEDs', g, (kx - .3, DECK_Y + .9, kz + 1.25), (.5, .05, .02), (.3, 1.0, .5), 1.4)
    for x, z, yaw in ((-6.6, 3.6, 0), (6.4, 3.0, 0)):
        s.prop('Road case', g, VM + 'RoadCase.obj', (x, DECK_Y, z), yaw, 1.0)
    s.prop('Cooler', g, VM + 'Cooler.obj', (-6.4, DECK_Y, 1.0), 20)
    return g


def build_screen(s, parent, marks, story_root):
    g = s.group('The screen', parent)
    lattice = M.screen_lattice(SCREEN_W, SCREEN_H, SCREEN_BOTTOM - ground_y(SCREEN_Z), 3.4)
    s.prop('Screen tower', g, lattice, (0, ground_y(SCREEN_Z), SCREEN_Z + .15), 0)
    # Black masking border just outside the picture.
    cx, cy, cz = SCREEN_C
    hw, hh = SCREEN_W / 2, SCREEN_H / 2
    ink = (.02, .02, .025)
    s.slab('Masking top', g, -hw - .45, hw + .45, cy + hh, cy + hh + .45, cz - .05, cz + .12, ink)
    s.slab('Masking bottom', g, -hw - .45, hw + .45, cy - hh - .45, cy - hh, cz - .05, cz + .12, ink)
    s.slab('Masking left', g, -hw - .45, -hw, cy - hh, cy + hh, cz - .05, cz + .12, ink)
    s.slab('Masking right', g, hw, hw + .45, cy - hh, cy + hh, cz - .05, cz + .12, ink)
    s.slab('Screen house', g, -9, 9, ground_y(SCREEN_Z), 3.0, cz + .6, cz + 4.0, (.5, .48, .44))
    s.screen('Live kit feed', marks, SCREEN_C, SCREEN_W, SCREEN_H, 'Stage', 1.6)
    # Until the last song, the station card fills the screen (a panel in front of the feed).
    card = s.story('FM station card (until the kit feed takes over)', story_root, 'hands_on_screen', False, 0, (cx, cy, cz - .32))
    c = s.box('88.9 FM card', card, (0, 0, 0), (SCREEN_W, SCREEN_H, .04), (1, 1, 1), shadows=False)
    textured(c, 'FMCard', glow=1.55)
    blue = s.story('The card lights the lot blue', story_root, 'hands_on_screen', False, 1.6, (0, 10, 40))
    blue = world(s, blue, (0, 10, 40))
    s.light('Screen spill (station card)', blue, (0, 13, 35), 'Spot', (.42, .62, 1.0), 10100, 66,
            rot=look_rotation((0, 13, 35), (0, 0, -10)), inner=40, outer=70, fog=.1)
    warm = s.story('The kit feed lights the lot warm', story_root, 'hands_on_screen', True, 1.6, (0, 10, 40))
    warm = world(s, warm, (0, 10, 40))
    s.light('Screen spill (kit feed)', warm, (0, 13, 35), 'Spot', (1.0, .78, .6), 12400, 66,
            rot=look_rotation((0, 13, 35), (0, 0, -10)), inner=40, outer=70, fog=.1)
    return g


def build_beam(s, story_root):
    frustum = M.beam()
    cx, cy, cz = SCREEN_C
    L = math.dist(PORT, (cx, cy, cz))
    rot = look_rotation(PORT, (cx, cy, cz))
    pitch = math.radians(rot[0])
    hw, hh = SCREEN_W / 2, SCREEN_H / 2 * math.cos(pitch)
    a = s.story('Projector beam (station card blue)', story_root, 'hands_on_screen', False, 1.6, PORT)
    additive(s, 'Beam to the screen', a, frustum, (0, 0, 0), rot, (hw, hh, L), (.35, .55, 1.0), .03)
    additive(s, 'Beam core', a, frustum, (0, 0, 0), rot, (hw * .55, hh * .55, L), (.5, .7, 1.0), .02)
    b = s.story('Projector beam (kit feed)', story_root, 'hands_on_screen', True, 1.6, PORT)
    additive(s, 'Beam to the screen', b, frustum, (0, 0, 0), rot, (hw, hh, L), (1.0, .85, .65), .03)
    additive(s, 'Beam core', b, frustum, (0, 0, 0), rot, (hw * .55, hh * .55, L), (1.0, .9, .75), .02)


def build_story(s, root, cast, cars):
    hx, hy, hz = next(c['pos'] for c in cars if c['kind'] == 'hatch')
    px, py, pz = next(c['pos'] for c in cars if c['kind'] == 'pickup')
    # Gate the pair in a single step. Scaling a whole group at the transition
    # used to slide bodies and quilts through the glass.
    at_hatch = s.story('The last two seats', root, 'quilt_at_hatch', fade=0, pos=(hx, hy, hz+2),
                       unless='quilt_on_roof')
    for i, sign in enumerate((-1, 1)):
        actor(s, at_hatch, 'Sharing the quilt', *CAST[i], (sign*.29, .147, .029), -sign*7,
              stance='Seated', SeatHeight=.6, Side=-sign*4, Bow=5, Nod=-10,
              motion=MOTION + ('LookRight' if i == 0 else 'LookLeft') + '.sequence',
              LeftArm=arm(hand=(-.23, .934, .385), pole=(-1, -1, 0)),
              RightArm=arm(hand=(.23, .934, .385), pole=(1, -1, 0)))
    s.prop('Patchwork across their knees', at_hatch, M.quilt(False), (0, 0, 0))
    props = s.story('Pickup lamp', root, 'quilt_at_hatch', fade=0)
    s.prop('Thermos', props, M.thermos(), (hx-1.24, hy+.45, hz+1.72))
    s.prop('Cooler of pop', props, VM+'Cooler.obj', (hx-1.19, hy, hz+1.69))
    s.prop('Paper cup', props, VM+'BeerCup.obj', (hx-1.4, hy+.45, hz+1.65))
    glow(s, 'Cargo lamp', props, (px, py+1.9, pz-.65), (.36, .1, .1), WARM, 6)
    s.light('Cargo lamp spill', props, (px+.6, py+2, pz-1.2), 'Point', WARM, 57, 5, fog=.12)
    s.light('Light off the screen', props, (hx-.85, hy+2.04, hz+3.94), 'Point', (.61, .79, 1), 26, 4.8, fog=0)
    roof = s.story('The quilt on the roof', root, 'quilt_on_roof', fade=0, pos=(hx, hy, hz))
    s.prop('Patchwork over the gutters', roof, M.quilt(True), (0, 0, 0))
    dancer(s, roof, 'His first step', 0, (1.41, 0, -.64), 24, .08)
    dancer(s, roof, 'The reply', 1, (2.32, 0, .58), -36, .62)
    s.light('Tailgate radio glow', roof, (1.89, 2.83, 1.77), 'Point', WARM, 28, 6.5, fog=.12)
    # The projected bodies have their own depth lanes in front of the slide.
    # None of the paper cutouts share a plane with a neighbour or the video.
    base = SCREEN_BOTTOM-.79
    cross = s.story('Their shadows cross the screen', root, 'quilt_on_roof', fade=0, unless='shadows_on_screen')
    walk = s.entity('Crossing', cross, (0, base, SCREEN_Z-.74))
    body = s.entity('Body', walk)
    silhouette(s, body, 'His shadow', (-1.75, 0, 0), 6.5, 'Cap', 1)
    silhouette(s, body, 'Her shadow', (1.75, 0, -.33), 5.9, 'Wave', 1.06)
    seq(walk, 'ShadowCross', {'Body': body})
    sh = s.story('Giant shadows', root, 'shadows_on_screen', fade=0, unless='hands_on_screen')
    beam_patch = s.story('Dancers in front of the projector', cast, 'shadows_on_screen', fade=0)
    rng = random.Random(99)
    for i in range(9):
        x = -16.3 + i * 4.02 + rng.uniform(-.4, .4)
        silhouette(s, sh, f'Raised arms {i + 1}', (x, base, SCREEN_Z-.66-.325*(i % 4)),
                   rng.uniform(6.8, 8.9), ('Wave', 'Cap', 'Fan')[i % 3], rng.uniform(.9, 1.15))
        x = (i % 3 - 1) * 1.43 + rng.uniform(-.11, .11)
        z = 13.32 + (i // 3) * 1.32 + rng.uniform(-.15, .15)
        dancer(s, beam_patch, f'In the beam {i + 1}', i+3, (x, ground_y(z), z),
               rng.uniform(-39, 39), rng.random())
    sticks = s.story('Giant sticks on the screen', root, 'hands_on_screen', fade=0)
    for side in (-1, 1):
        pivot = s.entity('Grip', sticks, (side*12.3, 7.14, SCREEN_Z-.7+side*.15), (0, 0, side*49))
        stroke = s.entity('Stroke', pivot)
        s.prop('Turned hickory', stroke, M.stick(), (0, 0, 0), scale=22.3)
        seq(pivot, 'Stroke', {'Body': stroke}, 1+.04*side)


def snack_bar(s, parent):
    g = s.entity('Late-night snack bar', parent, (-15, 0, -.5), (0, -16, 0))
    s.slab('Lower tile', g, -4, 4, 0, 1.1, 0, .42, AQUA)
    s.slab('Kitchen floor', g, -4, 4, 0, .27, .42, 3.1, AQUA)
    for x in (-3.73, 3.73):
        s.box('Pillar', g, (x, 1.94, 1.55), (.54, 1.52, 3.1), CREAM)
    s.slab('Kitchen wall', g, -3.46, 3.46, .27, 2.7, 2.92, 3.1, CREAM)
    s.slab('Canopy', g, -4.6, 4.6, 2.7, 2.97, -1.28, 3.55, ENAMEL)
    s.slab('Counter lip', g, -3.74, 3.74, 1.1, 1.18, -.47, .5, CREAM)
    glow(s, 'Fluorescent tubes', g, (0, 2.64, -.65), (6.99, .076, .12), WARM, 1.8)
    glow(s, 'Neon return', g, (0, 2.84, -1.31), (9.12, .055, .032), TUBE, 2.6)
    board(s, 'Snack Bar', g, 'SnackBar', (0, 3.61, -1.1), 6.04, 1.284, 1.1)
    for x in (-2.76, 2.76):
        board(s, 'Menu', g, 'Menu', (x, 1.94, .76), 1.28, 1.28, .72)
        s.light('Sodium strip', g, (x*.65, 2.43, -.96), 'Point', WARM, 34, 5, fog=.15)
    s.prop('Hot dogs', g, VM+'CounterWarmer.obj', (-1.35, 1.18, .04), 180)
    s.prop('Cash register', g, VM+'CounterTill.obj', (.65, 1.18, -.19), 157)
    for i in range(4):
        s.prop('Soft drink', g, VM+'BeerCup.obj', (1.22+i*.17, 1.18, -.23))
    s.light('Arcade bounce', g, (.6, 2.21, -3.03), 'Point', (.26, .76, .78), 17, 5, fog=0)
    worker = actor(s, g, 'Order up', 'Mother_02', '03_B', (1.23, .27, .56), 180, Bow=16,
                   LeftArm=arm(57, 12, 22), RightArm=arm(14, 9, 53))
    worker.add({'Type': 'VenueBeat', 'Offset': [0, 0, 0], 'Every': 4, 'Nod': 12})
    for i, (x, z, yaw) in enumerate([(1.34, -.96, -9), (.51, -1.76, 38), (-.62, -1.44, 41)]):
        guest = actor(s, g, 'Waiting for fries', *CAST[3+i], (x, 0, z), yaw,
                      LeftArm=arm(22, 12, 49), RightArm=arm(62 if i == 0 else 15, 12, 23))
        guest.add({'Type': 'VenueBeat', 'Offset': [0, 0, 0], 'Every': 2, 'Nod': 10, 'Phase': i*.23})


def build_surroundings(s, parent, rng):
    g = s.group('Beyond the lot', parent)
    fence = M.fence_run(40.0)
    for x0 in (-40, 0, 40):
        s.prop('Lot fence (back)', g, fence, (x0, 2.0, -52), 0)
        s.prop('Lot fence (screen end)', g, fence, (x0, -1.2, 56), 0)
    for z in (-32, 8, 48):
        for x in (-48, 48):
            s.prop('Lot fence (side)', g, fence, (x, ground_y(z), z), 90)
    for i in range(46):
        side = i % 2
        if i < 30:
            x = (-1 if side else 1) * rng.uniform(52, 75)
            z = rng.uniform(-60, 70)
        else:
            x = rng.uniform(-80, 80)
            z = rng.choice((rng.uniform(62, 80), rng.uniform(-80, -60)))
        s.prop('Treeline', g, BY + 'GardenTree.obj', (x, -1.6, z), rng.uniform(0, 360), rng.uniform(1.6, 2.6))
    for x, z, sx, sy, sz in [(-120, 160, 120, 30, 40), (40, 190, 160, 42, 50), (170, 120, 90, 26, 40),
                                             (-180, 60, 70, 22, 60), (180, -40, 60, 18, 60)]:
        s.box('Hills', g, (x, -6, z), (sx * 2, sy * 2, sz * 2), (.018, .026, .03), shape='Sphere', rough=1, shadows=False)
    # The town over the hill.
    for i in range(40):
        x = rng.uniform(-150, -40); z = rng.uniform(140, 170); y = rng.uniform(4, 14)
        glow(s, 'Town light', g, (x, y, z), (.5, .4, .3), (1, .75, .4) if i % 3 else (.6, .8, 1), 4.0)
    # The entry road and its lamps, along the left side.
    for z in (-44, -26, -4, 16):
        s.prop('Lot lamp', g, BY + 'StreetLamp.obj', (-30.5, ground_y(z), z), 90, 1.3)
        s.light('Lot lamp light', g, (-30.0, ground_y(z) + 5.6, z), 'Point', (1, .66, .32), 110, 14)
    # Roadside sign, box office and a pair of candy-striped clearance posts.
    sign_tower(s, g, -21.7, 3.56, -42.6, 1.51, -11)
    for x in (-25.85, -17.55):
        s.box('Pylon', g, (x, 3.55, -42.6), (.31, 3.1, .31), ENAMEL)
    s.box('Footing', g, (-21.7, 3.55, -42.6), (9.4, .27, 1.98), CREAM)
    for x in (-27.8, -16):
        for j in range(5):
            s.box('Striped bollard', g, (x, 2.12+.24*j, -43), (.19, .24, .19), CREAM if j%2 else ENAMEL)
    s.box('Ticket office', g, (-22.1, 2.65, -43.5), (2.8, 1.3, 1.4), AQUA)
    glow(s, 'Cashier glass', g, (-22.1, 3.67, -43.5), (2.74, .74, 1.38), WARM, .65)
    s.box('Awning', g, (-22.1, 4.12, -43.5), (3.55, .16, 2.1), ENAMEL)
    s.light('Entrance', g, (-23, 5.22, -45.78), 'Point', WARM, 104, 10, fog=.18)
    # The pole lamps form staggered pools of light looking back from the stage.
    for row, z in enumerate((-11.7, -20.1, -28.7, -37.1)):
        y = ground_y(z)
        for side in (-1, 1):
            x = side * ((17.9, 14.1, 6.5, 6.5) if side < 0 else (6.5, 14.1, 6.5, 17.9))[row]
            pos = (x, y, z-.24)
            pole = s.group('Mercury lamp standard', g, pos)
            s.box('Pole', pole, (0, 2.65, 0), (.105, 5.3, .105), AQUA)
            bar(s, 'Crook', pole, (0, 5.22, 0), (-side*.81, 5.59, 0), .105, AQUA)
            s.box('Enamel hood', pole, (-side*.84, 5.54, 0), (.78, .145, .45), AQUA)
            glow(s, 'Opal glass', pole, (-side*.84, 5.43, 0), (.58, .21, .39), WARM, 3.7, 'Sphere')
            s.light('Parking lamp', pole, (-side*.84, 5.17, 0), 'Point',
                    (1, .57, .28) if row%2 else (.45, .82, 1), 212, 13, fog=.52)
    for x, y, z in [(-26, 0, .6), (-28, 2, -38), (-26, -.8, 22)]:
        s.box('Exit pole', g, (x, y+1.7, z), (.14, 3.4, .14), AQUA)
        board(s, 'Exit arrow', g, 'Exit', (x, y+3.4, z-.26), 3.42, 1.31, .82, -26)
    snack_bar(s, g)
    s.prop('Artist bus', g, VM + 'TourBus.obj', (13.5, 0, 4.2), 0)
    s.prop('Broadcast truck', g, VM + 'Truck.obj', (-12.8, 0, 6.65), 180)
    s.prop('Satellite dish', g, VM + 'UplinkDish.obj', (-12.8, 3.75, 6.22), 200)
    for x in (-24, 24):
        for z in (-6, 9):
            s.prop('Festival flag', g, VM + ('FlagA.obj' if x < 0 else 'FlagB.obj'), (x, 0, z), 0, 1.6)


def build_towers(s, parent):
    tower = M.light_tower(9.0)
    g = s.group('Light towers', parent)
    spots = [(-24, -2.5), (24, -2.5), (-24, -22), (24, -22), (-24, 20), (24, 20)]
    for x, z in spots:
        s.prop('Light tower', g, tower, (x, ground_y(z), z), 0)
        for lamp in (-1, 0, 1):
            s.prop('PAR can', g, VM+'FloodLight.obj', (x+lamp, ground_y(z)+9.1, z),
                   (150 if x>0 else -150) + lamp*10, 1.3)
    return [(x, ground_y(z) + 9.0, z) for x, z in spots]


def build_festoons(s, parent):
    g = s.group('Festoons', parent)
    runs = [((-6.8, 4.7, 4.3), (-24, 8.5, -2.5), 1.4, 16), ((6.8, 4.7, 4.3), (24, 8.5, -2.5), 1.4, 16),
            ((-24, 8.5, -2.5), (-24, 8.5, -22), 1.6, 14), ((24, 8.5, -2.5), (24, 8.5, -22), 1.6, 14)]
    cols = (WARM, AMBER, WARM, TUBE, AMBER)
    for k, (a, b, sag, n) in enumerate(runs):
        def at(t):
            return tuple(a[i] + (b[i] - a[i]) * t - (4 * t * (1 - t) * sag if i == 1 else 0) for i in range(3))
        prev = a
        for i in range(1, n + 1):
            p = at(i / n)
            bar(s, 'Festoon wire', g, prev, p, .025, (.05, .05, .05), shadows=False)
            prev = p
            m = at((i - .5) / n)
            glow(s, 'Festoon bulb', g, (m[0], m[1] - .15, m[2]), (.16, .2, .16), cols[(i + k) % len(cols)], 3.7, 'Sphere')


def build_lights(s, parent, towers):
    g = s.group('Show lights', parent)
    s.light('Moon over the screen', g, (20, 60, 120), 'Directional', (.55, .65, 1.0), 2.6, rot=(32, 196, 0), shadows=True, show='Static')

    def spot(n, pos, to, col, power, reach, inner, outer, role, group=0):
        s.light(n, g, pos, 'Spot', col, power, reach, rot=look_rotation(pos, to), inner=inner, outer=outer, show=role, group=group)
    dx, dy, dz = DRUMMER
    kx, ky, kz = KEYS
    # Follow spots from the back of the lot and from the booth's roof.
    spot('Follow: drummer (from the back terrace)', (0, 9.5, -38), (dx, dy + 1.2, dz), (1, .95, .85), 24200, 58, 3.5, 6.5, 'Spot', 0)
    spot('Follow: electronics (from the back terrace)', (-3, 9.5, -38), (kx, ky + 1.2, kz), (.95, .9, 1.0), 21300, 58, 3.5, 6.5, 'Spot', 1)
    spot('Key: drummer from above', (dx + 1.5, 4.0, dz - 3.0), (dx, dy + 1.0, dz), (1, .85, .7), 140, 8, 20, 38, 'Spot', 2)
    # Washes along the front of the booth roof, pointing down at the deck.
    wash_cols = (PINK, CYAN, VIOLET, AMBER, PINK, CYAN, VIOLET, AMBER)
    for i in range(8):
        x = -5.6 + i * 1.6
        spot(f'Deck wash {i + 1}', (x, 4.4, 4.0), (x * .8, DECK_Y, 0.8), wash_cols[i], 223, 8, 24, 46, 'Wash', i % 3)
    # Beams: the booth roof throws them over the lot; the towers sweep the cars.
    for i in range(8):
        x = -6.2 + i * (12.4 / 7)
        s.prop('Moving head', g, VM+'FloodLight.obj', (x, 4.45, 4.55), 180-x*2.2, 1.18)
        to = (x * 3.0, 9 + (i % 2) * 6, -40)
        spot(f'Roof beam {i + 1}', (x, 4.95, 4.6), to, (CYAN, PINK, VIOLET, (1, 1, 1))[i % 4], 5900, 65, 1.5, 3.5, 'Beam', i % 2)
    for i, (x, y, z) in enumerate(towers):
        to = (x * .3, 0, z + (8 if z < 0 else -8))
        spot(f'Tower beam {i + 1}', (x, y + .3, z), to, (PINK, CYAN, VIOLET)[i % 3], 6000, 40, 2.5, 5, 'Beam', i % 2)
    for i, (x, y, z) in enumerate(towers[:4]):
        s.light(f'Tower strobe {i + 1}', g, (x * .97, y + .1, z), 'Point', (1, 1, 1), 1800, 30, show='Strobe', group=i)
    for i, x in enumerate((-4.5, 4.5)):
        s.light(f'Roof strobe {i + 1}', g, (x, 5.0, 4.4), 'Point', (.9, .95, 1), 900, 18, show='Strobe', group=i)
    for i, x in enumerate((-5.4, -1.8, 1.8, 5.4)):
        spot(f'Deck blinder {i + 1}', (x, DECK_Y + .3, -1.4), (x * 1.6, 1.2, -16), (1, .78, .5), 1400, 20, 22, 48, 'Blinder', i % 2)


def build_crowd(s, marks):
    # A strip reserved for the skinned front row keeps the procedural crowd
    # and the stair treads clear, even with a crowd size override.
    for i in range(10):
        x = (i - 4.5) * 1.14
        dancer(s, marks, f'At the stage {i+1}', i+1, (x, 0, -2.29-.12*(i%3)), -x*4, .17*i)
    floor = s.crowd('Dance floor', marks, (0, 0, -5.05), 13, 3.7, 49, .48, 0, 'Posed')
    floor.components[-1]['DanceFloor'] = True
    s.crowd('Beside the snack bar', marks, (-17.6, 0, -5.55), 5, 2.3, 12, .62)
    s.crowd('At the right stack', marks, (15.8, 0, -4.38), 9, 4.2, 38, .64, -28, 'Posed', outline='Rectangle')
    for label, z in [('A', -11.7), ('B', -20.1), ('C', -28.7), ('D', -37.1)]:
        s.crowd('Centre aisle '+label, marks, (0, ground_y(z), z-.28), 5, 5, 13, .76, posed_rows=2)
    s.crowd('Tailgate party', marks, (0, 2, -42.8), 40, 3.5, 58, .84)
    for z in (15, 23, 31):
        for side in (-1, 1):
            s.crowd('Outside aisle', marks, (side*23, ground_y(z), z), 2.42, 5.8, 10, .7, -side*17)
    s.crowd('Under the screen', marks, (0, -1.2, 36.55), 40, 3.2, 35, .56)


def build_cameras(s, marks, cars):
    g = s.group('Camera positions', marks)
    hatch = next(c for c in cars if c['kind'] == 'hatch')
    hx, hy, hz = hatch['pos']
    cams = [
        ('top-of-the-hill', 'Wide', (0, 9.1, -40), (0, 9.25, 21), 32),
        ('over-the-roofs', 'Crane', (-15.6, 9, -16), (-1.4, 4.12, 4), 37),
        ('back-terrace-long-lens', 'Desk', (2.5, 6.4, -40), (-1.1, 2.47, 2.8), 12),
        ('quilt-in-the-hatch', 'Custom', (hx-.81, hy+1.61, hz+4.53), (hx-.11, hy+1.12, hz+2.11), 41),
        ('quilt-on-the-roof', 'Custom', (hx+2.38, hy+2.37, hz+4.94), (hx+1.2, hy+1.06, hz+.16), 36),
        ('hillside-of-headlights', 'Custom', (5.26, 4.35, -4.34), (-3.26, 3.21, -21.31), 31),
        ('shadows-on-the-screen', 'Custom', (1.02, 2.47, 12), (-.3, 12.82, 40), 52),
        ('down-the-beam', 'Custom', (-9.1, 6.66, 6.9), (.16, 11.85, 39), 50),
        ('kit-and-pads', 'Close', (DRUMMER[0]+1.66, DECK_Y+1.84, DRUMMER[2]-2.4), (.73, 2.12, 2.8), 38),
        ('the-booth-from-the-flat', 'Custom', (-6.5, 2.86, -8), (-1.9, 3.65, 3.7), 48),
        ('cutaway/midnight-fries', 'Custom', (-10.42, 2.12, -5.72), (-14.51, 2.11, -.48), 41),
        ('cutaway/hands-in-the-air', 'Custom', (4.27, 2.37, -.81), (1.5, 1.36, -2.45), 46),
        ('cutaway/the-aisle', 'Custom', (0, 3.9, -22), (0, 4.24, 6), 32),
    ]
    # Ordinary cuts should never return to an empty hatch or unoccupied aisle.
    gates = {'quilt-in-the-hatch': s.story('Hatch coverage', g, 'quilt_at_hatch', fade=0, unless='quilt_on_roof'),
             'quilt-on-the-roof': s.story('Aisle coverage', g, 'quilt_on_roof', fade=0)}
    for tag, kind, eye, aim, fov in cams:
        s.camera_spot(tag, gates.get(tag, g), eye, aim, kind, fov, tag)
    # Cued moves hold the story action long enough to read behind the highway.
    for name, flag, end, aim, fov in [
            ('hillside-of-headlights', 'headlights_on/4', (7, 6, -3.2), (1.44, 2.6, -20), 36),
            ('quilt-in-the-hatch', 'quilt_at_hatch/5/leadl', (hx-.44, hy+1.38, hz+4.08), (hx, hy+1.2, hz+2.1), 35),
            ('quilt-on-the-roof', 'quilt_on_roof/5/leadr', (hx+2.12, hy+1.76, hz+3.74), (hx+1.63, hy+1.1, hz+.1), 41),
            ('shadows-on-the-screen', 'shadows_on_screen/5', (-1.26, 4.4, 11.8), (0, 11, 40), 46),
            ('down-the-beam', 'hands_on_screen/6', (-4.36, 7.62, 11.78), (0, 15.5, 40), 44)]:
        _, _, eye, start, lens = next(cam for cam in cams if cam[0] == name)
        s.camera_spot(name, g, eye, start, 'Custom', lens, 'story/'+flag)
        s.camera_spot(name+' landing', g, end, aim, 'Custom', fov, 'story/'+flag.split('/')[0]+'/end')
    walk = [((-23, 4.87, -51), (-21.6, 6.4, -42.6)), ((-15, 6.1, -49), (-19, 6, -41)),
            ((-10.5, 7.6, -46), (-8, 4, -29)), ((-5.5, 8.7, -42), (-1, 5, -3)),
            ((-2, 9.1, -38), (0, 7.3, 12)), ((.18, 8.43, -33), (0, 7.82, 20))]
    for i, (eye, aim) in enumerate(walk):
        tag = f'arrival/glide/{i+1:02}'
        s.camera_spot(tag, g, eye, aim, 'Custom', 49-i*2, tag)


def build():
    rng = random.Random(909)
    M.palette_mtl()
    write_clips()
    s = Scene('story-drive-in-v1')
    root = s.group('Midnight at the FM Drive In')
    ground = s.group('Gravel lot', root)
    lot = s.group('Parked cars', root)
    lamps = s.group('Car lamps', root)
    posts = s.group('Speaker posts', root)
    booth = s.group('Booth and deck', root)
    screen = s.group('Screen', root)
    story = s.group('Story', root)
    cast = s.group('People', root)
    lights = s.group('Lights', root)
    marks = s.group('Venue markers', root)
    build_ground(s, ground)
    cars = build_cars(s, lot, lamps, rng)
    build_posts(s, posts, cars)
    build_booth(s, booth)
    build_deck(s, booth)
    build_screen(s, screen, marks, story)
    build_beam(s, story)
    build_story(s, story, cast, cars)
    build_surroundings(s, root, rng)
    towers = build_towers(s, root)
    build_festoons(s, root)
    build_lights(s, lights, towers)
    s.info(marks, 'Midnight at the FM Drive In', 'Drumsmith', outdoor=True, room_back=-48, half_width=30, desk_z=-40,
           fog_color=(.036, .055, .096), haze=.36, sky_time=23.2, moon=1.32, fog_max_opacity=.5)
    s.spot(marks, 'Drummer', DRUMMER)
    s.spot(marks, 'Keys', KEYS, 12)
    build_crowd(s, marks)
    build_cameras(s, marks, cars)
    return s


def main():
    if '--textures' in sys.argv:
        import story_drive_in_textures
        story_drive_in_textures.main()
    folder = venue_folder(ID)
    scene = build()
    scene.write(os.path.join(folder, ID + '.lvl'))
    preview = 'Preview.jpg' if os.path.exists(os.path.join(folder, 'Preview.jpg')) else None
    write_venue_json(folder, 'Midnight at the FM Drive In', ID + '.lvl', preview=preview, ambience='Assets/Sounds/crowd.mp3')
    print(f'{len(scene.entities)} entities in {ID}')


if __name__ == '__main__':
    main()
