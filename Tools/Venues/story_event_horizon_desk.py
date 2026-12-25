"""Contact's ring drive desk (StoryEventHorizon): the singer's station for the fourth song.

Contact has nothing to sing after its opening lines (the NASA recording, which the singer
speaks into the desk's microphone), so for that song the singer stands at a console at the front
of the stage and runs the ring drive: a master dial that reads to 13, five ring levers, meters. (Spinal Tap's amps
go to 11, Guitar Hero III's to 12; ours go one louder again.)
The desk is there only in Contact (the story flag at_the_desk, cued at the song's start), and the
singer's spot there is a station (VenueSpot Flag + Station): they never leave it, hold no mic,
and their hands go to the desk's holds (VenueHold).

What happens at it, on the song's clock (CONTROLS, HANDS):
  the opening     both hands on the rail; at "eleven o'clock" the right hand nudges the dial 3 -> 4
  arm_fifth       the left hand throws the fifth ring's lever as the drums come in
  drive_up        through the song's break the dial goes up, 4 -> 7 and 7 -> 9
  to_thirteen     two and a half seconds before the Hall jolts: 9 -> 10, a beat, and past the
                  end of the scale, catching on 11 and 12, to 13. The lamp by the 13 lights,
                  the array runs away, and
                  the hole starts taking the Hall (the set's tremor, the next moment)
  desk_goes       the desk is torn off the dais out of their hands, early in the horizon

The opening's shots (SHOTS) are the venue's establishing shots, cut against the singer at the
desk speaking the lines. Helper of make_story_event_horizon.py.
"""
import math
import os

from venuegen import look_rotation
import story_event_horizon_mesh as em
from story_event_horizon_mesh import Mesh, add, mul, unit
import story_event_horizon_props as pr
import story_event_horizon_beyond as by
import story_event_horizon_textures as tx

FLAG = 'at_the_desk'                      # the song's own, cued at its start
TOP = pr.STAGE_H
SINGER = (0.0, TOP, 2.62)                 # where the singer stands at it, facing the house (-z)
NEAR_Z, FAR_Z = 2.40, 1.95                # the work surface: its edge at the singer's belt, and its far edge
NEAR_Y, FAR_Y = 1.00, 1.10                # ...and how high each is over the stage: it slopes up away from them
HALF_W = 1.1
SLOPE = math.degrees(math.atan2(FAR_Y - NEAR_Y, NEAR_Z - FAR_Z))
NORMAL = unit((0.0, NEAR_Z - FAR_Z, FAR_Y - NEAR_Y))
DIAL = (-0.42, 2.17)                      # the master dial (x, z): under the singer's right hand
DIAL_SIZE = 0.34
LEVERS = tuple((0.36 + 0.15 * i, 2.15) for i in range(5))   # the five ring levers, under their left: the fifth nearest the middle
LEVER_BACK, LEVER_ON = 24.0, -24.0        # degrees a lever leans toward the singer (off) and away (thrown)
BRIDGE = 0.15                             # how tall the meter bridge along the far edge stands
RAIL = (NEAR_Z + 0.035, NEAR_Y + 0.012)   # the brass rail along the near edge (z, height over the stage)
MIC = (0.0, TOP + 1.5, 2.2)               # the head of the desk's microphone

# The dial: 0 at half past seven, 13 at half past four, clockwise as the singer reads it.
DIAL_FROM, DIAL_SWEEP, DIAL_TOP = -135.0, 270.0, 13
# The song's seconds (Contact's sections: the set's cues are bound to them).
T_ELEVEN_OCLOCK = 43.7
T_ARM = 87.3
T_ARMED = by.T_ARMED
T_DRIVE_UP = 135.2
T_DRIVE_MORE = 150.7
T_REACH = 162.9
T_TO_THIRTEEN = 163.55
T_TREMOR = by.FLAG_AT['tremor']
# What the dial reads, and when (seconds, value): straight from each to the next.
DIAL_KEYS = ((0.0, 3.0), (T_ELEVEN_OCLOCK + 1.5, 3.0), (T_ELEVEN_OCLOCK + 2.1, 4.0), (T_DRIVE_UP + 1.0, 4.0), (T_DRIVE_UP + 3.0, 7.0),
             (T_DRIVE_MORE + 1.0, 7.0), (T_DRIVE_MORE + 2.6, 9.0), (T_TO_THIRTEEN + 0.65, 9.0), (T_TO_THIRTEEN + 1.15, 10.0),
             (T_TO_THIRTEEN + 1.9, 10.0), (T_TO_THIRTEEN + 2.08, 11.0), (T_TO_THIRTEEN + 2.16, 11.0), (T_TO_THIRTEEN + 2.3, 12.0),
             (T_TO_THIRTEEN + 2.36, 12.0), (T_TO_THIRTEEN + 2.45, 13.0))
