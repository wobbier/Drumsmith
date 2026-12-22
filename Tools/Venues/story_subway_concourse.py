"""Bellwoods concourse. Models in metres, one Town material plus separate lamp meshes.

The coffee window and the ticket booth look along +Z, towards the platform.
On that face the reader's right is -X. The can machine uses the same convention
before turning 90 degrees to face across the station.
"""
import math

from story_afterlife_art import mat, model
from story_event_horizon_mesh import Mesh, write_mtl
from venuegen import venue_folder


LOCAL = 'Assets/Venues/StorySubway/Models/'
FOLDER = venue_folder('StorySubway', 'Models')
# Sample the existing Town atlas at the centre of each painted swatch.
SWATCHES = {
    'iron': (697, 1220), 'charcoal': (582, 1830), 'black': (80, 2025), 'steel': (176, 1270),
    'aluminium': (759, 1080), 'silver': (800, 2025), 'white': (992, 2025), 'pewter': (176, 1430),
    'paper': (140, 1258), 'amber': (429, 1260), 'gold': (1100, 1765), 'brass': (429, 1430),
    'oak': (350, 1080), 'walnut': (914, 1130), 'red': (1080, 1660), 'claret': (201, 1180),
    'teal': (634, 1219), 'jade': (666, 1180), 'mint': (660, 1037), 'blue': (15, 1080),
}


class Prop(Mesh):
    def face(self, pts, ink, outward=None, uvs=None):
        x, y = SWATCHES[ink]
        uv = ((x + .5) / 2048, 1 - (y + .5) / 2048)
        super().face(pts, ink, outward, [uv] * len(pts))

    def mount(self, s, parent, glow=None, power=1.0):
        path = LOCAL + self.write(FOLDER, 'Concourse')
        finish = mat('StorySubway', None, glow=glow, power=power) if glow else None
        return model(s, parent, self.name, path, material=finish, shadows=not glow)

    def stripe(self, points, z, width, ink):
        """Cut mitres where the tubes bend, so each letter shines evenly."""
        normals = []
        for (a, b), (c, d) in zip(points, points[1:]):
            length = math.hypot(c-a, d-b)
            normals.append(((b-d)/length, (c-a)/length))
        closed = points[0] == points[-1]
        before = [normals[-1] if closed else normals[0]] + normals
        after = normals + [normals[0] if closed else normals[-1]]
        strips = []
        for (x, y), (u, v), (a, b) in zip(points, before, after):
            k = width * .5 / max(.31, 1 + a*u + b*v)
            strips.append([(x + sign*k*(u+a), y + sign*k*(v+b), z) for sign in (-1, 1)])
        for a, b in zip(strips, strips[1:]):
            self.face(a + b[::-1], ink, (0, 0, 1))

    def sign(self, word, centre, h, ink='white'):
        """Centred tube letters on a 4 by 6 unit grid."""
        x, y, z = centre
        unit = h / 6
        for i, ch in enumerate(word):
            x0 = x + (len(word) * 3.25 - i * 6.5 - 1.25) * unit
            for j, line in enumerate(LETTERS[ch].split('/')):
                points = [(x0 - int(a) * unit, y + (int(b) - 3) * unit) for a, b in line.split()]
                self.stripe(points, z + j * .001, unit, ink)


LETTERS = {
    'A': '00 16 36 40/12 32', 'C': '45 36 16 05 01 10 30 41', 'D': '00 06 26 45 41 20 00',
    'E': '46 06 00 40/03 33', 'F': '46 06 00/03 33', 'G': '45 36 16 05 01 10 30 41 43 23',
    'H': '06 00/46 40/03 43', 'I': '06 46/26 20/00 40', 'L': '06 00 40', 'N': '00 06 40 46',
    'O': '10 01 05 16 36 45 41 30 10', 'R': '00 06 36 45 44 33 03/23 40',
    'S': '46 16 05 04 13 33 42 41 30 00', 'T': '06 46/26 20', 'W': '06 00 23 40 46',
    '1': '05 26 20/00 40', '2': '05 16 36 45 44 01 00 40', '5': '46 06 03 33 42 41 30 00',
}


