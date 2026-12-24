"""Rolling Mill No. 3. Reusable ironwork in metres, with one material per model."""
import math
from pathlib import Path

from story_afterlife_mesh import Mesh, add, palette_png, write_mtl
from venuegen import venue_folder

MODELS = Path(venue_folder('StorySteelMill', 'Models'))
LOCAL = 'Assets/Venues/StorySteelMill/Models/'


def prop(s, parent, model, pos=(0, 0, 0), yaw=0, scale=(1, 1, 1)):
    return s.entity(model, parent, pos, (0, yaw, 0), scale).add(
        {'Type': 'Model', 'ModelPath': LOCAL + model + '.obj', 'Compact': True})


def ring(m, centre, r, hole, depth, ink, axis='y', sides=24):
    # A continuous annulus with an open bore, including the inside wall.
    h = depth / 2
    profile = [(hole, -h), (r, -h), (r, h), (hole, h), (hole, -h)]
    def point(r, along, angle):
        a, b = r*math.cos(angle), r*math.sin(angle)
        if axis == 'x':
            return (along, a, b)
        return (a, along, -b) if axis == 'y' else (a, b, along)
    m.loft([[add(centre, point(r, along, math.tau*i/sides)) for i in range(sides)]
            for r, along in profile], ink)


def chain():
    """One metre of linked chain. Adjacent lengths share a pitch."""
    m = Mesh('Chain')
    for k in range(8):
        y = -.125*(k+.5)
        loop = [(.049*math.cos(i*math.tau/10), y+.087*math.sin(i*math.tau/10)) for i in range(11)]
        m.tube([(0, b, a) if k%2 else (a, b, 0) for a, b in loop], .017, 'post', 5, caps=False)
    return m


def coil():
    m = Mesh('StripCoil')
    ring(m, (0, 0, 0), 1, .36, 2, 'rail', 'x')
    for side in (-1, 1):
        for r in (.41, .58, .78, .97):
            ring(m, (side, 0, 0), r, r-.024, .012, 'post', 'x')
        ring(m, (side*.66, 0, 0), 1.014, .995, .09, 'iron', 'x')
        m.box((side*.66, .01, -1.02), (.14, .21, .036), 'brass')
    return m


def ladle():
    """Tapered vessel with refractory lining, pouring lip and Z-axis trunnions."""
    m = Mesh('TeemingLadle')
    m.lathe((0, 0, 0), [(1.16, -1.33), (1.34, -1.17), (1.72, .96), (1.74, 1.12),
                        (1.48, 1.12), (1.16, -.87)], 'stone_red', 24)
    for y, r in [(-1.13, 1.41), (-.55, 1.52), (.10, 1.64), (.91, 1.78), (1.13, 1.81)]:
        ring(m, (0, y, 0), r, r-.19, .14, 'iron' if y < .9 else 'post')
    for i in range(16):
        a = i * math.tau / 16
        def at(r, y):
            return (r*math.cos(a), y, r*math.sin(a))
        m.tube([at(1.33, -1.07), at(1.67, .87)], .071, 'stone', 5)
        for y, r in ((-.55, 1.5), (.91, 1.76)):
            m.tube([at(r, y), at(r+.09, y)], .065, 'rail', 6)
    for side in (-1, 1):
        profile = [(.54, 1.42), (.54, 1.75), (.28, 1.8), (.28, 2.05), (.36, 2.08), (.36, 2.17)]
        m.lathe((0, 0, 0), [(r, side*z) for r, z in profile[::side]], 'post', 12, 'z')
        m.box((1.87, 1.15, side*.33), (.88, .35, .12), 'stone_red', (0, 0, -9))
    m.box((1.9, 1.01, 0), (.91, .14, .72), 'iron', (0, 0, -9))
    return m


def bail():
    m = Mesh('LadleYoke')
    for side in (-1, 1):
        z = side*1.91
        ring(m, (0, 0, z), .47, .30, .22, 'gold_dark', 'z', 12)
        m.tube([(0, .36, z), (0, 2.04, z), (0, 2.58, side*1.54), (0, 3.04, 0)],
               .15, 'gold_dark', 6)
        m.box((0, 1.8, z), (.31, .32, .31), 'iron')
    ring(m, (0, 3.26, 0), .42, .24, .22, 'post', 'z', 16)
    return m


def hoist():
    """The crane operator's underslung cab, drop ladder and maintenance balcony."""
    m = Mesh('BridgeCab')
    for y, w, h in [(-.5, 3, .3), (-2.96, 2.85, .18), (-3.2, 4.5, .2)]:
        m.box((0, y, 0), (w, h, 2.5), 'gold_dark')
    m.box((0, -2.44, 0), (2.65, .9, 2.2), 'gold_dark')
    m.box((0, -1.3, 0), (2.56, 1.48, 2.12), 'glass')
    for side in (-1, 1):
        for x in (-1.3, -.44, .44, 1.3):
            m.box((x, -1.31, side*1.09), (.082, 1.6, .09), 'iron')
        m.tube([(side*1.16, -.36, 0), (side*1.16, .15, 0)], .14, 'steel')
        for y in (-2.14, -2.66):
            m.box((0, y, side*1.106), (2.66, .09, .045), 'iron')
        for z in (-1.2, 1.2):
            m.tube([(side*2.18, -3.2, z), (side*2.18, -2.06, z)], .048, 'brass')
        for y in (-2.1, -2.6):
            m.tube([(side*2.18, y, -1.2), (side*2.18, y, 1.2)], .04, 'brass')
            m.tube([(-2.18, y, side*1.2), (2.18, y, side*1.2)], .04, 'brass')
    for x in (1.55, 2.14):
        m.tube([(x, -3.15, .17), (x, 2.5, .17)], .048, 'steel')
    for k in range(17):
        m.tube([(1.55, -2.95+k*.32, .17), (2.14, -2.95+k*.32, .17)], .036, 'rail', 6)
    return m