# The right hand on the dial: (flag it goes on at, the flag it comes off at, the song's seconds of each).
DIAL_HANDS = (('eleven_oclock', 'diameters', T_ELEVEN_OCLOCK, 47.8), ('drive_up', 'drive_set', T_DRIVE_UP, T_DRIVE_UP + 4.2),
              ('drive_more', 'drive_held', T_DRIVE_MORE, T_DRIVE_MORE + 3.6), ('reach_dial', 'braced', T_REACH, T_TREMOR + 1.4))
DESK_GOES = 4.45                          # seconds after the horizon flag that the desk is torn off (the set's desk_goes is just before)

# Which way a yaw turns as the singer reads the dial from over it: +1 if a positive yaw about the
# dial's own up is clockwise to them.
CLOCKWISE = 1.0


def top(x, z, up=0.0):
    """A point on the work surface (venue space), up metres off it along its normal."""
    y = TOP + NEAR_Y + (NEAR_Z - z) / (NEAR_Z - FAR_Z) * (FAR_Y - NEAR_Y)
    return add((x, y, z), mul(NORMAL, up))


def clock(value):
    """Degrees clockwise from twelve (the singer's twelve: away from them) the dial points at for a reading."""
    return DIAL_FROM + DIAL_SWEEP * value / DIAL_TOP


def reading(seconds):
    for (t0, v0), (t1, v1) in zip(DIAL_KEYS, DIAL_KEYS[1:]):
        if seconds <= t1:
            return v0 if seconds <= t0 else v0 + (v1 - v0) * (seconds - t0) / (t1 - t0)
    return DIAL_KEYS[-1][1]


