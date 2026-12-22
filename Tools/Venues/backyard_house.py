"""Last House Awake. The rear elevation, rooftop party and hand-painted drum backdrop.

All dimensions are venue metres, with the audience on the -Z side. The windows are
shallow shadow boxes. Only their silhouettes move, so dozens of illuminated panes
and festoon bulbs can share a handful of static draws.
"""
import math

from backyard_meshes import geo, mesh_file, stripe


LOCAL = 'Assets/Venues/Backyard/Models/'
AMBER = (1, .46, .135)
CORAL = (1, .066, .20)
LAGOON = (.08, .68, 1)


def _gable(m, rope, left, right, front, eaves, height):
    x = (left + right) / 2
    back = 17
    ridge = eaves + height
    width = right - left
    m.box((x, eaves / 2 - .09, (front + back) / 2), (width, eaves + .18, back - front), 'slate')
    tri = [(left, eaves, front), (x, ridge, front), (right, eaves, front)]
    m.face(tri, 'blue')
    m.face([(a, b, back) for a, b, _ in reversed(tri)], 'slate')
    # Lap siding. Only model the lips, with deeper trim dividing the two floors.
    for i in range(1, int(ridge / .26)):
        y = i * .26
        span = width * min(1, (ridge - y) / height)
        m.box((x, y, front - .013), (span, .022, .032), 'peat' if y < eaves else 'navy')
    for y in (.23, 3.24, eaves - .10):
        m.box((x, y, front - .045), (width + .08, .13, .12), 'canvas')
    for sign, edge in ((-1, left), (1, right)):
        m.box((edge - sign * .075, eaves / 2, front - .056), (.16, eaves, .145), 'canvas')
        start = (x, ridge + .08, front - .49)
        end = (edge + sign * .27, eaves - .04, front - .49)
        direction = geo.sub(end, start)

        def slope(t):
            return geo.add(start, geo.mul(direction, t))

        # Broken courses of shingles with a shadow line under the lip.
        for i in range(14):
            a, b = slope(i / 14), slope((i + 1) / 14)
            roof = [a, (*a[:2], back + .37), (*b[:2], back + .37), b]
            m.face(roof[::sign], 'navy' if i % 4 else 'peat')
            m.box((b[0], b[1], (front + back) / 2), (.048, .044, back - front + .82), 'rubber')
        m.beam(start, end, .24, 'canvas')
        m.beam(geo.add(start, (0, -.21, .06)), geo.add(end, (0, -.21, .06)), .12, 'wood')
        # Little sockets along the rake read as one continuous warm line at the gate.
        count = round(math.hypot(*direction[:2]) / .39)
        for i in range(count):
            p = geo.add(slope((i + .5) / count), (0, -.08, -.16))
            rope.sphere(p, .042, 'white', sides=6, bands=3)
        m.box((end[0], eaves - .1, (front + back) / 2), (.17, .2, back - front + .98), 'canvas')
        m.beam((edge - sign * .1, eaves - .79, front), geo.add(end, (0, -.11, .11)), .115, 'wood')
    m.box((x, ridge + .09, (back + front) / 2), (.19, .11, back - front + 1.06), 'peat')


def _round_window(m, glass, x, y, z, r):
    for i, (radius, ink) in enumerate(((r + .14, 'navy'), (r + .10, 'canvas'), (r, 'wood'))):
        m.tube((x, y, z - .032 * i), (x, y, z - .04 - .032 * i), radius, radius, ink, 12)
    glass.tube((x, y, z - .105), (x, y, z - .12), r - .04, r - .04, 'white', 12)
    for i in range(4):
        a = math.pi * i / 4
        dx, dy = r * math.sin(a), r * math.cos(a)
        m.beam((x - dx, y - dy, z - .15), (x + dx, y + dy, z - .15), .058, 'peat')
    m.tube((x, y, z - .14), (x, y, z - .20), r * .27, r * .27, 'canvas', 8)