def press():
    """Portal of a hydraulic forging press. The moving ram and the heat are separate."""
    m = Mesh('ForgePress')
    for y, w, h, depth, ink in [(1.12, 2.82, 2.24, 2, 'iron'), (2.36, 2.92, .24, 2.16, 'steel'),
                            (2.57, 2.32, .2, 1.84, 'post'), (6.54, 2.94, .31, 2.12, 'iron'),
                            (7.1, 2.8, .88, 2, 'stone_red'), (7.64, 3, .22, 2.1, 'iron')]:
        m.box((0, y, 0), (w, h, depth), ink)
    for side in (-1, 1):
        x = side*1.12
        m.box((x, 4.4, .36), (.53, 4.25, 1.24), 'stone_red')
        m.lathe((x, 0, -.59), [(.26, 2.4), (.26, 3.02), (.155, 3.1), (.155, 5.9),
                             (.26, 5.98), (.26, 6.5)], 'rail', 10)
        m.tube([(x, 7.74, 0), (x, 8.01, 0), (side*.88, 8.27, 0), (side*.46, 8.27, 0)],
               .117, 'brass', 8)
        for y in (2.87, 6.08, 7.86):
            m.lathe((x, y, -.59), [(.22, -.1), (.22, .1)], 'steel_dark', 6)
        m.tube([(side*1.35, 1.94, .4), (side*1.62, 2.18, .4), (side*1.62, 6.56, .4),
                (side*1.32, 6.87, .4)], .12, 'post')
        for y in (.32, 1.93, 6.98, 7.35):
            m.tube([(x, y, -1), (x, y, -1.07)], .084, 'chrome', 6)
    m.lathe((0, 0, 0), [(.66, 5.53), (.76, 5.67), (.76, 8.12), (.59, 8.27), (.59, 8.48)], 'post', 16)
    for y in (5.6, 5.98, 8.22):
        m.lathe((0, 0, 0), [(.81, y), (.81, y+.1)], 'iron', 16)
    for k in range(-4, 5):
        m.box((k*.232, 1.07, -1.06), (.065, 1.66, .085), 'steel_dark')
        m.box((k*.26, 7.11, -1.02), (.119, .55, .05), 'brass', (0, 0, -24))
    return m


def ram():
    m = Mesh('Hammer')
    m.lathe((0, 0, 0), [(.41, .34), (.41, 2.94)], 'chrome', 12)
    for y, w, h, ink in [(.12, 1.33, .24, 'steel_dark'), (.46, 1.86, .44, 'gold_dark'), (.77, 1.66, .18, 'iron')]:
        m.box((0, y, 0), (w, h, 1.63), ink)
    for x in (-.65, -.36, .36, .65):
        m.tube([(x, .46, -.815), (x, .46, -.86)], .07, 'steel', 6)
    return m


def crash_barrier():
    m = Mesh('PitBarrier')
    m.box((0, .04, .42), (1.98, .08, .98), 'post')
    m.box((0, .58, .01), (1.94, .98, .045), 'steel_dark')
    m.tube([(-.99, 1.13, -.045), (.99, 1.13, -.045)], .065, 'rail', 10)
    for x in (-.936, .936):
        m.box((x, .59, 0), (.077, 1.1, .1), 'rail')
        m.tube([(x, .08, .8), (x, .94, .045)], .042, 'post', 6)
        m.box((x, 1.12, -.05), (.096, .16, .16), 'brass')
    for k in range(-6, 7):
        m.box((k*.132, .57, -.022), (.035, .96, .024), 'post')
    for y in (.14, 1):
        m.box((0, y, -.047), (1.98, .055, .036), 'rail')
    return m


