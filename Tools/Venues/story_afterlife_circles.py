"""The nine circles the band falls through in Free Bird (Design/Highway-to-the-Afterlife.md,
"The nine circles"): Dante's, from Limbo straight under the road they smash through down to
Treachery. Under the ninth is the frozen heart of hell they land in (make_story_afterlife.hell,
story_afterlife_heart), whose stands have nine tiers, one for each circle. Circles 6 to 9 are made
by story_afterlife_lower_circles (lower()); the rest of this module is the machinery they share.

Each circle is a tube of its own rock round the shaft's axis, dressed with what Dante found
there, streaming up past the band on a loop: its shape repeats every 'period' metres, so the loop
never jumps. The circles are stacked, as the pit is: when a circle's story flag lands (circle_1 ..
circle_9) it comes up from under the one they are in while that one goes on up, both at the same
speed, the bare rock of the deep shaft between them for a moment. During this TRAVEL-second move
the two loops hold their phase (rush_0!) so an exposed edge never jumps back a whole period.
The circle above stays where it went until the one after next.

The fall gets faster circle by circle with the guitar (SPEED: 45 m/s in Limbo to 105 in the
ice); each circle streams up past them at its own, and its air (streaks, embers, rain, snow) races
up as much faster.

The ledges go all the way round: each is one whole turn of a spiral, winding down the wall as it
goes (lift), one circle's clockwise, the next one's the other way, its end under its own start.
Three quarters of the turn is the ledge proper, where the damned are (the horseshoe: arc()). The
rest, on the audience side (-z), is no wider than a path along the wall (PATH), bare, because the
venue's own cameras (Wide, Desk, Crane) stand inside it: only the wall goes through those.

Dress.crowd gives bodies and heads separate beats. Dress.piece gives each prop its own pivot.
Dress.rig places the animated models from Art/Venues/StoryHell/Inferno.blend on the same ledges.
VenueBeat Calm holds them back while the drums are wrong, Trigger sets them off on the player's
hits, big notes or misses, and a crowd's good and bad twins show by VenueMood. Cerberus sits on
Gluttony's ledge, then runs after the band, level with them, falling behind on bad playing.

The fall never slows for the scenery. The scenery gets its own shots instead (shots()): a camera
riding up with the rock over a knot of each circle's damned, framed to one side clear of the note
highway (the shot's lead), as the band zips down through the shaft beside them and is gone. Such
a camera has to rise with the rock at exactly the rock's speed, so each circle's stream is held
to the song's clock from its flag (VenueStory Mode Clock) and the shot's cue is worked out from
where its ledge then is (pass_time): every moment of the fall in the story manifest is this
module's, written there by running it (python3 Tools/Venues/story_afterlife_circles.py
--manifest). In Lust the camera also goes round the band with the hurricane, as one of the
lustful; in Gluttony it watches over Cerberus's shoulder and then follows his chase.
"""
import json
import os
import sys
import math
import random

import story_afterlife_art as A
import story_afterlife_people as P
import story_afterlife_inferno as I
from story_afterlife_mesh import Mesh, fbm3, rot
from venuegen import look_rotation

AXIS = (0.0, 0.0, 3.0)      # the shaft's axis in the venue (the band falls about it)
TRAVEL = 5.0                # seconds one circle takes to come up as the one above goes
FADE = 3.0                  # seconds a circle's light and weather take over from the last one's
SHAFT = 390.0               # the height of the shaft under the road, which the first circle follows
DROP = 14.0                 # how far a ledge winds down the wall from one end of its horseshoe to the other
GROUPS = 3                  # how many ways the damned of a circle move
WALL = 16.2                 # the walls' least radius: outside the venue's cameras (the Wide stands 14.5 from the axis)
# The fall's lights are all but out of the haze: its volume is the room's box, which shows as a
# slab of light across a shaft. (Not 0: the renderer sorts lights with no haze last, and they are
# the first a full light cluster drops.)
FOG = 0.02
# How fast the band falls through each circle, m/s: faster circle by circle as the guitar takes
# off, from Limbo to the ice. Each circle streams up past them at its own.
SPEED = (45.0, 52.0, 59.0, 66.0, 73.0, 81.0, 89.0, 97.0, 105.0)
BAND_Y = 2.0                # the height of the middle of the band above the venue's floor
# About when the band passes a circle's two cameras, seconds after its flag (they are timed to
# the nearest moment its ledge is level with them: pass_time).
PASS_AT = {1: (10.5, 20.5), 2: (8.0, None), 3: (8.2, 11.8), 4: (11.0, 24.0), 5: (10.0, 19.5),
           6: (10.0, 19.5), 7: (10.0, 19.5), 8: (7.0, 9.85), 9: (7.2, 9.45)}
ORBIT = (10.1, 9.2, 7.0, 8.8)    # Lust's second shot: seconds after its flag, how long, seconds a lap (the outer ring's), radius
# The arc the venue's cameras stand in, in degrees about the axis (+z is 90, -z is -90): the
# ledges are bare through it and, for most of it, only a path along the wall, this far out.
OPEN = (-128.0, -34.0)
PATH = 15.2
TURN = 360.0 / (OPEN[0] + 360.0 - OPEN[1])     # a ledge's whole turn, in horseshoes

# name, the caption that names it, the section of Free Bird's chart (Rock Band 3's) it comes on
# and how many seconds after that section starts. The guitar solo's sections, one circle each:
# Limbo straight under the road they smash through at the solo's first riff, Treachery thirteen
# seconds into Fraud's (the ice is brief: they are pressing deeper), and the landing in the frozen
# heart of hell on gtr_solo_h (make_story_afterlife.hell and story_afterlife_heart from there).
CIRCLES = (
    ('Limbo', 'The First Circle: Limbo', 'gtr_solo', 0.0),
    ('Lust', 'The Second Circle: Lust', 'gtr_solo_a', 0.0),
    ('Gluttony', 'The Third Circle: Gluttony', 'gtr_solo_b', 0.0),
    ('Greed', 'The Fourth Circle: Greed', 'gtr_solo_c', 0.0),
    ('Wrath', 'The Fifth Circle: Wrath', 'gtr_solo_d', 0.0),
    ('Heresy', 'The Sixth Circle: Heresy', 'gtr_solo_e', 0.0),
    ('Violence', 'The Seventh Circle: Violence', 'gtr_solo_f', 0.0),
    ('Fraud', 'The Eighth Circle: Fraud', 'gtr_solo_g', 0.0),
    ('Treachery', 'The Ninth Circle: Treachery', 'gtr_solo_g', 13.0),
)
# Those sections in the Rock Band 3 chart (seconds), and the recording's length: the cues' at:
# fallback is the share of it, for a recording without sections.
SECTIONS = {'gtr_solo': 304.22, 'gtr_solo_a': 331.23, 'gtr_solo_b': 350.46, 'gtr_solo_c': 369.67, 'gtr_solo_d': 401.32,
            'gtr_solo_e': 426.54, 'gtr_solo_f': 452.0, 'gtr_solo_g': 477.0, 'gtr_solo_h': 502.56}
SONG = 583.07
LANDING = 'gtr_solo_h'      # the section the fall ends on (the landing's own moments are hell's)
CAPTION_AT = 2.0            # seconds after its flag a circle's name comes up, as it closes round them


def flag(k):
    return f'circle_{k}'


def starts(k):
    """Seconds into the chart circle k's flag lands."""
    _, _, section, offset = CIRCLES[k - 1]
    return SECTIONS[section] + offset


def lasts(k):
    """Seconds from circle k's flag to the next one's (the last: to the landing)."""
    return (starts(k + 1) if k < len(CIRCLES) else SECTIONS[LANDING]) - starts(k)


def cue(k, plus=0.0):
    """The manifest's cue for plus seconds after circle k's flag: section, else share of the song."""
    _, _, section, offset = CIRCLES[k - 1]
    share = round(SECTIONS[section] / SONG, 3)
    at = round(offset + plus, 3)
    return f'section:{section}+{at:g}|at:{share}+{at:g}' if at else f'section:{section}|at:{share}'


# ---- placing on the ring ----------------------------------------------------------------------
def pol(a, r, y):
    return (r * math.cos(a), y, r * math.sin(a))


def arc(count, rng=None, jitter=0.0):
    """count angles spread round the closed part of the ring (the horseshoe)."""
    a0, a1 = math.radians(OPEN[1] + 6.0), math.radians(OPEN[0] + 360.0 - 6.0)
    out = []
    for i in range(count):
        t = (i + 0.5) / count
        if rng and jitter:
            t += rng.uniform(-jitter, jitter) / count
        out.append(a0 + (a1 - a0) * t)
    return out


_wind = 0.0     # the circle being built winds down this far (DROP, or -DROP the other way)


def lift(a, wind=None):
    """How far the ledges (and everything on them) stand above their nominal height at angle a:
    they wind down the wall, by the wind from one end of the horseshoe to the other and on at
    the same slope along the path behind the cameras, a whole turn from the horseshoe's top."""
    t = ((math.degrees(a) - OPEN[1]) % 360.0) / (OPEN[0] + 360.0 - OPEN[1])
    return (_wind if wind is None else wind) * (0.5 - t)


def narrow(a):
    """How much of a path the ledge is at angle a: 0 in the horseshoe, 1 behind the cameras."""
    d = (math.degrees(a) + 180.0) % 360.0 - 180.0
    t = max(0.0, min(1.0, min(d - OPEN[0], OPEN[1] - d) / 12.0))
    return t * t * (3.0 - 2.0 * t)


def spol(a, r, y):
    return pol(a, r, y + lift(a))


class Folk(Mesh):
    """A figure, or a thing with figures on it: the bodies (and whatever moves with them) are
    its own triangles, the heads a mesh of their own, so a circle can nod them separately."""

    def __init__(self, name):
        super().__init__(name)
        self.head = Mesh(name + '_head')

    def merge(self, other, pos=(0, 0, 0), euler=(0, 0, 0), scale=1.0):
        super().merge(other, pos, euler, scale)
        if isinstance(other, Folk):
            self.head.merge(other.head, pos, euler, scale)
        return self


class Dress(Mesh):
    """One period of a circle's dressing. What is put on it that is Folk goes to one of its
    GROUPS (bodies, heads) in turn instead of into the rock.

    The damned who answer the playing are in crowds and pieces of their own instead:
    crowd(key, beat, head_beat, mood) is a Folk to put figures into (put(folk, soul(), a, r, y)
    as into the dressing), one entity in the scene (VenueBeat from beat, its heads on a child
    with head_beat, VenueMood from mood: dicts of those markers' fields); piece(key, mesh, at,
    euler, scale, beat, mood, glow) is one thing with its own pivot at at (circle space: spol()),
    mesh in its own space about that pivot, euler its rest rotation, its own entity. Both are
    repeated with the tube's copies. A crowd's entity stands on the axis, so its Turn turns it
    about the axis (along the ring) and its Offset moves the whole ring one way; a piece's turn
    about its own pivot (a cage on its chain, a soul leaning into a push)."""

    def __init__(self):
        super().__init__('s')
        self.folk = [(Mesh(f'b{i}'), Mesh(f'h{i}')) for i in range(GROUPS)]
        self.turn = 0
        self.rigs = []
        self.crowds = {}        # key -> (Folk, beat, head_beat, mood), in the order made
        self.pieces = []        # (key, mesh, at, euler, scale, beat, mood, glow)

    def rig(self, name, at, rotation=(0, 0, 0), scale=1., **options):
        """One Blender action, mounted on every copy of this ledge."""
        self.rigs.append((name, at, rotation, scale, options))

    def crowd(self, key, beat=None, head_beat=None, mood=None):
        """The crowd key (the same Folk for the same key: its markers are the first call's)."""
        if key not in self.crowds:
            self.crowds[key] = (Folk(f'c{len(self.crowds)}'), beat, head_beat, mood)
        return self.crowds[key][0]

    def piece(self, key, mesh, at, euler=(0, 0, 0), scale=1.0, beat=None, mood=None, glow=False):
        """One thing on its own pivot. Pieces under one key that are the same mesh share its
        model file; keep a circle to about 40 of them (each is an entity, in every copy)."""
        self.pieces.append((key, mesh, tuple(at), tuple(euler), scale, beat, mood, glow))


