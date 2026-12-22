"""The west fence games table, a two-player rally and dancing on the pallets."""
import json
import math

from backyard_guests import guest, quat
from backyard_meshes import MODELS, geo, mesh_file, save


YARD = 'Assets/Venues/Backyard/'
PINK = (1, .055, .21)
ICE = (.055, .82, 1)
CENTRE = (-10.36, 0, -12.97)
TOP = .80
RACK_Z = 1.045


def cup(m, x, z):
    # Leave the mouth open so the ball can settle inside. Batch the twenty cups
    # with the table and keep the lip bright even in the shadows.
    profile = [(0, .040, 'wine'), (.02, .042, 'pink'), (.098, .055, 'wine'),
               (.105, .056, 'pink'), (.15, .062, 'white'), (.16, .062, 'white'),
               (.16, .056, 'wine'), (.137, .054, 'wine')]
    for i in range(10):
        a, b = i*math.tau/10, (i+1)*math.tau/10
        def v(t, y, r):
            return (x+r*math.cos(t), TOP+y, z+r*math.sin(t))
        for (y, r, ink), (h, w, _) in zip(profile, profile[1:]):
            m.face([v(b, y, r), v(a, y, r), v(a, h, w), v(b, h, w)], ink)
    m.tube((x, TOP+.135, z), (x, TOP+.137, z), .054, .054, 'wine', 10)


def table():
    m = geo.Mesh('PongTable', 'Folding trestles, a hand-painted plywood court and two racks of cups.')
    m.box((0, TOP-.036, 0), (.94, .064, 2.44), 'wood_light')
    for side, paint, trim in [(-1, 'teal', 'aqua'), (1, 'navy', 'pink')]:
        m.box((0, TOP-.004, side*.61), (.94, .008, 1.22), paint)
        m.box((0, TOP+.001, side*1.177), (.89, .002, .025), 'canvas')
        m.box((side*.433, TOP+.001, 0), (.024, .002, 2.33), 'canvas')
        m.box((side*.467, TOP-.045, 0), (.021, .065, 2.44), 'rubber')
        for x in (-.36, .36):
            foot = (x, .024, side*1.04)
            m.tube(foot, (x, .75, side*.83), .023, .026, 'silver')
            m.tube((x, 0, side*1.044), (x, .066, side*1.025), .029, .029, 'rubber')
            m.beam((x, .38, side*.94), (x, .73, side*.47), .02, 'slate')
            m.box((x, .718, side*.82), (.075, .052, .135), 'rubber')
        m.tube((-.36, .26, side*.97), (.36, .26, side*.97), .017, .017, 'silver')
        for j in range(4):
            for i in range(4-j):
                cup(m, (i-(3-j)/2)*.14, side*(RACK_Z-.122*j))
        # Taped chevrons pointing toward the opposing end.
        for j in range(3):
            z = side*(.255+.095*j)
            for sx in (-1, 1):
                face = [(0, .804, z), (sx*.294, .804, z+side*.127),
                        (sx*.294, .804, z+side*.174), (0, .804, z+side*.047)]
                m.face(face if sx*side < 0 else face[::-1], 'white' if j == 0 else trim)
    for ink, radius, h in [('cream', .18, .803), ('navy', .145, .806), ('orange', .07, .809)]:
        m.tube((0, h-.002, 0), (0, h, 0), radius, radius, ink, 16)
    mesh_file(m, False)