def flight_case():
    """Battered black case, front clear for the tour stencil. Origin between the casters."""
    m = Mesh('DrumTrunk')
    m.box((0, .705, 0), (1.79, 1.09, 1.06), 'rubber')
    for y in (.18, 1.04, 1.23):
        m.box((0, y, 0), (1.86, .054, 1.12), 'rail')
    for side in (-1, 1):
        x = side*.898
        # Recessed spring handles and butterfly catches on the ends.
        m.box((x, .7, 0), (.05, .35, .52), 'post')
        m.box((x*1.032, .7, 0), (.016, .26, .42), 'iron')
        m.tube([(x*1.04, .77, -.16), (x*1.07, .65, -.16), (x*1.07, .65, .16),
                (x*1.04, .77, .16)], .022, 'chrome')
        for z in (-.53, .53):
            m.box((x, .71, z), (.065, 1.05, .074), 'steel')
            for y in (.21, 1.19):
                m.box((x, y, z), (.124, .14, .124), 'chrome')
            m.tube([(x*.76, .09, z*.69), (x*.87, .09, z*.69)], .09, 'black', 10)
            m.box((x*.824, .143, z*.69), (.122, .079, .12), 'rail')
        for z in (-.31, .31):
            m.box((x*1.03, 1.02, z), (.057, .26, .13), 'chrome')
            m.box((x*1.066, 1, z), (.02, .11, .065), 'iron')
        m.box((side*.58, .68, .55), (.36, .23, .05), 'steel')
        m.box((side*.58, .675, .58), (.28, .13, .024), 'black')
        m.box((side*.58, .71, .6), (.28, .04, .04), 'chrome')
        m.box((side*.59, .32, .54), (.37, .09, .02), 'brass', (0, 0, side*7))
    return m


def bass_case(cafe):
    """Moulded cases for the two song-two cameos. The same shell, different identifiers."""
    m = Mesh('CafeCase' if cafe else 'StrapCase')
    widths = [(0, .14), (.058, .217), (.18, .232), (.34, .195), (.46, .215),
              (.53, .198), (.62, .104), (1.28, .085), (1.36, .069)]
    def section(y, w):
        return [(w * math.cos(i * math.tau / 12), y, -.118 * math.sin(i * math.tau / 12))
                for i in range(12)]
    m.loft([section(y, w) for y, w in widths], 'amp', cap_start=True, cap_end=True)
    for side in (-1, 1):
        m.tube([(w * side, y, 0) for y, w in widths], .012, 'rail', 5)
        for y, w in widths[1::3]:
            m.box((w * side, y, 0), (.025, .048, .063), 'chrome')
    m.tube([(.194, .49, 0), (.24, .54, 0), (.24, .69, 0), (.098, .73, 0)], .023, 'rubber')
    if cafe:
        m.lathe((0, .37, 0), [(.134, -.129), (.134, -.095)], 'cab_red', 24, 'z')
        m.lathe((0, .37, 0), [(.117, -.131), (.117, -.127)], 'paper', 24, 'z')
        m.box((-.012, .345, -.134), (.111, .067, .005), 'deck_dark')
        m.box((0, .297, -.134), (.146, .009, .005), 'deck_dark')
        ring(m, (.049, .354, -.134), .026, .015, .005, 'deck_dark', 'z', 10)
        for x in (-.035, .006):
            m.tube([(x, .392, -.134), (x-.008, .414, -.134), (x+.004, .436, -.134)], .006, 'deck_dark', 5)
    else:
        m.tube([(-.146, .15, -.084), (-.061, .39, -.131), (.05, .74, -.12), (.063, 1.15, -.109),
                (0, 1.27, 0)], .037, 'paper', 8, squash=.3)
        m.box((-.016, .519, -.134), (.086, .063, .017), 'steel', (0, 0, -17))
    return m


def towel():
    m = Mesh('StageTowel')
    m.tube([(-.139, .551, .09), (-.155, .55, -.041), (-.113, .542, -.127),
            (.107, .542, -.127), (.155, .55, -.041), (.139, .551, .09)], .058, 'paper')
    for side in (-1, 1):
        y = .19 + side*.04
        path = [(side*.139, .55, .09), (side*.121, .496, .152), (side*.097, .403, .164),
                (side*.11, .286, .144), (side*.107, y, .151)]
        m.tube(path, .061, 'paper', 8, squash=.48)
        for offset in (.018, .038):
            m.box((side*.107, y+offset, .15), (.121, .011, .063), 'navy')
    return m


def console():
    m = Mesh('MixPosition')
    m.box((0, .37, 0), (3.16, .74, 1.21), 'amp')
    m.box((0, .79, 0), (3.26, .1, 1.28), 'steel_dark')
    for side in (-1, 1):
        m.box((side*1.63, .78, 0), (.08, .22, 1.31), 'wood')
        m.box((side*.84, 1.18, .52), (.91, .59, .11), 'rubber', (-12, 0, 0))
        m.box((side*.84, 1.185, .46), (.82, .48, .018), 'glass', (-12, 0, 0))
    for i in range(24):
        x = (i-11.5)*.128
        m.box((x, .842, -.32), (.018, .012, .48), 'black')
        m.box((x, .868, -.32+.16*math.sin(i*13)), (.077, .045, .058), 'paper')
        for k, ink in enumerate(('cab_red', 'brass', 'steel')):
            m.box((x, .867, .125*k), (.048, .055, .048), ink)
    return m


def build():
    palette_png(MODELS/'Mill.png')
    write_mtl(MODELS, 'Mill', 'Mill.png')
    for make in (chain, coil, ladle, bail, hoist, press, ram, crash_barrier, flight_case, console, towel):
        make().write(MODELS, 'Mill')
    for cafe in (False, True):
        bass_case(cafe).write(MODELS, 'Mill')