def _window(m, glass, x, y, z, width, height, panes, blinds=0):
    # z is the wall. An 18cm recess between the glass and the outer sash
    # leaves the dancers room to move without crossing a mullion.
    m.box((x, y, z - .049), (width + .34, height + .31, .11), 'peat')
    glass.box((x, y, z - .12), (width, height, .02), 'white')
    for sign in (-1, 1):
        m.box((x + sign * (width + .11) / 2, y, z - .18), (.145, height + .25, .32), 'canvas')
        m.box((x, y + sign * (height + .10) / 2, z - .19), (width + .42, .134, .39), 'canvas')
        m.box((x, y + sign * (height + .22) / 2, z - .206), (width + .51, .056, .44), 'wood_light')
    for i in range(1, panes):
        m.box((x + width * (i / panes - .5), y, z - .306), (.072, height, .092), 'peat')
    m.box((x, y + height * .27, z - .302), (width, .051, .069), 'peat')
    for i in range(blinds):
        m.box((x, y + height / 2 - .066 - .107 * i, z - .245), (width, .07, .065), 'wood')


def _silhouettes(s, parent):
    # The frosted glass shows the outlines of three poses. Pivot each at the
    # waist, just below the sill. An extended lower edge stays behind the frame.
    poses = [
        ((-.42, .57), (-.35, .92), (.47, .28), (.25, .13)),
        ((-.32, .07), (-.40, .26), (.43, .64), (.53, .95)),
        ((-.32, .15), (-.28, -.17), (.44, .19), (.53, .39)),
    ]
    names = []
    for i, pose in enumerate(poses):
        m = geo.Mesh('CurtainGuest' + str(i + 1), 'Dancing shadow behind frosted glass, pivot at sill.')
        names.append(m.name)
        m.tube((0, -.13, 0), (0, .37, 0), .155, .198, 'black', 6)
        m.tube((0, .34, 0), (.02, .56, 0), .082, .069, 'black', 6)
        m.sphere((.03, .6, 0), .163, 'black', sides=8, bands=5)
        if i == 1:
            m.sphere((-.077, .75, 0), .09, 'black', sides=6, bands=3)
        if i == 2:
            m.box((.08, .696, 0), (.37, .057, .19), 'black')
        for side, elbow, hand in ((-1, *pose[:2]), (1, *pose[2:])):
            m.tube((side * .125, .329, 0), (*elbow, 0), .082, .062, 'black', 6)
            m.tube((*elbow, 0), (*hand, 0), .063, .043, 'black', 6)
            m.sphere((*hand, 0), .065, 'black', sides=6, bands=3)
        if i == 2:
            m.tube((.55, .33, 0), (.56, .49, 0), .052, .075, 'black', 6)
        m.faces = [([(x, y, z * .24) for x, y, z in face], ink, group) for face, ink, group in m.faces]
        mesh_file(m, False)
    for i, (pose, x, y, z) in enumerate([
            (2, -10.43, 3.84, 7.86), (0, -9.42, 3.84, 7.86), (1, -8.41, 3.84, 7.86),
            (1, 4.13, 4.49, 8.27), (0, 7.32, 3.49, 8.12), (2, 8.43, 3.49, 8.12),
            (0, 9.54, 3.49, 8.12), (1, 10.65, 3.49, 8.12),
            (2, -1.11, 4.49, 8.27), (0, .19, 4.49, 8.27)]):
        node = s.prop('Dancing in the window', parent, LOCAL + names[pose] + '.obj',
                      (x, y, z - .19), 180 if i == 6 else 0, (1.0, 1.16, .93)[i % 3])
        node.add({'Type': 'VenueBeat', 'Sway': True, 'Every': 4 if pose == 2 else 2,
                  'Phase': .37 * i, 'Calm': .32, 'Offset': [0, .052, 0], 'Turn': [0, 0, 9]})