def put(m, sub, a, r, y, yaw=0.0, scale=1.0, euler=None):
    """Merge sub into m at angle a, radius r, height y (plus the ledges' lift there). sub is built
    facing the axis: its +z points inward, +x along the ring, +y up. yaw turns it about its own
    up first (degrees); euler, if given, is applied before that (to lay a figure down). Into a
    Folk (a crowd), a Folk's heads go to the crowd's heads."""
    ca, sa = math.cos(a), math.sin(a)
    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    sc = scale if isinstance(scale, tuple) else (scale, scale, scale)
    y += lift(a)
    parts = [(sub, m)]
    if isinstance(sub, Folk):
        parts = [(sub, m), (sub.head, m.head if isinstance(m, Folk) else m)]
        if isinstance(m, Dress):
            body, head = m.folk[m.turn % GROUPS]
            m.turn += 1
            parts = [(sub, body), (sub.head, head)]
    for source, into in parts:
        for pts, uvs in source.tris:
            q = []
            for p in pts:
                x, h, z = p[0] * sc[0], p[1] * sc[1], p[2] * sc[2]
                if euler:
                    x, h, z = rot((x, h, z), euler)
                x, z = x * cy + z * sy, -x * sy + z * cy
                q.append((r * ca - x * sa - z * ca, y + h, r * sa + x * ca - z * sa))
            into.tris.append((tuple(q), uvs))


def walls(venue, name, period, copies, seed, radius=WALL, rough=0.2):
    """A circle's wall: a ragged rock tube seen from inside whose shape and texture repeat every
    period metres."""
    def build(m):
        sides = 28
        per = max(4, int(round(period / 5.0)))
        step = period / per
        rows = per * copies

        def n(a, y):
            return fbm3(math.cos(a) * 1.6 + 3 + seed, y * 0.07, math.sin(a) * 1.6 + 8, 12 + seed) + 0.35 * (
                fbm3(math.cos(a) * 6 + 1, y * 0.3 + seed, math.sin(a) * 6 + 4, 14 + seed) - 0.5)
        rings = []
        for k in range(rows + 1):
            t = (k % per) / per
            ring = []
            for i in range(sides):
                a = 2 * math.pi * i / sides
                v = (1 - t) * n(a, t * period) + t * n(a, t * period - period)
                ring.append(pol(a, radius * (1.0 + rough * max(v - 0.1, 0.0)), -period * copies / 2 + step * k))
            rings.append(ring)
        for r_ in range(rows):
            for i in range(sides):
                j = (i + 1) % sides
                q = [rings[r_][i], rings[r_][j], rings[r_ + 1][j], rings[r_ + 1][i]]
                v0, v1 = r_ * 4.0 / per, (r_ + 1) * 4.0 / per
                m.face(q, uvs=[(i / sides * 6, v0), ((i + 1) / sides * 6, v0), ((i + 1) / sides * 6, v1), (i / sides * 6, v1)])
    return A.prop(venue, name, build, 'Rock')


def ledge(m, y, r_in, ink, thick=1.4, seed=0, jag=0.5, r_out=WALL * 1.2, sides=40, whole=False):
    """A shelf of rock round the wall, its top at y, ragged along its lip: one whole turn of a
    spiral from the horseshoe's top, down round it and on along the path behind the cameras to
    under where it began (whole: a level ring, as wide all the way round)."""
    start = 0.0 if whole else math.radians(OPEN[1])

    def lip(a):
        r = r_in + jag * (fbm3(math.cos(a) * 2.2 + seed, seed * 1.7, math.sin(a) * 2.2, 5 + seed) * 2 - 1)
        return r if whole else r + (max(PATH, r) - r) * narrow(a)

    def at(i, r, h):
        # (Not spol: the turn's last corner is a whole turn down from its first, at the same angle.)
        a = start + 2 * math.pi * i / sides
        return pol(a, r, h if whole else h + _wind * (0.5 - TURN * i / sides))
    for i in range(sides):
        r0, r1 = lip(start + 2 * math.pi * i / sides), lip(start + 2 * math.pi * (i + 1) / sides)
        # The turn's two ends are closed off.
        for j, r, end in ((i, r0, i == 0), (i + 1, r1, i == sides - 1)):
            if end and not whole:
                m.face([at(j, r, y), at(j, r_out, y), at(j, r_out, y - thick * 3.2), at(j, r + 0.5, y - thick)], ink, both=True)
        a0 = start + 2 * math.pi * i / sides
        m.face([at(i, r0, y), at(i + 1, r1, y), at(i + 1, r_out, y), at(i, r_out, y)], ink, outward=(0, 1, 0))
        m.face([at(i, r0, y), at(i + 1, r1, y), at(i + 1, r1 + 0.5, y - thick), at(i, r0 + 0.5, y - thick)], ink,
               outward=(-math.cos(a0), -0.2, -math.sin(a0)))
        m.face([at(i, r0 + 0.5, y - thick), at(i + 1, r1 + 0.5, y - thick), at(i + 1, r_out, y - thick * 3.2), at(i, r_out, y - thick * 3.2)], ink,
               outward=(0, -1, 0))


def sheet(m, a, r, y_top, y_bottom, width, ink):
    """Falls down the wall (water, blood, a seam of gold), facing the axis: a few strands of
    different lengths rather than one ribbon."""
    for k in range(6):
        u = fbm3(a * 9.1 + k * 3.7, y_top * 0.37, k * 1.3, 77)
        w = width * (0.025 + 0.06 * u) / r
        at = a + (k - 2.5) * width * 0.2 / r
        bottom = y_bottom + (y_top - y_bottom) * 0.45 * fbm3(a * 5.3, k * 2.9, y_top * 0.11, 78)
        # Thinning to nothing as it falls.
        m.face([spol(at, r, bottom), spol(at + w, r + 0.3, y_top), spol(at - w, r + 0.3, y_top)], ink, both=True)


def stack(venue, name, unit, period, copies):
    """unit (one period of dressing, its heights 0..period) repeated up the tube."""
    def build(m):
        for j in range(copies):
            m.merge(unit, (0, (j - copies / 2.0) * period, 0))
    return A.prop(venue, name, build)


# ---- the damned -------------------------------------------------------------------------------
_SOULS = {}


def distant_soul(ink='marble_shade', pose='stand'):
    """A shade: a robed figure 1.8 high standing on the origin, facing +z. Poses: stand, weep
    (hands to the face), reach (arms up), push (arms out in front), fly (arms flung wide), dance
    (one fist up, the other out), swim (both arms up over the head, reaching on), mosh (elbows
    out, fists up)."""
    key = (ink, pose)
    if key not in _SOULS:
        t = Folk('soul')
        t.tube([(0, 0, 0), (0, 0.9, 0.02), (0, 1.46, 0)], [0.32, 0.23, 0.2], ink, 6)
        t.head.blob((0, 1.66, 0.02), 0.17, ink, 0)
        for side in (-1, 1):
            hand = {'stand': (side * 0.3, 0.85, 0.06), 'weep': (side * 0.09, 1.62, 0.2), 'reach': (side * 0.42, 2.05, 0.12),
                    'push': (side * 0.2, 1.22, 0.66), 'fly': (side * 0.85, 1.55, -0.1),
                    'dance': (-0.3, 2.15, 0.1) if side < 0 else (0.75, 1.25, 0.25), 'swim': (side * 0.22, 2.2, 0.35),
                    'mosh': (side * 0.3, 1.75, 0.3)}[pose]
            if pose == 'mosh':
                t.tube([(side * 0.23, 1.4, 0), (side * 0.55, 1.3, 0.1), hand], [0.075, 0.07, 0.06], ink, 4)
            else:
                t.tube([(side * 0.23, 1.4, 0), hand], [0.075, 0.06], ink, 4)
        _SOULS[key] = t
    return _SOULS[key]


def complexion(ink):
    return {'stone_red': ('velvet', 'skin_red', 'brass'), 'sky': ('navy', 'sky', 'feather_tip'),
            'bone': ('bone_dark', 'bone', 'marble'), 'skin_red': ('horn', 'skin_red', 'brass'),
            'marble_shade': ('post', 'marble_shade', 'marble'), 'stone': ('stone', 'bone_dark', 'brass'),
            'bone_dark': ('stone', 'bone_dark', 'bone')}.get(ink, ('steel_dark', ink, 'brass'))


def face(ink, index=0):
    return I.mesh('Shade' + str(index % 3), *complexion(ink))


def soul(ink='marble_shade', pose='stand'):
    """Tunic, head and bent sleeves. Keep a neck inside the collar throughout the nod."""
    key = ('near', ink, pose)
    if key not in _SOULS:
        t = Folk('shade')
        cloth, skin, trim = complexion(ink)
        t.merge(I.mesh('Tunic', cloth, skin, trim))
        t.head.merge(face(ink, sum(map(ord, pose + ink))), (0, 1.657, .018))
        for side in (-1, 1):
            elbow, hand = {
                'stand': ((.33, 1.15, -.03), (.31, .88, .09)),
                'weep': ((.31, 1.28, .21), (.094, 1.62, .2)),
                'reach': ((.48, 1.67, .12), (.4, 2.03, .18)),
                'push': ((.34, 1.19, .27), (.2, 1.22, .61)),
                'fly': ((.55, 1.58, .02), (.87, 1.51, -.13)),
                'dance': ((.41, 1.72, -.06), (.31, 2.07, .12)) if side < 0 else ((.53, 1.17, .02), (.71, 1.36, .25)),
                'swim': ((.46, 1.68, -.07), (.18, 2., .18)) if side > 0 else ((.45, 1.33, -.21), (.52, 1.05, -.41)),
                'mosh': ((.56, 1.35, .09), (.32, 1.66, .27))}[pose]
            p, q = (side * elbow[0], *elbow[1:]), (side * hand[0], *hand[1:])
            t.tube([(side * .2, 1.39, 0), p], [.132, .095], cloth, 5)
            t.tube([p, q], [.084, .056], skin, 5)
            t.box(q, (.14, .158, .14), skin, taper=.85)
        _SOULS[key] = t
    return _SOULS[key]


def glutton(ink='drum_skin', pose='feast'):
    key = ('glutton', ink, pose)
    if key not in _SOULS:
        t = Folk('glutton').merge(I.mesh('Glutton', *complexion(ink)))
        t.head.merge(face(ink, 1), (0, 1.703, .105), scale=1.45)
        for side in (-1, 1):
            hand = {'feast': (.14, 1.62, .394) if side > 0 else (-.45, 1., .5),
                    'wallow': (side * .36, .98, .58), 'reach': (side * .48, 2.1, .22)}[pose]
            t.tube([(side * .36, 1.42, 0), (side * .61, 1.66 if pose == 'reach' else 1.15, .22), hand], [.17, .14, .098], ink, 6)
            t.box(hand, (.22, .22, .23), ink, taper=.9)
        if pose == 'feast':
            t.head.merge(I.mesh('Drumstick'), (.16, 1.554, .431), (18, 15, 0))
        _SOULS[key] = t
    return _SOULS[key]


def flame(ink='fire'):
    """A tongue of flame 1 high on the origin (for a glow mesh)."""
    t = Mesh('flame')
    rings = []
    for k in range(5):
        u = k / 4
        r = 0.36 * math.sin(math.pi * (0.15 + 0.85 * u) ** 0.7) * (1 - u) ** 0.5 + 0.0001
        rings.append([(r * math.cos(2 * math.pi * i / 5 + u * 1.4) + 0.1 * math.sin(u * 5), u, r * math.sin(2 * math.pi * i / 5 + u * 1.4)) for i in range(5)])
    t.loft(rings, ink)
    return t


# ---- the damned and the playing ---------------------------------------------------------------
# The crowds of circles 1 to 5 answer the player (VenueMood, VenueBeat Calm and Trigger): a good
# crowd shown while the mood is at or over GOOD, its bad twin under it.
GOOD = 0.55


def good(threshold=GOOD):
    return {'Show': 'Good', 'Threshold': threshold, 'Seconds': 1.0}


def bad(threshold=GOOD):
    return {'Show': 'Bad', 'Threshold': threshold, 'Seconds': 1.0}


