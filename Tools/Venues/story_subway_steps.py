"""Mum hurries downstairs with the last train, puts her bag down and joins the clapping."""
from math import cos, radians, sin

from story_afterlife_people import actor, arm, clip, ftrack, leg, to_figure, track
from venuegen import bind_visibility, visibility_track

# Tread centres, followed by the curve around the kids' scooter. A mark is
# a footfall (x, y, z, facing). Repeat the last one to bring both feet level.
STEPS = [(4.6 + (i - .5) * .31, i * .18, -1.32, -90) for i in range(7, -1, -1)]
STEPS += [(4.17, 0, -1.13, -35), (4.10, 0, -.76, 2), (4.19, 0, -.34, 10),
          (4.22, 0, .12, 1), (4.23, 0, .62, 0), (4.23, 0, 1.11, -5),
          (4.17, 0, 1.55, -22), (3.96, 0, 1.86, -62), (3.96, 0, 1.86, -73)]
FIRST, LAST = STEPS[0], STEPS[-1]
PICKUP = 15
SET_DOWN = PICKUP + (len(STEPS) - 1) * 9
END = SET_DOWN + 20


def sole(mark, side):
    x, y, z, yaw = mark
    return x + side*.10*cos(radians(yaw)), y, z - side*.10*sin(radians(yaw))


def descent():
    """Plant the supporting foot in world space, even during the turn. Do
    the inverse transform only after finding the hips and facing at each key."""
    feet = [sole(FIRST, -1), sole(FIRST, 1)]
    roots, turns, arms = [], [], []
    planted = [[], []]
    lean = [(0, 0), (9, 17), (PICKUP, 5)]
    for step in range(1, len(STEPS)):
        side = step % 2
        new = sole(STEPS[step], 2*side-1)
        old = feet[side]
        support = feet[1-side]
        start = PICKUP + (step - 1) * 9
        # Swing the foot past the stair nosing before lowering the heel.
        for delta, advance, lift in ((0, 0, 0), (3, .30, .09), (6, .84, .06), (9, 1, 0)):
            if delta == 0 and step > 1:
                continue
            t = delta / 9
            frame = start + delta
            yaw = STEPS[step - 1][3] * (1-t) + STEPS[step][3] * t
            feet[side] = tuple(a + (b-a) * advance for a, b in zip(old, new))
            if lift:
                # Clear both treads, even when stepping down two risers.
                x, _, z = feet[side]
                feet[side] = x, (old[1] if delta == 3 else support[1]) + lift, z
            pos = tuple((a + b + (c-a)*t)/2 for a, b, c in zip(old, support, new))
            roots.append((frame, pos))
            turns.append((frame, (0, yaw, 0)))
            for foot, keys in zip(feet, planted):
                keys.append((frame, to_figure(pos, yaw, foot)))
        arms.append((start+9, (-.22, .81, .29 if side else -.09)))
    lean += [(SET_DOWN, 4), (SET_DOWN+9, 19), (END, 1)]
    # The first and last frames are the two standing poses in the level.
    # The rigged double is needed only for the stair treads and the handoff.
    def bind(slot, prop, keys, mode='Linear'):
        return dict(track(prop, keys, mode), Binding=slot)

    return [
        visibility_track([(0, True), (1, False)], 'Watch'),
        visibility_track([(0, False), (1, True), (END, False)], 'Body'),
        visibility_track([(0, False), (END, True)], 'Clap'),
        bind('Carrier', 'Position', roots),
        bind('Carrier', 'Rotation', turns),
        bind('Bag', 'Position', [(0, (.37, 0, .065)), (9, (.37, 0, .065)), (PICKUP, (.37, .344, .065)),
                                 (SET_DOWN, (.37, .344, .065)), (SET_DOWN+9, (.37, 0, .065))], 'SmoothStep'),
        ftrack('LeftLeg.Foot', planted[0]),
        ftrack('RightLeg.Foot', planted[1]),
        ftrack('Crouch', [(f, .25 if v > 10 else 0) for f, v in lean], 'SmoothStep'),
        ftrack('Bow', lean, 'SmoothStep'),
        ftrack('Nod', [(0, 16), (9, 30), (72, 15), (98, 1), (SET_DOWN, 8), (END, 1)], 'SmoothStep'),
        ftrack('HeadTurn', [(0, 31), (9, 20), (34, 0), (104, -29), (SET_DOWN, 0)], 'SmoothStep'),
        ftrack('RightArm.Hand', [(0, (-.14, 1.24, .24)), (9, (.37, .48, .065)), (PICKUP, (.37, .824, .065)),
                                 (SET_DOWN, (.37, .824, .065)), (SET_DOWN+9, (.37, .48, .065)),
                                 (END, (.13, 1.23, .48))], 'SmoothStep'),
        ftrack('LeftArm.Hand', [(0, (.16, 1.16, .23)), (9, (-.26, .74, .33)), *arms,
                                (SET_DOWN+9, (-.25, .77, .29)), (END, (-.13, 1.23, .48))], 'SmoothStep')]


def join(s, parent, person):
    group = s.story('Mum on the seventh step', parent, 'family_at_pitch', fade=.45, pos=FIRST[:3])
    cue = s.entity('Mum joins the children', group, [-v for v in FIRST[:3]])
    cue.add({'Type': 'VenueStory', 'Flag': 'second_train_gone', 'Mode': 'Play', 'WhenSet': True})
    watch = s.entity('Mum watching from the stairs', cue, FIRST[:3], (0, FIRST[3], 0))
    person(s, watch, 'Mum on the stairs', 'Mother_01', '04_A', 'Watch', (0, 0, 0), 0)
    clap = s.entity('Mum clapping by the bucket', cue, LAST[:3], (0, LAST[3], 0))
    person(s, clap, 'Mum clapping', 'Mother_01', '04_A', 'Clap', (0, 0, 0), 0)

    # Keep the tote attached to the carrier's pivot, independently of the
    # rig's visibility. Its loop and the palm have the same travel in the clip.
    carrier = s.entity('Down the stairs', cue, FIRST[:3], (0, FIRST[3], 0))
    body = actor(s, carrier, 'Stepping down', 'Mother_01', '04_A', (0, 0, 0),
                 LeftLeg=leg(foot=(-.1, 0, 0)), RightLeg=leg(foot=(.1, 0, 0)),
                 LeftArm=arm(hand=(.16, 1.16, .23), pole=(-1, -1, 0)),
                 RightArm=arm(hand=(-.14, 1.24, .24), pole=(1, -1, 0), grip=.75))
    bag = s.prop('Shopping bag', carrier, 'Assets/Venues/StorySubway/Models/NightBag.obj', (.37, 0, .065))
    slots = dict(Watch=watch, Body=body, Clap=clap, Bag=bag, Carrier=carrier)
    tracks = descent()
    for tr in tracks:
        if tr['Component'] == 'VenueVisibility':
            bind_visibility(slots[tr['Binding']], tr)
    cue.add({'Type': 'Sequence', 'Clip': clip('StorySubway', 'Downstairs', END, tracks),
             'PlayOnStart': False, 'Loop': False, 'Speed': 1.,
             'Bindings': [{'Slot': slot, 'Target': node.guid} for slot, node in slots.items()]})