def _awning(m, glow):
    # Striped cloth over a metal hood, with a short scalloped valance.
    m.box((0, 2.55, -.45), (4.23, .16, 1.94), 'walnut')
    for i in range(17):
        a, b = (i - 8.5) * .26, (i - 7.5) * .26
        ink = 'red' if i % 2 == 0 else 'paper'
        m.face([(a, 2.49, .75), (b, 2.49, .75), (b, 2.69, .12), (a, 2.69, .12)], ink)
        m.face([(a, 2.49, .75), (a, 2.37, .75), (a+.045, 2.32, .75), (b-.045, 2.32, .75),
                (b, 2.37, .75), (b, 2.49, .75)], ink)
    for side in (-1, 1):
        x = side * 2.21
        m.face([(x, 2.49, .75), (x, 2.69, .12), (x, 2.49, .12)], 'claret', (side, 0, 0))
        m.tube((side * 2, 2, 0), (side * 2, 2.47, .61), .022, .022, 'brass')
    m.box((0, 2.9, -.54), (4.26, .55, 1.79), 'teal')
    for y in (2.68, 3.12):
        m.box((0, y, -.54), (4.33, .035, 1.84), 'brass')
    m.box((0, 3.2, -.54), (4.38, .06, 1.89), 'iron')
    glow.sign('NIGHT', (1.03, 2.9, .38), .302)
    glow.sign('OWL', (-1.40, 2.9, .38), .302)
    # The owl's ears break the roofline. Its eyes sit in separate enamel cups.
    cx = -.39
    m.tube((cx, 2.91, .37), (cx, 2.91, .43), .391, .391, 'brass', 16)
    m.tube((cx, 2.91, .43), (cx, 2.91, .45), .359, .359, 'claret', 16)
    for side in (-1, 1):
        x = cx + .138 * side
        m.face([(cx, 3, .46), (cx+.26*side, 3.19, .46), (cx+.22*side, 2.9, .46)], 'amber', (0, 0, 1))
        glow.tube((x, 2.958, .46), (x, 2.958, .48), .119, .119, 'white', 12)
        m.tube((x, 2.958, .48), (x, 2.958, .50), .064, .064, 'iron', 10)
        m.tube((x-.02, 2.982, .50), (x-.02, 2.982, .51), .018, .018, 'white', 6)
    m.face([(cx-.055, 2.85, .47), (cx, 2.749, .47), (cx+.055, 2.85, .47)], 'gold')
    for x in (-1.14, 1.14):
        m.tube((x, 2.17, -.09), (x, 2.50, -.09), .013, .013, 'black', 6)
        m.tube((x, 2.02, -.09), (x, 2.20, -.09), .174, .056, 'red', 10)
        glow.tube((x, 1.996, -.09), (x, 2.018, -.09), .135, .17, 'white', 10)