def along(degrees):
    """A crowd's Turn that moves it this far along the ring, toward the higher angles (a turn
    about +y takes a point the other way round)."""
    return (0.0, -degrees, 0.0)


def _apart(rng, count, avoid=()):
    """count angles over the horseshoe, jittered, none within avoid's (centre, half width) arcs
    (radians)."""
    out = []
    for a in arc(count * 2, rng, 0.8):
        if any(abs(a - c) < w for c, w in avoid):
            continue
        out.append(a)
    rng.shuffle(out)
    return sorted(out[:count])


# ---- 1. Limbo -----------------------------------------------------------------------------------
def limbo(rng):
    """The virtuous unbaptised: no torment, only sighs. A grey twilight, the ruined colonnades
    of the noble castle with its seven gates, and the shades in droves lining both ledges to watch
    the band go by: wallflowers back against the wall, swaying to the music but holding back
    (Calm: they hardly move unless the drums are right); while the player plays well they come
    forward to the lip and dance instead. (The two read apart from across the shaft by where
    they stand: a crowd along the lip for a good player, the lip bare and the shades back
    among the columns for a bad one.)"""
    period = 80.0
    m, g = Dress(), Mesh('g')
    nod = {'Offset': (0, -0.07, 0), 'Every': 1.0, 'Calm': 0.3}
    walls_ = [m.crowd(f'wallflowers {i}', {'Turn': along(0.8 if i else -0.8), 'Sway': True, 'Every': 2.0, 'Phase': 0.5 * i, 'Calm': 0.25}, nod, bad())
              for i in range(2)]
    dancers = [m.crowd(f'dancers {i}', {'Offset': (0, 0.5, 0), 'Every': 1.0, 'Phase': 0.5 * i, 'Calm': 1.0},
                       {'Offset': (0, -0.14, 0), 'Every': 0.5, 'Phase': 0.25 * i}, good()) for i in range(2)]

    def shades(y, r_lip, front, back):
        """front shades packed two deep along the lip (watching the shaft the band comes down:
        weeping, hands to their mouths, or just looking), back more against the wall; the dancers
        on the same spots."""
        rows = [(a, r_lip + 0.35 + 0.65 * (i % 2) + rng.uniform(-0.1, 0.1)) for i, a in enumerate(arc(front, rng, 0.3))]
        rows += [(a, rng.uniform(13.6, 15.3)) for a in _apart(rng, back)]
        for i, (a, r) in enumerate(rows):
            # (Robes of a few greys, so that one shade reads against the next.)
            ink = rng.choice(('marble_shade', 'marble_shade', 'stone', 'bone_dark', 'steel'))
            put(walls_[i % 2], soul(ink, rng.choice(('stand', 'weep', 'weep', 'stand', 'weep'))), a, max(r, rng.uniform(13.4, 15.2)), y, rng.uniform(-20, 20), rng.uniform(1.4, 1.6))
            put(dancers[i % 2], soul(ink, rng.choice(('dance', 'reach', 'fly', 'reach'))), a + rng.uniform(-0.01, 0.01), r, y, rng.uniform(-40, 40), rng.uniform(1.4, 1.6))
    # The castle's gates (passed first: the higher ledge).
    ledge(m, 58.0, 11.6, 'stone', seed=3)
    for a in arc(7):
        put(m, I.mesh('Arcade'), a, 13., 58.)
    shades(58.0, 11.6, 60, 0)
    # The colonnade.
    ledge(m, 20.0, 11.0, 'marble_shade', seed=1, jag=0.3)
    col, stump, lintel = (I.mesh(name) for name in ('Column', 'Stump', 'Frieze'))
    columns = arc(22)
    whole = [rng.random() > 0.22 for _ in columns]
    for i, a in enumerate(columns):
        put(m, col if whole[i] else stump, a, 12.6, 20.0, rng.uniform(0, 360) if not whole[i] else 0.0)
        if i and whole[i] and whole[i - 1]:
            put(m, lintel, (a + columns[i - 1]) / 2, 12.6, 20.0)
    shades(20.0, 11.0, 110, 30)
    # The one fire that holds back the dark.
    put(m, I.mesh('Votive'), math.pi / 2, 11.6, 20.)
    m.rig('Watchfire', spol(math.pi / 2, 11.6, 20.))
    return period, m, g