def sign(s, parent, lit):
    m = geo.Mesh('PongBoard', 'A broken panel of fence, slapdash paint and two chalk tallies.')
    for side in (-1, 1):
        z = side*1.56
        m.box((-2.16, 1.485, z), (.10, 2.97, .11), 'wood_light')
        m.beam((-2.16, 1.03, z), (-2.90, .02, z), .083, 'wood')
        m.box((-2.30, .055, z), (1.45, .11, .15), 'wood')
        m.box((-2.06, 1.93, side*1.23), (.055, .34, .61), 'rubber')
        for i in range(4 if side < 0 else 3):
            a = side*1.23-.142+.092*i
            m.beam((-2.02, 1.83, a), (-2.02, 2.03, a+.025), .022, 'white')
        if side < 0:
            m.beam((-2.01, 2, -1.442), (-2.01, 1.86, -1.014), .021, 'white')
    for j, w in enumerate((3.53, 3.41, 3.58, 3.46, 3.51)):
        m.box((-2.06, 2.201+j*.161, 0), (.086, .158, w), 'navy' if j % 2 else 'peat')
    for side, ink in [(-1, 'aqua'), (1, 'pink')]:
        for i in range(3):
            z = side*(1.11+i*.158)
            m.beam((-1.994, 2.33, z), (-1.994, 2.71, z+.124), .072, ink)
        for y in (2.24, 2.78):
            m.tube((-2.024, y, side*1.57), (-2.001, y, side*1.57), .028, .028, 'silver', 6)
        lit('Tape light', geo.add(CENTRE, (-1.99, 2.17, side*.82)),
            (.021, .021, 1.61), ICE if side < 0 else PINK, 2.1, 'Cube')
    mesh_file(m, False)
    s.prop('Both teams claim the lead', parent, YARD+'Models/PongBoard.obj', (0, 0, 0))

    # Draw once as a single continuous-looking piece of bent rope light.
    rope = geo.Mesh('PongNeon', 'Flexible tubing clipped to the slats above the tally.')
    letters = [
        [(0, 0), (0, 1), (.76, 1), (1, .86), (1, .61), (.76, .48), (0, .48)],
        [(0, .15), (0, .85), (.2, 1), (.8, 1), (1, .85), (1, .15), (.8, 0), (.2, 0), (0, .15)],
        [(0, 0), (0, 1), (1, 0), (1, 1)],
        [(.98, .84), (.78, 1), (.20, 1), (0, .82), (0, .18), (.20, 0), (1, 0), (1, .49), (.53, .49)]]
    for j, stroke in enumerate(letters):
        path = [(-1.971, 2.30+.455*v, -.90+j*.48+.344*u+.032*v) for u, v in stroke]
        for a, b in zip(path, path[1:]):
            rope.tube(a, b, .026, .026, 'pink', 6)
    mesh_file(rope, False)
    material = {'Type': 'StandardMaterial', 'DiffuseColor': PINK,
                'EmissiveColor': (1, .135, .29), 'EmissiveIntensity': 2.9}
    s.entity('Pong in lights', parent).add({
        'Type': 'Model', 'ModelPath': YARD+'Models/PongNeon.obj', 'Compact': True,
        'Parts': {'PongNeon.obj#0/PongNeon#0/@#0': {'CastShadows': False, 'Material': material}}})


def figure(s, parent, label, look, pos, yaw):
    body = s.entity(label, parent, pos, (0, yaw, 0))
    def part(name, at, anchor):
        return s.prop(name, anchor, f'Assets/Models/People/Crowd/{look}/{name}.obj', at)
    part('Legs', (0, 0, 0), body)
    spine = part('Torso', (0, .8763, 0), body)
    head = part('Head', (0, .5727, -.0242), spine)
    left = part('ArmL', (-.191, .5141, -.0484), spine)
    right = part('ArmR', (.191, .5141, -.0484), spine)
    return spine, head, left, right


def animate(node, name, frames, channels, speed=1):
    tracks, bindings = [], []
    for slot, target, field, poses in channels:
        bindings.append({'Slot': slot, 'Target': target.guid})
        # Keep the scene posed when sequences are paused in the editor.
        target.components[0][field] = list(poses[0][1])
        keys = [{'Frame': frame,
                 'Value': quat(v) if field == 'Rotation' else [*(round(a, 6) for a in v), 0],
                 'Interpolation': 'SmoothStep' if field == 'Rotation' else 'Linear'}
                for frame, v in poses]
        tracks.append({'Binding': slot, 'Component': 'Transform', 'Property': field, 'Keys': keys})
    clip = {'Version': 1, 'Name': name, 'FrameRate': 30, 'DurationFrames': frames, 'Tracks': tracks}
    save(MODELS.parent/'Motion'/(name+'.sequence'), json.dumps(clip, indent=1)+'\n')
    node.add({'Type': 'Sequence', 'Clip': YARD+'Motion/'+name+'.sequence', 'PlayOnStart': True,
              'Loop': True, 'Speed': speed, 'Bindings': bindings})