def _coffee_window(s, g):
    m = Prop('NightOwl', 'Night Owl coffee counter, striped awning, owl crest and pendant shades.')
    glass = Prop('NightOwlLetters', 'Coffee window sign and pendant diffusers.')
    _awning(m, glass)
    m.box((0, 1.25, -1.37), (4.08, 2.5, .12), 'oak')
    m.box((0, .46, -.015), (4.08, .92, .48), 'claret')
    m.box((0, .075, -.015), (4.09, .15, .511), 'iron')
    for x in range(-16, 17):
        m.box((x*.12, .535, .238), (.111, .735, .026), 'red')
    m.box((0, .96, -.01), (4.28, .08, .59), 'paper')
    m.box((0, .904, -.01), (4.24, .032, .57), 'brass')
    m.box((0, .53, .266), (1.83, .45, .039), 'brass')
    m.box((0, .53, .294), (1.79, .41, .024), 'teal')
    m.sign('COFFEE', (0, .53, .316), .228, 'paper')
    # Shelves with ridged tins behind the server. Leave the centre free for the cast.
    for side in (-1, 1):
        m.box((2*side, 1.22, -.65), (.11, 2.45, 1.50), 'teal')
        m.box((2*side, 1.23, .13), (.107, 2.46, .064), 'brass')
        for j in range(3):
            y = 1.06 + .386 * j
            m.box((1.28*side, y, -1.19), (1.28, .045, .28), 'walnut')
            for i in range(5):
                x = side * (.795 + i*.236)
                color = ('iron', 'red', 'teal', 'white', 'brass')[(i//2+j) % 5]
                m.tube((x, y+.023, -1.19), (x, y+.27, -1.19), .093, .093, color)
                m.tube((x, y+.27, -1.19), (x, y+.29, -1.19), .10, .10, 'amber')
                m.box((x, y+.18, -1.095), (.098, .083, .01), 'paper')
    m.box((0, 1.81, -1.27), (1.21, .93, .06), 'walnut')
    m.box((0, 1.81, -1.23), (1.15, .87, .035), 'charcoal')
    for row, (word, price) in enumerate((('COFFEE', '2'), ('TEA', '1'), ('ROLL', '5'))):
        y = 2.025 - .228 * row
        m.sign(word, (.21, y, -1.20), .092, 'paper')
        m.sign(price, (-.416, y, -1.20), .092, 'amber')
    for x, count in ((.33, 1), (.75, 4), (.89, 7)):
        m.tube((x, 1, .075), (x, 1.146+count*.012, .075), .037, .055, 'white')
        m.tube((x, 1.04, .075), (x, 1.102, .075), .049, .052, 'red')
        for i in range(count):
            y = 1.146 + .012*i
            m.tube((x, y, .075), (x, y+.008, .075), .057, .057, 'paper')
    m.mount(s, g)
    glass.mount(s, g, (1, .60, .21), 1.86)
    for label, name, x, scale in [('Hot pastries', 'CounterWarmer', 1.47, .74),
                                   ('Grinder', 'BurrGrinder', -1.53, 1), ('Till', 'CounterTill', -.67, 1)]:
        s.prop(label, g, 'Assets/Models/Venue/' + name + '.obj', (x, 1, -.02), scale=scale)
    for side in (-1, 1):
        s.light('Counter pendant', g, (side*1.14, 1.954, -.09), 'Point', (1, .57, .22), 10, 4,
                show='Static', fog=.1)


def _booth(s, g):
    m = Prop('FareOffice', 'Clipped corners, drawn blinds, fare speaker, coin tray and aluminium counter.')
    glass = Prop('FareOfficeGlass', 'The fare collector has left one light on behind the blinds.')

    def casing(y, height, w, d, ink):
        a = .22
        outline = [(-w, -d+a), (-w, d-a), (-w+a, d), (w-a, d), (w, d-a), (w, -d+a), (w-a, -d), (-w+a, -d)]
        bottom = [(x, y, z) for x, z in outline]
        top = [(x, y+height, z) for x, z in outline]
        for i in range(len(outline)):
            m.face([bottom[i-1], bottom[i], top[i], top[i-1]], ink)
        m.face(top, ink)
        m.face(bottom[::-1], ink)

    casing(0, 1.02, 1.12, .83, 'teal')
    casing(.04, .10, 1.13, .84, 'iron')
    casing(.88, .055, 1.13, .84, 'brass')
    casing(1, .06, 1.19, .915, 'silver')
    casing(2.27, .36, 1.165, .875, 'teal')
    casing(2.61, .09, 1.22, .935, 'iron')
    m.box((0, 1.665, 0), (1.77, 1.21, 1.61), 'pewter')
    glass.box((.00, 1.725, 0), (1.80, 1.09, 1.62), 'white')
    glass.box((0, 1.725, 0), (2.10, 1.09, 1.18), 'white')
    for side in (-1, 1):
        for x in (-.89, -.39, .39, .89):
            m.box((x, 1.67, .835*side), (.05, 1.23, .053), 'steel')
        m.box((1.103, 1.67, .57*side), (.057, 1.23, .061), 'steel')
        for x in (-1, 1):
            m.box((x, 1.67, .718*side), (.33, 1.23, .039), 'jade', 45*side*x)
    for j in range(11):
        m.box((0, 2.205-j*.091, .835), (1.77, .055, .024), 'iron')
        m.box((1.08, 2.205-j*.091, 0), (.022, .055, 1.20), 'iron')
    m.tube((0, 1.53, .854), (0, 1.53, .908), .157, .157, 'steel', 12)
    for i in range(-3, 4):
        m.box((0, 1.53+i*.03, .91), (.22-i*i*.01, .016, .006), 'black')
    m.box((0, 1.09, .859), (.42, .082, .127), 'black')
    m.box((0, 1.137, .86), (.46, .02, .145), 'silver')
    m.box((.02, 1.919, .889), (.568, .216, .02), 'red')
    m.sign('CLOSED', (.02, 1.919, .902), .074)
    glass.sign('FARES', (0, 2.45, .88), .21)
    m.mount(s, g)
    glass.mount(s, g, (1, .65, .31), .82)


def _gates(s, g):
    m = Prop('Turnstiles', 'Tripod gates with steel cabinets, tap pads and one reader out of service.')
    go = Prop('GateArrows', 'Green direction arrows on the turnstiles.')
    stop = Prop('GateCrosses', 'Red crosses on the turnstiles.')
    m.box((0, .003, -.91), (5.71, .006, .099), 'gold')
    for i in range(5):
        x = (i-2)*1.2
        m.box((x, .47, 0), (.287, .94, 1.04), 'steel')
        m.box((x, .06, 0), (.31, .12, 1.07), 'iron')
        m.box((x, .95, 0), (.32, .056, 1.119), 'aluminium')
        m.box((x, 1, 0), (.302, .05, 1.121), 'charcoal')
        for side in (-1, 1):
            m.box((x, .821, side*.53), (.249, .244, .029), 'black')
            m.box((x, .48, side*.521), (.142, .31, .006), 'pewter')
            m.box((x, .50, side*.526), (.129, .256, .006), 'steel')
            for j in range(4):
                m.box((x, .245-j*.029, side*.526), (.145, .012, .004), 'iron')
            # One read head and its raised contactless tap pad on each approach.
            m.box((x, 1.06, side*.39), (.192, .08, .22), 'iron')
            m.box((x, 1.11, side*.39), (.161, .021, .193), 'blue' if i != 2 else 'red')
            m.tube((x, 1.122, side*.39), (x, 1.129, side*.39), .056, .056, 'paper', 10)
            if (side == 1 and i in (1, 3)) or (side == -1 and i in (0, 4)):
                go.box((x, .798, side*.554), (.039, .094, .01), 'white')
                for sign in (-1, 1):
                    go.tube((x, .893, side*.554), (x+.066*sign, .82, side*.554), .023, .023, 'white', 5)
            else:
                for sign in (-1, 1):
                    stop.tube((x-.069*sign, .754, side*.554), (x+.069*sign, .888, side*.554), .022, .022, 'white', 5)
        if i == 4:
            break
        # Tripod axis is inclined so that the two resting arms angle down.
        m.tube((x+.13, .839, 0), (x+.244, .735, 0), .14, .113, 'iron', 10)
        for j in range(3):
            a = 2 * math.pi * j / 3
            end = (x+.54+.30*math.cos(a), .448+.292*math.cos(a), .478*math.sin(a))
            m.tube((x+.24, .741, 0), end, .029, .023, 'silver', 7)
        for n in range(i % 3):
            m.box((x+.29+.1*n, .003, .71+n*.21), (.064, .004, .104), 'paper', 27*i-12*n)
    m.mount(s, g)
    go.mount(s, g, (.13, 1, .50), 2.6)
    stop.mount(s, g, (1, .044, .019), 2.4)


def _soda(s, g):
    m = Prop('SodaMachine', 'Refillable vending machine with slightly picked-over rows and coin return.')
    glow = Prop('SodaLights', 'Fluorescent backlight and tiny selection lamps.')
    m.box((0, .983, -.064), (1.07, 1.939, .736), 'red')
    m.box((0, .071, 0), (1.055, .142, .806), 'iron')
    m.box((0, .981, .31), (1.055, 1.88, .101), 'claret')
    for side in (-1, 1):
        m.box((side*.514, 1, .36), (.036, 1.88, .173), 'red')
    m.box((.101, 1.218, .371), (.769, 1.171, .031), 'iron')
    glow.box((.101, 1.217, .39), (.718, 1.116, .009), 'white')
    m.box((.101, 1.74, .427), (.706, .13, .11), 'red')
    glow.sign('SODA', (.101, 1.74, .487), .085)
    for row in range(4):
        y = .693+row*.245
        m.box((.10, y, .45), (.741, .042, .137), 'steel')
        for i in range(6):
            x = .395-.118*i
            if (row, i) in ((0, 1), (1, 3), (1, 4), (3, 5)):
                m.box((x, y, .525), (.061, .017, .009), 'red')
                continue
            ink = ('gold', 'mint', 'red', 'blue', 'jade')[(i//2+row) % 5]
            m.tube((x, y+.021, .45), (x, y+.182, .45), .046, .046, ink)
            m.tube((x, y+.182, .45), (x, y+.199, .45), .046, .037, 'silver')
            m.stripe([(x-.021, y+.091), (x+.023, y+.132)], .499, .02, 'white')
            glow.box((x, y, .525), (.048, .015, .009), 'white')
    m.box((-.383, 1.147, .383), (.179, .69, .093), 'iron')
    glow.box((-.383, 1.41, .435), (.143, .058, .014), 'white')
    for i in range(12):
        m.box((-.438 + .055*(i%3), 1.31-.048*(i//3), .434), (.043, .031, .018), 'paper')
    m.box((-.383, 1.073, .432), (.103, .017, .017), 'black')
    m.tube((-.38, .913, .426), (-.38, .913, .457), .046, .046, 'steel')
    m.box((.10, .404, .379), (.67, .236, .045), 'black')
    m.box((.10, .44, .398), (.602, .124, .025), 'pewter')
    for i in range(4):
        m.box((-.368, .484-.044*i, .365), (.165, .021, .012), 'charcoal')
    m.mount(s, g)
    glow.mount(s, g, (.64, .89, 1), 1.45)


def _bench():
    m = Prop('PlatformSeats', 'Pressed seats with a waterfall lip, tubular rails and bolted feet.')
    m.box((0, .366, 0), (2.19, .104, .146), 'iron')
    for x in (-.853, .853):
        m.box((x, .048, .034), (.152, .095, .452), 'pewter')
        m.box((x, .201, 0), (.106, .315, .122), 'iron')
        for z in (-.135, .205):
            m.tube((x, .094, z), (x, .112, z), .03, .03, 'silver', 6)
        m.tube((x, .34, 0), (x, .341, .31), .036, .036, 'steel')
        m.tube((x, .34, .30), (x, .866, .388), .038, .038, 'steel')
    # The rolled front, seat pan, fillet and back share a continuous cross-section.
    profile = [(-.28, .411, .216), (-.26, .46, .242), (.19, .46, .26), (.249, .515, .26),
               (.316, .908, .239), (.327, .957, .19)]
    for j in range(4):
        x = (j-1.5)*.55
        ink = 'gold' if j == 3 else 'jade'
        rings = []
        for i, (z, y, w) in enumerate(profile):
            dz, dy = ((0, -.036) if i < 3 else (.036, 0))
            rings.append([(x-w, y, z), (x+w, y, z), (x+w, y+dy, z+dz), (x-w, y+dy, z+dz)])
        for a, b in zip(rings, rings[1:]):
            for k in range(4):
                m.face([a[k], a[k-1], b[k-1], b[k]], ink)
        m.face(rings[0], ink, (0, 0, -1))
        m.face(rings[-1], ink, (0, 1, 0))
    return LOCAL + m.write(FOLDER, 'Concourse')


def _bin(s, g):
    m = Prop('PlatformBin', 'Fluted bin, abandoned drink and folded evening paper.')
    m.tube((0, 0, 0), (0, .785, 0), .243, .276, 'iron', 12)
    for i in range(12):
        u, v = math.cos(i*math.tau/12), math.sin(i*math.tau/12)
        m.tube((.25*u, .044, .25*v), (.28*u, .774, .28*v), .019, .019, 'jade', 5)
    m.tube((0, .746, 0), (0, .822, 0), .31, .31, 'steel', 12)
    m.tube((0, .822, 0), (0, .92, 0), .307, .223, 'teal', 12)
    m.tube((0, .921, 0), (0, .93, 0), .18, .18, 'black', 12)
    m.tube((.307, .043, -.14), (.412, .056, -.242), .038, .056, 'red')
    m.tube((.412, .056, -.242), (.418, .056, -.248), .058, .058, 'paper')
    m.tube((.418, .056, -.248), (.42, .056, -.25), .047, .047, 'walnut')
    m.box((-.308, .005, -.424), (.287, .01, .23), 'paper', -8)
    for i in range(6):
        m.box((-.315 + .003*i, .012, -.491 + i*.024), (.236 if i else .154, .002, .008 if i else .024),
              'iron' if i else 'red', -8)
    m.mount(s, g)


def concourse(s, parent):
    write_mtl(FOLDER, 'Concourse', 'Assets/Models/Venue/PolygonTown_01_A.png')
    g = s.group('Concourse and platform furniture', parent)
    _coffee_window(s, s.group('Night Owl coffee window', g, (2, 0, -11.5)))
    _booth(s, s.group("Collector's booth", g, (-9.6, 0, -8.6)))
    _gates(s, s.group('Fare line', g, (-7.8, 0, -4.6)))
    _soda(s, s.entity('Vending machine', g, (-10.45, 0, -1.6), (0, 90, 0)))
    seats = _bench()
    for x in (-8.8, 7.6):
        s.prop('Platform bench', g, seats, (x, 0, 2.7))
    _bin(s, s.group('Bin', g, (-6.2, 0, 2.9)))
    return g