def _terrace(m, rope):
    # Flat garage roof. The playable crowd and roof guests stand at 5.50 m.
    m.box((8.92, 2.625, 12.56), (6.52, 5.45, 8.88), 'jade')
    m.box((8.94, 5.365, 12.46), (6.68, .27, 9.14), 'slate')
    m.box((8.94, 5.262, 7.91), (6.78, .15, .18), 'canvas')
    m.box((8.74, 1.37, 8.08), (4.64, 2.74, .10), 'wood')
    for x in (6.51, 10.97):
        m.box((x, 1.37, 7.92), (.137, 2.74, .2), 'silver')
    m.box((8.74, 2.65, 7.91), (4.65, .18, .22), 'silver')
    for i in range(11):
        m.box((6.13 + i * .56, 5.936, 8.067), (.06, .872, .066), 'peat')
    for y in (5.67, 6.36):
        m.box((8.93, y, 8.067), (5.83, .081, .105), 'wood_light')
        m.box((11.93, y, 12.54), (.099, .079, 8.98), 'wood_light')
    for i in range(1, 10):
        m.box((11.93, 5.936, 8.03 + i * .95), (.072, .872, .072), 'peat')
    # Two lengths of slack festoon attached to the rail, a striped towel over the far end.
    for start in (6.13, 8.93):
        prev = (start, 6.35, 7.98)
        for i in range(1, 11):
            t = i / 10
            p = (start + 2.8 * t, 6.35 - 1.4 * t * (1 - t), 7.98)
            m.tube(prev, p, .014, .014, 'rubber', 5, caps=False)
            rope.sphere(p, .047, 'white', sides=6, bands=3)
            prev = p
    for j, ink in enumerate(('teal', 'aqua', 'canvas', 'pink', 'canvas', 'aqua')):
        x = 10.47 + j * .133
        m.box((x, 5.92, 7.91), (.133, 1.05, .036), ink)
        m.box((x, 6.432, 8.04), (.133, .04, .27), ink)
        m.box((x, 6.256, 8.17), (.133, .38, .036), ink)


def _mural(m, amber, coral):
    """A hand-cut sunset and palm trees on the boards over the sliding doors."""
    m.box((0, 1.946, 8.108), (5.84, 3.19, .136), 'wood')
    for i in range(13):
        m.box((0, .53 + i * .24, 8.02), (5.64, .232, .078), 'navy')
    # Circular sun broken up by progressively wider bands near the horizon.
    for i in range(10):
        y1 = -.87 + i * .18
        y2 = y1 + .093 + i * .009
        a, b = (math.sqrt(.95 ** 2 - y ** 2) for y in (y1, y2))
        glass = amber if i > 5 else coral
        glass.face([(-a, 2.32 + y1, 7.963), (-b, 2.32 + y2, 7.963),
                    (b, 2.32 + y2, 7.963), (a, 2.32 + y1, 7.963)], 'white')
    for i in range(11):
        side = 1 if i % 2 else -1
        x = side * (.15 + (i * .86) % 1.67)
        y = 1.59 - .088 * i
        stripe(m, (x - .54, y), (x + .54, y + .018), .045, ('teal', 'pink', 'ripple')[i % 3], 7.935)
    for side, base, h in ((-1, 2.39, 2.59), (1, 2.16, 2.285)):
        centre = (side * (base - .47), h)
        trunk = [(side * base, .438), (side * (base - .16), 1.76), centre]
        for i, (a, b) in enumerate(zip(trunk, trunk[1:])):
            stripe(m, a, b, .14 - .04 * i, 'rubber', 7.928)
        for dx, dy in [(-.72, -.50), (-.84, .10), (-.54, .55), (.25, .62), (.70, .38), (.65, -.32), (.11, -.56)]:
            x, y = centre
            mid = (x + dx * .52, y + dy * .57 + .11)
            tip = (x + dx, y + dy)
            stripe(m, centre, mid, .126, 'jade', 7.913)
            stripe(m, mid, tip, .078, 'jade', 7.911)
            for j in range(3):
                a = (mid[0] + dx * j * .125, mid[1] + (tip[1] - mid[1]) * j / 4)
                stripe(m, a, (a[0] + .08 * dx, a[1] - .19 + .04 * j), .041, 'ripple', 7.902)


def _pergola(m, lit):
    for sign in (-1, 1):
        for x, z in ((3.38 * sign, 3.77), (3.91 * sign, 7.65)):
            m.box((x, 2.195, z), (.181, 3.69, .181), 'wood')
            for y, ink in ((.51, 'peat'), (3.11, 'wood_light'), (3.67, 'canvas')):
                m.box((x, y, z), (.221, .134, .219), ink)
            m.beam((x, 3.12, z), (x - sign * .68, 3.89, z), .13, 'wood_light')
        m.beam((sign * 3.38, 3.89, 3.71), (sign * 3.91, 3.89, 7.81), .17, 'wood')
    for z in (3.77, 7.65):
        m.box((0, 3.913, z), (8.32, .228, .19), 'wood_light')
        m.box((0, 4.022, z), (8.38, .055, .215), 'canvas')
    # The overhead kit camera sinks through this gap.
    for i in (-4, -3, -2, 2, 3, 4):
        m.box((i * .93, 4.10, 5.68), (.131, .143, 4.57), 'wood')
    # Paper globe lanterns with wire hoops and short tassels. Keep the
    # drummer and the shot from the stool clear between the two clusters.
    for i, (x, y, z, col) in enumerate([
            (-2.68, 3.12, 7.65, CORAL), (-2.13, 3.44, 7.65, AMBER),
            (2.45, 3.20, 7.65, AMBER), (2.79, 2.90, 6.45, CORAL)]):
        m.tube((x, 4.08, z), (x, y - .43, z), .012, .012, 'wine', 5)
        for sign in (-1, 1):
            m.tube((x, y + .194 * sign, z), (x, y + .235 * sign, z), .103, .098, 'wood', 8)
        m.tube((x, y - .30, z), (x, y - .49, z), .024, .046, 'pink', 6)
        lit('Lantern ' + str(i + 1), (x, y, z), (.435, .48, .435), col, 1.28)


