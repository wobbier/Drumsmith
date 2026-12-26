"""Contact's ending for StoryEventHorizon: what is beyond the Hall (make_story_event_horizon.py).

Contact is the set's fourth song. From 3:17 the Hall is sucked into the black hole; at 4:50 the band
is through the horizon and falling down a wormhole; at 5:55 they are launched through the multiverse; and
when they reach another universe’s surface the picture switches off (the story flag tv_off). This is a
block-out: the shapes, the timing and the cameras, to be dressed later. Story flags
(Design/Story-Mode-Setlists.json, Contact's Moments):

  tremor         the first jolt, and the hole takes the outside of the Hall first (exterior()):
                 from out past the end of a boom, looking back along it at the rotunda, its
                 beacon mast, panels and last bay snap off and go by the lens. The hole is
                 behind that camera: on the cut the hole in the window stops being the Hall's
                 picture of one (KerrDisk, a plane) and becomes the real thing, traced
                 (gravity(): the song's cross_ flags from here on). The booms go on losing a
                 piece every few seconds until
  falling_in     the black disc starts to grow in the window. The rest of the booms and the
                 walkway under the window are stripped off, then the window itself is torn out,
                 top first; and only then, with the window open, does anything inside go:
                 the house a guest at a time (the song's taken_ flags: the game's own crowd),
                 the plaques and plates off the walls, the ones by the window first, and dust
  tearing        the dome rips away in pieces
  breaking       the columns and the gallery walls go, the hole's side first
  hall_torn      what is left of the shell goes at once and the floor breaks up under the last
                 of the house; the band is left on the stage
                 dais, and the accretion disk is there below, coming up at them
  rings_taken    the last two rings whirl and throw themselves apart (gyro(): the array has been
                 turning since the song's cue and coming apart from the outside in since the
                 walls went); the dais is skimming the disk now, the gas streaming across it
  horizon        through the event horizon (crossing()), in one take: from the house's side the
                 hole's black is most of the picture; the camera goes round the band as the black
                 comes to half the sky and past it, its edge sweeping across the picture, and ends
                 on the hole's side of them looking back the way they came. What stands on the
                 dais is torn off it, and then the dais from under them
  last_light     (no cut: lights, and the band afloat) the outside is a circle now, the disk and
                 the Milky Way drawn into it, closing to a point behind the band and going red

All the way down the song's ride_ flags shake the cameras harder and its lens_ flags bend the
scene further round the hole (the VenueLens marker: gravity()). There is one hole in the picture:
the Hall's own (KerrDisk) until the tremor, the traced one after, each hidden while the other
shows. The traced hole is worked out for every pixel (Tools/Venues/graphs/GravityLens.glsl), so
it is right from any distance: the song's cross_ flags bring the camera down to its horizon and
the sky closes behind it by the hole's own geometry. Everything that breaks off does it the same way
(Wreck.tear): it rattles where it stands, snaps, and tumbles into the hole, drawn out longer and
thinner as it goes. The Hall's show lights go with its dome (the generator's rig group): from
there the band is lit by plain lights that show no glow in the haze, so no lamp hangs in the sky.
  wormhole       the Hall's whole place is gone: a tunnel of indigo cloud in rolls streams past,
                 stretches of its wall lighting up on the beat, a different turn of them each beat
  wormhole_deep  (a camera only)
  worm_end       follow the band through the bright ring until the ejection beat
  multiverse     the same throat recedes behind them. Nested universes spiral toward the impact point
  floor_rises    the band closes the last gap to the fractal boundary
  tv_off         contact with the surface switches off the picture (Director::SetPictureOff)

Everything of cloud is one material, Assets/ShaderGraphs/Venue/Wormhole.shadergraph: UV.x runs
round a roll and UV.y from its dark root to its lit lip, so the meshes here only have to be rolls.
(Its Custom Function and the lens's are Tools/Venues/graphs/*.glsl: Tools/Venues/build_graphs.sh.)
"""
import math
import random

from venuegen import look_rotation, visibility_track
import story_event_horizon_mesh as em
from story_event_horizon_mesh import Mesh, add, cross, mul, sub, unit
from contact_fractal_mesh import archipelago_mesh, boundary_mesh, firmament_mesh

VID = 'StoryEventHorizon'
LOCAL = f'Assets/Venues/{VID}/Models/'
GRAPH = 'Assets/ShaderGraphs/Venue/Wormhole.shadergraph'
# The venue's root in the world (VenueLayout::kVenueOrigin): the cloud's brightening toward the
# tunnel's far end is worked out from world positions.
VENUE_ORIGIN = (-500.0, 0.0, 0.0)
FPS = 30

# The song's seconds (Justin's chart; the set's cues name its sections).
T_FALL, T_TORN, T_RINGS, T_HORIZON, T_WORMHOLE, T_MULTIVERSE, T_OFF = 197.1, 243.5, 259.0, 274.5, 290.0, 355.75, 373.4
T_TREMOR, T_TEARING, T_BREAKING = 166.16, 212.6, 228.06
T_LAST_LIGHT = 283.8                      # the cut to the look back (the flag last_light)

BAND = (0.0, 2.6, 5.8)                    # the middle of the band, about chest height on the dais
HOLE = (0.0, 48.0, 125.0)                 # the black hole, far outside the window (make_story_event_horizon's)
T_STRIPPED = T_HORIZON + 5.4              # what the band holds is torn from them (the flag band_stripped)
T_PULLED = T_HORIZON + 7.5                # ...and they go after it, head first (band_pulled)
T_OPEN = T_FALL + 6.0                     # the window is open: from here the inside of the Hall starts to go (the set's taken_0)
# When each of the song's moments lands, for whatever has to know where a thing is at a time.
FLAG_AT = {'tremor': T_TREMOR, 'falling_in': T_FALL, 'tearing': T_TEARING, 'breaking': T_BREAKING, 'hall_torn': T_TORN,
           'rings_taken': T_RINGS, 'horizon': T_HORIZON, 'last_light': T_LAST_LIGHT, 'wormhole': T_WORMHOLE, 'multiverse': T_MULTIVERSE}

# ---- the rings, turning ----------------------------------------------------------------------
T_ARMED = 88.8                            # the song's cue (fifth_ring_armed): the fifth ring swings in and the array starts to turn
# How fast the array turns, as the song's rush_ flags have it (seconds, percent; straight from
# one to the next): the gyro's clips are held to the sum of it (a VenueStory Clock with Rush),
# and what breaks off a ring is put where that says the ring has got to. The set's flags
# (Design/Story-Mode-Setlists.json, Contact) have to say the same.
SPIN_RUSH = ((T_ARMED, 0.0), (T_ARMED + 12.0, 25.0), (T_TREMOR, 32.0), (T_TREMOR + 0.84, 75.0), (T_FALL, 95.0), (T_TEARING, 140.0),
             (T_BREAKING, 200.0), (T_TORN, 290.0), (T_RINGS, 420.0), (T_RINGS + 13.5, 600.0))
# Each ring's axis in the frame of the ring outside it, and the seconds a turn takes at rush 100.
# The first turns flat in its own plane, held by the pylons' pins (tumbling, it would go through
# the drummer); each of the others is pinned across the one outside it and tumbles end over end
# inside it: a gyroscope's gimbals.
RING_SPIN = (('z', 16.0), ('x', 11.0), ('y', 8.5), ('x', 6.5), ('y', 5.0))
# When each ring comes apart (the song's seconds, its first piece to its last): from the outside in.
RING_BREAKS = ((233.0, 246.0), (245.0, 253.0), (252.0, 259.5), (259.2, 266.0), (265.5, 271.5))

# ---- the wormhole --------------------------------------------------------------------------
TUNNEL_AT = (0.0, 3.4, 5.8)               # a point on the tunnel's axis: the band is in the middle of it
# Degrees its far end is above the horizontal: it runs on the way they were falling, at the hole.
TUNNEL_TILT = math.degrees(math.atan2(HOLE[1] - TUNNEL_AT[1], HOLE[2] - TUNNEL_AT[2]))
TUNNEL_SPEED = 40.0                       # m/s the rolls stream past
ROLL_PITCH = 14.0                         # metres from one roll to the next
ROLLS = 4                                 # different rolls before the pattern repeats
TUNNEL_PERIOD = ROLL_PITCH * ROLLS
TUNNEL_FROM, TUNNEL_PERIODS = -252.0, 11  # the mesh's reach along the axis (to 364 m ahead)
TUNNEL_LIP = 26.0                         # a roll's radius at its lip (its root is wider)
TUNNEL_END = 340.0                        # the black disc in its bright ring, ahead: a dot in the light the tunnel goes into
                                          # (the venue camera sees 400 m: no further than that from any spot in the tunnel)
TUNNEL_BACK = 230.0                       # behind the band the wall is lost in the dark over this many metres
MIST = (0.74, 0.76, 1.25)                 # the far end's light at its rim, and the wall's by the time it gets there

# The fall down it gathers speed in phrases, four bars of the song each (and the last, cut short by
# the crash). At the start of each the tunnel kicks on over a second, then creeps until the next.
# Each list is a value a phrase, and the value at the crash: RUSH is the stream's speed in percent
# (the set's rush_ flags: keep Design/Story-Mode-Setlists.json's the same), STRETCH how far the
# tunnel is drawn out along its length and NARROW how far it has closed in (its frame's scale).
PHRASE = 7.75
RUSH = (100, 120, 144, 173, 207, 249, 299, 358, 430, 560)
# (Drawn out no further than this: a roll is dark at its root and lit at its lip, and much longer
# than it is wide the wall beside the lens is all root and the tunnel is a far-off lit ring in the dark.)
STRETCH = (1.0, 1.12, 1.25, 1.4, 1.57, 1.76, 1.97, 2.2, 2.46, 2.8)
NARROW = (1.0, 0.95, 0.9, 0.85, 0.8, 0.75, 0.7, 0.66, 0.62, 0.6)
KICK = 1.0                                # seconds a phrase's kick takes
CREEP = 1.06                              # how far past its own value a phrase has crept by the next
# The end of it: for most of the fall a black dot in the light far ahead. Over the last seconds it
# comes: a black wall with a bright rim, eating the tunnel a roll at a time, and they go into it.
END_COMES = 11.0                          # seconds before the multiverse that it starts up the tunnel
END_AT_CUT = -4.9                         # where along the tunnel it has got to at the cut: on the last shot's lens (TUNNEL_SHOTS)

# ---- the multiverse ------------------------------------------------------------------------
# The last open chamber sits below the end of the flight. The rest of the void has no floor.
FALL = 620.0                              # metres under the last shot's lens the floor is when they come out
SINK = 10.0                               # m/s they sink at first (the void rises past them)
FLOOR_EYE = BAND[1] + 9.0                 # the height of the last shot's lens: the floor reaches it at tv_off
FLOOR_FROM = FLOOR_EYE - FALL
FLOOR_OUT = 3400.0                        # how far out the floor goes: it is lost in the dark by then, and the void goes on past it
# The other universes: what each mouth is rolled out of (its dark, its lit lip).
HUES = (((0.05, 0.04, 0.2), (0.56, 0.52, 0.93)), ((0.02, 0.1, 0.15), (0.42, 0.92, 0.88)), ((0.15, 0.03, 0.13), (1.0, 0.5, 0.9)),
        ((0.17, 0.07, 0.02), (1.0, 0.72, 0.38)), ((0.18, 0.02, 0.04), (1.0, 0.4, 0.42)), ((0.03, 0.12, 0.05), (0.55, 1.0, 0.62)),
        ((0.08, 0.1, 0.2), (0.86, 0.93, 1.0)))

INDIGO = (0.05, 0.04, 0.2)
LAVENDER = (0.56, 0.52, 0.93)


def tunnel_axis():
    t = math.radians(TUNNEL_TILT)
    return (0.0, math.sin(t), math.cos(t))


def in_tunnel(x, y, z):
    """A venue point from the tunnel's own (x across, y up, z along its axis from TUNNEL_AT)."""
    t = math.radians(TUNNEL_TILT)
    up = (0.0, math.cos(t), -math.sin(t))
    return add(TUNNEL_AT, add((x, 0.0, 0.0), add(mul(up, y), mul(tunnel_axis(), z))))


# ---- materials -----------------------------------------------------------------------------
def cloud(glow=1.0, swirl=1.0, deep=INDIGO, lip=LAVENDER, origin=None, axis=None, far=0.0, flash=None, arc=None, mist=None, veil=0.0, back=0.0):
    """The wormhole's cloud. glow 0 is plain black. origin / axis / far (venue space): brighter
    the further along the axis, over far metres, and by then lost in mist (a colour); back: and
    lost in the dark that many metres behind origin. veil: the far end's glow (mist at UV.y 0).
    flash: the colour it lights up when a VenueBeat drives its Pulse; arc: the stretch round the
    roll that does (its middle and half its width, in turns of UV.x)."""
    params = {'Glow': [glow] * 4, 'Swirl': [swirl] * 4, 'Deep': list(deep) + [1.0], 'Lip': list(lip) + [1.0]}
    if mist:
        params['Mist'] = list(mist) + [1.0]
    if veil:
        params['Veil'] = [veil] * 4
    if back:
        params['Back'] = [back] * 4
    if flash:
        params['Flash'] = list(flash) + [1.0]
    if arc:
        params['Arc'] = [round(arc[0] % 1.0, 5), round(arc[1], 5), 0.0, 0.0]
    if far > 0:
        params['Origin'] = [round(c, 4) for c in add(origin, VENUE_ORIGIN)] + [0.0]
        params['Axis'] = [round(c, 5) for c in unit(axis)] + [0.0]
        params['Far'] = [far] * 4
    return {'Type': 'ShaderGraphMaterial', 'Graph': GRAPH, 'Params': params, 'Textures': {}}


def lamp(color, power):
    return {'Type': 'StandardMaterial', 'DiffuseColor': list(color), 'Roughness': 0.9, 'EmissiveColor': list(color),
            'EmissiveIntensity': power, 'FaceMode': 2}


def shaped(s, name, parent, obj, material, pos=(0, 0, 0), rot=(0, 0, 0), scale=1.0):
    """A Model of one of this file's meshes with its single part's material overridden."""
    e = s.entity(name, parent, pos, rot, (scale,) * 3 if isinstance(scale, (int, float)) else scale)
    e.add({'Type': 'Model', 'ModelPath': LOCAL + obj, 'Compact': True,
           'Parts': {em.part(obj, obj[:-4]): {'CastShadows': False, 'Material': material}}})
    return e