# ---- 2. Lust ------------------------------------------------------------------------------------
def lust_whirl(venue, name, rng, r0, r1, count, rise=0.0):
    """The hurricane: the lustful flung round the shaft for ever, some of them two by two. One
    mesh about the axis; the generator spins it. rise: the souls repeat every rise metres up it
    (a whirl that carries them up and away on a loop), else they are spread 84 m deep. Returns
    (souls, wind streaks)."""
    def build_souls(m):
        for i in range(count):
            a, r, y = rng.uniform(0, 2 * math.pi), rng.uniform(r0, r1), rng.uniform(0, rise) if rise else rng.uniform(-42, 42)
            lay = (rng.uniform(60, 110), 0, rng.uniform(-40, 40))
            for copy in ((-1, 0, 1, 2) if rise else (0,)):
                put(m, soul('bone', 'fly'), a, r, y + copy * rise, 90 + rng.uniform(-25, 25), 1.25, lay)
                if i % 3 == 0:      # a pair, hand in hand
                    put(m, soul('bone', 'reach'), a + 1.3 / r, r + 0.3, y + copy * rise + 0.5, 90, 1.1, lay)

    def build_wind(m):
        for i in range(count // 2):
            a, r, y, sweep = rng.uniform(0, 2 * math.pi), rng.uniform(r0, r1), rng.uniform(-45, 45), rng.uniform(0.5, 1.1)
            lift, w = rng.uniform(-2.5, 2.5), rng.uniform(0.05, 0.14)
            for k in range(8):
                t0, t1 = k / 8, (k + 1) / 8
                m.face([pol(a + sweep * t0, r, y + lift * t0 - w * math.sin(math.pi * t0)), pol(a + sweep * t1, r, y + lift * t1 - w * math.sin(math.pi * t1)),
                        pol(a + sweep * t1, r, y + lift * t1 + w * math.sin(math.pi * t1)), pol(a + sweep * t0, r, y + lift * t0 + w * math.sin(math.pi * t0))], 'white', both=True)
    return A.prop(venue, name, build_souls), A.prop(venue, name + 'Wind', build_wind)


LUST_FLOCK = 30.0           # the height in Lust's period the swimmers are thickest about (its first shot's)


def lust(rng):
    """Bare black rock: the storm is everything here. A few torn crags for the wind to scream on,
    and the lustful along the wall, swimming up against the wind that drags them down, trying to
    get out. While the player plays well they give it up and dance in it instead; while they
    don't, the storm has them, flung every way (and the hurricane round the band whips its own
    souls round faster and up and away: build())."""
    period = 65.0
    m, g = Dress(), Mesh('g')
    for i, a in enumerate(arc(9, rng, .45)):
        y = rng.uniform(0, period)
        put(m, I.mesh('WindSpur'), a, WALL, y, rng.uniform(-8, 8), (rng.uniform(.85, 1.15), rng.uniform(.7, 1.2), rng.uniform(.74, 1.06)))
        m.rig('Pennant', spol(a, 14.35, y + 1.33), I.heading(a, 84), speed=.85 + .046 * i)
    # One streamer crosses the foreground of the swimmer shot.
    near = math.radians(30.)
    put(m, I.mesh('WindSpur'), near, WALL, 24., scale=(.84, .94, 1.))
    m.rig('Pennant', spol(near, 13.23, 25.48), I.heading(near, -42), speed=1.14)
    # Thick about LUST_FLOCK (where the first shot is), thinner up and down the rest of the period.
    def heights(count):
        return [LUST_FLOCK + rng.uniform(-4.5, 5.5) if i % 5 else rng.uniform(0, period) for i in range(count)]
    # Swimming up the wind, arms over their heads, a stroke and a surge up on every beat (two
    # crowds, a half beat apart), dragged back down between.
    swim = [m.crowd(f'swimmers {i}', {'Offset': (0, 1.1, 0), 'Turn': (-6.0 if i else 6.0, 0.0, 0.0), 'Every': 1.0, 'Phase': 0.5 * i, 'Sharp': True, 'Calm': 0.5},
                    {'Offset': (0, 0.1, 0), 'Every': 1.0, 'Phase': 0.5 * i + 0.1}) for i in range(2)]
    for i, (a, y) in enumerate(zip(arc(70, rng, 0.8), heights(70))):
        put(swim[i % 2], soul('bone', 'swim'), a, rng.uniform(12.6, 15.2), y, rng.uniform(-35, 35), rng.uniform(1.45, 1.7), (rng.uniform(-22, 8), 0, rng.uniform(-15, 15)))
    revel = [m.crowd(f'revellers {i}', {'Offset': (0, 0.45, 0), 'Turn': along(1.2 if i else -1.2), 'Every': 1.0, 'Phase': 0.5 * i},
                     {'Offset': (0, -0.15, 0), 'Every': 0.5}, good()) for i in range(2)]
    for i, (a, y) in enumerate(zip(arc(50, rng, 0.8), heights(50))):
        put(revel[i % 2], soul('bone', rng.choice(('dance', 'fly', 'reach'))), a, rng.uniform(12.0, 14.8), y, rng.uniform(-40, 40), rng.uniform(1.4, 1.6), (rng.uniform(-15, 15), 0, rng.uniform(-20, 20)))
    tossed = [m.crowd(f'tossed {i}', {'Turn': (6.0, 0.0, 5.0) if i else (-5.0, 3.0, -6.0), 'Sway': True, 'Every': 1.5 + i, 'Phase': 0.3 * i},
                      {'Offset': (0, 0.25, 0.0), 'Every': 0.5, 'Sharp': True}, bad()) for i in range(2)]
    for i, (a, y) in enumerate(zip(arc(60, rng, 0.8), heights(60))):
        put(tossed[i % 2], soul('bone', rng.choice(('fly', 'swim', 'reach'))), a, rng.uniform(11.8, 15.0), y, rng.uniform(0, 360), rng.uniform(1.4, 1.6),
            (rng.uniform(-150, 150), rng.uniform(-60, 60), rng.uniform(-150, 150)))
    return period, m, g


# ---- 3. Gluttony --------------------------------------------------------------------------------
CERBERUS_AT = 75.0          # degrees: where on Gluttony's lower ledge Cerberus sits (in the horseshoe, toward +z)


def gluttony(rng):
    """The gluttons sit sunk to the waist in freezing mire under a rain that never stops, slime
    hanging off every ledge: fat, still feasting, rocking with the music in the mud (the more,
    the better the playing). Cerberus sits on the lower ledge (his own rig and path)."""
    period = 70.0
    m, g = Dress(), Mesh('g')
    # A bad player: sunk to the chin in it, feeding, hardly moving. A good one: up out of it to
    # the belly, arms in the air, bouncing to the beat (so the two read apart from across the
    # shaft).
    fat = [m.crowd(f'gluttons {i}', {'Offset': (0, -0.1, 0), 'Turn': along(0.3 if i else -0.3), 'Every': 2.0, 'Phase': 0.5 * i, 'Calm': 0.3},
                   {'Offset': (0, -0.05, 0), 'Every': 1.0, 'Phase': 0.5 * i, 'Calm': 0.3}, bad()) for i in range(2)]
    up = [m.crowd(f'gluttons up {i}', {'Offset': (0, 0.45, 0), 'Turn': along(1.0 if i else -1.0), 'Every': 1.0, 'Phase': 0.5 * i, 'Calm': 1.0},
                  {'Offset': (0, -0.15, 0), 'Every': 0.5, 'Phase': 0.25 * i}, good()) for i in range(2)]
    dog = math.radians(CERBERUS_AT)
    for y, r_in, seed, sitting in ((50.0, 11.8, 4, 24), (16.0, 10.9, 6, 30)):
        ledge(m, y, r_in, 'deck_dark', thick=1.8, seed=seed, jag=0.9)
        clear = ((dog, math.radians(26)),) if y < 30 else ()
        for i, a in enumerate(_apart(rng, sitting, clear)):
            r, ink, yaw, size = rng.uniform(r_in + 0.7, 15.0), rng.choice(('drum_skin', 'drum_skin', 'skin_red')), rng.uniform(-50, 50), rng.uniform(1.25, 1.5)
            put(fat[i % 2], glutton(ink, rng.choice(('feast', 'feast', 'wallow'))), a, r, y - rng.uniform(1.0, 1.2) * size, yaw, size)
            put(up[i % 2], glutton(ink, rng.choice(('reach', 'reach', 'feast'))), a, r, y - rng.uniform(0.35, 0.5) * size, yaw, size)
        for a in arc(10, rng, 0.45):
            if not any(abs(a - c) < w for c, w in clear):
                put(m, Mesh('pool').lathe((0, 0, 0), [(rng.uniform(0.8, 1.8), 0.03), (0.0, 0.05)], 'glass', 9), a, rng.uniform(r_in + 1.0, 13.5), y)
        for a in arc(34, rng, 0.5):
            r = r_in + rng.uniform(0.5, 2.5)
            h = rng.uniform(1.5, 8.0)
            yaw = rng.uniform(-28, 28)
            put(m, I.mesh('Drips'), a, r, y - 1.85, yaw, (1., h, 1.))
    return period, m, g


# ---- 4. Greed -----------------------------------------------------------------------------------
def greed(rng):
    """The hoarders and the wasters, rolling great weights for ever up the spiral of their ledge
    with their chests, Sisyphus's work, the gold they fought over heaped against the walls. They
    heave on each big note the player hits (a crash, a kick: VenueBeat Trigger Accent). While the
    playing is good they go up in step, an even column; while it isn't they straggle and bump
    into one another, and slip back on every miss."""
    period = 70.0
    m, g = Dress(), Mesh('g')
    way = 1 if _wind < 0 else -1                 # up the slope: toward the higher angles where the ledge climbs
    grade = math.atan(abs(_wind) / math.radians(OPEN[0] + 360. - OPEN[1]) / 12.3)
    for y, seed in ((48., 2), (14., 8)):
        ledge(m, y, 10.9, 'stone', seed=seed, jag=.35)
        for i, a in enumerate(arc(8)):
            # Each whole team has a local uphill frame. The axle turns inside
            # that frame, never around the centre of the shaft.
            for orderly in (True, False):
                angle = a if orderly else a + rng.uniform(-.066, .066)
                radius = 12.3 if orderly else rng.uniform(12., 12.9)
                size = 1. if orderly else rng.uniform(.83, 1.12)
                m.rig('Heave', spol(angle, radius, y), I.heading(angle, 90 * way, -math.degrees(grade)),
                      size, mood=good() if orderly else bad(),
                      beat={'SyncSequence': True, 'Every': 2., 'Phase': 0. if orderly else .37 * (i % 5)})
        # Heaps of coin, a chest or two.
        for a in arc(13, rng, 0.45):
            size = rng.uniform(1.0, 2.6)
            put(m, I.mesh('Hoard'), a, rng.uniform(14.6, 15.8), y, scale=size)
            if rng.random() < .4:
                put(m, I.mesh('Coffer'), a + .12, 14.4, y, rng.uniform(-30, 30))
    # Seams of gold in the wall between the roads.
    for a in arc(16, rng, 0.5):
        y = rng.uniform(0, period)
        sheet(g, a, WALL - 0.2, y + rng.uniform(4, 9), y, rng.uniform(0.8, 1.6), 'gold_dark')
    return period, m, g


# ---- 5. Wrath -----------------------------------------------------------------------------------
def wrath(rng):
    """The Styx: the spiral of the ledge is a river running down round the wall, and the
    wrathful in it a pool party gone to a mosh pit, waist deep, shoving each other about on the
    beat while the player hits (it dies down to sullen shuffling while they miss: Calm), and
    shoved again on every note hit; rubber rings and a ball bobbing among them, the sullen under
    the water; the watchtower with its two fires, and the ferryman's boat."""
    period = 65.0
    m, g = Dress(), Mesh('g')
    y = 22.0
    ledge(m, y, 10.6, 'pine_dark', thick=1.0, seed=5, jag=0.6)
    ledge(g, y + 0.06, 10.8, 'navy', thick=0.05, seed=5, jag=0.6, r_out=15.6)       # the river's skin, lit
    pit = [m.crowd('mosh pit', {'Turn': along(1.6), 'Offset': (0, 0.25, 0), 'Every': 1.0, 'Calm': 0.1}, {'Offset': (0, -0.16, 0), 'Every': 0.5, 'Calm': 0.15}),
           m.crowd('mosh pit back', {'Turn': along(-1.6), 'Offset': (0, 0.2, 0), 'Every': 1.0, 'Phase': 0.5, 'Calm': 0.1}, {'Offset': (0, -0.16, 0), 'Every': 0.5, 'Phase': 0.25, 'Calm': 0.15}),
           m.crowd('mosh pit jumping', {'Offset': (0, 0.55, 0), 'Every': 1.0, 'Phase': 0.25, 'Calm': 0.05}, {'Offset': (0, -0.12, 0), 'Every': 0.5, 'Calm': 0.15}),
           m.crowd('mosh pit shoved', {'Trigger': 'Hit', 'Turn': (1.5, along(0.9)[1], -1.5), 'Offset': (0, 0.2, 0)}, {'Offset': (0, -0.1, 0), 'Every': 1.0})]
    for i, a in enumerate(arc(46, rng, 0.6)):
        r = rng.uniform(11.2, 14.6)
        if abs(math.degrees(a) - 58.) < 17.:
            r = max(13.7, r)    # keep the hull clear through the full oar stroke
        pose = rng.choice(('mosh', 'mosh', 'push', 'reach', 'mosh'))
        put(pit[i % 4], soul('stone_red', pose), a, r, y - rng.uniform(0.7, 1.0), rng.uniform(0, 360), rng.uniform(1.25, 1.4))
    for i, a in enumerate(arc(12, rng, .58)):
        r = rng.uniform(11.4, 14.2)
        if abs(math.degrees(a) - 58.) < 17.:
            r = 14.2
        ball = i % 3 == 2
        m.rig('Volley' if ball else 'Buoy', spol(a, r, y + .07), I.heading(a, i * 39),
              speed=.83 + .038 * i, beat={'Every': 2., 'Phase': .37 * i, 'Sway': True,
                                        'Calm': .16, 'Offset': (0, .125 if ball else .048, 0)})
    for a in arc(22, rng, 0.5):     # the sullen: no more than the tops of their heads
        sunk = Folk('sunk')
        sunk.head.blob((0, 0, 0), 0.19, 'grille', 0)
        put(m, sunk, a, rng.uniform(11.0, 14.0), y + 0.02)
    for a in arc(30, rng, 0.5):     # reeds
        r, h = rng.uniform(13.6, 15.2), rng.uniform(0.8, 2.2)
        put(m, I.mesh('Rushes'), a, r, y, rng.uniform(-36, 36), h / 1.85)
    # The tower, and its two signal fires.
    ta = math.radians(128)
    put(m, I.mesh('Beacon'), ta, 14., y)
    for x in (-0.7, 0.7):
        put(g, flame(), ta + x / 14.0, 14.0, y + 11.6, 0, (0.9, 2.4, 0.9))
    # Phlegyas and his boat.
    m.rig('Ferry', spol(math.radians(58), 11.9, y), I.heading(math.radians(58), 80, 13))
    # The water coming down the wall into it, and going on down over the lip.
    for a in arc(9, rng, 0.4):
        sheet(g, a, WALL - 0.2, y + rng.uniform(18, 30), y + 0.1, rng.uniform(1.5, 3.0), 'navy')
        sheet(g, a + 0.2, 11.0, y - 1.0, y - rng.uniform(14, 22), rng.uniform(1.0, 2.2), 'navy')
    return period, m, g


# ---- the stands -----------------------------------------------------------------------------------
def tier_colour(k):
    """The colour of the circle tier k of the stands stands for: the top tier is Limbo, the one
    by the floor Treachery (as the pit itself narrows)."""
    return LOOKS[len(LOOKS) - 1 - k][5]


def stands_crowd(venue, name, spots, scale, seed):
    """A block of demons for an upper tier of the stands in one mesh: spots are (position, yaw).
    Far enough off that robed, horned shapes with their arms up read as the crowd."""
    def build(m):
        rng = random.Random(seed)
        for at, yaw in spots:
            d = Folk('d').merge(distant_soul(rng.choice(('skin_red', 'crimson', 'cab_red', 'horn')), rng.choice(('reach', 'reach', 'push', 'stand'))))
            for side in (-1, 1):
                d.tube([(side * 0.1, 1.78, 0.02), (side * 0.22, 2.08, -0.03)], [0.055, 0.0], 'bone_dark', 4, caps=False)
            sc = scale * rng.uniform(0.9, 1.1)
            for pts, uvs in d.tris + d.head.tris:
                m.tris.append((tuple((rot((p[0] * sc, p[1] * sc, p[2] * sc), (0, yaw, 0))[0] + at[0], rot((p[0] * sc, p[1] * sc, p[2] * sc), (0, yaw, 0))[1] + at[1],
                                      rot((p[0] * sc, p[1] * sc, p[2] * sc), (0, yaw, 0))[2] + at[2]) for p in pts), uvs))
    return A.prop(venue, name, build)


# ---- the scene ----------------------------------------------------------------------------------
def lower(name):
    """Defer the import until Dress and the placement helpers are defined."""
    def make(rng):
        import story_afterlife_lower_circles
        return getattr(story_afterlife_lower_circles, name)(rng)
    return make


# For each circle: its builder, the wall's tint and glow, the glow its dressing gives off (the
# shaft is nearly unlit), its additive parts' colour and power, and the colours of its two lights
# (from below, from above). (Its speed is SPEED's; its copies are copies(k).) Rows 6 to 9 are
# story_afterlife_lower_circles' makers.
LOOKS = (
    (limbo, (0.8, 0.9, 1.1), ((0.5, 0.62, 0.95), 1.5), ((0.6, 0.7, 0.95), 0.5), ((1.0, 0.85, 0.55), 5.0), (0.6, 0.72, 1.0), (0.75, 0.8, 1.0)),
    (lust, (0.5, 0.35, 0.55), ((0.8, 0.1, 0.55), 1.3), ((0.9, 0.5, 0.75), 0.4), ((1.0, 0.45, 0.85), 2.2), (1.0, 0.4, 0.75), (0.5, 0.3, 1.0)),
    (gluttony, (0.7, 0.7, 0.4), ((0.45, 0.55, 0.2), 2.6), ((0.5, 0.6, 0.3), 0.6), ((1.0, 0.2, 0.05), 6.0), (0.55, 0.8, 0.35), (0.5, 0.6, 0.55)),
    (greed, (0.65, 0.5, 0.25), ((1.0, 0.68, 0.18), 1.3), ((1.0, 0.8, 0.4), 0.7), ((1.0, 0.75, 0.25), 3.0), (1.0, 0.75, 0.3), (1.0, 0.6, 0.2)),
    (wrath, (0.4, 0.55, 0.55), ((0.15, 0.55, 0.45), 2.2), ((0.5, 0.7, 0.6), 0.45), ((0.9, 1.0, 1.0), 2.4), (0.2, 0.8, 0.65), (1.0, 0.15, 0.1)),
    (lower('heresy'), (0.55, 0.3, 0.25), ((1.0, 0.24, 0.06), 1.5), ((1.0, 0.4, 0.2), 0.9), ((1.0, 0.5, 0.12), 3.5), (1.0, 0.35, 0.1), (1.0, 0.2, 0.05)),
    (lower('violence'), (0.5, 0.2, 0.2), ((0.9, 0.07, 0.04), 0.9), ((1.0, 0.5, 0.4), 1.0), ((1.0, 0.85, 0.75), 2.0), (1.0, 0.12, 0.08), (1.0, 0.45, 0.1)),
    (lower('fraud'), (0.55, 0.5, 0.48), ((0.7, 0.55, 0.28), 1.5), ((1.0, 0.92, 0.82), 1.1), ((1.0, 0.9, 0.8), 3.0), (1.0, 0.7, 0.25), (0.7, 0.7, 0.85)),
    (lower('treachery'), (0.9, 1.0, 1.1), ((0.45, 0.8, 1.0), 2.6), ((0.6, 0.85, 1.0), 0.6), ((0.7, 0.95, 1.0), 1.6), (0.55, 0.9, 1.0), (0.85, 0.95, 1.0)),
)


def _weather(s, g, V, k):
    """What the air is full of in circle k. Its streaks and mist were set for a fall of 32 m/s:
    they race up past the band as many times faster as the fall through k is (living as much
    shorter, so they still reach as high, and coming as much thicker, so there are as many)."""
    at = (AXIS[0], -30.0, AXIS[2])
    puff = A.tex(V, 'Puff')
    rush = SPEED[k - 1] / 32.0

    def streaks(name, speed, size, colours, rate, most, euler=(0, 0, 0), intensity=5.0, stretch=0.06, noise=1.5, box=(24, 6, 24), pos=at, life=(1.6, 2.6)):
        speed, life, rate = [v * rush for v in speed], [v / rush for v in life], rate * rush
        A.particles(s, g, name, pos, euler, Shape='Box', BoxSize=list(box), Lifetime=list(life), Speed=list(speed), Size=list(size),
                    StartColor=list(colours[0]), StartColor2=list(colours[1]), EndColor=list(colours[2]), Intensity=intensity, Gravity=0.0, Drag=0.0,
                    NoiseStrength=noise, NoiseFrequency=0.4, Blend='Additive', EmissionRate=rate, MaxParticles=most, Alignment='Stretched',
                    StretchFactor=stretch, FadeIn=0.05)

    def mist(name, colours, alpha, rate, most, speed=(14, 22), size=(2.5, 5.0)):
        speed, rate = [v * rush for v in speed], rate * rush
        A.particles(s, g, name, at, Shape='Box', BoxSize=[24, 4, 24], Lifetime=[round(2.4 / rush, 3), round(3.6 / rush, 3)], Speed=list(speed), Size=list(size), EndSize=1.6,
                    StartColor=list(colours[0]), StartColor2=list(colours[1]), EndColor=list(colours[2]), StartAlpha=alpha, EndAlpha=0.0, Gravity=0.0,
                    Drag=0.0, NoiseStrength=0.8, Blend='Alpha', EmissionRate=rate, MaxParticles=most, Texture=puff, FadeIn=0.25)
    if k == 1:
        mist('Mist', ((0.6, 0.66, 0.8), (0.4, 0.45, 0.6), (0.3, 0.33, 0.45)), 0.16, 12, 50, speed=(9, 15), size=(3.5, 7.0))
        streaks('Motes', (16, 26), (0.03, 0.06), ((0.7, 0.8, 1.0), (0.5, 0.6, 0.9), (0.3, 0.4, 0.7)), 60, 180, intensity=2.5, stretch=0.04)
    elif k == 2:
        # The wind: across the shaft, not up it.
        for i, yaw in enumerate((0, 120, 240)):
            a = math.radians(yaw)
            streaks(f'Gale {i}', (30, 46), (0.03, 0.08), ((1.0, 0.6, 0.9), (0.8, 0.3, 0.9), (0.5, 0.1, 0.6)), 70, 150, euler=(0, -yaw, -78),
                    intensity=4.0, stretch=0.09, noise=4.0, box=(10, 22, 30), pos=(AXIS[0] + 16 * math.cos(a), 2.0, AXIS[2] + 16 * math.sin(a)), life=(0.8, 1.3))
        mist('Storm wrack', ((0.35, 0.1, 0.3), (0.2, 0.08, 0.25), (0.1, 0.05, 0.12)), 0.2, 12, 50, speed=(20, 30))
    elif k == 3:
        streaks('Rain', (26, 40), (0.025, 0.05), ((0.6, 0.75, 0.6), (0.45, 0.55, 0.45), (0.3, 0.4, 0.3)), 180, 440, euler=(0, 0, 9), intensity=1.8, stretch=0.1,
                noise=0.3)
        streaks('Hail', (20, 30), (0.07, 0.12), ((0.8, 0.9, 0.85), (0.6, 0.7, 0.65), (0.4, 0.5, 0.45)), 40, 110, euler=(0, 0, 9), intensity=1.6, stretch=0.0, noise=0.6)
        mist('Sleet', ((0.3, 0.36, 0.22), (0.2, 0.25, 0.15), (0.1, 0.13, 0.08)), 0.2, 10, 40)
    elif k == 4:
        streaks('Coin', (14, 24), (0.05, 0.1), ((1.0, 0.85, 0.4), (1.0, 0.7, 0.2), (0.8, 0.45, 0.05)), 80, 240, intensity=5.0, stretch=0.02, noise=2.5)
    elif k == 5:
        mist('Marsh gas', ((0.2, 0.4, 0.33), (0.12, 0.3, 0.26), (0.05, 0.14, 0.12)), 0.22, 14, 55)
        streaks('Spite', (18, 30), (0.04, 0.08), ((1.0, 0.3, 0.2), (1.0, 0.15, 0.1), (0.5, 0.05, 0.03)), 30, 90, intensity=5.0, noise=3.0)
    elif k == 6:
        streaks('Embers', (20, 36), (0.04, 0.1), ((1.0, 0.7, 0.3), (1.0, 0.35, 0.08), (1.0, 0.2, 0.03)), 110, 300, intensity=6.0)
        mist('Tomb smoke', ((0.22, 0.08, 0.04), (0.1, 0.06, 0.05), (0.05, 0.04, 0.04)), 0.24, 14, 55)
    elif k == 7:
        # The rain of fire comes down slower than they do: broad flakes, drifting up past them.
        A.particles(s, g, 'Rain of fire', at, Shape='Box', BoxSize=[26, 6, 26], Lifetime=[3.0, 4.5], Speed=[9, 16], Size=[0.12, 0.34], StartColor=[1.0, 0.7, 0.25],
                    StartColor2=[1.0, 0.4, 0.1], EndColor=[1.0, 0.15, 0.02], Intensity=7.0, Gravity=0.0, Drag=0.0, NoiseStrength=1.2, NoiseFrequency=0.3,
                    Blend='Additive', EmissionRate=90, MaxParticles=420, Texture=puff, FadeIn=0.1, AngularVelocity=[-90, 90])
        mist('Blood steam', ((0.4, 0.04, 0.03), (0.25, 0.03, 0.03), (0.1, 0.02, 0.02)), 0.22, 12, 50)
    elif k == 8:
        mist('Pitch smoke', ((0.3, 0.26, 0.12), (0.16, 0.14, 0.1), (0.06, 0.06, 0.05)), 0.26, 16, 60)
        streaks('Sparks', (18, 30), (0.04, 0.08), ((1.0, 0.85, 0.4), (1.0, 0.6, 0.15), (0.9, 0.3, 0.05)), 60, 170, intensity=5.0, noise=2.5)
    elif k == 9:
        streaks('Snow', (12, 20), (0.04, 0.09), ((0.9, 0.97, 1.0), (0.7, 0.88, 1.0), (0.5, 0.75, 1.0)), 150, 520, euler=(0, 0, 14), intensity=2.2, stretch=0.02,
                noise=2.2, life=(2.2, 3.4))
        mist('Breath of the ice', ((0.75, 0.88, 1.0), (0.55, 0.72, 0.9), (0.35, 0.5, 0.7)), 0.18, 14, 55, speed=(8, 13), size=(3.5, 7.0))


def clocked(s, parent, label, on, clip_path, pos=(0, 0, 0), loop=True, rush=False):
    """An entity whose clip is held to the song's clock from the moment the story flag lands
    (VenueStory Mode Clock), and its 'Body' child: put what moves under it."""
    root = s.entity(label, parent, pos)
    body = s.entity('Body', root)
    root.add({'Type': 'Sequence', 'Clip': clip_path, 'PlayOnStart': False, 'Loop': loop, 'Speed': 1.0,
              'Bindings': [{'Slot': 'Body', 'Target': body.guid}]})
    marker = {'Type': 'VenueStory', 'Flag': on, 'WhenSet': True, 'FadeSeconds': 0.0, 'Mode': 'Clock', 'Speed': 1.0}
    if rush:
        marker['Rush'] = True
    root.add(marker)
    return body


_MADE = None


def hold(k):
    """Seconds a shot riding up with circle k's rock holds: shorter as the fall gets faster, so
    that the ride stays inside the tube."""
    return round(max(2.6, min(3.6, 270.0 / SPEED[k - 1])), 2)


def copies(k, period=None):
    """How many periods of circle k are stacked up its tube: enough that a camera riding up with
    the rock for a whole shot (the band level with it half way) has rock round it from start to
    end whatever the loop's phase, and some to spare above and below."""
    period = period or made()[k - 1][0]
    ride = SPEED[k - 1] * hold(k)
    return max(4, int(math.ceil((ride + period + 34.0) / period)))


def made():
    """Every circle's dressing, built once: [(period, dressing, glows, height of its tube)]."""
    global _MADE, _wind
    if _MADE is None:
        _MADE = []
        for k, look in enumerate(LOOKS, 1):
            _wind = DROP if k % 2 else -DROP
            period, solid, glow = look[0](random.Random(100 + k))
            _MADE.append((period, solid, glow, period * copies(k, period)))
        _wind = 0.0
    return _MADE


def travel(k):
    """Centre separation with a strip of bare shaft even at the lowest outgoing loop phase.
    The incoming loop waits at -period/2. The throat has no loop during this move."""
    previous, above = 0.0, SHAFT
    if k > 1:
        previous, _, _, above = made()[k - 2]
    period, _, _, height = made()[k - 1]
    return (above + previous + height - period) / 2 + 32.0


def arrives(V, k):
    """A shared lift for both tubes. Match the outgoing and incoming speeds at the joins.
    The middle covers the remaining distance, including the strip of bare rock."""
    frames, d = int(TRAVEL * 30), travel(k)
    before = stream(k - 1)[1] if k > 1 else SPEED[0]
    after = stream(k)[1]
    path = [(0, 0.0), (30, before), (frames - 30, d - after), (frames, d)]

    def lift_clip(name, offset):
        keys = [(frame, (0, y + offset, 0)) for frame, y in path]
        return P.clip(V, f'Circle{k}{name}', frames, [P.track('Position', keys)])
    return lift_clip('Arrives', -d), lift_clip('Above', 0.0)


def _markers(e, beat, mood):
    """Put a VenueBeat (beat: its fields) and a VenueMood (mood: its fields) on e."""
    if beat:
        e.add(dict({'Type': 'VenueBeat', 'Offset': [0.0, 0.0, 0.0], 'Sway': False}, **{f: list(v) if isinstance(v, tuple) else v for f, v in beat.items()}))
    if mood:
        e.add(dict({'Type': 'VenueMood'}, **{f: list(v) if isinstance(v, tuple) else v for f, v in mood.items()}))
    return e


def _moves(beat, mood):
    """Whether beat and mood both move their entity (so the mood needs a parent of its own)."""
    def moved(d, f):
        return d and any(abs(c) > 1e-9 for c in d.get(f, (0, 0, 0)))
    return bool(mood and (moved(mood, 'Offset')) and beat)


def _model_with(s, parent, label, path, pos, euler, material, beat, mood):
    """A model at pos carrying beat and mood (the mood on a parent at pos when both move it)."""
    if _moves(beat, mood):
        parent = _markers(s.entity(label + ' (as the playing goes)', parent, pos), None, mood)
        pos, mood = (0, 0, 0), None
    if path is None:
        return _markers(s.entity(label, parent, pos, euler), beat, mood)
    return _markers(A.model(s, parent, label, path, pos, euler, 1.0, material, shadows=False), beat, mood)


def build(s, fall, V):
    """The nine circles under fall (the group the fall shows in)."""
    for k, (maker, tint, (wall_glow, wall_power), (prop_glow, prop_power), (fire_glow, fire_power), below, above) in enumerate(LOOKS, 1):
        name = CIRCLES[k - 1][0]
        period, solid, glow, height = made()[k - 1]
        n = copies(k, period)
        # There from its flag (far below, under the circle they are in) until the one after next
        # (far above by then); it comes up on its own flag and goes on up on the next.
        # Both culled while hidden (DRU-113): a circle waits, shrunk to a point far below, from 'fell'
        # until its flag, and is gone again from the one after next to the landing.
        g = P.gated(s, fall, f'Circle {k}: {name}', flag(k), True, 1.0, (AXIS[0], -3 * travel(k), AXIS[2]), cull=True)
        if k + 2 <= len(LOOKS):
            g = P.gated(s, g, f'Circle {k} (until the one after next)', flag(k + 2), False, 1.0, (AXIS[0], 3 * travel(k + 1), AXIS[2]), cull=True)
        if k < len(LOOKS):
            g = clocked(s, g, f'{name} goes on up', flag(k + 1), arrives(V, k + 1)[1], loop=False)
        g = clocked(s, g, f'{name} comes up', flag(k), arrives(V, k)[0], loop=False)
        frames = stream(k)[0]
        # Centre the loop about the band so a camera can ride equally far in either direction.
        clip = P.clip(V, f'Circle{k}', frames, [P.track('Position', [(0, (0, -period / 2, 0)), (frames, (0, period / 2, 0))])])
        body = clocked(s, g, 'Streaming', flag(k), clip, rush=True)
        solid_mat = A.mat(V, 'Palette', (1, 1, 1), glow=prop_glow, power=prop_power)
        glow_mat = A.mat(V, 'Palette', (0, 0, 0), glow=fire_glow, power=fire_power, additive=True, both=True)
        A.model(s, body, 'Walls', walls(V, f'Circle{k}Walls', period, n, k * 7), AXIS, (0, 0, 0), 1.0,
                A.mat(V, 'Rock', tint, glow=wall_glow, power=wall_power, tiling=(2, 2)), shadows=False)
        if solid.tris:
            A.model(s, body, name, stack(V, f'Circle{k}', solid, period, n), AXIS, (0, 0, 0), 1.0, solid_mat, shadows=False)
        if glow.tris:
            A.model(s, body, name + ' glow', stack(V, f'Circle{k}Glow', glow, period, n), AXIS, (0, 0, 0), 1.0, glow_mat, shadows=False)
        # The damned not in a crowd of their own: each group dips with the beat its own way (on
        # it, every other one, off it), and their heads nod on top of that.
        for i, (bodies, heads) in enumerate(solid.folk):
            if not bodies.tris and not heads.tris:
                continue
            dip, every, late = ((0.12, 1.0, 0.0), (0.2, 2.0, 0.0), (0.1, 1.0, 0.5))[i % 3]
            folk = s.entity(f'{name}, the damned {i}', body, AXIS)
            folk.add({'Type': 'VenueBeat', 'Offset': [0.0, -dip, 0.0], 'Every': every, 'Phase': late, 'Sway': False})
            if bodies.tris:
                A.model(s, folk, 'Bodies', stack(V, f'Circle{k}Folk{i}', bodies, period, n), (0, 0, 0), (0, 0, 0), 1.0, solid_mat, shadows=False)
            if heads.tris:
                nod = A.model(s, folk, 'Heads', stack(V, f'Circle{k}Heads{i}', heads, period, n), (0, 0, 0), (0, 0, 0), 1.0, solid_mat, shadows=False)
                nod.add({'Type': 'VenueBeat', 'Offset': [0.0, -0.1, 0.0], 'Every': 1.0, 'Phase': late, 'Sway': False})
        # One model per crowd part. Instance the same period along the
        # stream to keep the detailed faces out of the repeated vertex data.
        def positions(at):
            for j in range(n):
                yield (AXIS[0] + at[0], AXIS[1] + at[1] + (j - n / 2.) * period, AXIS[2] + at[2])

        for i, (key, (crowd, beat, head_beat, mood)) in enumerate(solid.crowds.items()):
            if not crowd.tris and not crowd.head.tris:
                continue
            file = f'Circle{k}Crowd{i}'
            bodies = A.prop(V, file, lambda m: m.merge(crowd)) if crowd.tris else None
            heads = A.prop(V, file + 'Heads', lambda m: m.merge(crowd.head)) if crowd.head.tris else None
            for pos in positions((0, 0, 0)):
                e = _model_with(s, body, f'{name}: {key}', bodies, pos, (0, 0, 0), solid_mat, beat, mood)
                if heads:
                    _markers(A.model(s, e, 'Heads', heads, material=solid_mat, shadows=False), head_beat, None)
        for action, at, rotation, scale, options in solid.rigs:
            for pos in positions(at):
                mount = s.entity(f'{name}: {action}', body, pos, rotation, (scale,) * 3)
                controls = options
                if _moves(options.get('beat'), options.get('mood')):
                    _markers(mount, None, options['mood'])
                    mount = s.entity(action, mount)
                    controls = dict(options, mood=None)
                I.build_rig(s, mount, V, action, solid_mat, glow_mat, **controls)
        # The pieces (Dress.piece): each on its own pivot, once in every copy of the period.
        files = {}
        for key, mesh, at, euler, scale, beat, mood, lit in solid.pieces:
            known = files.setdefault(key, [])
            for j, (seen, _) in enumerate(known):
                if seen is mesh:
                    path = known[j][1]
                    break
            else:
                whole = Mesh(mesh.name)
                whole.merge(mesh)
                if isinstance(mesh, Folk):
                    whole.merge(mesh.head)
                path = A.prop(V, f'Circle{k}Piece_{"".join(c for c in key.title() if c.isalnum())}{len(known) or ""}', lambda m, w=whole: m.merge(w))
                known.append((mesh, path))
            for pos in positions(at):
                e = _model_with(s, body, f'{name}: {key}', path, pos, euler, glow_mat if lit else solid_mat, beat, mood)
                if scale != 1.0:
                    sc = scale if isinstance(scale, tuple) else (scale, scale, scale)
                    for c in e.components:
                        if c.get('Type') == 'Transform':
                            c['Scale'] = [float(v) for v in sc]
        if k == 2:
            # The hurricane round the band (not on the rock: it goes round with them, as fast as
            # they fall). While the playing is bad it whips them round faster (VenueMood Speed),
            # and a third whirl takes souls up and away off it, out of the crowd.
            rng = random.Random(202)
            wind_mat = A.mat(V, 'Palette', (0, 0, 0), glow=(1.0, 0.5, 0.9), power=0.45, additive=True, both=True)
            for i, (r0, r1, count, seconds) in enumerate(((6.2, 8.6, 22, 5.0), (9.0, 11.6, 34, ORBIT[2]))):
                frames = int(seconds * 30)
                spin = P.clip(V, f'Circle2Whirl{i}', frames, [P.track('Rotation', [(0, (0, 0, 0)), (frames // 3, (0, 120, 0)), (2 * frames // 3, (0, 240, 0)), (frames, (0, 359.9, 0))])])
                ring = P.looping(s, g, f'Hurricane {i}', spin, AXIS)
                _markers(s.entities[-2], None, {'Speed': 2.4, 'Seconds': 1.5})
                souls, wind = lust_whirl(V, f'Circle2Whirl{i}', rng, r0, r1, count)
                A.model(s, ring, 'The lustful', souls, (0, 0, 0), (0, 0, 0), 1.0, solid_mat, shadows=False)
                A.model(s, ring, 'Wind', wind, (0, 0, 0), (0, 0, 0), 1.0, wind_mat, shadows=False)
            rise, frames = 36.0, 75
            away = P.clip(V, 'Circle2Away', frames, [P.track('Position', [(0, (0, 0, 0)), (frames, (0, rise, 0))]),
                                                      P.track('Rotation', [(0, (0, 0, 0)), (frames // 3, (0, -120, 0)), (2 * frames // 3, (0, -240, 0)), (frames, (0, -359.9, 0))])])
            cycled = _markers(s.entity('Hurricane, taking them away', g, AXIS), None, bad())
            ring = P.looping(s, cycled, 'Up and away', away)
            souls, _ = lust_whirl(V, 'Circle2Away', rng, 4.5, 12.0, 26, rise)
            A.model(s, ring, 'The lustful, going', souls, (0, -1.5 * rise, 0), (0, 0, 0), 1.0, solid_mat, shadows=False)
        if k == 3:
            # Cerberus: sat on the lower ledge going up with it (his own clip, as fast as the
            # rock), until in_circle_3_c; then running after the band, his own clip from that
            # flag, under a VenueMood that leaves him behind them while the playing is bad.
            sits, runs = cerberus_clips(V)
            glow_eyes = A.mat(V, 'Palette', (0, 0, 0), glow=(1.0, 0.5, 0.3), power=2.2, additive=True, both=True)
            hide = A.mat(V, 'Palette', (1, 1, 1), glow=(0.9, 0.75, 0.55), power=1.42)
            sat = clocked(s, P.between(s, g, 'Cerberus, sitting', None, 'in_circle_3_c', 0.0, AXIS), 'Cerberus sits', flag(3), sits, loop=False)
            watch = s.entity('Cerberus • alert', sat, scale=(CERBERUS_SIZE,) * 3)
            I.build_rig(s, watch, V, 'Cerberus', hide, glow_eyes, take='Watch', cue='in_circle_3_b')
            behind = s.entity('Cerberus, as the playing goes', g)
            run = clocked(s, P.between(s, behind, 'Cerberus, running', 'in_circle_3_c', None, 0.0, AXIS), 'Cerberus runs', 'in_circle_3_c', runs, loop=False)
            # Offset the clock's root, so he starts at his sitting mark at every mood and
            # loses ground during the dive. Keep him in the chase camera's frame.
            _markers(run.parent, None, {'Offset': (0.0, 6.0, 0.0), 'Seconds': CERBERUS_CATCH})
            chase = s.entity('Cerberus • give chase', run, scale=(CERBERUS_SIZE,) * 3)
            dog = I.build_rig(s, chase, V, 'Cerberus', hide, glow_eyes, take='Chase', cue='in_circle_3_c')
            s.light('Cerberus glare', dog['Chest'], (0, 1.8, 5), 'Point', (1., .45, .2), 130., 11, fog=FOG)
        # Its light and its weather don't travel with it: they take over round the band from the
        # last circle's as it comes.
        air = P.gated(s, fall, f'{name}, its air', flag(k), True, FADE, AXIS)
        if k < len(LOOKS):
            air = P.gated(s, air, f'{name}, its air (until the next)', flag(k + 1), False, FADE, AXIS)
        _weather(s, air, V, k)
        # Below even the lowest riding lens. At -95 the camera passed through a bright disc.
        A.glow_card(s, air, V, f'{name}, the depth', (AXIS[0], -210, AXIS[2]), 70.0, below, 2.2, (90, 0, 0))
        s.light(f'{name} below', air, (AXIS[0], -12, AXIS[2]), 'Point', below, 2600.0, 45, fog=FOG)
        s.light(f'{name} above', air, (AXIS[0], 16, AXIS[2]), 'Point', above, 1300.0, 40, fog=FOG)
        # The band's own light here: the two above and below only catch the tops and soles of them.
        key = tuple(0.45 + 0.55 * c for c in below)
        for i, x in enumerate((-5.0, 5.0)):
            at = (x, 4.5 - 2.5 * i, -6.5)
            s.light(f'{name} key {i}', air, at, 'Spot', key, 1100.0 - 300.0 * i, 24, rot=look_rotation(at, (x * 0.2, 2.2, 3.5)), inner=20, outer=38, fog=FOG)


# ---- the shots from inside the circles ----------------------------------------------------------
# The ledge marks are in period space. Freeze the eye height that determines
# each cue, so a new silhouette or a different triangle count cannot move a cut.
VIEWS = {
    1: (
        dict(y=20.0, eye=(9.45519, 28.21053, -3.25568), aim=(11.65472, 26.63684, 1.84593), fov=52.0, lead='r',
             do="Low along the lip of Limbo's colonnade, the shades packed two deep down the line of it, a wall of sad watchers: weeping, hands to their faces, swaying and holding back (dancing when the drums are good); the band drops past them and is gone."),
        dict(y=20.0, eye=(-5.2, 27.50526, 10.6), aim=(2.0, 21.96, 11.52), fov=57.0, lead='l',
             do="Over the colonnade, the castle's gates above it: the shades in droves along the ledge, watching them go by."),
    ),
    2: (
        dict(y=30.0, eye=(11.48711, 25.71053, 1.61441), aim=(11.03215, 29.28947, 8.61926), fov=55.0, lead='r',
             do='In the storm among the lustful along the wall, swimming up against the wind that drags them down (dancing in it when the drums are good, flung about by it when not): the band streaks down past them.'),
    ),
    3: (
        dict(y=50.0, eye=(9.46, 56.68947, 1.32), aim=(10.86, 54.4, 8.54), fov=52.0, lead='r',
             do='Low over the mire, the gluttons sunk to the waist in it, fat, still feasting, rocking to the music under the rain: the band falls past them.'),
    ),
    4: (
        dict(y=48.0, eye=(-6.93, 54.18421, -0.74), aim=(-12.12, 53.23, 0.69), fov=54.0, lead='l',
             do='Side on to a team of the hoarders from out in the shaft, a little below them: three men shoving a boulder up the slope with their chests, heaving on the big notes (in step when the drums are good, bumping into each other when not); the band falls past behind.'),
        dict(y=14.0, eye=(6.42788, 14.62105, 7.66044), aim=(0.0, 14.72632, 12.3), fov=55.0, lead='r',
             do="Along the wasters' road, up the slope: the whole column of boulders and pushers winding up it into the distance."),
    ),
    5: (
        dict(y=22.0, eye=(4.0, 27.21053, 4.8), aim=(6.23, 25.18, 10.25), fov=56.0, lead='l',
             do="Waist deep in the Styx among the wrathful: the river is a pool party and a mosh pit, shoving each other about on the beat (it dies down when the drums are wrong): the band falls past the watchtower's fires."),
        dict(y=22.0, eye=(7.95, 31.97368, 1.88), aim=(11.48, 26.93, 3.22), fov=55.0, lead='r',
             do='The pit from over the reeds on its other side, rings and a ball bobbing in it: the band drops through the marsh gas.'),
    ),
    6: (
        dict(y=40.5, eye=(8.46, 38.39474, 13.31), aim=(7.67, 37.26, 6.55), fov=48.0, lead='l',
             do='Out among the chains hung from the wall of Dis, beside a maiden as she swings, the face of the damned screaming out of her window, the line of them going on round the ring: swinging to the music when the drums are good, hanging still and red hot when not. The band drops past.'),
        dict(y=44.0, eye=(9.77037, 41.42105, 11.64388), aim=(2.67957, 38.59096, 9.79812), fov=55.0, lead='r',
             do="Looking down past the maidens to the heretics' burning tombs under them: swinging in time when the drums are good, hanging still while the fires flare up the chains at them when not. The band falls through the smoke."),
    ),
    7: (
        dict(y=66.0, eye=(6.95, 71.39474, 6.66), aim=(11.06, 76.9, 3.85), fov=59.0, lead='l',
             do='From behind the wood of the suicides, the river glowing beyond it: the twisted trees lashing at the harpies and driving them off over the river when the drums are good, the harpies in them tearing at them when not. The band falls past the branches.'),
        dict(y=21.0, eye=(-4.27, 20.77368, 5.41), aim=(-7.88, 20.96, 7.81), fov=53.0, lead='l',
             do='On the bank of Phlegethon, the murderers in the boiling blood to the waist rocking out and the skeletons on the burning sand up and dancing (under the blood and lying dead when the drums are bad): the band comes down through the rain of fire.'),
    ),
    8: (
        dict(y=114.0, eye=(9.72, 109.80526, -4.14), aim=(12.23, 110.66, 0.13), fov=56.0, lead='r',
             do='The first ditch: the panderers and seducers filing round, a horned demon cracking his whip at them on the beat.'),
        dict(y=66.0, eye=(-0.21, 67.07368, 15.28), aim=(2.516, 66.6, 11.48), fov=60.0, lead='l',
             do="The fifth ditch of Malebolge, a Malebranche's hook jabbing in the near side and the grafters coming up out of the boiling pitch: the band falls past the ditches stacked down the spiral."),
    ),
    9: (
        dict(y=62.0, eye=(-5.42, 61.61579, 5.02), aim=(-10.54, 61.47, 8.87), fov=45.0, lead='l',
             do='Low over the ice of Caina among the traitors frozen in it to the chest: they still rock out, heads banging, when the drums are good (stiff as the ice when not). The band drops through the snow.'),
        dict(y=8.0, eye=(-6.41, 8.08421, 3.25), aim=(-10.69, 5.85, 4.17), fov=49.0, lead='r',
             do='Deeper, in Judecca: only faces left out of the ice, and a hand making the horns (clawing at nothing when the drums are bad): the band presses on down toward the heart of hell.'),
    ),
}


def stream(k):
    """Circle k's loop: its length in frames, and the speed that comes to (m/s, near its SPEED)."""
    period = made()[k - 1][0]
    frames = int(round(period / SPEED[k - 1] * 30))
    return frames, period * 30.0 / frames


def pass_time(k, y, want):
    """Seconds after circle k's flag at which height y of its period is level with the band, the
    time nearest want. Its stream starts at -period/2 once the shared lift has finished."""
    period = made()[k - 1][0]
    v = stream(k)[1]
    lap = period / v
    base = TRAVEL + ((BAND_Y - y + (copies(k) + 1) / 2.0 * period) % period) / v
    return base + round((want - base) / lap) * lap


def _right(eye, target):
    """The picture's right, flat (the engine's camera: +x to the right looking down +z)."""
    f = (target[0] - eye[0], target[2] - eye[2])
    n = math.hypot(*f) or 1.0
    return (f[1] / n, -f[0] / n)


def _lead_side(eye, target, other):
    """'l' or 'r': the side of the picture target is on, from eye, with other on the far side."""
    rx, rz = _right(eye, other)
    return 'r' if (target[0] - eye[0]) * rx + (target[2] - eye[2]) * rz > 0 else 'l'


def _ride(k, eye, aim, fov, seconds, after=0.0):
    """The two ends of a camera's ride up with circle k's rock, seconds long, the band level with
    its eye half way (and after seconds more on the end): eye and aim are in the period (about
    the axis); the views are in the venue."""
    v = stream(k)[1]
    half = v * seconds / 2.0
    out = []
    for sign in (-1, 1):
        y = BAND_Y + sign * half + (v * after if sign > 0 else 0.0)
        at = (AXIS[0] + eye[0], y, AXIS[2] + eye[2])
        to = (AXIS[0] + aim[0], y + aim[1] - eye[1], AXIS[2] + aim[2])
        out.append((tuple(round(c, 3) for c in at), tuple(round(c, 3) for c in to), fov))
    return out


# ---- Cerberus ---------------------------------------------------------------------------------
# He sits on Gluttony's lower ledge (CERBERUS_AT degrees, this far out, this big), going up with
# the rock, his heads cocked at the band as they fall past (in_circle_3_b: over his shoulder);
# then he leaps off it after them and runs head first down through the shaft, level with them,
# between them and the ledges' lips, going round the outside of the fall (in_circle_3_c, the flag he leaps on, follows him) until the next circle takes him away
# above (Gluttony's tube goes on up, and he with it). He falls behind while the player misses
# (VenueMood Offset). He keeps pace with the band, not with the rock: his run is his own clip.
CERBERUS_R = 14.4
CERBERUS_HEADS = 8.8        # his heads' height over his paws, sitting
CERBERUS_RUN_R = 7.4        # his middle's radius as he runs (inside the ledges' lips, outside the band)
CERBERUS_SIZE = 1.27        # one skeleton and one scale through the launch
CERBERUS_TURN = 9.0         # degrees a second he goes round the wall as he runs
CERBERUS_CATCH = 1.7        # seconds from his leap to being level with them
CERBERUS_WATCH = (2.4, 0.9)  # the over-the-shoulder shot: seconds before the band is level with his heads (from the end of the mire's), and after
CERBERUS_CHASE = 6.6        # the chase shot's length


def _euler(forward, up):
    """Euler degrees (rot()'s order) turning +z to forward and +y to up (up made square to it)."""
    f = A_unit(forward)
    u = A_unit(tuple(up[i] - f[i] * sum(up[j] * f[j] for j in range(3)) for i in range(3)))
    x = (u[1] * f[2] - u[2] * f[1], u[2] * f[0] - u[0] * f[2], u[0] * f[1] - u[1] * f[0])
    # R = [x u f] (columns) = Rz Ry Rx.
    b = math.asin(max(-1.0, min(1.0, -x[2])))
    a = math.atan2(u[2], f[2])
    g = math.atan2(x[1], x[0])
    return tuple(round(math.degrees(v), 3) for v in (a, b, g))


def A_unit(v):
    n = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / n for c in v)


def cerberus_times():
    """When the band is level with his heads, and when he leaps: seconds after Gluttony's flag."""
    a = math.radians(CERBERUS_AT)
    t_p = pass_time(3, 16.0 + lift(a, DROP) + CERBERUS_HEADS, PASS_AT[3][1])
    return t_p, t_p + CERBERUS_WATCH[1]


def cerberus_sits(t):
    """Where his paws are (venue, the circle at rest) t seconds after Gluttony's flag, and the
    turn that faces him at the axis."""
    a = math.radians(CERBERUS_AT)
    t_p, _ = cerberus_times()
    v = stream(3)[1]
    x, _, z = pol(a, CERBERUS_R, 0.0)
    return (AXIS[0] + x, BAND_Y - CERBERUS_HEADS + v * (t - t_p), AXIS[2] + z), (0.0, math.degrees(math.atan2(-x, -z)), 0.0)


def cerberus_runs(t):
    """Where he is and how he is turned t seconds after he leaps (his origin, under his paws),
    his angle round the shaft (radians) and where his middle is. He runs head first down through the air inside the
    ledges' lips, his back turned the way he goes round."""
    _, leap = cerberus_times()
    v = stream(3)[1]
    a = math.radians(CERBERUS_AT + CERBERUS_TURN * max(t, 0.0))
    start, _ = cerberus_sits(leap)
    y0 = start[1] + 3.6 * CERBERUS_SIZE
    # Up off the ledge with the rock's speed, over, and down after them: a curve from going up at
    # v to level with the band at rest, then level (heaving a little as he runs).
    u = min(max(t, 0.0) / CERBERUS_CATCH, 1.0)
    h00, h10, h01 = 2 * u ** 3 - 3 * u ** 2 + 1, u ** 3 - 2 * u ** 2 + u, -2 * u ** 3 + 3 * u ** 2
    y = h00 * y0 + h10 * v * CERBERUS_CATCH + h01 * (BAND_Y + 1.0)
    if t > CERBERUS_CATCH:
        y += .82 * (1 - math.cos((t - CERBERUS_CATCH) * 1.6))
    s = min(max(t, 0.0) / 0.7, 1.0)
    s = s * s * (3 - 2 * s)
    inward = (-math.cos(a), 0.0, -math.sin(a))
    ahead = (-math.sin(a), 0.0, math.cos(a))
    # From sat up facing the axis to head down, his back the way he goes round.
    face = A_unit(tuple(inward[i] * (1 - s) + (-1.0 if i == 1 else 0.0) * s + ahead[i] * 0.25 * s for i in range(3)))
    up = A_unit(tuple((1.0 if i == 1 else 0.0) * (1 - s) + ahead[i] * s for i in range(3)))
    r = CERBERUS_R + (CERBERUS_RUN_R - CERBERUS_R) * s
    x, _, z = pol(a, r, 0.0)
    # (r and y are his middle's: the origin is under his paws.)
    lift_ = 3.6 * CERBERUS_SIZE
    return (AXIS[0] + x - up[0] * lift_, y - up[1] * lift_, AXIS[2] + z - up[2] * lift_), _euler(face, up), a, (AXIS[0] + x, y, AXIS[2] + z)


def cerberus_clips(V):
    """His two clips: sitting (from Gluttony's flag, going up with the rock until he leaps) and
    running (from the leap, on until the circle has gone)."""
    _, leap = cerberus_times()
    last = int(math.ceil((leap + 1.0) * 30))
    sits = P.clip(V, 'CerberusSits', last, [P.track('Position', [(0, cerberus_sits(0)[0]), (last, cerberus_sits(last / 30.0)[0])]),
                                            P.track('Rotation', [(0, cerberus_sits(0)[1]), (last, cerberus_sits(0)[1])])])
    frames = int(math.ceil((lasts(3) - leap + TRAVEL + 1.0) * 30))
    keys = [(f, cerberus_runs(f / 30.0)) for f in range(frames + 1)]
    runs = P.clip(V, 'CerberusRuns', frames, [P.track('Position', [(f, r[0]) for f, r in keys]), P.track('Rotation', [(f, r[1]) for f, r in keys])])
    return sits, runs


def cerberus_shots():
    """Over his shoulder as he watches them go by, then ahead of him looking back up the shaft."""
    t_p, leap = cerberus_times()
    watch = []
    for t in (t_p - CERBERUS_WATCH[0], leap):
        paws, yaw = cerberus_sits(t)
        s = CERBERUS_SIZE

        def local(p):
            q = rot((p[0] * s, p[1] * s, p[2] * s), yaw)
            return (paws[0] + q[0], paws[1] + q[1], paws[2] + q[2])
        # At his shoulder, inside the wall even with the lateral offset.
        eye = local((-6.71, 8.61, 4.94))
        head = local((-.35, 5.3, 2.81))
        # At his middle head (all of it going up with him), turned out to its side of the picture
        # by the lead, so that the heads are clear of the note highway and the shaft the band
        # drops down is the other side. (Aimed between the two, he sat under the highway.)
        watch.append((tuple(round(c, 3) for c in eye), tuple(round(c, 3) for c in head), 64.0))
    out = [{'flag': 'in_circle_3_b', 'circle': 3, 'at': round(t_p - CERBERUS_WATCH[0], 3), 'hold': round(sum(CERBERUS_WATCH), 3), 'views': watch,
            'lead': _lead_side(watch[0][0], watch[0][1], AXIS),
            'do': 'Over Cerberus\'s shoulder on the ledge: the band catches his eye; he stops dead, all three heads cocked, ears up, like a dog, as they drop past his noses.'}]
    chase = []
    steps = 40
    for i in range(steps + 1):
        t = CERBERUS_CHASE * i / steps
        _, _, a, mid = cerberus_runs(t)
        # Look back up from ahead of the dive. The band crosses behind
        # the noses as the camera banks out to a three-quarter profile.
        dive = min(t / 1.65, 1.)
        arc = .5 - .5 * math.cos(math.pi * i / steps)
        c = pol(a + math.radians(99. + 35. * arc), 9.35, 0.)
        eye = (AXIS[0] + c[0], mid[1] - 3. - 8. * dive, AXIS[2] + c[2])
        # Split the vertical room between a runner on time and one
        # trailing by six metres. Leave the outside head inside the frame.
        dx, dz = mid[0] - eye[0], mid[2] - eye[2]
        aim = (mid[0] - .116 * dz, mid[1] + .48, mid[2] + .116 * dx)
        chase.append((tuple(round(v, 3) for v in eye), tuple(round(v, 3) for v in aim), 77. - 11. * arc))
    lead = _lead_side(chase[-1][0], chase[-1][1], (AXIS[0], BAND_Y, AXIS[2]))
    out.append({'flag': 'in_circle_3_c', 'circle': 3, 'at': round(leap, 3), 'hold': CERBERUS_CHASE, 'views': chase, 'lead': lead,
                'do': 'Cerberus gives chase: off the ledge and head first down the shaft after them, round the outside of the fall, keeping level with the band (falling behind while the drums go wrong).'})
    return out


_SHOTS = None


def shots():
    """The story shots of the fall, two or three to a circle: [{flag, circle, at (seconds after
    the circle's flag), hold, views [(eye, target, fov), ...], lead, hand, do}]. All of them run
    at one speed (the story shot tag 'lin')."""
    global _SHOTS
    if _SHOTS is not None:
        return _SHOTS
    out = []
    for k in range(1, len(LOOKS) + 1):
        for i, view in enumerate(VIEWS[k]):
            eye, aim, lead = view['eye'], view['aim'], view['lead']
            y = eye[1]
            seconds = hold(k)
            out.append({'flag': f'in_circle_{k}' + ('_b' if i else ''), 'circle': k, 'at': round(pass_time(k, y, PASS_AT[k][i]) - seconds / 2.0, 3), 'hold': seconds,
                        'views': _ride(k, eye, aim, view.get('fov', 55.0), seconds), 'lead': lead, 'do': view['do'],
                        'ride': (eye, aim, view.get('fov', 55.0))})
        if k == 2:
            # Round the band with the hurricane, in the gap between its two rings and at the
            # outer one's pace: the lustful beside the camera hang there with it, the inner ring
            # overtakes, the band turns in the middle and the wall goes round behind.
            at, held, lap, radius = ORBIT
            steps = 8
            views = []
            for i in range(steps + 1):
                a = math.radians(-90.0) - math.tau * (held / lap) * i / steps
                eye = (AXIS[0] + radius * math.cos(a), BAND_Y + 0.6 - 1.3 * math.cos(2 * math.pi * i / steps), AXIS[2] + radius * math.sin(a))
                views.append((tuple(round(c, 3) for c in eye), (AXIS[0], BAND_Y, AXIS[2] + 0.4), 60.0))
            out.append({'flag': 'in_circle_2_b', 'circle': k, 'at': at, 'hold': held, 'views': views,
                        'do': 'Round and round the band with the hurricane, as one of the lustful: the others flung past the lens (whipped round faster, and away up the shaft, when the drums go wrong), the band turning in the eye of it.'})
        if k == 3:
            out.extend(cerberus_shots())
    out.sort(key=lambda s: (s['circle'], s['at']))
    # A ride that ends less than a second before the next look in its circle rides on up to it
    # (a little past: the later shot takes the screen), rather than leave the director's own cut
    # a flash of half a second between them; as far as the tube has rock to spare.
    for a, b in zip(out, out[1:]):
        gap = b['at'] - (a['at'] + a['hold'])
        k = a['circle']
        if 'ride' in a and b['circle'] == k and 0.0 < gap < 1.0:
            after = round(gap + 0.05, 3)
            period, _, _, height = made()[k - 1]
            if BAND_Y + stream(k)[1] * (a['hold'] / 2 + after) < (height - period) / 2 - 5.0:
                a['views'] = _ride(k, *a['ride'], a['hold'], after)
                a['hold'] = round(a['hold'] + after, 3)
    _SHOTS = out
    return _SHOTS


# The first crossing starts on the impact. Tilt back down from the tear to find the
# drummer in Limbo. Keep the other eight moves on the house side, rising from below
# the kit to look down into the next circle. The band stays on screen right.
IMPACT_LEAD = 0.18
ICE_EXIT = 'out_of_ice'


def crossings():
    """Story cameras for the crossings, in venue space. No chart cuts between the rims."""
    yield 'fell', TRAVEL + IMPACT_LEAD, [
        ((2.2, 0.4, -0.8), (0, 2.0, 3.0), 66),
        ((1.0, 1.0, -1.4), (0, 140, 3.2), 50),
        ((3.0, 4.6, -5.0), (0, 1.8, 3.0), 58)]
    for k in range(2, len(CIRCLES) + 1):
        # Stay with the band until the first ride when there is less than a bar to spare.
        first = next(shot['at'] for shot in shots() if shot['circle'] == k)
        duration = first + 0.05 if first < TRAVEL + 2.0 else TRAVEL + 0.25
        side = 1 if k % 2 else -1
        yield flag(k), round(duration, 3), [
            ((side * 3.4, -1.8, -4.0), (0, BAND_Y, 3.0), 56),
            ((side * 1.0, 3.0, -5.5), (0, BAND_Y, 3.0), 65),
            ((-side * 2.8, 7.0, -3.6), (0, BAND_Y - 0.5, 3.0), 58)]
    # Match the low kick camera on the island. The cut at landed takes over on contact.
    yield ICE_EXIT, 2.0, [
        ((3.6, 2.7, -1.8), (0, BAND_Y, 4.6), 58),
        ((2.6, 0.75, 0.9), (0.2, 1.0, 4.4), 54),
        ((2.4, 0.45, 1.2), (0.2, 0.7, 4.4), 52)]


def moments():
    """Every moment of the fall in the story manifest, in order: each circle's flag, its name and
    its shots from inside."""
    out = []
    for k in range(1, len(CIRCLES) + 1):
        name, caption = CIRCLES[k - 1][:2]
        speed = f'{SPEED[k - 1]:g} m/s'
        previous = CIRCLES[k - 2][0] if k > 1 else 'the road'
        arrival = {'On': cue(k), 'StateAfter': [flag(k), 'rush_0!']}
        if k > 1:
            arrival['Shot'] = 'story/' + flag(k)
        arrival['Do'] = f'Stay with the band as {previous} recedes overhead and {name} rises from below. Hold the same shot through the crossing.'
        out.append(arrival)
        out.append({'On': cue(k, CAPTION_AT), 'StateAfter': [], 'Caption': caption, 'CaptionSeconds': 4, 'Do': 'Its name, as it closes round them.'})
        out.append({'On': cue(k, TRAVEL), 'StateAfter': ['rush_100!'], 'Do': f'The walls of {name} now pass the band at about {speed}.'})
        for shot in (shot for shot in shots() if shot['circle'] == k):
            out.append({'On': cue(k, shot['at']), 'StateAfter': [shot['flag']], 'Shot': 'story/' + shot['flag'], 'Do': shot['do']})
    # Start the 2.5 s pose blend in the air so the kick reaches the island on landed.
    landing_share = round(SECTIONS[LANDING] / SONG, 3)
    out.append({'On': f'section:{LANDING}-2.5|at:{landing_share}-2.5', 'StateAfter': ['band_playing'],
                'Do': 'The band levels out above the snow. The kit touches down on the landing cue.'})
    # The sectionless stand-in has a shorter final passage. Give Judecca its close-up
    # there too, then pick up the drummer for the last metre of the fall.
    out.append({'On': f'section:{LANDING}-1.95|at:{landing_share}-1.1', 'StateAfter': [ICE_EXIT],
                'Shot': 'story/' + ICE_EXIT, 'Do': 'Leave the faces in the ice and follow the kick down into the snow.'})
    return out


def sync_manifest(path):
    """Write the fall's moments into the story manifest (Free Bird in highway-afterlife): every
    circle's flag, caption and shot moment is replaced by moments(), where the first of them was."""
    with open(path, encoding='utf-8') as f:
        text = f.read()
    data = json.loads(text)
    tail = '\n' if text.endswith('\n') else ''
    if json.dumps(data, indent=2, ensure_ascii=False) + tail != text:
        raise RuntimeError('the manifest is not laid out the way json.dumps writes it: not touching it')
    captions = {c[1] for c in CIRCLES}
    done = 0
    for song in (song for st in data.get('Sets', []) + data.get('ProposedSets', []) for song in st.get('Songs', [])):
        moments_ = song.get('Moments') or []
        if not any(flag(1) in m.get('StateAfter', []) for m in moments_):
            continue

        at = next(i for i, m in enumerate(moments_) if flag(1) in m.get('StateAfter', []))
        end = next(i for i, m in enumerate(moments_) if 'landed' in m.get('StateAfter', []))

        def ours(m):
            flags = m.get('StateAfter', [])
            return (m.get('Caption') in captions or flags in (['rush_100!'], [ICE_EXIT], ['band_playing'])
                    or any(f.startswith(('in_circle_', 'circle_')) for f in flags))
        kept = [m for m in moments_[at:end] if not ours(m)]
        song['Moments'] = moments_[:at] + moments() + kept + moments_[end:]
        done += 1
    if done != 1:
        raise RuntimeError(f'found {done} songs with the circles in the manifest')
    with open(path, 'w', encoding='utf-8') as f:
        f.write(json.dumps(data, indent=2, ensure_ascii=False) + tail)


if __name__ == '__main__':
    for shot in shots():
        print(f"{shot['flag']:16s} +{shot['at']:7.3f} s for {shot['hold']:g} s  from {shot['views'][0][0]} toward {shot['views'][0][1]}")
    if '--manifest' in sys.argv:
        sync_manifest(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Design', 'Story-Mode-Setlists.json'))
        print('Design/Story-Mode-Setlists.json: the circles\' shots written; now run Tools/Story/make_story.py')