# ---- meshes --------------------------------------------------------------------------------
def desk():
    m = Mesh('DriveDesk', 'The ring drive desk: a walnut and brass console with a sloped panel, a meter bridge and a microphone. Venue space; the operator stands behind it facing -z.')
    mid_z = (NEAR_Z + FAR_Z) / 2 - 0.02
    # The carcass and its plinth, the cheeks at either end.
    m.box((0, TOP + 0.5, mid_z), (2 * HALF_W - 0.04, 0.92, 0.42), 'walnut')
    m.box((0, TOP + 0.04, mid_z), (2 * HALF_W + 0.1, 0.08, 0.52), 'brass_dark')
    for side in (-1, 1):
        x = side * (HALF_W + 0.03)
        m.box((x, TOP + 0.62, mid_z + 0.01), (0.06, 1.24, 0.6), 'walnut')
        m.box((x, TOP + 1.25, mid_z + 0.01), (0.09, 0.03, 0.63), 'brass')
    # The work surface, sloped: a dark enamel panel with a brass lip.
    a, b = top(-HALF_W, NEAR_Z), top(HALF_W, NEAR_Z)
    c, d = top(HALF_W, FAR_Z), top(-HALF_W, FAR_Z)
    m.face([a, b, c, d], 'navy', NORMAL)
    drop = (0, -0.08, 0)
    m.face([a, b, add(b, drop), add(a, drop)], 'brass_dark', (0, 0, 1))
    m.tube((-HALF_W, TOP + RAIL[1], RAIL[0]), (HALF_W, TOP + RAIL[1], RAIL[0]), 0.022, 0.022, 'brass', 8)
    for x in (-0.8, 0.0, 0.8):
        m.tube((x, TOP + RAIL[1], RAIL[0]), (x, TOP + NEAR_Y - 0.03, NEAR_Z - 0.01), 0.012, 0.012, 'brass_dark', 6, caps=False)
    # The meter bridge along the far edge, its meters facing the operator.
    # (Low: from the house the operator is seen over it from the chest up.)
    bridge_y, bridge_z = TOP + FAR_Y + BRIDGE / 2 - 0.02, FAR_Z - 0.05
    m.box((0, bridge_y, bridge_z), (2 * HALF_W, BRIDGE, 0.1), 'hull')
    m.box((0, bridge_y + BRIDGE / 2 + 0.01, bridge_z), (2 * HALF_W + 0.02, 0.025, 0.13), 'brass')
    for i in range(7):
        x = -0.9 + i * 0.3
        face = (x, bridge_y + 0.005, FAR_Z + 0.002)
        m.annulus(face, (0, 0, 1), 0.0, 0.052, 'ivory', 12, both=False)
        m.torus(add(face, (0, 0, 0.004)), (0, 0, 1), 0.056, 0.007, 0.006, 'brass', 12)
        lean = math.radians(-50 + 17 * ((i * 5) % 7))
        m.tube(add(face, (0, -0.032, 0.004)), add(face, (0.045 * math.sin(lean), -0.032 + 0.062 * math.cos(lean), 0.004)), 0.004, 0.002, 'black', 4)
    # The house's side: the Hall's five rings in brass, and a kick rail.
    front_z = mid_z - 0.21
    for k in range(5):
        m.torus((0, TOP + 0.55, front_z - 0.012), (0, 0, -1), 0.36 - 0.068 * k, 0.012, 0.012, 'brass' if k % 2 == 0 else 'brass_pale', 28)
    m.box((0, TOP + 0.97, front_z - 0.01), (2 * HALF_W - 0.2, 0.03, 0.02), 'brass')
    m.box((0, TOP + 0.14, front_z - 0.01), (2 * HALF_W - 0.2, 0.03, 0.02), 'brass')
    for side in (-1, 1):
        for row in range(3):
            m.box((side * 0.78, TOP + 0.38 + 0.17 * row, front_z - 0.008), (0.34, 0.09, 0.016), 'steel_dark')
    # The panel's small controls: rows of knobs and switches down the middle, two faders at the far right.
    for row, z in enumerate((2.06, 2.16, 2.26)):
        for col in range(5):
            x = -0.13 + 0.085 * col
            if (row + col) % 3 == 2:
                m.box(top(x, z, 0.012), (0.03, 0.024, 0.016), 'steel')
                m.tube(top(x, z, 0.02), top(x, z - 0.012, 0.05), 0.005, 0.004, 'hull_light', 5)
            else:
                m.tube(top(x, z), top(x, z, 0.03), 0.019, 0.016, 'ivory' if (row + col) % 2 else 'brass', 8)
    for x in (-0.95, -0.82):
        m.box(top(x, 2.17, 0.004), (0.02, 0.008, 0.3), 'black')
        m.box(top(x, 2.11 + 0.1 * (x > -0.9), 0.02), (0.05, 0.03, 0.035), 'ivory')
    # The dial's bezel and the levers' slots (the dial's face, its knob and the levers are their own meshes).
    m.torus(top(DIAL[0], DIAL[1], 0.008), NORMAL, DIAL_SIZE / 2 + 0.012, 0.012, 0.01, 'brass', 28)
    for x, z in LEVERS:
        m.box(top(x, z, 0.006), (0.05, 0.012, 0.2), 'black')
        m.box(top(x, z - 0.13, 0.008), (0.07, 0.01, 0.03), 'brass_pale')
    # The microphone: a gooseneck from the middle of the bridge up toward the operator's mouth.
    neck = [(0.0, bridge_y + BRIDGE / 2 + 0.02, bridge_z), (0.0, TOP + 1.42, bridge_z + 0.05), (0.0, MIC[1] + 0.02, MIC[2] - 0.12), (0.0, MIC[1], MIC[2] - 0.045)]
    for p, q in zip(neck, neck[1:]):
        m.tube(p, q, 0.009, 0.009, 'steel_dark', 6, caps=False)
    m.tube((0.0, MIC[1], MIC[2] - 0.05), MIC, 0.022, 0.026, 'black', 8)
    m.tube((0.0, MIC[1], MIC[2] - 0.055), (0.0, MIC[1], MIC[2] - 0.045), 0.028, 0.028, 'brass', 8)
    return m