def dark_light(s, name, parent, pos, kind, color, power, reach, **kw):
    """A light that lights what it falls on and shows nothing of itself in the haze: nothing here
    is a lamp anybody could see (the hole's light, the cloud's), and a glow hanging in the sky
    where one stands reads as a stage light left behind."""
    return s.light(name, parent, pos, kind, color, power, reach, fog=0.0, **kw)


# ---- motion --------------------------------------------------------------------------------
def quat(euler):
    """Euler degrees (applied Rz * Ry * Rx, as a Transform's) to the sequence's [x, y, z, w]."""
    hx, hy, hz = (math.radians(a) / 2 for a in euler)
    cx, sx, cy, sy, cz, sz = math.cos(hx), math.sin(hx), math.cos(hy), math.sin(hy), math.cos(hz), math.sin(hz)
    return [round(v, 6) for v in (sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz,
                                  cx * cy * sz - sx * sy * cz, cx * cy * cz + sx * sy * sz)]


def track(entity, prop, keys):
    """A Transform track on entity: keys are (seconds, value), straight from one to the next."""
    out = []
    for at, value in sorted(keys, key=lambda k: k[0]):
        v = quat(value) if prop == 'Rotation' else [round(c, 5) for c in value] + [0]
        frame = int(round(at * FPS))
        if out and out[-1]['Frame'] >= frame:
            frame = out[-1]['Frame'] + 1
        out.append({'Frame': frame, 'Value': v, 'Interpolation': 'Linear'})
    return {'Target': entity.guid, 'Component': 'Transform', 'Property': prop, 'Keys': out}


def sequence(entity, name, seconds, tracks, loop=False):
    entity.add({'Type': 'Sequence', 'Name': name, 'FrameRate': FPS, 'DurationFrames': int(round(seconds * FPS)),
                'PlayOnStart': False, 'Loop': loop, 'Tracks': tracks})


def vanish(entity, sizes, end, appear=None):
    """Taper to the last visible frame. The rig stays live for seeks and retakes."""
    scale = track(entity, 'Scale', sizes)
    last = scale['Keys'][-1]
    off = round(end * FPS)
    frames = off - last['Frame']
    if frames > 1:
        # One frame short of zero, so the transform stays invertible even when hidden.
        scale['Keys'].append({'Frame': off - 1, 'Value': [round(v / frames, 5) for v in last['Value']],
                              'Interpolation': 'Linear'})
    shown = [(0, True)] if appear is None else [(0, False), (round(appear * FPS), True)]
    return [scale, visibility_track([*shown, (off, False)], target=entity)]


def moved(s, parent, name, flag, mode='Play'):
    """An entity whose own clips (PlayOnStart off) run from the story flag: Play once on the
    frame's time, Clock held to the song's clock (a loop wrapping)."""
    e = s.entity(name, parent)
    e.add({'Type': 'VenueStory', 'Flag': flag, 'WhenSet': True, 'FadeSeconds': 0.0, 'Mode': mode})
    return e


# ---- meshes --------------------------------------------------------------------------------
def wave(rnd, harmonics=(1, 2, 3, 5)):
    """A smooth wobble round a circle, -1 to 1."""
    terms = [(h, rnd.uniform(0, math.tau), rnd.uniform(0.4, 1.0) / math.sqrt(h)) for h in harmonics]
    norm = sum(a for _, _, a in terms)
    return lambda th: sum(a * math.sin(h * th + p) for h, p, a in terms) / norm


def lathe(m, profile, rnd, seg=48, u0=0.0, wobble=0.09, slip=0.14, twist=0.0, only=None):
    """Turns a profile of (radius, z, v) round the z axis into a ragged roll: the radius wobbles
    round the circle and each ring slips along the axis, more the further along the profile.
    UV.x is the way round (u0 + 0..1), UV.y the profile's v. only: (first, past the last) of the
    seg steps round, for a stretch of the roll (the same roll, given the same rnd)."""
    radial, axial = wave(rnd), wave(rnd)
    z0 = profile[0][1]
    span = max(abs(p[1] - z0) for p in profile) or 1.0

    def point(k, i):
        r, z, _ = profile[i]
        th = k * math.tau / seg
        far = abs(z - z0) / span
        r *= 1.0 + wobble * radial(th) * (0.35 + 0.65 * far)
        z += slip * span * far * axial(th)
        a = th + twist * far
        return (r * math.cos(a), r * math.sin(a), z)

    for k in range(*(only or (0, seg))):
        ua, ub = u0 + k / seg, u0 + (k + 1) / seg
        for i in range(len(profile) - 1):
            va, vb = profile[i][2], profile[i + 1][2]
            m.face([point(k, i), point(k + 1, i), point(k + 1, i + 1), point(k, i + 1)], 'white',
                   uvs=[(ua, va), (ub, va), (ub, vb), (ua, vb)])


def roll_profile(z0, length, root, lip, steps=6):
    """A roll of the tunnel seen from inside: wide and dark at its root, curling in to its lit
    lip, then its back, out to where the next roll's root is."""
    profile = []
    for i in range(steps + 1):
        f = i / steps
        profile.append((root + (lip - root) * math.sin(f * math.pi / 2), z0 + length * f, f))
    # (Its back is not quite dark: looking back the way they came there are rolls to see, dim.)
    profile.append((root * 1.03, z0 + length * 1.02, 0.42))
    profile[-2] = (profile[-2][0], profile[-2][1], 1.0)
    return profile


ARCS = 3                                  # stretches round each roll that light up on their own
TUNNEL_SEG = 48


def tunnel_arc(roll, arc):
    """The stretch's middle and half its width round the roll, in turns of UV.x."""
    return (roll * 0.37 + (arc + 0.5) / ARCS, 0.5 / ARCS)


