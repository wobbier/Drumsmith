"""Skinned regulars of the food court and the crew who close the stalls for the last time."""
import math
from story_afterlife_people import actor, arm, clip, ftrack

VENUE = 'StoryFoodCourt'
KID = ('SchoolGirl_01', '04_A')
GUARD = ('ShopKeeper_01', '04_B')


def clips():
    # Skaters and staff share the song clock. All the poses loop back through the first key.
    def loop(name, frames, **tracks):
        clip(VENUE, name, frames, [
            ftrack(key.replace('_', '.'), [(round(i*frames/(len(values)-1)), value) for i, value in enumerate(values)],
                   'SmoothStep') for key, values in tracks.items()])

    loop('Idle', 128, HeadTurn=[0, 19, 12, -7, 0], RightArm_Elbow=[9, 40, 21, 9])
    loop('Guard', 83, HeadTurn=[0, 12, -7, 0], RightArm_Elbow=[37, 62, 58, 37])
    loop('Bounce', 60, Side=[-6, 0, 5, 0, -6], Turn=[-6, 4, 8, 2, -6], Crouch=[.085, 0, .09, .01, .085],
         LeftArm_Raise=[16, 47, 24, 35, 16], RightArm_Elbow=[64, 98, 51, 72, 64], Mouth=[.1, .42, .1])
    loop('Clap', 30, **{
        side+'Arm_Hand': [(sign*x, y, z) for x, y, z in ((.032, 1.31, .49), (.18, 1.34, .53), (.29, 1.29, .51),
                                                       (.21, 1.26, .5), (.032, 1.31, .49))]
        for side, sign in (('Left', -1), ('Right', 1))}, Mouth=[.2, .12, .46, .2])
    loop('ArmsUp', 60, LeftArm_Raise=[142, 165, 138, 170, 142], RightArm_Raise=[155, 137, 170, 140, 155],
         LeftArm_Elbow=[22, 4, 22], Side=[-4, 3, -4], Mouth=[.29, .69, .44, .68, .29])
    loop('Point', 60, RightArm_Raise=[59, 129, 98, 147, 59], RightArm_Elbow=[85, 7, 36, 5, 85],
         LeftArm_Elbow=[21, 64, 21], Nod=[0, -11, 0], Mouth=[0, .51, 0])


def person(s, parent, name, costume, action, pos, yaw, phase=0, height=1):
    pose = {'LeftArm': arm(11, 14, 28), 'RightArm': arm(24, 19, 36)}
    if action == 'Clap':
        for side, sign in (('Left', -1), ('Right', 1)):
            pose[side+'Arm'] = arm(hand=(sign*.032, 1.31, .49), palm=(-sign, 0, 0), fingers=(0, .55, 1),
                                   pole=(sign*.56, -1, 0), grip=.04)
    elif action == 'ArmsUp':
        pose.update(LeftArm=arm(158, 22, 11), RightArm=arm(155, 21, 10, grip=.68))
    elif action == 'Point':
        pose.update(RightArm=arm(70, 17, 10, grip=.85))
    elif action == 'Guard':
        pose.update(LeftArm=arm(2, 19, 8), RightArm=arm(14, 18, 33))
    moving = action not in ('Idle', 'Guard')
    figure = actor(s, parent, name, *costume, pos, yaw, Height=height, speed=0 if moving else 1,
                   motion=f'Assets/Venues/{VENUE}/Motion/{action}.sequence', **pose)
    if moving:
        figure.add({'Type': 'VenueBeat', 'SyncSequence': True, 'Every': 1 if action == 'Clap' else 2,
                    'Offset': [0, .13 if action == 'ArmsUp' else 0, 0], 'Nod': 0 if costume == GUARD else 8,
                    'Phase': phase, 'Calm': .4})
    return figure


def regulars(s, parent):
    # Inside the octagon, around the dry bowl. Keep the east sight line to the head open.
    looks = [('Mother_01', '04_B'), ('SchoolBoy_01', '03_A'), ('Rigged', '01_A'), ('Son_01', '02_C'),
             ('SchoolGirl_01', '01_B'), ('Mother_02', '04_C'), ('Daughter_01', '03_A'), ('Son_01', '03_B'),
             ('Rigged', '02_B'), ('SchoolBoy_01', '01_A'), ('SchoolGirl_01', '02_C'), ('Daughter_01', '04_C')]
    for i, (x, z) in enumerate([(-2, -3.82), (-1, -3.09), (.18, -3.44), (1.34, -3.24), (2.08, -4.05),
                                (-2.44, -5.26), (-1.23, -4.67), (1.2, -4.84), (-1.83, -6.36),
                                (-.96, -7.26), (.46, -7.32), (1.55, -6.48)]):
        person(s, parent, f'Fountain regular {i+1}', looks[i], ('Clap', 'Bounce', 'Point', 'ArmsUp', 'Bounce')[i%5],
               (x, .094, z), -math.degrees(math.atan2(x, 2-z)), (.02, .12, .06, .5, .22)[i%5], .91+.04*(i%4))


def staff(s, parent, crew, radius, z0, lip):
    # Walk the three stone edges, instead of standing on a circle outside the coping.
    for i, (name, body, colour) in enumerate(crew):
        a = math.radians(148 + i * 16)
        edge = radius * math.cos(math.pi/8) / math.cos(a - round(a/(math.pi/4)) * (math.pi/4))
        x, z = edge*math.cos(a), z0 + edge*math.sin(a)
        role = ('Clap', 'Point', 'Clap', 'ArmsUp')[i%4]
        variant = ('02_A', '03_C', '01_B', '02_C', '04_A', '04_C', '03_A', '01_C')[i]
        figure = person(s, parent, name, (body, variant), role, (x, lip, z),
                        -math.degrees(math.atan2(x, 3-z)), .06*(i%4))
        # The staff's torsos stay upright in the clapping and pointing clips.
        s.box('Laminate badge', figure, (.096, 1.284, .142), (.092, .069, .009), (.95, .91, .82), shadows=False)
        s.box('Shop colour', figure, (.096, 1.304, .15), (.091, .023, .008), colour, shadows=False)
        s.box('Name', figure, (.096, 1.275, .15), (.062, .008, .008), (.07, .05, .05), shadows=False)