def dial_face():
    """The dial's face, flat on the panel: the texture's top is away from the operator, its right their right."""
    m = Mesh('DriveDial', 'The ring drive dial\'s face, 0 to 13 (texture DriveDial).')
    half = DIAL_SIZE / 2
    along = half * math.cos(math.radians(SLOPE))
    corner = lambda u, v: top(DIAL[0] + (0.5 - u) * 2 * half, DIAL[1] + (0.5 - v) * 2 * along, 0.004)
    m.face([corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 1)], None, NORMAL, uvs=[(0, 0), (1, 0), (1, 1), (0, 1)])
    return m


def knob():
    m = Mesh('DriveKnob', 'The dial\'s knob. Local: its foot at the origin, +y up out of the panel, the pointer toward -z.')
    m.tube((0, 0, 0), (0, 0.012, 0), 0.085, 0.085, 'brass', 20)
    m.tube((0, 0.012, 0), (0, 0.06, 0), 0.066, 0.056, 'black', 20)
    # A chicken-head: a bar across it, long toward the pointer, with a white line down it.
    m.box((0, 0.068, -0.012), (0.034, 0.03, 0.15), 'black')
    m.box((0, 0.0845, -0.04), (0.008, 0.004, 0.09), 'white')
    return m


def lever():
    m = Mesh('DriveLever', 'A ring lever. Local: its pivot at the origin (on the panel), the arm up +y, thrown by a turn about x.')
    m.tube((0, 0, 0), (0, 0.15, 0), 0.011, 0.009, 'hull_light', 6)
    m.sphere((0, 0.172, 0), 0.03, 'wine', 8, 6)
    return m


def lamps():
    """The lamps over the levers, one to a ring, on the bridge's top (the first four are lit when
    Contact starts; the fifth with its ring); and the red ones that light when the dial passes ten."""
    bridge_top = TOP + FAR_Y + BRIDGE - 0.02 + 0.045
    made = []
    for name, which in (('DeskLamps', range(4)), ('DeskLamp5', (4,))):
        m = Mesh(name, 'Ring lamps on the drive desk.')
        for i in which:
            m.sphere((LEVERS[4 - i][0], bridge_top, FAR_Z - 0.05), 0.028, 'amber', 8, 5)
        made.append(m)
    m = Mesh('ElevenLamps', 'The drive desk\'s overload lamps: the jewel by the 13 and a row along the bridge.')
    jewel = math.radians(clock(DIAL_TOP))
    r = DIAL_SIZE / 2 + 0.045
    m.sphere(top(DIAL[0] - r * math.sin(jewel), DIAL[1] - r * math.cos(jewel) * math.cos(math.radians(SLOPE)), 0.012), 0.016, 'wine', 8, 5)
    for i in range(9):
        m.sphere((-0.96 + 0.1 * i, bridge_top, FAR_Z - 0.05), 0.02, 'wine', 6, 4)
    made.append(m)
    return made


def dial_png(path):
    """The dial's face: black enamel, ivory numerals 0 to 10, then a red 11 and 12 past the end of the scale
    and a bigger red 13 at the very end of it."""
    w = 512
    f = tx.font()
    c, r_num, r_tick = w / 2, 178.0, 226.0
    filters = [f'drawbox=x=0:y=0:w={w}:h={w}:color=0x101014:t=fill', f'drawbox=x=6:y=6:w={w - 12}:h={w - 12}:color=0x6a5326:t=3']
    for half in range(DIAL_TOP * 2 + 1):
        value = half / 2
        a = math.radians(clock(value))
        x, y = c + r_tick * math.sin(a), c - r_tick * math.cos(a)
        size = 10 if half % 2 == 0 else 5
        colour = '0xd8261c' if value > 10 else '0xe8dcc0'
        filters.append(f'drawbox=x={x - size / 2:.0f}:y={y - size / 2:.0f}:w={size}:h={size}:color={colour}:t=fill')
    for value in range(DIAL_TOP + 1):
        a = math.radians(clock(value))
        x, y = c + r_num * math.sin(a), c - r_num * math.cos(a)
        size, colour = (58, '0xff3a2c') if value == DIAL_TOP else (40, '0xd8261c') if value > 10 else (40, '0xe8dcc0')
        filters.append(f"drawtext=fontfile='{f}':text='{value}':fontsize={size}:x={x:.0f}-text_w/2:y={y:.0f}-text_h/2:fontcolor={colour}")
    filters.append(f"drawtext=fontfile='{f}':text='RING DRIVE':fontsize=26:x=(w-text_w)/2:y={c + 178:.0f}:fontcolor=0xb89a54")
    tx.render(path, w, w, filters, bg='0x101014', sheen=False)