def tunnel():
    """The wormhole: rolls of cloud along +z, the same four over and over (it streams by one
    period on a loop). In twelve meshes, a third of the way round each of the four rolls, so that
    each stretch of wall can light up on its own beat (wormhole())."""
    out = []
    for i in range(ROLLS):
        for a in range(ARCS):
            m = Mesh(f'WormWall_{i}_{a}', f'The wormhole\'s wall: stretch {a + 1} of {ARCS} round roll {i + 1} of {ROLLS}, every time it comes round.')
            for j in range(i, TUNNEL_PERIODS * ROLLS, ROLLS):
                rnd = random.Random(4100 + i)
                lip = TUNNEL_LIP * (1.0 + rnd.uniform(-0.1, 0.1))
                root = lip + rnd.uniform(9.0, 13.0)
                lathe(m, roll_profile(TUNNEL_FROM + j * ROLL_PITCH, ROLL_PITCH * 1.3, root, lip), rnd, seg=TUNNEL_SEG, u0=i * 0.37, twist=0.3,
                      only=(a * TUNNEL_SEG // ARCS, (a + 1) * TUNNEL_SEG // ARCS))
            out.append(m)
    return out


def tunnel_end():
    """Far down the tunnel: a black disc, the thin bright ring round it, and the light round that,
    which is what the tunnel goes into: at its rim it is the mist the wall has turned to by then
    (cloud()'s mist and veil), wider than the tunnel's throat, so there is no edge to it."""
    # (The exported mesh is StoryEventHorizon.blend's, and there it is a throat, not a disc: a
    # black tube 60 long from the ring on down the tunnel, closed at its far end and open toward
    # the band, both sides drawn. What goes into the end is still seen inside it, so the band's
    # threads and the point they meet at show until the lens itself goes in. A model's z is
    # mirrored on import: the tube runs to z -60 in the OBJ.)
    disc = Mesh('WormEndDisc', 'The far end of the wormhole: the black disc.')
    disc.annulus((0, 0, 0), (0, 0, 1), 0.0, 7.6, 'black', 48)
    ring = Mesh('WormEndRing', 'The far end of the wormhole: the bright ring round the disc.')
    ring.annulus((0, 0, -0.2), (0, 0, 1), 7.4, 8.6, 'white', 64)
    halo = Mesh('WormEndHalo', 'The far end of the wormhole: the light round the ring, mist at its rim.')
    lathe(halo, [(8.6, -0.1, 1.0), (12.0, -0.6, 0.86), (18.0, -1.4, 0.62), (27.0, -2.0, 0.34), (38.0, -2.4, 0.12), (52.0, -2.6, 0.0)], random.Random(4207),
          seg=48, wobble=0.0, slip=0.0)
    wall = Mesh('WormEndWall', 'The end of the wormhole as it comes: the black out past its bright ring, wider than the tunnel.')
    wall.annulus((0, 0, 0.05), (0, 0, 1), 8.4, 90.0, 'black', 48)
    return [disc, ring, halo, wall]


def tunnel_back():
    m = Mesh('WormBack', 'The way they came: the dark that closes the tunnel behind.')
    m.annulus((0, 0, 0), (0, 0, 1), 0.0, 70.0, 'black', 40)
    return m


def folded_rim(m, point, samples, phase, relief=1.0):
    """A raised lip with a lit crest and a dark return. The open centre shows the next fold."""
    profile = ((1.00, 0.04, 0.23), (0.90, -0.10, 0.97), (0.68, 0.09, 0.62), (0.59, 0.23, 0.20))
    def row(i):
        a = math.tau * i / samples
        ridge = math.cos(3 * a + phase)
        return [point(a, r * (1.0 + 0.14 * ridge + 0.045 * math.cos(6 * a + 2 * phase)),
                      relief * (z + 0.22 * math.sin(3 * a + phase + 1.8 * z))) for r, z, _ in profile]
    last = row(0)
    for i in range(1, samples + 1):
        nxt = row(i)
        for j in range(len(profile) - 1):
            a, b = phase / math.tau + (i - 1) / samples, phase / math.tau + i / samples
            va, vb = profile[j][2], profile[j + 1][2]
            m.face([last[j], nxt[j], nxt[j + 1], last[j + 1]], 'white', uvs=[(a, va), (b, va), (b, vb), (a, vb)])
        last = nxt


def eye():
    """A throat that opens into smaller tilted copies of itself, even around its outside."""
    m = Mesh('WormEye', 'A recursive three-lobed aperture; its smaller throats turn onto other axes.')
    def aperture(c, radius, tilt, roll, depth):
        cs, sn = math.cos(roll), math.sin(roll)
        u = (cs, sn, 0.0)
        v = (-sn * math.cos(tilt), cs * math.cos(tilt), math.sin(tilt))
        n = cross(u, v)
        def point(a, r, z):
            return add(c, mul(add(add(mul(u, r * math.cos(a)), mul(v, r * math.sin(a))), mul(n, z)), radius))
        folded_rim(m, point, (15, 24, 42)[depth], roll)
        if depth:
            for i in range(3):
                a = i * math.tau / 3 - roll / 3
                aperture(point(a, 1.03, -0.04), radius * 0.34, tilt + (0.7 if i != 1 else -0.85),
                         roll + a + 0.61, depth - 1)
    aperture((0, 0, 0), 1.22, -0.12, 0.24, 2)
    # Behind the first aperture its bore changes axis and handedness on each scale.
    for i in range(1, 5):
        r = 1.16 * 0.63 ** i
        aperture((0.19 * math.sin(i), 0.12 * math.cos(i), 0.28 + 0.20 * i), r,
                 (-1) ** i * 0.37, i * 0.83, 0)
    return m


def universe_dust():
    """Batched, open apertures beyond the hero folds, visible even on a direct story seek."""
    rnd = random.Random(91337)
    center = sub(BAND, mul(ejection(T_OFF - T_MULTIVERSE), 0.5))
    meshes = [Mesh(f'UniverseDust{i}', 'Thousands of open universe rims across a deep volume, batched by colour.') for i in range(len(HUES))]
    for i in range(8400):
        reach = 12000 * (100000 / 12000) ** rnd.random()
        normal = unit((rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1)))
        c = add(center, mul(normal, reach))
        u, v = em.basis(normal)
        radius = reach * rnd.uniform(0.0005, 0.0028)
        # A crescent opening, with an off-centre smaller opening through it.
        mesh = meshes[i % len(meshes)]
        phase = rnd.uniform(0, math.tau)
        for child in range(2):
            r = radius * (1.0 if child == 0 else 0.38)
            origin = c if child == 0 else add(c, mul(u, radius * 0.38))
            for k in range(10):
                points = []
                for a, width in ((k, 1), (k+1, 1), (k+1, 0.78), (k, 0.78)):
                    angle = phase + a * math.tau / 12
                    points.append(add(origin, add(mul(u, r * width * math.cos(angle)), mul(v, r * width * math.sin(angle)))))
                mesh.face(points, 'white')
    return meshes


# (mesh, out to, how bright)
FLOOR_PARTS = (('VoidFloor', 140.0, 4.2), ('VoidFloorB', 390.0, 3.4), ('VoidFloorC', 900.0, 2.6), ('VoidFloorD', 1700.0, 1.7),
               ('VoidFloorE', 2600.0, 0.9), ('VoidFloorF', FLOOR_OUT, 0.35))
FLOOR_HUE = ((0.07, 0.05, 0.26), (0.74, 0.7, 1.0))   # its dark and its lit lips: the tunnel's own cloud, paler


# The floor turns through a narrow lip into a chamber. Its far wall curls back into
# the same mouth at CHILD_SCALE, turned about the fall axis. The next mesh starts
# on that exact loop, so the camera can fly the length of the reveal without a cut.
CHILD_SCALE = 0.48
FOLD_TURN = 0.62
FOLD_DEPTH = 1.93
FOLD_SIZE = 92.0
FOLD_ENTRY = FLOOR_FROM + 305.0
FOLD_LEVELS = (('VoidFoldOuter', 96, 52), ('VoidFoldInner', 72, 40), ('VoidFoldHeart', 48, 32))


def fold_section(a, t):
    """Position and ridge brightness in a section of the vault; t runs from lip to lip."""
    swing = math.sin(math.pi * t)
    scale = 1.0 + (CHILD_SCALE - 1.0) * t
    # The waist opens sideways into a bulb. Its return sweeps the next lip into
    # the right-hand wall; the fall line stays in the hollow throughout.
    center = -0.72 * swing ** 1.5
    phase = a + 0.93 * swing
    waves = sum(0.5 ** k * math.cos(3 ** k * (3 * phase + 2.8 * t) + 4 * swing)
                for k in range(3))
    contour = 1.0 + 0.09 * math.cos(3 * a - 0.6) + 0.036 * math.sin(6 * a)
    # Side alcoves repeat the lip as a crescent ridge around a recess. Each recess
    # contains an off-centre echo, visible in parallax when its wall passes the lens.
    pocket, crest = 0.0, 0.0
    for bearing, height in ((0.35, 0.31), (2.75, 0.51), (4.8, 0.66)):
        arc = (a - bearing + math.pi) % math.tau - math.pi
        rise = (t - height) / 0.16
        arc = arc / 0.84 + 0.34 * rise
        for u, v, weight in ((arc, rise, 1.0), ((arc-0.25)*2.5, (rise+0.17)*2.5, 0.42)):
            radius = math.hypot(u, v)
            rim = math.exp(-((radius - 0.77) / 0.18) ** 2)
            pocket += weight * (0.46 * math.exp(-2.8 * radius**2) - 0.115 * rim)
            crest += weight * rim
    contour += (0.105 * waves + pocket) * swing
    x = center + (scale + 0.88 * swing) * contour * math.cos(a)
    z = (0.24 * scale + 0.86 * swing) * contour * math.sin(a)
    turn = FOLD_TURN * t
    y = -FOLD_DEPTH * t + 0.12 * swing * math.sin(3 * phase)
    return ((x * math.cos(turn) - z * math.sin(turn), y,
             x * math.sin(turn) + z * math.cos(turn)), 0.75 * waves + 1.3 * crest)


def chamber_mesh(name, sides, rows):
    m = Mesh(name, 'Open recursive vault with a folded mineral surface and a smaller exit in its wall.')
    def sample(i, j):
        t, u = j / rows, i / sides
        p, ridges = fold_section(u * math.tau, t)
        # A directional violet grazing light catches the branching crests while the
        # concave shells fall into shadow. The field stays attached as the camera passes.
        grazing = (0.5 + 0.5 * math.cos(u * math.tau - 2.1 + t)) ** 0.7
        value = 0.16 + 0.48 * grazing + 0.29 * math.tanh(ridges * 1.9)
        return p, (u + 0.52 * t, max(0.04, min(1.0, value)))
    for j in range(rows):
        for i in range(sides):
            face = [sample(k, h) for k, h in ((i,j), (i+1,j), (i+1,j+1), (i,j+1))]
            points, uv = zip(*face)
            m.face(list(points), 'white', outward=(-math.cos(math.tau*i/sides), 0, -math.sin(math.tau*i/sides)), uvs=list(uv))
    return m


def fold_lip():
    m = Mesh('VoidFoldLip', 'A fluted incandescent edge that gathers at one end of the opening.')
    sides = 96
    def sample(i, j):
        u = i / sides
        a = u * math.tau
        (x, y, z), _ = fold_section(a, 0)
        focus = (0.5 + 0.5 * math.cos(a - 0.5)) ** 2
        width = (0.027 + 0.082 * focus) * (1.0 + 0.16 * math.cos(9*a))
        r = 1.0 + (j - 2) * width
        return (x*r, 0.006 + (2 - abs(j-2)) * width * 0.20, z*r), (u, (0.18, 0.65, 1, 0.77, 0.13)[j] * (0.55 + 0.45*focus))
    for i in range(sides):
        for j in range(4):
            pts, uv = zip(*(sample(k,h) for k,h in ((i,j),(i+1,j),(i+1,j+1),(i,j+1))))
            m.face(list(pts), 'white', (0,1,0), list(uv))
    return m


def approach_surface():
    m = Mesh('VoidFloor', 'The dark approach surface draws down into an open seam.')
    def sample(i, j):
        u, t = i / 72, j / 12
        a = math.tau * u
        (x, _, z), _ = fold_section(a, 0)
        x = FOLD_SIZE*x*(1-t) + 140*math.cos(a)*t
        z = FOLD_SIZE*z*(1-t) + 140*math.sin(a)*t
        y = math.sin(math.pi*t) * (2.4*math.sin(3*a + t) + 1.0*math.cos(6*a - 3*t))
        return (x,y,z), (u+0.2*t, 0.27+0.18*math.cos(3*a+2*t)+0.32*(1-t)**4)
    for i in range(72):
        for j in range(12):
            p,uv=zip(*(sample(k,h) for k,h in ((i,j),(i+1,j),(i+1,j+1),(i,j+1))))
            m.face(list(p),'white',(0,1,0),list(uv))
    return m


def chamber_layout(scene, floor):
    depth, size, yaw = 0.0, FOLD_SIZE, 0.0
    for level, (name, _, _) in enumerate(FOLD_LEVELS):
        pos, rot = (0, -depth, 0), (0, yaw, 0)
        shaded = cloud(glow=1.85, swirl=0.28, deep=(0.059,0.044,0.14), lip=(0.46,0.37,0.82))
        shaped(scene, name, floor, name + '.obj', shaded, pos, rot, size)
        ember = cloud(glow=4.8, swirl=0.22, deep=(0.18,0.035,0.095), lip=(1.0,0.65,0.28))
        shaped(scene, 'Lit crease ' + str(level + 1), floor, 'VoidFoldLip.obj', ember, pos, rot, size)
        depth += FOLD_DEPTH * size
        size *= CHILD_SCALE
        yaw -= math.degrees(FOLD_TURN)
    shaped(scene, 'Light beyond the last fold', floor, 'VoidFoldLip.obj',
           cloud(glow=5.2, swirl=0.18, deep=(0.15,0.04,0.12), lip=(1.0,0.77,0.44)),
           (0,-depth,0), (0,yaw,0), size)


def void_floor():
    """The floor of the multiverse: a sea of the same cloud in slow rings round where they will
    come down, kilometres across. In six meshes by how far out (FLOOR_PARTS), each dimmer than
    the one inside it, and its last ring dark at its rim: it has no edge to see, and the void
    goes on past it."""
    parts = [Mesh(name, f'The floor of the multiverse: cloud in rings round where the band comes down, out to {out:g} m.') for name, out, _ in FLOOR_PARTS]
    radii = [0.0, 5.0, 11.0, 19.0, 29.0, 42.0, 58.0, 78.0, 104.0, 140.0, 180.0, 232.0, 300.0, 390.0, 510.0, 660.0, 900.0, 1150.0, 1400.0, 1700.0,
             2100.0, 2600.0, 3000.0, FLOOR_OUT]
    seg = 72
    for i in range(len(radii) - 1):
        m = parts[next(k for k, (_, out, _) in enumerate(FLOOR_PARTS) if radii[i + 1] <= out + 1e-6)]
        # (Lit across most of each ring, its lip brightest: it has to be seen from half a kilometre up.)
        va, vb = (1.0, 0.45) if i % 2 == 0 else (0.45, 1.0)
        if i == len(radii) - 2:
            vb = 0.0
        for k in range(seg):
            a0, a1 = k * math.tau / seg, (k + 1) * math.tau / seg
            ua, ub = k / seg + 0.11 * i, (k + 1) / seg + 0.11 * i
            pts = [(radii[i] * math.cos(a0), 0.0, radii[i] * math.sin(a0)), (radii[i] * math.cos(a1), 0.0, radii[i] * math.sin(a1)),
                   (radii[i + 1] * math.cos(a1), 0.0, radii[i + 1] * math.sin(a1)), (radii[i + 1] * math.cos(a0), 0.0, radii[i + 1] * math.sin(a0))]
            uvs = [(ua, va), (ub, va), (ub + 0.11, vb), (ua + 0.11, vb)]
            if i == 0:
                pts, uvs = pts[1:], uvs[1:]
            m.face(pts, 'white', uvs=uvs)
    # A packing of tangent circular basins under a logarithmic twist. Invert a bounding
    # circle through the other three to find the next gap (Descartes' circle theorem).
    # Repeating the packing inside the two largest basins gives the descending camera
    # the same landmarks at kilometre, stage and instrument scales.
    def basin(cx, cz, radius, angle, level):
        distance = math.hypot(cx, cz)
        part = parts[next(i for i, (_, bound, _) in enumerate(FLOOR_PARTS) if distance <= bound)]
        samples = 48 if radius > 30 else 24
        def surface(a, r, z):
            # Warp the whole plane continuously; pieces on opposite sides of a mesh
            # boundary still meet. At the origin the band goes through at the original cue.
            a += angle
            x, y = cx + radius * r * math.cos(a), cz + radius * r * math.sin(a)
            reach = math.hypot(x, y)
            turn = 0.42 * math.log1p(reach / 4.0)
            c, s = math.cos(turn), math.sin(turn)
            return (x * c - y * s, 0.028 + min(3.5, radius * 0.05) * (0.50 - z), x * s + y * c)
        folded_rim(part, surface, samples, angle, 0.68)
        if level:
            # An off-centre pair and their two interstices, tangent before the warp.
            # Complex coordinates hold centres weighted by signed curvature.
            split = 0.57
            a, b = 1 / split, 1 / (1 - split)
            k = -1 + a + b
            seed = ((-1, 0j), (a, complex(-a * (1 - split))), (b, complex(b * split)))
            x = (seed[1][1] + seed[2][1]).real / k
            y = math.sqrt(max(0, (1 - 1 / k) ** 2 - x * x))
            rot = complex(math.cos(angle), math.sin(angle))
            def place(circle, recurse):
                curvature, weighted = circle
                p = complex(cx, cz) + rot * weighted / curvature * radius * 0.87
                basin(p.real, p.imag, radius * 0.87 / curvature, angle + 0.83, recurse)
            for circle in seed[1:]:
                place(circle, level - 1)
            for sign in (-1, 1):
                fourth = (k, k * complex(x, sign * y))
                place(fourth, 0)
                for i in (1, 2):
                    others = [circle for j, circle in enumerate((*seed, fourth)) if i != j]
                    place((2 * sum(v for v, _ in others) - seed[i][0],
                           2 * sum(w for _, w in others) - seed[i][1]), 0)
    # The outer basins surround the entrance. The central tile is the approach to the crease.
    for i in range(7):
        a = i * math.tau / 7
        basin(1470 * math.cos(a), 1470 * math.sin(a), 640, a, 3)
    for size, phase in ((680, 0.0), (190, 0.88), (52, 1.76), (14, 2.64), (3.7, 3.52), (0.95, 4.4)):
        for i in range(4):
            a = i * math.pi / 2 + phase
            basin(size * math.cos(a), size * math.sin(a), size * 0.61, a, 2)
    parts[0] = approach_surface()
    return parts


def meshes():
    return [*tunnel(), *tunnel_end(), tunnel_back(), eye(), *void_floor(),
            *(chamber_mesh(*level) for level in FOLD_LEVELS), fold_lip()]


def speck_png(path):
    """A mouth too far off to be anything but its light: a ring with a lit middle, on black (it is
    added to the picture, so black is clear). Written once; the bytes are the same every time."""
    n = 96
    rows = []
    for y in range(n):
        row = bytearray()
        for x in range(n):
            r = math.hypot(x - (n - 1) / 2, y - (n - 1) / 2) / (n / 2)
            ring = math.exp(-((r - 0.62) / 0.09) ** 2)
            core = 0.9 * math.exp(-(r / 0.2) ** 2)
            glow = 0.16 * max(0.0, 1.0 - r) ** 2
            v = int(round(255 * min(1.0, ring + core + glow)))
            row += bytes((v, v, v))
        rows.append(bytes(row))
    em.write_png(path, n, n, rows)


STALE = ('WormTunnel', 'Horizon', 'DiskSheet', 'VoidFloorMid', 'VoidFloorFar') + tuple(f'RingGlow{k}' for k in range(1, 6))   # meshes this venue used to write


# ---- the wreck -----------------------------------------------------------------------------
HALL_AT = (0.0, 0.0, -2.0)                # the rotunda's centre on the floor (story_event_horizon_props.HALL_C)
WINDOW_HALF = 58.0                        # degrees either side of +z that are the great window (story_event_horizon_props.WINDOW_HALF)
CHUNKS = []                               # (file, pivot, band, bearing, radius): filled by split_hall(), read by the generator
FLOOR_TILES = (6, 10, 14, 18)             # tiles round each of the floor's rings (story_event_horizon_props.FLOOR_RINGS)


def split_hall(floor, shell, rings):
    """The rotunda's floor and shell cut into the pieces that break off: the shell in twelve
    30-degree sectors of three bands (0 the gallery wall, 1 the columns and the plaque wall, 2 the
    dome), the floor in tiles, rings of them (band -1; rings: the rings' radii from HALL_AT).
    The great window is the first of the shell to go, and goes in smaller pieces: 15-degree
    stretches of its sill and of its three storeys, each with the transom over it (bands 3 to
    6, from the floor up). Returns the meshes and fills CHUNKS."""
    del CHUNKS[:]
    out = []

    def cut(mesh, prefix, key):
        parts = {}
        for pts, ink, uvs in mesh.faces:
            c = mul(tuple(map(sum, zip(*pts))), 1.0 / len(pts))
            bearing = math.degrees(math.atan2(c[0] - HALL_AT[0], c[2] - HALL_AT[2]))
            parts.setdefault(key(c, bearing), []).append((pts, ink, uvs, c))
        for (band, sector), faces in sorted(parts.items()):
            name = f'{prefix}_{band if band >= 0 else "f"}_{sector:02}' if band >= 0 else f'HallTile_{sector // 100}_{sector % 100:02}'
            m = Mesh(name, f'A piece of the rotunda that breaks off whole ({mesh.name}).')
            m.faces = [(pts, ink, uvs) for pts, ink, uvs, _ in faces]
            pivot = mul(tuple(map(sum, zip(*(c for _, _, _, c in faces)))), 1.0 / len(faces))
            radius = max(math.dist(q, pivot) for pts, _, _, _ in faces for q in pts)
            CHUNKS.append((name + '.obj', tuple(round(v, 3) for v in pivot), band,
                           math.degrees(math.atan2(pivot[0] - HALL_AT[0], pivot[2] - HALL_AT[2])), round(radius, 2)))
            out.append(m)

    def tile(c, b):
        out_from = math.hypot(c[0] - HALL_AT[0], c[2] - HALL_AT[2])
        ring = max(i for i in range(len(rings) - 1) if out_from >= rings[i] - 1e-6)
        return (-1, 100 * ring + int((b + 180.0) // (360.0 / FLOOR_TILES[ring])) % FLOOR_TILES[ring])

    def wall(c, b):
        if c[1] < 34.2 and abs(b) < WINDOW_HALF:
            return (3 if c[1] < 1.3 else 4 if c[1] < 12.4 else 5 if c[1] < 22.4 else 6, int((b + 180.0) // 15.0) % 24)
        return (0 if c[1] < 7.9 else 1 if c[1] < 34.2 else 2, int((b + 180.0) // 30.0) % 12)

    cut(shell, 'HallPiece', wall)
    cut(floor, 'HallPiece', tile)
    return out


def way(u):
    """How far along the line to the hole a torn thing is, 0 to 1, at u of its flight: slowly at
    first, then away."""
    return 0.05 * u + 0.95 * u ** 2.6


def bulge(u):
    """How much of its bow (Wreck.bow) a torn thing has at u of its flight: out to the side as
    it leaves, held while it passes what it is going round, and back on the line as it arrives."""
    smooth = lambda x: (lambda c: c * c * (3.0 - 2.0 * c))(min(1.0, max(0.0, x)))
    return smooth(u / 0.22) * (1.0 - smooth((u - 0.5) / 0.5))


def thrown_off(u):
    """How far a thing has gone the way it was moving when it broke off, at u of its flight, as a
    share of its speed times the flight: at that speed as it leaves, and none of it left by the end."""
    return u * (1.0 - u) ** 2


def seg_dist(p, a, b):
    """From a point to the line between two."""
    ab = sub(b, a)
    span = sum(c * c for c in ab)
    t = 0.0 if span < 1e-9 else min(1.0, max(0.0, sum(x * y for x, y in zip(sub(p, a), ab)) / span))
    return math.dist(p, add(a, mul(ab, t)))


class Wreck:
    """What breaks off the Hall and when. tear() hangs a thing under a rig that rattles it where
    it stands, snaps it off and tumbles it into the hole; the schedule helpers spread a list of
    things over a stretch of the song, the hole's side first."""

    def __init__(self, s, hole, seed=1729):
        self.s, self.hole, self.rnd = s, hole, random.Random(seed)
        self.count = 0
        self.keep = []      # (a, b, radius, since, until, over): keep_out()
        self.bowed = 0

    def keep_out(self, a, b, radius, since=-1e9, until=1e9, over=0.0):
        """Nothing torn off flies through here: within radius of the line a to b (venue space),
        between since and until (the song's seconds). over: it only matters to things at least
        that big (a guest may go through the rings; a wall may not)."""
        self.keep.append((a, b, radius, since, until, over))

    def _short(self, pivot, toward, reach, bow, size, stretch, at, flight, fling=None):
        """How far a thing going this way comes inside the keep-outs, summed along it (0: clear).
        Its first moments don't count: what starts inside one can only leave."""
        short = 0.0
        n = 36
        for i in range(2, n + 1):
            u = i / n
            when = at + flight * u
            across = max(1.0 - 0.9 * u ** 1.5, 0.1)
            along = 1.0 + (stretch - 1.0) * u * u
            centre = add(pivot, add(mul(toward, reach * way(u)), mul(bow, bulge(u))))
            if fling:
                centre = add(centre, mul(fling, flight * thrown_off(u)))
            weigh = min(1.0, max(0.0, (u - 0.06) / 0.16))
            for a, b, radius, since, until, over in self.keep:
                if when < since or when > until or size < over:
                    continue
                need = radius + size * across
                for off in (0.0, -0.5, 0.5):
                    q = add(centre, mul(toward, off * size * along))
                    d = seg_dist(q, a, b)
                    if d < need:
                        short += (need - d) * weigh
        return short

    def bow(self, pivot, size, stretch, at, flight, fling=None):
        """The way round: how far off the straight line to the hole a thing bows, at its widest
        (a venue-space vector square to that line), to keep clear of the band, the cameras and
        whatever else keep_out() has. The smallest that does, or the best there is."""
        toward = unit(sub(self.hole, pivot))
        reach = 0.97 * math.dist(self.hole, pivot)
        if not self.keep or self._short(pivot, toward, reach, (0, 0, 0), size, stretch, at, flight, fling) <= 0.0:
            return (0.0, 0.0, 0.0)
        e1 = unit(cross(toward, (0.0, 1.0, 0.0)))
        e2 = cross(e1, toward)
        best, cost = (0.0, 0.0, 0.0), 1e18
        for far in (3.0, 5.0, 7.5, 10.0, 13.0, 17.0, 22.0, 28.0, 36.0):
            for k in range(12):
                t = k * math.tau / 12 + 0.26
                b = add(mul(e1, far * math.cos(t)), mul(e2, far * math.sin(t)))
                c = self._short(pivot, toward, reach, b, size, stretch, at, flight, fling) * 200.0 + far
                if c < cost:
                    best, cost = b, c
            if cost < far + 1.0:
                break
        self.bowed += 1
        return best

    def exposure(self, at):
        """How near the hole's side of the Hall a point is (the first to go)."""
        return sum((a - c) * d for a, c, d in zip(at, HALL_AT, unit(sub(self.hole, HALL_AT))))

    def spread(self, things, flag, first, last, ease=1.0, key=None):
        """things: [(pivot, ...)] -> [(thing, (flag, delay))], the most exposed first, a little
        out of order, from first to last seconds after the flag; ease under 1 bunches them late."""
        order = sorted(things, key=lambda th: -(self.exposure((key or (lambda x: x[0]))(th)) + self.rnd.uniform(-6.0, 6.0)))
        n = max(len(order), 1)
        return [(th, (flag, first + (last - first) * ((i + self.rnd.uniform(0.15, 0.85)) / n) ** ease)) for i, th in enumerate(order)]

    def tear(self, parent, name, pivot, when, seconds=(2.4, 3.4), rattle=1.1, shake=0.1, stretch=4.5, spin=420.0, appears=False, steps=10, size=1.0, fling=None):
        """Returns the entity to put the thing under (its children keep their venue-space places).
        when: (story flag, seconds after it that it snaps). seconds: how long the flight is (a
        range). rattle / shake: how long it rattles first and how far (metres). stretch: how long
        it is drawn out along the way. spin: degrees it may tumble about each axis. appears: there
        is nothing of it until it goes (a guest out of the crowd). size: its radius, metres: the
        way it goes bows round whatever keep_out() says it must not fly through. fling: it was
        moving when it broke off (metres a second, venue space): it leaves the way it was going
        and the hole takes that out of it (less of it, or none, if that way is through a keep-out)."""
        s, rnd = self.s, self.rnd
        flag, delay = when
        self.count += 1
        toward = unit(sub(self.hole, pivot))
        reach = 0.97 * math.sqrt(sum(c * c for c in sub(self.hole, pivot)))
        rot = look_rotation(pivot, self.hole)
        rig = s.entity(name, parent, pivot, rot)
        rig.add({'Type': 'VenueStory', 'Flag': flag, 'WhenSet': True, 'FadeSeconds': 0.0, 'Mode': 'Play'})
        flight = rnd.uniform(*seconds)
        snaps = FLAG_AT.get(flag, 0.0) + delay
        bow = self.bow(pivot, size, stretch, snaps, flight, fling)
        if fling:
            for less in (1.0, 0.6, 0.3, 0.0):
                thrown_at = mul(fling, less)
                bow = self.bow(pivot, size, stretch, snaps, flight, thrown_at)
                if self._short(pivot, toward, reach, bow, size, stretch, snaps, flight, thrown_at) <= 0.0:
                    break
            fling = thrown_at
        if any(bow):
            steps = max(steps, 18)
        places, sizes, turns = [(0.0, pivot)], [(0.0, (1.0, 1.0, 1.0))], [(0.0, (0, 0, 0))]
        start = max(delay - rattle, 0.02)
        if not appears and delay - start > 0.2:
            places.append((start, pivot))
            turns.append((start, (0, 0, 0)))
            n = int((delay - start) / 0.07)
            for i in range(1, n):
                grow = i / n
                places.append((start + (delay - start) * grow, add(pivot, tuple(rnd.uniform(-1, 1) * shake * grow for _ in range(3)))))
                turns.append((start + (delay - start) * grow, tuple(rnd.uniform(-1, 1) * 30.0 * shake * grow for _ in range(3))))
        sizes.append((delay, (1.0, 1.0, 1.0)))
        tumble = tuple(rnd.uniform(-spin, spin) for _ in range(3))
        for i in range(steps + 1):
            u = i / steps
            at = delay + flight * u
            last = max(0.0, (u - 0.85) / 0.15)
            across = max((1.0 - 0.9 * u ** 1.5) * (1.0 - 0.97 * last), 0.002)
            along = max((1.0 + (stretch - 1.0) * u * u) * (1.0 - 0.95 * last), 0.02)
            place = add(pivot, add(mul(toward, reach * way(u)), mul(bow, bulge(u))))
            if fling:
                place = add(place, mul(fling, flight * thrown_off(u)))
            places.append((at, place))
            if 0 < i < steps:
                sizes.append((at, (across, across, along)))
            turns.append((at, tuple(a * u ** 1.2 for a in tumble)))
        body = s.entity('(tumbling)', rig)
        scale, shown = vanish(rig, sizes, delay + flight, delay if appears else None)
        rig.add({'Type': 'Sequence', 'Name': name, 'FrameRate': FPS, 'DurationFrames': int(round((delay + flight) * FPS)) + 2,
                 'PlayOnStart': False, 'Loop': False,
                 'Tracks': [track(rig, 'Position', places), scale, track(body, 'Rotation', turns), shown]})
        # Undo the rig's aim, so what is under it stands as it was authored.
        level = s.entity('(level)', body, rot=(-rot[0], 0, 0))
        square = s.entity('(square)', level, rot=(0, -rot[1], 0))
        return s.entity(name + ', in venue space', square, mul(pivot, -1))


# The Hall's cameras, here so that what is torn off can be kept from flying through them
# (keep_clear) as well as placed (make_story_event_horizon).
HALL_CAMERAS = (
    ('down-the-rings', 'Wide', (0.0, 4.5, -20.0), (0, 10.0, 8.0), 60),
    ('gallery-crane', 'Crane', (-15.5, 13.0, -12.0), (0, 7.0, 8.0), 58),
    ('long-lens', 'Desk', (2.5, 3.6, -21.0), (0, 2.2, 6.0), 30),
    ('under-the-rings', 'Custom', (-5.5, 2.3, -5.0), (0, 15.5, 12.0), 64),
    ('stand-and-lamp', 'Custom', (3.4, 2.4, 3.2), (0.2, 1.7, 7.6), 52),
    ('conductor', 'Custom', (2.5, 2.3, 1.6), (7.2, 1.9, 7.2), 50),
    ('sticks', 'Close', (1.5, 2.7, 4.7), (0, 1.9, 7.7), 46),
    ('bass-locks-eyes', 'Custom', (7.5, 2.4, 1.2), (1.0, 2.0, 7.2), 50),
    ('ring-window', 'Crane', (12.0, 9.0, -6.0), (-2.0, 13.0, 14.0), 60))
# The story shots of the Hall coming apart: flag -> (name, eye, aim, lens, seconds, then eye, aim, lens).
STORY_SHOTS = {
    # From out past the end of the house's left boom, just over it, looking back down its length
    # at the lit rotunda: its tip comes apart in the foreground and goes by the lens toward the
    # hole, which is behind it.
    'tremor': ('The tremor', (-27.4, 21.9, 68.6), (-15.5, 5.0, 22.0), 68, 5, (-27.9, 22.8, 70.6), (-15.0, 5.5, 22.0), 64),
    # From the floor beside the stage, past the band and up through the window: the disc growing.
    'falling_in': ('The Hall is falling', (-7.5, 1.9, -4.5), (1.0, 17.0, 40.0), 60, 8, (-5.5, 2.2, -1.0), (1.0, 19.0, 40.0), 56),
    # Up into the dome as it comes away rib by rib.
    'tearing': ('The dome goes', (7.0, 1.9, -12.0), (-1.0, 38.0, 6.0), 72, 8, (5.0, 2.1, -9.0), (0.0, 34.0, 30.0), 68),
    # From the back of the house: the walls going, the house going over the band a guest at a time.
    'breaking': ('The walls go', (-11.0, 5.5, -24.5), (5.0, 13.0, 16.0), 70, 8, (-8.0, 4.5, -18.0), (4.0, 15.0, 20.0), 66),
    # Looking up as the shell goes over their heads and into the hole.
    # (From beside the stage, clear of the house: a camera among the crowd had the galleries go through it.)
    'hall_torn': ('The Hall is torn', (11.2, 1.6, 0.6), (-4.0, 15.0, 20.0), 78, 9, (10.2, 1.9, 1.6), (-2.0, 20.0, 44.0), 70),
    # Up at the last two rings from below, whirling and coming apart, the hole behind them.
    'rings_taken': ('The last rings go', (-8.5, 2.6, -2.0), (0.4, 17.5, 24.0), 62, 8, (-7.0, 2.8, -0.6), (0.3, 16.5, 21.0), 58)}
BAND_SPOTS = ((0.0, 7.9), (4.2, 5.0), (-4.2, 5.0), (0.0, 2.6))   # where they stand on the stage (x, z)


SHOT_TAGS = {'tremor': '/hand'}          # what else a story shot's tag carries


def story_shots(s, cams):
    for flag, (name, eye, aim, lens, seconds, eye2, aim2, lens2) in STORY_SHOTS.items():
        s.camera_spot(name, cams, eye, aim, 'Custom', lens, f'story/{flag}/{seconds}' + SHOT_TAGS.get(flag, ''))
        if eye2:
            s.camera_spot(name + ', after it', cams, eye2, aim2, 'Custom', lens2, f'story/{flag}/end')


def keep_clear(wreck, ring_c, ring_r):
    """What nothing torn off the Hall may fly through (Wreck.keep_out): the band where it stands
    and, once it is pulled, on its way; the rings while they are there (big things only); every
    camera the director has in the Hall, and each story shot's for as long as it holds."""
    toward = unit(sub(wreck.hole, BAND))
    wreck.keep_out((-4.6, 2.3, 5.2), (4.6, 2.3, 6.6), 4.4, until=T_WORMHOLE)
    wreck.keep_out((0.0, 2.6, 7.6), (0.0, 2.6, 7.9), 3.2, until=T_WORMHOLE)
    wreck.keep_out(BAND, add(BAND, mul(toward, 8.0)), 4.8, since=T_PULLED - 0.5, until=T_WORMHOLE)
    wreck.keep_out(ring_c, ring_c, ring_r + 0.8, until=RING_BREAKS[-1][1], over=2.5)
    for flag, (_, eye, _, _, seconds, eye2, _, _) in STORY_SHOTS.items():
        wreck.keep_out(eye, eye2 or eye, 3.4, since=FLAG_AT[flag] - 0.5, until=FLAG_AT[flag] + seconds + 1.5)
    for _, _, eye, _, _ in HALL_CAMERAS:
        wreck.keep_out(eye, eye, 2.4, until=T_HORIZON)
    eyes = [eye for eye, _ in crossing_way(wreck.hole)]
    for a, b in zip(eyes[:-1], eyes[1:]):
        wreck.keep_out(a, b, 2.8, since=T_HORIZON - 0.5, until=T_WORMHOLE)


# When each layer of the stage goes, in seconds after the horizon flag (first, last): the rim,
# then the deck from its edge in, the frame under each ring of it as that opens, what is stored
# under it, the footings; the tiles the band stands on, the riser and the hub last, once the band
# is off them (T_PULLED).
STAGE_GOES = {'rim': (2.0, 4.6), 'deck2': (3.6, 6.2), 'joist1': (5.6, 7.4), 'beam1': (6.2, 7.6), 'store': (5.0, 9.0), 'deck1': (6.8, 8.6),
              'footing0': (7.0, 8.6), 'footing1': (8.2, 9.4), 'footing2': (9.2, 10.0), 'beam0': (8.4, 9.4), 'joist0': (8.6, 9.6),
              'deck0': (9.4, 10.2), 'riser_rim': (9.2, 9.9), 'riser_top': (9.7, 10.4), 'riser_frame': (10.5, 10.6), 'hub': (10.3, 10.4)}
UNDER_FOOT = (9.0, 9.6)                   # ...and the tiles of the middle ring that somebody stands on


def stage(s, wreck, parent, pieces):
    """The stage torn from under the band, a layer at a time (story_event_horizon_props.stage:
    140 pieces, each with a rig of its own): the hole's side of each layer first, every piece
    bowing round the band and the camera on its way (Wreck.bow)."""
    layers = {}
    for piece in pieces:
        layers.setdefault(piece[1], []).append(piece)
    for layer, things in layers.items():
        first, last = STAGE_GOES[layer]
        if layer == 'store':
            # From the edge in, as the deck over each opens.
            order = sorted(things, key=lambda th: -th[5])
            plan = [(th, ('horizon', first + (last - first) * (i + wreck.rnd.uniform(0.2, 0.8)) / len(order))) for i, th in enumerate(order)]
        else:
            stood_on = [th for th in things if layer == 'deck1' and any(math.hypot(th[2][0] - x, th[2][2] - z) < 2.3 for x, z in BAND_SPOTS)]
            free = [th for th in things if th not in stood_on]
            plan = wreck.spread(free, 'horizon', first, last, key=lambda th: th[2]) + wreck.spread(stood_on, 'horizon', *UNDER_FOOT, key=lambda th: th[2])
        for (obj, _, pivot, radius, _, _), when in plan:
            under = wreck.tear(parent, f'{obj[:-4]}, torn away', pivot, when, seconds=(1.5, 2.3), rattle=0.9, shake=0.07,
                               spin=720.0 if layer == 'store' else 380.0, stretch=3.5, size=radius, steps=12)
            s.entity(obj[:-4], under).add({'Type': 'Model', 'ModelPath': LOCAL + obj})


def particles(s, parent, name, pos, euler=(0, 0, 0), **kw):
    e = s.entity(name, parent, pos, euler)
    comp = {'Type': 'ParticleSystem', 'Simulation': 'CPU', 'SimulationSpace': 'World', 'Looping': True, 'SoftParticleDistance': 0}
    comp.update(kw)
    e.add(comp)
    return e


def streaks(s, parent, name, pos, euler, box, speed, life, size, colours, rate, most, intensity=4.0, stretch=0.06, noise=1.5):
    """Sparks drawn out along the way they go (they leave along the emitter's +Y)."""
    return particles(s, parent, name, pos, euler, Shape='Box', BoxSize=list(box), Lifetime=list(life), Speed=list(speed), Size=list(size),
                     StartColor=list(colours[0]), StartColor2=list(colours[1]), EndColor=list(colours[2]), Intensity=intensity, Gravity=0.0,
                     Drag=0.0, NoiseStrength=noise, NoiseFrequency=0.4, Blend='Additive', EmissionRate=rate, MaxParticles=most,
                     Alignment='Stretched', StretchFactor=stretch, FadeIn=0.05)


def debris(s, place, hole):
    """Dust, grit and sparks going out of the Hall toward the hole, more of it at every stage."""
    aim = look_rotation(HALL_AT, hole)
    out = (aim[0] + 90.0, aim[1], 0.0)        # the emitter's +Y on the hole
    pale = ((0.9, 0.86, 0.8), (1.0, 0.75, 0.5), (0.5, 0.3, 0.2))
    hot = ((1.0, 0.85, 0.55), (1.0, 0.55, 0.2), (0.9, 0.22, 0.05))
    for flag, until, rate, most, speed, life, colours, power in (
            ('falling_in', 'tearing', 45, 180, (10, 22), (2.4, 3.6), pale, 1.6),
            ('tearing', 'breaking', 130, 420, (18, 36), (1.8, 2.8), pale, 2.2),
            ('breaking', 'hall_torn', 260, 700, (28, 55), (1.3, 2.2), hot, 3.5),
            ('hall_torn', 'last_light', 380, 800, (45, 90), (0.9, 1.6), hot, 5.0)):
        g = s.story(f'Dust going into the hole, from {flag}', place, flag, True, 0.5, unless=until)
        streaks(s, g, 'Grit', (0.0, 9.0, -8.0), out, (46, 6, 20), speed, life, (0.04, 0.12), colours, rate, most, power, 0.07, 2.2)
    # Through the great window: whatever was on the sill.
    g = s.story('Glass going out of the window', place, 'falling_in', True, 0.3, unless='breaking')
    streaks(s, g, 'Glass', (0.0, 14.0, 22.0), out, (30, 3, 22), (30, 60), (1.0, 1.8), (0.05, 0.16),
            ((0.8, 0.95, 1.0), (0.6, 0.85, 1.0), (1.0, 0.7, 0.4)), 70, 200, 3.0, 0.1, 1.0)


# When what is outside the window goes (exterior()). On the tremor, under its shot: the tip of the
# house's left boom, as (kind, bay, seconds after the flag). Then until the Hall starts to fall,
# a piece every few seconds off one boom or the other: (side, kind, bay, seconds after the tremor).
TREMOR_GOES = (('mast', None, 0.5), ('panel', 7, 1.35), ('panel', 6, 2.3), ('bay', 7, 3.1), ('panel', 5, 4.05))
TREMBLE_GOES = ((1, 'mast', None, 7.6), (-1, 'bay', 6, 10.4), (1, 'panel', 7, 13.2), (-1, 'bay', 5, 16.3), (1, 'bay', 7, 19.1), (-1, 'panel', 4, 21.8),
                (1, 'panel', 6, 24.9), (-1, 'tank', 4, 27.7))
BOOMS_GONE = (0.3, 8.0)                   # seconds after falling_in the rest of the booms go over, from their tips in
WALK_GOES = (2.6, 6.6)                    # ...the walkway, from under the middle of the window out
WINDOW_GOES = (3.6, 12.6)                 # ...and the window itself, its head first


def exterior(s, wreck, parent, pieces, beacon):
    """The outside of the Hall is the first of it to go (story_event_horizon_props.exterior: two
    booms and the walkway round the sill, 45 pieces, each with a rig of its own). The tremor
    takes the tip of the house's left boom, under its shot; while the room trembles the booms
    lose a piece every few seconds; and when the Hall starts to fall the rest is stripped off
    from the tips in, the walkway after. beacon: makes the light at the end of a mast, under its rig."""
    named = lambda piece: (piece[4], piece[1], int(piece[0][:-4].rsplit('Bay', 1)[-1].rsplit('Panel', 1)[-1].rsplit('Tank', 1)[-1]) if piece[1] in ('bay', 'panel', 'tank') else None)
    when = {}
    for kind, bay, after in TREMOR_GOES:
        when[(-1, kind, bay)] = ('tremor', after)
    for side, kind, bay, after in TREMBLE_GOES:
        when[(side, kind, bay)] = ('tremor', after)
    rest = sorted((p for p in pieces if p[4] and named(p) not in when), key=lambda p: (p[5], p[4]))
    for i, p in enumerate(rest):
        when[named(p)] = ('falling_in', BOOMS_GONE[0] + (BOOMS_GONE[1] - BOOMS_GONE[0]) * (i + wreck.rnd.uniform(0.2, 0.8)) / len(rest))
    walk = sorted((p for p in pieces if not p[4]), key=lambda p: p[5])
    for i, p in enumerate(walk):
        when[(0, 'walk', p[0])] = ('falling_in', WALK_GOES[0] + (WALK_GOES[1] - WALK_GOES[0]) * (i + wreck.rnd.uniform(0.2, 0.8)) / len(walk))
    for p in pieces:
        obj, kind, pivot, radius, side, _ = p
        at = when[named(p) if side else (0, 'walk', obj)]
        # (They are close to the hole's side of everything and light: they go quickly.)
        under = wreck.tear(parent, f'{obj[:-4]}, torn off', pivot, at, seconds=(1.9, 2.7), rattle=1.2 if at[0] == 'tremor' else 0.9, shake=0.12,
                           spin=520.0 if kind in ('panel', 'mast') else 260.0, stretch=3.5, size=radius, steps=12)
        s.entity(obj[:-4], under).add({'Type': 'Model', 'ModelPath': LOCAL + obj})
        if kind == 'mast':
            beacon(under, side)
    # The hole's light on the outside of the Hall, for the tremor's shot (it is the only one from
    # out here): from behind that camera, the way the hole is. Until the tremble (the set's
    # ride_5, a second after the shot): inside, it would be one more lamp.
    lit = s.story('The hole\'s light on the outside', parent, 'tremor', True, 0.0, unless='ride_5')
    at = add(HALL_AT, mul(unit(sub(wreck.hole, HALL_AT)), 112.0))
    dark_light(s, 'Hole light, outside', lit, at, 'Spot', (1.0, 0.74, 0.5), 150000.0, 170.0, rot=look_rotation(at, (-6.0, 10.0, 30.0)), inner=16, outer=26)
    eye = STORY_SHOTS['tremor'][1]
    dark_light(s, 'Hole light on the boom', lit, add(eye, (5.0, 6.0, 6.0)), 'Point', (1.0, 0.8, 0.6), 1800.0, 40.0)


# ---- gravity and the disk ------------------------------------------------------------------
HOLE_SHADOW = 19.0                        # the radius of the picture's black disc, in the picture's own metres, as it shows on screen
                                          # (KerrDisk draws 3 to the gravitational radius)
HOLE_SCALE = 2.2                          # the picture's size through Contact (fourth_ring_charged has grown it)
CROSS_NEAR = 46.0                         # what is nearer the camera than this falls with it: never bent once the hole is close
DISK_DIP = 6.0                            # degrees the band is over the disk's plane, seen from the hole (the picture's 5.6)
DISK_ROLL = 5.4                           # degrees the disk is rolled about the line of sight (the picture's)
DISK_SKIM = 3.5                           # ...by rings_taken: skimming the gas
DISK_LEFT = 7.0                           # ...and by the horizon: looking back, the disk is seen from over it


def sky_frame(hole, seen_from):
    """The night sky's frame, as venue directions: the Milky Way's pole, and its bright middle
    (across the way they came, a little off it: what the circle of sky closes on). The traced
    hole's sky and the Hall's own dome (story_event_horizon_props.night_sky) are both hung on it."""
    back = mul(unit(sub(hole, seen_from)), -1.0)
    return unit((0.5, 0.82, -0.28)), unit(add(back, (0.3, 0.12, 0.0)))


def gravity(s, place, hole, seen_from):
    """The VenueLens marker: the black hole itself, from the tremor on. The song's lens_ flags
    bend the scene round it, and from its first cross_ flag the hole is traced there, with its
    disk and a night sky, in place of the Hall's picture of it (the same size at the swap:
    HOLE_SHADOW at the picture's scale). The disk lies in the marker's XZ plane, a few degrees
    under the line from the hole to the band, so its near side reaches out under the stage: when
    the floor goes (hall_torn) it is a sea of fire below, and the marker tips until the band is
    skimming the gas (rings_taken); through the horizon it tips back, to show the disk from over
    it in the circle of sky that is left. The Milky Way lies across the way they came, its
    bright centre a little off it, so that is what the circle closes on."""
    sight = unit(sub(hole, seen_from))
    rise = math.degrees(math.asin(sight[1]))
    pole, centre = sky_frame(hole, seen_from)
    # (place: the venue's root. The Hall's own group is gone at the wormhole, and the marker is
    # still what the band is pulled at and what the picture bends round: from there it is the
    # tunnel's far end, where the clip below puts it on the frame of the cut.)
    e = s.entity('Gravity', place, hole, (-(rise + DISK_DIP), 0, DISK_ROLL), (HOLE_SCALE,) * 3)
    e.add({'Type': 'VenueLens', 'Radius': 26.0, 'Ripple': 0.6, 'Light': [1.0, 1.0, 1.0], 'Shadow': HOLE_SHADOW, 'Near': CROSS_NEAR,
           'DiskInner': 1.65, 'DiskOuter': 6.5, 'DiskHeat': 0.35, 'Stars': 1.0, 'MilkyWay': 1.0,
           'SkyPole': [round(c, 4) for c in pole],
           'SkyCentre': [round(c, 4) for c in centre],
           'SeenFrom': list(seen_from)})
    e.add({'Type': 'VenueStory', 'Flag': 'hall_torn', 'WhenSet': True, 'FadeSeconds': 0.0, 'Mode': 'Play'})
    seconds = T_WORMHOLE - T_TORN
    tip = lambda dip: (-(rise + dip), 0, DISK_ROLL)
    far_end = in_tunnel(0.0, 0.0, TUNNEL_END)
    jump = {'Target': e.guid, 'Component': 'Transform', 'Property': 'Position', 'Keys': [
        {'Frame': 0, 'Value': [round(c, 4) for c in hole] + [0], 'Interpolation': 'Hold'},
        {'Frame': int(round(seconds * FPS)), 'Value': [round(c, 4) for c in far_end] + [0], 'Interpolation': 'Hold'}]}
    sequence(e, 'The disk comes up to the band', seconds, [track(e, 'Rotation', [
        (0.0, tip(DISK_DIP)), (T_RINGS - T_TORN, tip(DISK_SKIM)), (T_HORIZON - T_TORN, tip(DISK_SKIM)), (seconds, tip(DISK_LEFT))]), jump])
    return e


def disk(s, place):
    """In the accretion disk (rings_taken): the gas itself is the traced hole's (gravity()); here
    is what goes by the band at arm's length, from the house's left to its right, and its light
    on them. (The crossing's black takes the disk with the rest of the sky.)"""
    inside = s.story('In the disk', place, 'rings_taken', True, 2.0, unless='last_light')
    hot = ((1.0, 0.88, 0.6), (1.0, 0.55, 0.2), (0.9, 0.22, 0.05))
    streaks(s, inside, 'Gas going by', (-48.0, 7.0, 6.0), (0, 0, -90), (60, 4, 24), (70, 125), (0.7, 1.1), (0.05, 0.16), hot, 280, 460, 6.0, 0.09, 3.0)
    particles(s, inside, 'Gas, in gouts', (-44.0, 7.0, 6.0), (0, 0, -90), Shape='Box', BoxSize=[50, 4, 20], Lifetime=[0.9, 1.4], Speed=[55, 90],
              Size=[2.5, 6.5], EndSize=1.5, StartColor=[1.0, 0.6, 0.25], StartColor2=[1.0, 0.4, 0.12], EndColor=[0.7, 0.12, 0.03], StartAlpha=0.22,
              EndAlpha=0.0, Intensity=2.2, Gravity=0.0, Drag=0.0, NoiseStrength=2.0, Blend='Additive', EmissionRate=38, MaxParticles=80, FadeIn=0.2)
    dark_light(s, 'Disk light', inside, add(BAND, (-7.0, 3.0, -3.0)), 'Point', (1.0, 0.62, 0.3), 1300.0, 34.0)
    dark_light(s, 'Disk light, under', inside, add(BAND, (5.0, -5.0, 2.0)), 'Point', (1.0, 0.45, 0.16), 900.0, 30.0)
    # From below, once the floor is gone: the sea of fire's light on the underside of everything.
    below = s.story('The disk\'s light from below', place, 'hall_torn', True, 3.0, unless='last_light')
    dark_light(s, 'Sea of fire', below, add(BAND, (0.0, -14.0, 6.0)), 'Point', (1.0, 0.5, 0.2), 1500.0, 40.0)
    return inside


def glare(s, place, hole):
    """The hole's light on the Hall, fiercer at every stage."""
    # (In the haze it glows where the window is, while there is a window; after, it is light only.)
    for flag, until, power in (('falling_in', 'tearing', 700.0), ('tearing', 'breaking', 1900.0), ('breaking', 'hall_torn', 3000.0), ('hall_torn', 'rings_taken', 3600.0)):
        g = s.story(f'Glare, from {flag}', place, flag, True, 3.0, unless=until)
        lamp = s.light if flag == 'falling_in' else lambda *args: dark_light(s, *args)
        lamp('Glare', g, (0.0, 19.0, 21.0), 'Point', (1.0, 0.58, 0.26), power, 56.0)


# ---- the rings: a gyroscope that tears itself apart ----------------------------------------
def spun(t):
    """The gyro's own clock at t seconds into the song: SPIN_RUSH summed since the array was
    armed, over 100 (VenueShow::StoryTrackSum does the same sum for the Clock that drives it)."""
    total = 0.0
    for (t0, r0), (t1, r1) in zip(SPIN_RUSH[:-1], SPIN_RUSH[1:]):
        if t <= t0:
            break
        end = min(t, t1)
        total += 0.5 * (r0 + r0 + (r1 - r0) * (end - t0) / (t1 - t0)) * (end - t0)
    if t > SPIN_RUSH[-1][0]:
        total += SPIN_RUSH[-1][1] * (t - SPIN_RUSH[-1][0])
    return total / 100.0


def turn_matrix(axis, degrees):
    c, n = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return {'x': ((1, 0, 0), (0, c, -n), (0, n, c)), 'y': ((c, 0, n), (0, 1, 0), (-n, 0, c)), 'z': ((c, -n, 0), (n, c, 0), (0, 0, 1))}[axis]


def mat_mul(a, b):
    return tuple(tuple(sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)) for i in range(3))


def mat_vec(a, v):
    return tuple(sum(a[i][k] * v[k] for k in range(3)) for i in range(3))


def euler_of(m):
    """A rotation as the Euler degrees a Transform takes (applied Rz * Ry * Rx)."""
    y = -math.asin(max(-1.0, min(1.0, m[2][0])))
    return (math.degrees(math.atan2(m[2][1], m[2][2])), math.degrees(y), math.degrees(math.atan2(m[1][0], m[0][0])))


def ring_turn(k, t):
    """How ring k (0-based) stands at t seconds into the song: its own turn inside every ring outside it."""
    m = turn_matrix('z', 0.0)
    for axis, period in RING_SPIN[:k + 1]:
        m = mat_mul(m, turn_matrix(axis, 360.0 * (spun(t) % period) / period))
    return m


def gyro(s, wreck, parent, ring_c, ring_r, arcs, flags, lit, hole):
    """The five rings in line, and from the moment the last of them is (fifth_ring_armed, Contact's
    cue) a gyroscope: the outer ring turning flat in the pylons' pins and each ring inside it
    tumbling across the one outside (RING_SPIN), slowly at first and faster at every stage of the
    song (its rush_ flags: SPIN_RUSH), a core of light swelling in the middle of them. It runs
    away with itself, and from the walls' going on it throws itself apart, from the outside in
    (RING_BREAKS): each ring is its bolted pieces, each piece works loose where it sits, and at
    its moment it is gone from the ring and a copy of it, standing just where the ring had it
    then, is thrown off the way it was moving and taken by the hole (Wreck.tear's fling). The
    last of the fifth ring goes three seconds before the horizon, the beam and the core with it.

    Each ring is in line only from its own flag (flags), as before: until the array is armed
    the clock stands at nothing and they hang as they always did. lit: each ring's (colour, power)."""
    rnd = random.Random(2718)
    array = s.entity('The array', parent, ring_c)
    turning = moved(s, array, 'The array, turning', 'fifth_ring_armed', 'Clock')
    turning.components[-1]['Rush'] = True
    spins = []
    frame = turning
    for k in range(5):
        axis, period = RING_SPIN[k]
        n = arcs[k]
        spin = s.entity(f'Ring {k + 1}, turning', frame)
        sequence(spin, f'Ring {k + 1} turns', period, [track(spin, 'Rotation', [(period * i / 3, tuple(120.0 * i if c == axis else 0.0 for c in 'xyz')) for i in range(4)])],
                 loop=True)
        spins.append(spin)
        frame = spin
        inline = s.story(f'Ring {k + 1} in line', spin, flags[k], True, 1.6)
        colour, power = lit[k]

        def piece_of(under):
            # (The fourth, charged: the whole band burns white.)
            if k == 3:
                shaped(s, 'Ring 4, white hot', under, 'RingArc4.obj', lamp((1.0, 0.95, 0.85), 0.35))
            else:
                s.entity(f'Ring {k + 1}', under).add({'Type': 'Model', 'ModelPath': LOCAL + f'RingArc{k + 1}.obj'})

        first, last = RING_BREAKS[k]
        order = list(range(n))
        rnd.shuffle(order)
        goes = {i: first + (last - first) * ((rank + rnd.uniform(0.2, 0.8)) / n) ** 0.85 for rank, i in enumerate(order)}

        def since(at):
            """The song's moment to count from: the last one a good second before."""
            flag = max((f for f in ('breaking', 'hall_torn', 'rings_taken') if FLAG_AT[f] <= at - 1.2), key=FLAG_AT.get)
            return flag, at - FLAG_AT[flag]

        for i in range(n):
            at = goes[i]
            flag, delay = since(at)
            name = f'Ring {k + 1}, piece {i + 1:02}'
            own = turn_matrix('z', 360.0 * i / n)
            # In the ring until it goes: it works loose over the last second, and then it is not here.
            piece = s.entity(name, inline, rot=(0, 0, 360.0 * i / n))
            piece.add({'Type': 'VenueStory', 'Flag': flag, 'WhenSet': True, 'FadeSeconds': 0.0, 'Mode': 'Play'})
            loose = max(delay - 0.9, 0.05)
            places = [(0.0, (0, 0, 0)), (loose, (0, 0, 0))]
            shakes = int((delay - loose) / 0.07)
            for j in range(1, shakes):
                places.append((loose + (delay - loose) * j / shakes, tuple(rnd.uniform(-1, 1) * 0.08 * j / shakes for _ in range(3))))
            sequence(piece, name + ' works loose', delay + 0.1, [
                track(piece, 'Position', places), visibility_track([(0, True), (round(delay * FPS), False)], target=piece)])
            piece_of(piece)
            shaped(s, f'Ring {k + 1} light', piece, f'RingArcGlow{k + 1}.obj', lamp(colour, power))
            # ...and here instead: where the ring had it at that moment, going the way it was going. Its light is out.
            where = lambda t: add(ring_c, mat_vec(mat_mul(ring_turn(k, t), own), (ring_r[k], 0.0, 0.0)))
            fling = mul(sub(where(at + 0.02), where(at - 0.02)), 1.0 / 0.04)
            under = wreck.tear(parent, name + ', thrown off', where(at), (flag, delay), seconds=(1.7, 2.6), stretch=3.5, spin=500.0, appears=True, steps=14,
                               size=1.6, fling=fling)
            piece_of(s.entity(name + ', as it broke', under, ring_c, euler_of(mat_mul(ring_turn(k, at), own))))
        # Its charge, from the array's arming until its first piece goes: it flares and is lost.
        flag, delay = since(first)
        charged = s.story(f'Ring {k + 1} charged', spin, 'fifth_ring_armed', True, 1.4)
        lost = moved(s, charged, f'Ring {k + 1}, its charge lost', flag)
        sequence(lost, f'Ring {k + 1} loses its charge', delay + 0.1,
                 vanish(lost, [(0.0, (1, 1, 1)), (delay - 0.5, (1, 1, 1)), (delay - 0.15, (1.03,) * 3)], delay))
        shaped(s, f'Charge nodes {k + 1}', lost, f'RingNodes{k + 1}.obj', lamp((0.75, 0.95, 1.0), 2.0))
        spill = s.story(f'Ring {k + 1} spill', spin, flags[k], True, 1.6, unless=flag)
        s.light(f'Ring {k + 1} spill', spill, (0, -ring_r[k] + 1.0, -2.0), 'Point', colour, 120.0 if k == 3 else 45.0, 12.0 if k == 3 else 8.0)
    # The beam from the rings' centre to the hole, and the core it comes out of: a ball of light
    # that swells as the array runs away, flares as the last ring goes, and is gone.
    armed = s.story('Array armed', array, 'fifth_ring_armed', True, 1.4)
    d = sub(hole, ring_c)
    length = math.sqrt(sum(x * x for x in d))
    pitch = math.degrees(math.atan2(math.hypot(d[0], d[2]), d[1]))
    done = RING_BREAKS[-1][1]
    beam = moved(s, armed, 'The beam', 'rings_taken')
    sequence(beam, 'The beam goes out', done - T_RINGS + 0.4,
             vanish(beam, [(0.0, (1, 1, 1)), (done - T_RINGS, (1, 1, 1))], done - T_RINGS + 0.3))
    s.box('Pulse beam', beam, mul(d, 0.5), (0.22, length, 0.22), (0.8, 0.95, 1.0), rot=(pitch, 0, 0),
          emissive=(0.7, 0.92, 1.0), emissive_intensity=2.5, shadows=False, shape='Cylinder')
    core = moved(s, armed, 'The core', 'tremor')
    sequence(core, 'The core swells', done - T_TREMOR + 0.5, vanish(core, [
        (0.0, (1, 1, 1)), (T_FALL - T_TREMOR, (1.5,) * 3), (T_TORN - T_TREMOR, (2.2,) * 3),
        (done - T_TREMOR, (3.2,) * 3), (done - T_TREMOR + 0.15, (6.0,) * 3)], done - T_TREMOR + 0.4))
    s.box('Pulse core', core, (0, 0, 0), (0.9, 0.9, 0.9), (1, 1, 1), emissive=(0.85, 0.97, 1.0),
          emissive_intensity=3.0, shadows=False, shape='Sphere')
    glow = s.story('Core light', array, 'fifth_ring_armed', True, 1.4, unless='rings_taken')
    s.light('Armed core', glow, (0, -6.0, -3.0), 'Point', (0.35, 0.85, 1.0), 70.0, 12.0)
    return spins


# ---- through the horizon -------------------------------------------------------------------
ORBIT_R = 10.5                            # metres from the band the crossing's camera goes round them...
ORBIT_IN = 7.0                            # ...and by the end of the turn: in on them for the look back
ORBIT_TURNS = (0.0, 35.0, 80.0, 125.0, 160.0, 176.0, 180.0)   # degrees round, at even steps of the move: it is round by two thirds of the way and holds


def crossing_way(hole):
    """The crossing's camera: (eye, aim) at each of its waypoints."""
    toward = unit(sub(hole, BAND))
    out = []
    for degrees in ORBIT_TURNS:
        turn = math.radians(degrees)
        closing = min(1.0, max(0.0, (degrees - 60.0) / 120.0))
        away = ORBIT_R + (ORBIT_IN - ORBIT_R) * closing * closing * (3.0 - 2.0 * closing)
        # (Its height at the end puts the band on the line back the way they came: the circle closes behind them.)
        eye = add(BAND, (-away * math.sin(turn), 0.7 + (away * toward[1] / math.hypot(toward[0], toward[2]) - 0.3) * (1.0 - math.cos(turn)) / 2.0, -away * math.cos(turn)))
        # (Over the band's heads at first, for the sky; on them by the end.)
        out.append((eye, add(BAND, (0.0, 0.4 + 2.8 * (1.0 + math.cos(turn)) / 2.0, 0.0))))
    return out


def crossing(s, place, cams, hole):
    """Through the event horizon in one take, as the song's cross_ flags bring the camera down to
    it (gravity(): the black, its edge and the closing circle are the traced hole's own).

    The shot starts on the house's side looking past the band into the hole, its black most of
    the picture. It goes round the band by the house's left, half a turn over the whole of the
    crossing, climbing: side on to the fall when the black is half the sky, its edge a wall
    across the picture with everything outside bent along it (the dais is torn from under the
    band about here); and it ends on the hole's side of them looking back the way they came, the
    band in silhouette on a circle of sky that closes to a point behind them. The song's flags
    keep the black's edge a little ahead of the camera's turn, so it is in the picture all the
    way round. leadr: the band is right of the note highway throughout, the edge beside them.

    last_light is no cut now: it lights the band from the circle, and floats them."""
    toward = unit(sub(hole, BAND))
    seconds = T_WORMHOLE - T_HORIZON
    steps = len(ORBIT_TURNS) - 1
    for i, (eye, aim) in enumerate(crossing_way(hole)):
        tag = f'story/horizon/{seconds:g}/leadr' if i == 0 else 'story/horizon/end' if i == steps else f'story/horizon/w{i}'
        s.camera_spot(f'Through the horizon, {i + 1} of {steps + 1}', cams, eye, aim, 'Custom', 70 - 6 * i / steps, tag)
    # The light of the circle on them, from where it is: it dies as the circle closes (the song's
    # cross_84 is where it starts to), and under it a little of the dark's own, so they are not lost.
    last = s.story('The last of the light', place, 'last_light', True, 0.25)
    closing = s.story('...until the circle closes', last, 'cross_84', False, 2.4)
    at = add(BAND, mul(toward, -13.0))
    dark_light(s, 'Light of the circle', closing, at, 'Spot', (1.0, 0.74, 0.5), 16000.0, 40.0, rot=look_rotation(at, BAND), inner=24, outer=40)
    dark_light(s, 'Light of the circle, spill', closing, add(BAND, (-5.0, -3.0, -7.0)), 'Point', (1.0, 0.6, 0.4), 500.0, 26.0)
    dark_light(s, 'The dark\'s own', last, add(BAND, (2.0, 6.0, 6.0)), 'Point', (0.3, 0.34, 0.7), 300.0, 24.0)


# ---- the wormhole --------------------------------------------------------------------------
# What a stretch of the wall lights up with, by the beat of the bar it takes (and how bright).
WALL_FLASH = [(0.8, 0.84, 1.0), (0.52, 0.8, 1.0), (0.86, 0.62, 1.0), (0.6, 0.64, 1.0)]
WALL_PULSE = 1.5
TUNNEL_SECONDS = T_MULTIVERSE - T_WORMHOLE
# The fall's story shots, a phrase each: flag -> (name, eye, aim, lens, then eye, aim, lens, tags),
# in the tunnel's own space (in_tunnel: x across, y up, z along it from the band; None: the far end).
TUNNEL_SHOTS = (
    # Out of the dark, from behind them: down the tunnel to the far end (the end of Outer Wilds),
    # the last of the kit (it has been decaying since the horizon: band_kit_decays) going ahead of them.
    ('wormhole', 'Down the wormhole', (0.8, 1.2, -8.5), None, 72, (0.3, 0.6, -5.5), None, 64, ''),
    # Beside them: four bodies laid out head first, the wall going by behind.
    ('worm_side', 'Beside them', (9.5, 0.6, 4.0), (0.0, -0.8, 1.2), 40, (8.0, 1.2, -1.0), (0.0, -0.8, 1.4), 36, ''),
    # From just ahead of them: their faces, coming on at the lens in the far end's light.
    ('worm_face', 'They come on', (-3.2, -1.6, 9.0), (0.0, -0.9, 1.6), 44, (2.2, -0.8, 7.5), (0.0, -0.9, 1.6), 40, ''),
    # The drummer, close: empty hands, the kit gone.
    ('worm_drummer', 'The drummer', (1.9, 0.2, 7.4), (0.0, -0.4, 3.4), 36, (-1.3, 0.4, 7.0), (0.0, -0.4, 3.4), 32, ''),
    # Half way down: over their shoulders and across the tunnel behind them, banking.
    ('wormhole_deep', 'Half way down', (-6.0, 3.0, -9.0), None, 70, (5.0, 2.5, -7.0), None, 66, ''),
    # Cross the stream broadside. Hold the chests in frame while the hands and feet run off both edges.
    ('worm_wide', 'The length of it', (7.5, 2.6, -2.4), (0, -0.4, 0), 45, (5.4, 1.6, 1.8), (0, -0.4, 0), 38, ''),
    # Under them and a little behind, looking up past their chests the way they are going.
    # (It stays behind them all the way: a lens that goes under its own aim turns right over.)
    ('worm_under', 'Under them', (2.2, -5.0, -5.0), (0.0, 1.9, 1.8), 62, (-1.6, -4.3, -3.6), (0.0, 1.9, 2.0), 58, ''),
    # Drift off axis to see the length of the straightening threads. Reverse only on Static.
    ('worm_end', 'The end is coming', (-5.4, 1.4, -3.6), (0, 0, 1.4), 46, (-3.8, -0.8, -9.0), (0, 0, 3.0), 54, '/calm'))
# (Degrees each of those is rolled at its start and by its end.)
TUNNEL_ROLLS = {'wormhole_deep': (-22.0, 18.0), 'worm_wide': (10.0, -8.0)}


def phrase_keys(values, hold=None):
    """A value per phrase (and the crash's) as keys in seconds after the wormhole: each phrase's
    is come to over its kick, and has crept on a little by the next."""
    keys = [(0.0, values[0])]
    for k in range(1, len(values) - 1):
        at = PHRASE * k
        before = values[k - 1] + (values[k] - values[k - 1]) * (CREEP - 1.0) * 2.0
        keys += [(at, before), (at + KICK, values[k])]
    keys.append((TUNNEL_SECONDS, values[-1]))
    return keys


def wormhole(s, root):
    place = s.story('The wormhole', root, 'wormhole', True, 0.0, unless='multiverse', cull=True)
    frame = s.entity('Tunnel', place, TUNNEL_AT, (-TUNNEL_TILT, 0, 0))
    # The fall gathers speed (PHRASE): the tunnel is drawn out along its length and closes in,
    # and the rolls stream by at the song's rush_ flags, a kick at the start of every phrase.
    warp = moved(s, frame, 'Tunnel, drawn out', 'wormhole')
    stretch, narrow = phrase_keys(STRETCH), phrase_keys(NARROW)
    sequence(warp, 'The tunnel is drawn out', TUNNEL_SECONDS, [track(warp, 'Scale', [(at, (n, n, z)) for (at, z), (_, n) in zip(stretch, narrow)])])
    motion = moved(s, warp, 'Tunnel, streaming', 'wormhole', 'Clock')
    motion.components[-1]['Rush'] = True
    spin = s.entity('Turning', motion)
    sequence(spin, 'The tunnel turns', 48.0, [track(spin, 'Rotation', [(0, (0, 0, 0)), (16, (0, 0, 120)), (32, (0, 0, 240)), (48, (0, 0, 359.9))])], loop=True)
    stream = s.entity('Streaming', spin)
    lap = TUNNEL_PERIOD / TUNNEL_SPEED
    sequence(stream, 'The rolls go by', lap, [track(stream, 'Position', [(0, (0, 0, 0)), (lap, (0, 0, -TUNNEL_PERIOD))])], loop=True)
    # The wall, in its twelve stretches (tunnel()). Each lights up from inside once every four
    # beats (a VenueBeat on the cloud's Pulse), a beat after the stretch before it round its roll
    # and after the same stretch of the roll before: so on every beat a different turn of the wall
    # is lit, three stretches winding round the tunnel, and the turn goes on down it with the song.
    for i in range(ROLLS):
        for a in range(ARCS):
            beat = (i + a) % 4
            wall = cloud(glow=2.0, swirl=1.4, origin=TUNNEL_AT, axis=tunnel_axis(), far=TUNNEL_END, flash=mul(WALL_FLASH[beat], WALL_PULSE), arc=tunnel_arc(i, a),
                         mist=MIST, back=TUNNEL_BACK)
            piece = shaped(s, f'Wall: roll {i + 1}, stretch {a + 1}', stream, f'WormWall_{i}_{a}.obj', wall)
            piece.add({'Type': 'VenueBeat', 'Offset': [0.0, 0.0, 0.0], 'Every': 4.0, 'Phase': float(beat), 'Sharp': True, 'Param': 'Pulse'})
    end = s.entity('Far end', frame, (0, 0, TUNNEL_END))
    # The far end's light answers the song: it flares on every accent. (At its rim it is the
    # wall's mist, flare or no: the two never part.)
    halo = shaped(s, 'Light round it', end, 'WormEndHalo.obj', cloud(glow=4.5, swirl=2.0, deep=(0.5, 0.5, 0.9), lip=(0.9, 0.9, 1.0), flash=(1.6, 1.7, 2.2),
                                                                    mist=MIST, veil=1.6))
    halo.add({'Type': 'VenueBeat', 'Offset': [0.0, 0.0, 0.0], 'Trigger': 'Accent', 'Param': 'Pulse'})
    # The end itself: a black disc in a bright ring, a dot in that light until the last seconds.
    # Then it comes up the tunnel at them (END_COMES): a black wall wider than the tunnel, its
    # ring as wide as the wall has closed in to, eating the rolls one at a time, through the band
    # and on to the lens as the multiverse lands. Nothing of the tunnel is seen past it; what has
    # gone into it is (the disc is a throat: tunnel_end()).
    coming = moved(s, frame, 'The end, coming', 'wormhole')
    start = TUNNEL_SECONDS - END_COMES
    ring_wide = 0.92 * TUNNEL_LIP * NARROW[-1] / 8.0
    sequence(coming, 'The end comes up the tunnel', TUNNEL_SECONDS, [
        track(coming, 'Position', [(0.0, (0, 0, TUNNEL_END)), (start, (0, 0, TUNNEL_END)), (TUNNEL_SECONDS, (0, 0, END_AT_CUT))]),
        track(coming, 'Scale', [(0.0, (1, 1, 1)), (start, (1, 1, 1)), (start + 0.45 * END_COMES, (ring_wide,) * 3), (TUNNEL_SECONDS, (ring_wide,) * 3)])])
    shaped(s, 'Black disc', coming, 'WormEndDisc.obj', cloud(glow=0.0))
    shaped(s, 'Bright ring', coming, 'WormEndRing.obj', lamp((0.86, 0.88, 1.0), 12.0))
    wall = s.entity('The black round it', coming)
    reveal = round((start + 0.6) * FPS) + 1
    sequence(wall, 'The black spreads', TUNNEL_SECONDS, [
        track(wall, 'Scale', [(reveal / FPS, (1 / FPS,) * 3), (start + 1.6, (1, 1, 1))]),
        visibility_track([(0, False), (reveal, True)], target=wall)])
    shaped(s, 'Black wall', wall, 'WormEndWall.obj', cloud(glow=0.0))
    by_ring = s.entity('The ring\'s light', coming, (0, 0, -3.0))
    dark_light(s, 'Ring light', by_ring, (0, 0, 0), 'Point', (0.8, 0.84, 1.0), 2600.0, 60.0)
    # (Behind, the wall is black before it gets here: cloud()'s back.)
    shaped(s, 'The way they came', frame, 'WormBack.obj', cloud(glow=0.0), (0, 0, TUNNEL_FROM + 4.0))
    # What goes by them: streaks of the cloud's own light coming up the tunnel, more of them and
    # faster a stage at a time (they leave along the emitter's +Y: back down the axis).
    pale = ((0.75, 0.8, 1.0), (0.6, 0.7, 1.0), (0.45, 0.4, 0.9))
    for flag, until, rate, most, speed, life, size, power in (
            ('wormhole', 'worm_drummer', 26, 60, (90, 150), (0.8, 1.2), (0.04, 0.1), 2.4),
            ('worm_drummer', 'worm_under', 80, 150, (170, 300), (0.5, 0.8), (0.05, 0.13), 3.2),
            ('worm_under', None, 190, 300, (320, 560), (0.3, 0.5), (0.06, 0.16), 4.5)):
        g = s.story(f'Streaks, from {flag}', frame, flag, True, 1.0, unless=until)
        streaks(s, g, 'Streaks', (0.0, 0.0, 0.5 * speed[1] * life[1]), (-90, 0, 0), (26, 4, 26), speed, life, size, pale, rate, most, power, 0.05, 0.6)
    # Light: the cloud's own, from all round, and the far end's on them. (No lamp to see.)
    dark_light(s, 'Cloud light', place, add(BAND, (0, 4.5, -5.0)), 'Point', (0.5, 0.46, 1.0), 950.0, 34.0)
    dark_light(s, 'Cloud light, before them', place, add(BAND, (-3.0, 2.0, -10.0)), 'Point', (0.62, 0.6, 1.0), 800.0, 30.0)
    dark_light(s, 'Cloud light, under', place, in_tunnel(2.0, -6.0, 4.0), 'Point', (0.4, 0.5, 1.0), 700.0, 30.0)
    back = in_tunnel(-3.0, 4.0, 46.0)
    dark_light(s, 'Far end light', place, back, 'Spot', (0.78, 0.8, 1.0), 15000.0, 80.0, rot=look_rotation(back, add(BAND, (0, 1.4, 0))),
               inner=10, outer=18)
    cams = s.group('Camera positions, wormhole', place)
    far_end = in_tunnel(0, 0, TUNNEL_END)
    # (The director's own cuts, between the story's: all of them inside the tunnel at its narrowest.)
    for tag, kind, eye_, aim, fov in (
            ('tunnel-wide', 'Wide', in_tunnel(0, 1.2, -18), far_end, 66),
            ('tunnel-crane', 'Crane', in_tunnel(-7.5, 4.0, -9), add(BAND, (0, 1.2, 1.0)), 58),
            ('tunnel-long', 'Desk', in_tunnel(2.6, 0.6, -24), add(BAND, (0, 1.0, 1.0)), 30),
            ('tunnel-back', 'Custom', in_tunnel(3.5, 0.5, 13), add(BAND, (-1.0, 1.2, 0)), 60)):
        s.camera_spot(tag, cams, eye_, aim, kind, fov, tag)
    for k, (flag, name, eye0, aim0, lens0, eye1, aim1, lens1, tags) in enumerate(TUNNEL_SHOTS):
        hold = PHRASE if k < len(TUNNEL_SHOTS) - 1 else TUNNEL_SECONDS - PHRASE * k
        at = lambda p: far_end if p is None else in_tunnel(*p)
        roll0, roll1 = TUNNEL_ROLLS.get(flag, (0.0, 0.0))
        s.camera_spot(name, cams, in_tunnel(*eye0), at(aim0), 'Custom', lens0, f'story/{flag}/{hold:g}' + tags, roll=roll0)
        s.camera_spot(name + ', by its end', cams, in_tunnel(*eye1), at(aim1), 'Custom', lens1, f'story/{flag}/end', roll=roll1)
    return frame


def offstage_until(s, root, name, flag, unless=None):
    # Culled story groups wake early. The collapsed pivot is outside the venue camera's
    # range, so the rendering warm-up cannot put any of the geometry beside the band.
    pivot = (130000.0, 0.0, 0.0)
    gate = s.story(name, root, flag, True, 0.0, pos=pivot, unless=unless, cull=True)
    return s.entity(name + ' geometry', gate, mul(pivot, -1.0))


def exit_throat_mesh():
    mesh = Mesh('WormExitThroat', 'A continuous bore, opening onto space at its lit lip.')
    profile = [(26, -140, 0.03), (23, -98, 0.12), (19, -68, 0.27), (17.5, -49, 0.45),
               (21, -37, 0.19), (19, -26, 0.5), (16.5, -16, 0.7), (17.5, -9, 0.38),
               (19.8, -4, 0.7), (22.0, -1.4, 0.94), (23.2, 0, 1.0),
               (24.8, -0.4, 0.78), (26.0, -3, 0.59), (26.8, -9, 0.28),
               (26.5, -36, 0.11), (29.0, -85, 0.02), (30.0, -140, 0.0)]
    lathe(mesh, profile, random.Random(1933), seg=96, wobble=0.085, slip=0.0, twist=0.54)
    return mesh


# In the band’s frame the exit and every universe follow the inverse of this path.
def ejection(t):
    # Carry the launch out along the bore, then drop vertically at increasing speed.
    launch = 860.0 * (1.0 - math.exp(-t))
    drop = 560.0 * (t + math.exp(-t) - 1.0) + 23.0 * t * t
    return add(mul(tunnel_axis(), launch), (0.0, -drop, 0.0))


def wormhole_exit(s, root):
    place = offstage_until(s, root, 'The open wormhole throat', 'multiverse', unless='floor_rises')
    frame = s.entity('Exit axis', place, TUNNEL_AT, (-TUNNEL_TILT, 0, 0))
    throat = moved(s, frame, 'The receding lip', 'multiverse', mode='Clock')
    axis = tunnel_axis()
    up = cross(axis, (1.0, 0.0, 0.0))
    # Start where the approaching ring ended, on the same clock as the fall.
    keys = []
    last = 11 * FPS
    for tick in range(last + 1):
        if tick > FPS and tick % 8 and tick != last:
            continue
        t = tick / FPS
        offset = ejection(t)
        keys.append((t, (0, -em.dot(offset, up), END_AT_CUT - em.dot(offset, axis))))
    sequence(throat, 'The exit recedes', 11.0, [track(throat, 'Position', keys)])
    shaped(s, 'Open bore and rim', throat, 'WormExitThroat.obj',
           cloud(glow=5.2, swirl=1.4, deep=(0.026, 0.023, 0.12), lip=(0.76, 0.72, 1.0),
                 mist=(0.008, 0.01, 0.03), veil=1.5))
    dark_light(s, 'Exit light', throat, (0, 0, -4), 'Point', (0.74, 0.79, 1.0), 16400.0, 115.0)
    dark_light(s, 'Light inside the exit', place, add(BAND, (0, 3, -7)), 'Point', (0.50, 0.48, 0.94), 1400, 28)


# ---- the multiverse ------------------------------------------------------------------------
def sunk(t):
    """Metres they have fallen toward the void's floor, t seconds after they came out: sinking at
    SINK at first, faster all the way, and FALL of it by tv_off."""
    u = t / (T_OFF - T_MULTIVERSE)
    slow = SINK * (T_OFF - T_MULTIVERSE) / FALL
    return FALL * (slow * u + (1.0 - slow) * u ** 3)


def universe_boundary(s, name, parent, pos, rotation, scale=1.0, exposure=1.0, flight=None):
    material = {'Type': 'ShaderGraphMaterial', 'Graph': 'Assets/ShaderGraphs/Venue/UniverseBoundary.shadergraph',
                'Params': {'Exposure': [exposure] * 4}, 'Textures': {}}
    if flight:
        material['Params'].update(Flight=[*flight, 0.0], Impact=[*BAND, 0.0])
    return shaped(s, name, parent, 'ContactSurface.obj', material, pos, rotation, scale)


def multiverse(s, root):
    """An uninterrupted flight through open space toward one universe's boundary."""
    place = offstage_until(s, root, 'The multiverse', 'multiverse')
    drift = moved(s, place, 'The flight between universes', 'multiverse', mode='Clock')
    toward = (0.0, -1.0, 0.0)
    up = cross(toward, (1.0, 0.0, 0.0))
    contact_time = T_OFF - T_MULTIVERSE
    destination = ejection(contact_time)

    def travel(t):
        return sub(destination, ejection(t))

    shaped(s, 'Stars between universes', place, 'BetweenStars.obj',
           {'Type': 'ShaderGraphMaterial', 'Graph': 'Assets/ShaderGraphs/Venue/UniverseBoundary.shadergraph',
            'Params': {'Sky': [1.0] * 4}, 'Textures': {}}, BAND)

    shaped(s, 'Distant families of universes', drift, 'DistantUniverses.obj',
           {'Type': 'ShaderGraphMaterial', 'Graph': 'Assets/ShaderGraphs/Venue/UniverseBoundary.shadergraph',
            'Params': {'Exposure': [0.42] * 4}, 'Textures': {}}, BAND)

    # Keep the same flight through contact and the ensuing CRT collapse. The chart's
    # contact time places the leading point of the destination directly on the band.
    duration = math.ceil(contact_time + 1.7)
    flight_keys = [i / FPS for i in range(duration * FPS + 1)]
    sequence(drift, 'Flight to the boundary', duration,
             [track(drift, 'Position', [(t, travel(t)) for t in flight_keys])])

    pitch, yaw, _ = look_rotation((0.0, 0.0, 0.0), toward)
    boundary_frame = s.entity('Cant of the far boundary', drift, BAND, (pitch - 90.0, yaw, 0.0))
    universe_boundary(s, 'The destination universe', boundary_frame, (0, 0, 0), (0, -32, 0), flight=toward)

    # These silhouettes share the same flight frame. Their lateral separation leaves
    # a clear corridor from the wormhole to the destination, including at impact.
    for i, (offset, rotation, scale, exposure) in enumerate((
            ((-8900, 3200, -29500), (8, 62, -21), 0.29, 0.52),
            ((6300, -2500, -17900), (-11, -48, 18), 0.12, 0.74),
            ((17200, 4100, -6400), (14, 37, 58), 0.42, 0.62),
            ((3600, 2350, -4800), (-17, 95, 77), 0.09, 0.85),
            ((-4200, -2200, -2400), (22, 14, -56), 0.12, 0.8))):
        x, y, z = offset
        position = add(BAND, add((x, 0.0, 0.0), add(mul(up, y), mul(toward, z))))
        peer_pitch, peer_yaw, _ = look_rotation(BAND, position)
        frame = s.entity(f'Bearing of distant boundary {i + 1}', drift, position,
                         (peer_pitch - 90.0, peer_yaw, 0.0))
        universe_boundary(s, f'Distant fractal boundary {i + 1}', frame, (0, 0, 0),
                          rotation, scale, exposure)

    spill = s.story('Exit debris', place, 'multiverse', True, 0.0, unless='void_ahead', cull=True)
    particles(s, spill, 'Last light carried from the wormhole', add(BAND, mul(tunnel_axis(), -8.0)),
              (-TUNNEL_TILT + 90.0, 0.0, 0.0), Looping=False, Duration=0.2, EmissionRate=0,
              BurstCount=120, MaxParticles=120, Shape='Cone', ConeAngle=19, ShapeRadius=4.0,
              Lifetime=[1.0, 2.3], Speed=[26.0, 98.0], Size=[0.035, 0.12], EndSize=0.22,
              StartColor=[0.84, 0.88, 1.0], StartColor2=[0.62, 0.77, 1.0], EndColor=[0.36, 0.43, 0.71], Intensity=3.5,
              Gravity=0.0, Drag=1.1, Blend='Additive', Alignment='Stretched', StretchFactor=0.054)
    dark_light(s, 'Faint light on the band, left', place, add(BAND, (-6.0, 9.0, -8.0)),
               'Point', (0.70, 0.78, 1.0), 4400.0, 49.0)
    dark_light(s, 'Faint light on the band, right', place, add(BAND, (7.0, -3.0, 8.0)),
               'Point', (0.58, 0.63, 0.85), 2450.0, 43.0)

    cams = s.group('Camera positions, multiverse', place)

    # One spline on the song clock, with equally timed waypoints. The debris
    # and exit can disappear on their own cues without interrupting the camera.
    axis = tunnel_axis()
    start = add((4, 0, 0), add(mul(cross(axis, (1, 0, 0)), 1.5), mul(axis, 16)))
    path = (
        ('The wormhole falls away behind the band', start, mul(axis, -12), 65),
        ('The rim rises behind them', (0, -9, 16), (0, 4, -7), 65),
        ('The plane of the band', (-17, -6, 15), (0, 1, -3), 68),
        ('The boundary enters the frame', (-31, 10, 1), (0, -5, 0), 71),
        ('The band above the boundary', (-30, 33, -15), (0, -10, 0), 72),
        ('One boundary grows across the distance', (-20, 47, -18), (0, -14, 0), 69),
        ('The descent', (-12, 35, -12), (0, -10, 0), 67),
        ('The surface lights up', (-8, 21, -7), (0, -6, 0), 64),
        ('The band makes contact', (-5, 11, -4), (0, -3, 0), 62))
    # Keep control through the CRT collapse.
    hold = contact_time + 0.8
    for i, (name, offset, target, fov) in enumerate(path):
        tag = f'{hold:g}/calm/lin' if i == 0 else 'end' if i == len(path) - 1 else f'w{i}'
        s.camera_spot(name, cams, add(BAND, offset), add(BAND, target), 'Custom', fov, f'story/multiverse/{tag}')
    # Cross successively smaller copies of the same branching belt. The
    # different bearings break up the silhouette and give the fall parallax.
    for i, (height, scale, yaw) in enumerate(((13900, 0.18, 52), (8500, 0.085, 127), (4200, 0.04, 202))):
        shaped(s, f'Nested universe belt {i + 1}', drift, 'DistantUniverses.obj',
               {'Type': 'ShaderGraphMaterial', 'Graph': 'Assets/ShaderGraphs/Venue/UniverseBoundary.shadergraph',
                'Params': {'Exposure': [0.48] * 4}, 'Textures': {}},
               add(BAND, (0, height, 0)), (0, yaw, 0), scale)
    return place


def contact_particles(s, spins, radii, depths, arcs, tunnel, void):
    """The drive sheds light, the tunnel pulses on phrase changes, then silence until the descent."""
    # Opposite charge nodes leave their light behind in world space. Pick nodes
    # away from the spin axis, and stop before the first segment can detach.
    for k, (spin, radius, depth, count, stop) in enumerate(zip(
            spins, radii, depths, arcs, ('breaking', 'hall_torn', 'hall_torn', 'rings_taken', 'rings_taken'))):
        charge = s.story(f'Ion trails on ring {k + 1}', spin, 'fifth_ring_armed', True, 0.0, unless=stop)
        node = count // 4 if RING_SPIN[k][0] == 'x' else 0
        angle = math.tau * (node + 0.5) / count
        for side in (-1, 1):
            pos = (side * radius * math.cos(angle), side * radius * math.sin(angle), -depth - 0.12)
            particles(s, charge, 'Charge wake', pos, Shape='Sphere', ShapeRadius=0.19,
                      Lifetime=[0.38, 0.86], Speed=[0.12, 0.85], Size=[0.07, 0.20], EndSize=0.08,
                      StartColor=[0.83, 0.98, 1.0], StartColor2=[0.35, 0.85, 1.0], EndColor=[0.25, 0.32, 0.95],
                      Gravity=0.0, NoiseStrength=0.65, Intensity=3.6, Blend='Additive', EmissionRate=45, MaxParticles=40)

    # Each kick sends a hollow wave down the tunnel. Radius follows the lip
    # as it closes in. The open centre keeps the close shots clear.
    # Close each gate at the next cue so seeking cannot trigger all earlier bursts.
    cues = [shot[0] for shot in TUNNEL_SHOTS] + ['multiverse']
    for i, (flag, until) in enumerate(zip(cues, cues[1:])):
        wave = s.story(f'Pressure wave, {flag}', tunnel, flag, True, 0.0, unless=until)
        speed = TUNNEL_SPEED * RUSH[i] / 100
        count = 96 + 12 * i
        particles(s, wave, 'Light stripped from the wall', (0, 0, 14), (-90, 0, 0),
                  Looping=False, Duration=0.1, EmissionRate=0, BurstCount=count, MaxParticles=count,
                  Shape='Cone', EmitFromShell=True, ShapeRadius=0.65 * TUNNEL_LIP * NARROW[i], ConeAngle=4,
                  Speed=[speed * 0.72, speed * 1.2], Lifetime=[36 / speed, 70 / speed],
                  Size=[0.06, 0.18], EndSize=0.2, Gravity=0.0, Drag=0.0, FadeIn=0.09,
                  StartColor=[0.55, 0.9, 1.0], StartColor2=[0.86, 0.64, 1.0], EndColor=[0.4, 0.26, 0.93],
                  Blend='Additive', Intensity=4.2, Alignment='Stretched', StretchFactor=0.045)

    # The band stays at BAND while the universe rises. Two depths of dust
    # move upward past them, leaving the quiet flight after ejection empty.
    descent = s.story('Dust above the boundary', void, 'floor_rises', True, 0.0, BAND, unless='tv_off')
    for radius, speed, rate, colour in (
            (22, 54, 140, [0.42, 0.78, 1.0]), (7, 36, 48, [1.0, 0.64, 0.32])):
        particles(s, descent, 'Boundary sparks', (0, -18, 0), Shape='Cone', ShapeRadius=radius,
                  EmitFromShell=True, ConeAngle=7, Lifetime=[1.1, 1.8], Speed=[speed * 0.75, speed * 1.25],
                  Size=[0.035, 0.13], EndSize=0.25, StartColor=colour, StartColor2=[0.9, 0.94, 1.0],
                  EndColor=colour, Gravity=0.0, Drag=0.0, NoiseStrength=3.0, FadeIn=0.18,
                  Blend='Additive', Intensity=3.2, Alignment='Stretched', StretchFactor=0.018,
                  EmissionRate=rate, MaxParticles=2 * rate)