def build_house(s, parent, lit):
    home = s.group('Last house on the block', parent)
    shell = geo.Mesh('TwinGables', 'Clapboard siding, layered shingled gables, divided windows and chimney.')
    terrace = geo.Mesh('GarageTerrace', 'Roof deck with iron rails and a striped towel over the edge.')
    stage = geo.Mesh('SunsetPorch', 'Timber canopy, paper lanterns and a cut-paper sunset behind the kit.')
    amber = geo.Mesh('KitchenGlass', 'Warm light from downstairs and the attic.')
    coral = geo.Mesh('BedroomGlass', 'Rose-coloured upstairs party light.')
    lagoon = geo.Mesh('LoftGlass', 'Blue party light in the room above the garage.')
    rope = geo.Mesh('EaveLights', 'Bulbs clipped to fascia and terrace rail.')
    _gable(shell, rope, -6.58, 5.66, 8.27, 6.92, 3.25)
    _gable(shell, rope, -12.24, -6.58, 7.86, 6.11, 2.36)
    shell.box((-5.26, 8.27, 11.0), (.99, 3.29, 1.13), 'wine')
    for y in (9.62, 9.91):
        shell.box((-5.26, y, 11.0), (1.16, .13, 1.31), 'slate')
    for x in (-5.46, -5.03):
        shell.tube((x, 9.96, 11.0), (x, 10.33, 11.0), .19, .16, 'wood_light', 8)
    _round_window(shell, amber, -.46, 8.47, 8.27, .62)
    _round_window(shell, amber, -9.41, 6.97, 7.86, .385)
    _window(shell, amber, -9.41, 1.86, 7.86, 3.40, 1.74, 3, 5)
    _window(shell, coral, -9.41, 4.60, 7.86, 3.03, 1.56, 3)
    _window(shell, amber, -4.75, 1.88, 8.27, 2.22, 1.86, 2, 2)
    _window(shell, lagoon, 4.29, 1.89, 8.27, 1.75, 1.65, 2, 5)
    # Keep the upstairs windows above the pergola, with the party visible
    # through the double sash directly beneath the round attic window.
    _window(shell, amber, -3.87, 5.21, 8.27, 1.23, 1.54, 1, 4)
    _window(shell, lagoon, -.46, 5.21, 8.27, 2.60, 1.54, 2)
    _window(shell, amber, 4.13, 5.21, 8.27, 1.23, 1.54, 1)
    _terrace(terrace, rope)
    _window(terrace, lagoon, 8.985, 4.09, 8.12, 4.44, 1.26, 4)
    _mural(stage, amber, coral)
    _pergola(stage, lit)
    for m in (shell, terrace, stage):
        mesh_file(m, False)
        s.prop(m.name, home, LOCAL + m.name + '.obj', (0, 0, 0))
    for m, col, power in [(amber, AMBER, .80), (coral, CORAL, .86), (lagoon, LAGOON, .61),
                          (rope, (1, .65, .31), 2.12)]:
        mesh_file(m, False)
        part = {'CastShadows': False, 'Material': {
            'Type': 'StandardMaterial', 'DiffuseColor': col, 'Roughness': .93,
            'EmissiveColor': col, 'EmissiveIntensity': power}}
        s.entity(m.name, home).add({'Type': 'Model', 'ModelPath': LOCAL + m.name + '.obj',
                                    'Compact': True, 'Parts': {f'{m.name}.obj#0/{m.name}#0/@#0': part}})
    _silhouettes(s, home)