def meshes():
    return [desk(), knob(), lever(), *lamps()]


def write_textured(models, textures):
    """The dial's face has a texture of its own (as the plaques do)."""
    dial_png(os.path.join(textures, 'DriveDial.png'))
    em.write_mtl(models, 'DriveDial', '../Textures/DriveDial.png')
    dial_face().write(models, 'DriveDial')


# ---- the opening's shots, and the desk's -----------------------------------------------------
HEAD = (SINGER[0], TOP + 1.66, SINGER[2] - 0.05)
DIAL_AT = top(DIAL[0], DIAL[1], 0.05)
# flag -> (name, eye, aim, lens, seconds, then eye, aim, lens, what else the tag carries).
SHOTS = {
    # Outside, from the hole's side: the rotunda and its two booms against the stars.
    'establish_station': ('The station, from outside', (78, 48, 104), (11, 21, 7), 36, 9.1, (28, 26, 78), (1, 19, 5), 42, '/lin/calm'),
    # Inside, from high at the back of the house: the gala floor, the stage, the rings and the hole in the window.
    'establish_hall': ('The Hall, from the back of the house', (-14, 12, -18), (1, 8, 5), 65, 9.7, (0, 4.5, -20), (0, 10, 11), 55, '/calm'),
    # The singer at the desk, from the house's left: "Hey Bob, I'm looking at what Jack was talking about".
    'control_desk': ('At the drive desk', (-1.7, TOP + 1.95, 0.1), (0.0, TOP + 1.3, 2.5), 36, 5.3, (-1.45, TOP + 1.95, 0.45), (0.0, TOP + 1.3, 2.5), 36, '/leadr'),
    # "...a bright object": clear the window mullions for the first unobstructed view of the disk.
    'bright_object': ('The bright object', (-5, 13, 25.8), (-18, 45, 125), 61, 5.15, (1, 16, 32), by.HOLE, 50, '/lin/calm'),
    # "...obviously rotating": up at the rings from the floor.
    'rotating': ('Up at the rings', (-9, 3, 0), (0, 14, 11), 57, 3.75, (-4, 2, -3), (0, 14, 11), 57, '/lin/calm'),
    # Close on the singer speaking: "...way out in the distance. Certainly rotating in a very rhythmic fashion".
    'desk_voice': ('The voice on the loop', (1.5, TOP + 1.68, 0.7), (0.0, TOP + 1.6, 2.55), 28, 5.5, (1.3, TOP + 1.7, 0.9), (0.0, TOP + 1.6, 2.55), 28, '/leadl'),
    # "...the flashes come around almost on time": the drummer, waiting, and the kit wired to the rings.
    'rhythmic': ('The kit, wired to the rings', (2.6, 2.9, 3.6), (0.0, 2.0, 7.7), 44, 4.7, (2.0, 2.8, 4.4), (0.0, 2.0, 7.7), 44, ''),
    # "...up at about eleven o'clock": over the singer's shoulder, down on the dial that reads to 13.
    'eleven_oclock': ('The dial that goes to thirteen', (-1.0, TOP + 1.9, 3.3), DIAL_AT, 34, 4.0, (-0.92, TOP + 1.82, 3.2), DIAL_AT, 34, ''),
    # "...ten or twelve Earth diameters": outside again, from behind the Hall, the hole past it.
    'diameters': ('The Hall against the hole', (-77, 9, -61), (-17, 25, 10), 44, 6.6, (-114, 1, -84), (-27, 28, 10), 41, '/lin/calm'),
    # "...but there's something out there": down the rings' own axis at the hole, pushing in.
    'something_out_there': ('Something out there', (0, 4.5, -20), by.HOLE, 49, 5.4, (0, 10.5, 0), by.HOLE, 49, '/calm'),
    # The fifth ring's lever, thrown as the drums come in: over the singer's other shoulder.
    'arm_fifth': ('The fifth lever', (0.98, TOP + 1.82, 3.22), top(LEVERS[0][0], LEVERS[0][1], 0.12), 34, 2.1, (0.92, TOP + 1.76, 3.14), top(LEVERS[0][0], LEVERS[0][1], 0.12), 31, '/calm/leadl'),
    # The break: the drive goes up.
    'drive_up': ('The drive goes up', (1.2, TOP + 2.2, 0.55), (-0.3, TOP + 1.2, 2.35), 34, 4.2, (1.0, TOP + 2.15, 0.75), (-0.3, TOP + 1.2, 2.35), 32, '/leadl'),
    # Up to thirteen: over the shoulder, tight on the dial and the hand on it (the highway is up by
    # then, for the drums' return: the dial is held clear of it, to its right).
    'to_thirteen': ('Up to thirteen', (-0.95, TOP + 1.76, 3.12), DIAL_AT, 30, 2.7, (-0.9, TOP + 1.7, 3.05), DIAL_AT, 27, '/calm/leadr'),
}