# One turn from the ball landing in a cup to the throw at the other end.
# Frame, spine pitch, throwing shoulder pitch / roll, head pitch, free arm pitch.
# The second player is left-handed so both shots are on the camera side.
TURN = 74
PICKUP = 15
RELEASE = 50
POSES = [
    (0, 8, -23, 19, 25, -22),
    (9, 15, -64, 12, 23, -12),
    (PICKUP, 18, -75, 0, 17, -8),
    (23, 6, -86, 0, 6, -30),
    (33, 0, -74, 0, 9, -40),
    (41, -5, -53, 0, 14, -57),
    (46, -3, -72, 0, 9, -38),
    (RELEASE, 5, -104, 0, -9, -13),
    (55, 9, -126, 4, -20, 8),
    (62, 6, -104, 14, -9, -12),
    (TURN, 8, -41, 22, 7, -48),
    (84, -8, -151, -26, -8, -158),
    (93, -5, -121, -32, 8, -132),
    (101, -4, -155, -20, 4, -161),
    (114, 0, -67, 24, 5, -56),
    (124, 5, -25, 22, -7, -21),
    (136, 0, -37, 28, -10, -26),
    (TURN*2, 8, -23, 19, 25, -22),
]


def palm(pitch, shoulder):
    # The forearm is straight during the underarm toss. Follow the centre of
    # the fingers in the same two rotations as the shoulder and spine.
    p, a = math.radians(pitch), math.radians(pitch+shoulder)
    return (.8763+.5141*math.cos(p)+.0484*math.sin(p)-.75*math.cos(a),
            .5141*math.sin(p)-.0484*math.cos(p)-.75*math.sin(a))


def rally(s, parent):
    channels = []
    floor_y, reach = palm(18, -75)
    distance = RACK_Z+reach
    for sign, name, look in [(1, 'Home', 'Rigged'), (-1, 'Away', 'Mother_01')]:
        spine, head, left, right = figure(s, parent, name, look, (.019, 0, -sign*distance),
                                         0 if sign == 1 else 180)
        throw, free = (right, left) if sign == 1 else (left, right)
        def keys(fn):
            poses = sorted(((p[0]+(TURN if sign < 0 else 0)) % (TURN*2), fn(p))
                           for p in POSES[:-1])
            return poses+[(TURN*2, poses[0][1])]
        channels.extend([
            (name+'Lean', spine, 'Rotation', keys(lambda p: (p[1], 0, 0))),
            (name+'Watch', head, 'Rotation', keys(lambda p: (p[4], sign*6, -sign*3))),
            (name+'Toss', throw, 'Rotation', keys(lambda p: (p[2], 0, sign*p[3]))),
            (name+'Cheer', free, 'Rotation', keys(lambda p: (p[5], 0, sign*(23 if p[5] < -90 else -14)))),
        ])
    # At rest the ball sits in the outside cup of row four. Follow the hand
    # from pickup to release, then use gravity over the flight to the same
    # cup on the opposite rack. Both players and the ball share one clock.
    path = [(0, (.21, floor_y, -RACK_Z))]
    for a, b in zip(POSES, POSES[1:]):
        if PICKUP <= a[0] < RELEASE:
            for frame in range(a[0], b[0]):
                t = (frame-a[0])/(b[0]-a[0])
                u = t*t*(3-2*t)
                y, z = palm(*(a[i]+(b[i]-a[i])*u for i in (1, 2)))
                path.append((frame, (.21, y, z-distance)))
    h, z = palm(5, -104)
    flight = (TURN-RELEASE)/30
    for frame in range(RELEASE, TURN):
        t = (frame-RELEASE)/(TURN-RELEASE)
        y = h+(floor_y-h)*t+4.905*flight**2*t*(1-t)
        path.append((frame, (.21, y, (z-distance)*(1-t)+RACK_Z*t)))
    path += [(frame+TURN, (x, y, -z)) for frame, (x, y, z) in path]
    path.append((TURN*2, path[0][1]))
    ball = s.box('Ping pong ball', parent, path[0][1], (.067,)*3, (1, .81, .37),
                 emissive=(1, .62, .17), emissive_intensity=1.6, shadows=False, shape='Sphere')
    channels.append(('Ball', ball, 'Position', path))
    animate(parent, 'PongRally', TURN*2, channels)


