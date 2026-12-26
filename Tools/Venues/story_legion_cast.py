"""Close cast at the service and reception. Positions are local to each set."""
from story_afterlife_mesh import write_png
from story_afterlife_people import actor, arm, clip, ftrack, leg
from story_legion_mesh import VENUE


def mourning_look(body, variant):
    """Charcoal at the service, with face and hair swatches for the Town rigs."""
    skin, shade, hair = {
        '01_C': ('906850', '6c5148', '4e3b37'),
        '03_A': ('ffccae', 'cdb3a1', '614637'),
        '01_B': ('d1a275', 'b28b66', '9c4e3f'),
        '02_C': ('906850', '6c5148', '77523d'),
    }[variant]
    # UV bounds in the Town palette. The narrow bands along the bottom
    # distinguish eyes, shadow, collar, wool, lining and metal accessories.
    size = 512
    colours = [
        (0, 0, 1, .127, '171924'), (0, .128, 1, .144, '373947'),
        (0, 0, .037, .045, '07070a'), (0, .145, .037, .257, shade),
        (0, .178, .037, .201, skin), (.038, .18, .072, .21, hair),
        (.478, 0, .50, .022, 'f5f5f5'), (.276, .111, .29, .127, hair),
        (.335, .097, .364, .113, hair), (.334, .115, .349, .125, 'a4adbb'),
        (.364, .109, .380, .126, hair), (.46, .66, .51, .71, hair),
    ]
    pixels = bytearray(bytes.fromhex('292a38') * size * size)
    for u0, v0, u1, v1, tone in colours:
        lo, hi = round(size*u0), round(size*u1)
        row = bytes.fromhex(tone) * (hi-lo)
        for y in range(size-round(size*v1), size-round(size*v0)):
            pixels[(y*size+lo)*3:(y*size+hi)*3] = row
    name = 'Mourning_' + variant + '.png'
    write_png(VENUE / 'Textures' / name, size, size, pixels)
    return 'Assets/Models/People/BodyType1_'+body+'.fbx', 'Assets/Venues/StoryLegion/Textures/'+name


def motion(name, frames, **channels):
    return clip('StoryLegion', name, frames, [ftrack(key.replace('_', '.'), keys, 'SmoothStep')
                                             for key, keys in channels.items()])


def aisle_seat(s, nave, side, row, z):
    body, variant = [('ShopKeeper_01', '03_A'), ('Mother_01', '01_B'), ('Rigged', '02_C'),
                     ('Son_01', '01_C')][(row + side) % 4]
    listen = motion('Listen', 229, Nod=[(0, 12), (61, 4), (129, 17), (194, 21), (229, 12)],
                    Lean=[(0, 4), (110, 9), (192, 6), (229, 4)])
    actor(s, nave, 'Beside the aisle', body, variant, (side*2.02, 0, z-.11), -side*9,
          'Seated', SeatHeight=.56, look=mourning_look(body, variant), motion=listen,
          speed=.75+row*.16+side*.07, HeadTurn=-side*8, LeftArm=arm(22, 11, 58), RightArm=arm(25, 12, 67))


def pay_respects(s, parent, body, variant, i):
    # The daughter and the friend lift their heads across the grave.
    # Keep the umbrella grips fixed through the bow.
    gaze = motion('Graveside', 208, Nod=[(0, 17), (71, 22), (119, 3), (163, 5), (208, 17)],
                  Bow=[(0, 3), (68, 7), (136, 1), (208, 3)], HeadTilt=[(0, -3), (139, 4), (208, -3)])
    hand = (.233, 1.26, .284)
    actor(s, parent, 'At the grave', body, variant, (0, 0, 0), look=mourning_look(body, variant),
          motion=gaze, speed=(1, .66, .96, .79)[i],
          RightArm=arm(hand=hand, fingers=(0, .12, 1), palm=(-1, 0, 0), grip=.88),
          LeftArm=arm(6+i*3, 9, 16), LeftLeg=leg(2, 12))
    return hand


def dance(s, parent):
    # The two partners have a common turn. Express the same two handholds
    # in opposite local frames and leave the hands planted through the steps.
    listen = motion('FirstTurn', 147, HeadTurn=[(0, 5), (48, -7), (123, 4), (147, 5)],
                    Nod=[(0, 20), (51, 6), (86, -8), (115, 3), (147, 20)],
                    HeadTilt=[(0, 3), (51, -9), (105, 9), (147, 3)],
                    Mouth=[(0, 0), (66, .04), (78, .54), (95, .11), (108, 0), (147, 0)],
                    Crouch=[(0, .032), (39, .01), (80, .056), (117, 0), (147, .032)])
    for side, role, body, variant in ((1, 'Her', 'Daughter_01', '01_C'), (-1, 'Him', 'ShopKeeper_01', '03_A')):
        actor(s, parent, role, body, variant, (0, 0, -.393*side), 0 if side > 0 else 180,
              motion=listen, speed=1 if side == 1 else .84,
              Bow=3, RightLeg=leg(8, 5), LeftLeg=leg(3, -4),
              LeftArm=arm(hand=(-.395, 1.199+.094*side, .376), palm=(1, 0, .2), fingers=(0, .2, 1), grip=.57),
              RightArm=arm(hand=(.395, 1.199-.094*side, .376), palm=(-1, 0, .2), fingers=(0, .2, 1), grip=.57))


def cousins(s, parent):
    sway = motion('Parquet', 72, Crouch=[(0, .062), (18, 0), (36, .099), (54, .012), (72, .062)],
                  HeadTurn=[(0, 18), (33, -21), (72, 18)], Side=[(0, -7), (36, 9), (72, -7)],
                  Nod=[(0, 8), (19, -9), (43, 12), (56, -7), (72, 8)])
    cheer = motion('Cheer', 72, Crouch=[(0, .032), (28, .117), (47, 0), (72, .032)],
                   RightArm_Raise=[(0, 108), (23, 57), (43, 158), (72, 108)],
                   Mouth=[(0, .13), (28, 0), (43, .74), (72, .13)],
                   Nod=[(0, 3), (28, 11), (43, -14), (72, 3)])
    cast = [
        ('Arms up', 'Son_01', '02_A', 1.2, .6, 200, (153, 13, 14), (117, 21, 11)),
        ('Twirl', 'SchoolGirl_01', '04_A', 2.1, -.6, 235, (147, 18, 27), (47, 27, 52)),
        ('Point', 'Mother_01', '03_B', .37, -2, 160, (46, 17, 76), (126, 11, 14)),
        ('Clap', 'SchoolBoy_01', '02_C', 2.4, 1.3, 215, (69, 14, 65), (74, 14, 68)),
        ('Jump', 'Rigged', '04_C', -1.75, 1.1, 158, (161, 22, 4), (172, 26, 12)),
        ('Sway', 'Mother_02', '01_B', 1.66, -1.9, 250, (103, 19, 62), (29, 15, 41)),
    ]
    for i, (name, body, variant, x, z, yaw, left, right) in enumerate(cast):
        actor(s, parent, 'Cousin '+name, body, variant, (x-.8, 0, z+1), yaw, motion=sway if i%2 else cheer,
              speed=.82+.089*i, LeftArm=arm(*left), RightArm=arm(*right), HeadTilt=6-i*2, RightLeg=leg(8))