def opening_layout(s, cams, marks):
    # Leave a processional aisle beneath the crane, continuing the line of the console
    # and the drum riser. The galleries and the two banks of guests frame the stage.
    s.keep_out('Centre aisle', marks, (0, 1, -14), 2.8, 21)

    # A grazing light separates the unlit side of the dome from the sky on the reverse.
    rim = s.story('Cold edge on the rotunda', cams, 'diameters', unless='something_out_there', fade=0.0)
    at = (-45, 37, -9)
    by.dark_light(s, 'Starlight on the gallery', rim, at, 'Spot', (0.32, 0.53, 1.0),
                  2200, 65, rot=look_rotation(at, (-17, 18, -16)), inner=18, outer=40)

    # Round the near boom, then pick up the same sweep inside the rotunda. The crane
    # drops toward the audience on the common axis of the drive rings and the disk.
    for flag, eye, aim, lens in (
            ('establish_station', (53, 36, 94), (6, 20, 6), 38),
            ('establish_hall', (-7, 6, -21), (1, 9, 7), 60)):
        s.camera_spot(SHOTS[flag][0] + ', midway', cams, eye, aim, 'Custom', lens, f'story/{flag}/w1')


def build(s, wreck, stays, cams, glow, model):
    """The desk, its controls and what the singer does at them, under the Hall's stage dressing
    (stays), and the shots (cams: the Hall's camera group). glow / model: the generator's."""
    shown = s.story('The ring drive desk (Contact)', stays, FLAG, True, 0.0)
    # Torn off the dais out of the singer's hands as the horizon comes (the tiles under it go soon after).
    rig = wreck.tear(shown, 'Drive desk, torn off the dais', (0.0, TOP + 0.7, 2.15), ('horizon', DESK_GOES), seconds=(1.6, 2.4), rattle=1.1, shake=0.07,
                     spin=420.0, stretch=3.0, size=1.4)
    model(s, 'Ring drive desk', rig, 'DriveDesk.obj')
    model(s, 'Drive dial face', rig, 'DriveDial.obj')
    glow(s, 'Ring lamps, in line', rig, 'DeskLamps.obj', (1.0, 0.62, 0.22), 3.0)
    glow(s, 'Fifth ring lamp', s.story('The fifth ring\'s lamp', rig, 'fifth_ring_armed', True, 0.0, top(LEVERS[0][0], FAR_Z)), 'DeskLamp5.obj', (0.35, 0.85, 1.0), 4.0)
    # Past ten: the jewel by the 13 and the overload row, as the Hall jolts.
    hot = s.story('Overload lamps', rig, 'tremor', True, 0.0, top(DIAL[0], DIAL[1]))
    glow(s, 'Overload lamps', hot, 'ElevenLamps.obj', (1.0, 0.1, 0.05), 6.0)
    by.dark_light(s, 'Overload glow', hot, top(DIAL[0], DIAL[1], 0.35), 'Point', (1.0, 0.12, 0.06), 9.0, 2.2)
    # A work light on the panel (it shows nothing of itself in the haze).
    by.dark_light(s, 'Desk work light', rig, top(-0.1, 2.12, 0.32), 'Point', (1.0, 0.82, 0.6), 1.3, 1.6)

    # The hands' resting places first: a hold listed later takes a hand from one listed before.
    hands = s.story('Hands on the desk', rig, FLAG, True, 0.0, unless='desk_goes')
    for side, x in (('Left', 0.4), ('Right', -0.4)):
        s.hold(f'{side} hand on the rail', hands, (x, TOP + RAIL[1] + 0.024, RAIL[0]), side, rot=(0, 180, 0), grip=0.6)

    # The controls, on the song's clock from its first frame (so a seek leaves them where they should be).
    controls = by.moved(s, rig, 'Desk controls, on the song\'s clock', FLAG, 'Clock')
    last = T_TREMOR + 2.0
    tracks = []
    pivot = s.entity('Drive dial', controls, top(DIAL[0], DIAL[1], 0.006), (SLOPE, 0, 0))
    turned = lambda value: (0.0, CLOCKWISE * clock(value), 0.0)
    drive = s.entity('Drive knob', pivot, rot=turned(DIAL_KEYS[0][1]))
    drive.add({'Type': 'Model', 'ModelPath': by.LOCAL + 'DriveKnob.obj'})
    tracks.append(by.track(drive, 'Rotation', [(at, turned(value)) for at, value in DIAL_KEYS] + [(last, turned(DIAL_KEYS[-1][1]))]))
    # The right hand on the knob, each time it is turned: it goes on wound back and turns with it.
    for on, off, since, until in DIAL_HANDS:
        swing = clock(reading(until)) - clock(reading(since))
        back = -8.0 - 0.6 * swing
        held = s.story(f'Right hand on the dial ({on})', pivot, on, True, 0.0, unless=off)
        aim = lambda at: (0.0, 180.0 + CLOCKWISE * (back + clock(reading(at)) - clock(reading(since))), 0.0)
        grip = s.hold(f'The dial, held ({on})', held, (0.0, 0.085, 0.0), 'Right', rot=aim(since), grip=0.7, watch=0.85)
        keys = sorted({since, until, *(at for at, _ in DIAL_KEYS if since < at < until)})
        tracks.append(by.track(grip, 'Rotation', [(0.0, aim(since))] + [(at, aim(at)) for at in keys] + [(last, aim(until))]))
    # The levers: four thrown already, the fifth by the left hand as the drums come in.
    for i, (x, z) in enumerate(LEVERS):
        stem = s.entity(f'Ring lever {5 - i}', s.entity(f'Ring lever {5 - i} pivot', controls, top(x, z, 0.004), (SLOPE, 0, 0)),
                        rot=(LEVER_BACK if i == 0 else LEVER_ON, 0, 0))
        stem.add({'Type': 'Model', 'ModelPath': by.LOCAL + 'DriveLever.obj'})
        if i == 0:
            tracks.append(by.track(stem, 'Rotation', [(0.0, (LEVER_BACK, 0, 0)), (T_ARMED - 0.4, (LEVER_BACK, 0, 0)), (T_ARMED, (LEVER_ON, 0, 0)), (last, (LEVER_ON, 0, 0))]))
            held = s.story('Left hand on the fifth lever', stem, 'arm_fifth', True, 0.0, unless='fifth_thrown')
            s.hold('The fifth lever, held', held, (0.0, 0.2, 0.0), 'Left', rot=(0, 180, 0), grip=0.85, watch=0.6)
    by.sequence(controls, 'The desk\'s controls', last, tracks)

    # The shots.
    for flag, (name, eye, aim, lens, seconds, eye2, aim2, lens2, more) in SHOTS.items():
        s.camera_spot(name, cams, eye, aim, 'Custom', lens, f'story/{flag}/{seconds:g}{more}')
        s.camera_spot(name + ', after it', cams, eye2, aim2, 'Custom', lens2, f'story/{flag}/end')
    # Warm key from the disk for the opening approach.
    lit = s.story('Light on the outside (establish_station)', shown, 'establish_station', True, 0.0, unless='establish_hall')
    at = add(by.HALL_AT, mul(unit((0.35, 0.3, 1.0)), 112.0))
    by.dark_light(s, 'Outside light (establish_station)', lit, at, 'Spot', (1.0, 0.78, 0.56), 26000.0, 190.0, rot=look_rotation(at, (0.0, 10.0, 6.0)), inner=17, outer=28)
    return rig