def dancers(s, parent):
    # Opposing shoulders lead each half-turn. A little delay on the wrists
    # leaves the light sticks hanging for a moment at the top of each swing.
    dance = [
        (0, (5, -12, -9), (9, 22, 12), (-154, 8, 34), (-57, -17, 24)),
        (7, (-6, 5, -2), (-14, -9, 7), (-168, 6, 18), (-113, -17, -23)),
        (14, (4, 15, 10), (11, -13, -12), (-78, 12, -24), (-156, -7, -33)),
        (21, (10, 8, 6), (2, -5, -4), (-34, -3, -21), (-109, -5, -24)),
        (28, (3, -11, -8), (8, 14, 9), (-135, -5, 32), (-162, 1, -22)),
        (35, (-9, -5, -2), (-12, 6, 3), (-177, 5, 19), (-169, -6, -28)),
        (42, (3, 14, 9), (8, -14, -11), (-141, 7, 31), (-155, 8, -34)),
        (49, (11, 7, 3), (-2, -4, 0), (-84, 8, -22), (-66, -9, 23))]
    for i, (name, look, pos, yaw, speed) in enumerate([
            ('Two pallets up', 'Mother_02', (-10.10, .391, 1.90), 125, 1.08),
            ('Dancing on the loading dock', 'Son_01', (-8.85, .391, 1.90), 207, .95),
            ('The late arrival', 'Daughter_01', (-7.30, 0, -17.55), 52, 1.19),
            ('Flashing the wristbands', 'ShopKeeper_01', (-6.10, 0, -17.60), -24, .92)]):
        root = s.group(name, parent)
        joints = figure(s, root, 'Dancer', look, pos, yaw)
        for arm, color in zip(joints[2:], [PINK, ICE]):
            s.box('Glow bracelet', arm, (0, -.587, 0), (.094, .047, .094),
                  color, emissive=color, emissive_intensity=2.0, shadows=False)
        channels = [(slot, joint, 'Rotation', [(p[0], p[j]) for p in dance]+[(56, dance[0][j])])
                    for j, (slot, joint) in enumerate(zip(('Spine', 'Head', 'Left', 'Right'), joints), 1)]
        animate(root, 'HandsUp', 56, channels, speed)


def build_social(s, parent, lit):
    games = s.group('West fence tournament', parent, CENTRE)
    table()
    s.prop('Folding table', games, YARD+'Models/PongTable.obj', (0, 0, 0))
    for side, color in [(-1, ICE), (1, PINK)]:
        lit('Strip under the plywood', geo.add(CENTRE, (.48, TOP-.042, side*.61)),
            (.014, .024, 1.18), color, 1.9, 'Cube')
    sign(s, games, lit)
    rally(s, games)
    guest(s, games, 'Instant replay', 'Daughter_01', 'FrameTheShot',
          (-1.06, 0, -.60), 71, .99, 1.07, 'phone')
    guest(s, games, 'Calling the next round', 'ShopKeeper_01', 'TellTheStory',
          (-1.15, 0, .62), 104, 1.03, 1.18)
    dancers(s, parent)
