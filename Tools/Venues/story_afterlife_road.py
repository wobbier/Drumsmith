"""Kickstart's highway furniture. Bake repeated details into one OBJ per material
and road section, so even the moving signs and lights have few transforms.
"""
import story_afterlife_art as A
from venuegen import look_rotation


# Source rectangles in Art/Venues/StoryHighway/Signs.png, from its top left.
PANELS = {
    'Billboard': (4, 4, 752, 360), 'BillboardHell': (4, 376, 752, 360),
    'RoadWork': (768, 4, 252, 252), 'MileMarker': (789, 320, 198, 264),
    'East': (4, 760, 500, 180), 'West': (520, 760, 500, 180),
}


def panel(m, name, centre, width, height, reverse=False):
    """Looking up the road (+z), text reads from -x to +x. Reverse for traffic coming back."""
    x, y, z = centre
    u, v, w, h = PANELS[name]
    side = -1 if reverse else 1
    corners = ((0, 1), (1, 1), (1, 0), (0, 0))
    if name == 'RoadWork':
        corners = ((0, .5), (.5, 1), (1, .5), (.5, 0))
    m.face([(x + side * (a - .5) * width, y + (.5 - b) * height, z) for a, b in corners],
           uvs=[((u + .5 + a * (w - 1)) / 1024, 1 - (v + .5 + b * (h - 1)) / 1024) for a, b in corners],
           outward=(0, 0, -side))


def signs(s, parent, venue, name, build, at, yaw=0, glow=1.0):
    return A.model(s, parent, name, A.prop(venue, name, build, 'HighwaySigns'), at, (0, yaw, 0),
                   material=A.mat(venue, 'HighwaySigns', glow=(1, 1, 1), power=glow), shadows=False)


def road_lines(s, parent, venue, z, torn_z):
    """Six 16 m repeats. Flatten the right-hand delineators at the torn guardrail."""
    def paint(m):
        for side in (-1, 1):
            for x, width, ink in ((10.625, .15, 'paper'), (.14, .12, 'gold')):
                m.grid(side * x - width / 2, side * x + width / 2, 0, 96, 1, 1, lambda x, z: .01, ink)
            for k in range(0, 96, 16):
                m.grid(side * 5.4 - .07, side * 5.4 + .07, k, k + 4, 1, 1, lambda x, z: .012, 'paper')

    flattened = {k for k in range(8, 96, 16) if torn_z is not None and abs(z + k - torn_z) < 10}

    def reflectors(m):
        for k in range(8, 96, 16):
            for side in (-1, 1):
                # Flush lane studs and a white paddle with an amber reflective band.
                x = 11.6 * side
                m.box((side * 5.4, .024, k), (.16, .048, .23), 'lamp', taper=.65)
                if side < 0 or k not in flattened:
                    m.box((x, .49, k), (.12, 1.06, .05), 'post', taper=.8)
                    m.box((x, .87, k), (.12, .22, .064), 'fire')
    A.model(s, parent, 'Lines', A.prop(venue, 'Lines96', paint), (0, 0, z), shadows=False)
    model = 'Reflectors96' + ('Torn' if flattened else '')
    A.model(s, parent, 'Reflectors', A.prop(venue, model, reflectors), (0, 0, z),
            material=A.mat(venue, glow=(1, .76, .46), power=1.1), shadows=False)


def poles(s, parent, venue, rows=range(-5, 7)):
    """A pair of tapered, curved davit poles with separate glowing lenses."""
    def pair(m):
        for side in (-1, 1):
            x = 13 * side
            m.lathe((x, 0, 0), [(.36, -.15), (.36, .38), (.25, .51)], 'post', 6)
            m.tube([(x, .5, 0), (x, 8.25, 0), (x - .19 * side, 9.05, 0), (x - .75 * side, 9.68, 0),
                    (x - 1.55 * side, 9.98, 0), (x - 2.8 * side, 9.98, 0)],
                   [.17, .11, .105, .10, .095, .09], 'rail', 6, caps=False)
            m.box((x, .65, 0), (.36, .22, .36), 'steel_dark')
            m.box((10.2 * side, 9.92, 0), (1.1, .26, .56), 'steel_dark', taper=.72)
            m.box((10.2 * side, 9.8, 0), (1.14, .07, .58), 'rail')

    def lenses(m):
        for x in (-10.2, 10.2):
            m.box((x, 9.71, 0), (.84, .13, .42), 'lamp', taper=1.16)

    # A 48 m scroll always leaves at least 240 m of poles in each direction.
    for k in rows:
        z = k * 48
        A.model(s, parent, 'Street lights', A.prop(venue, 'StreetLights', pair), (0, 0, z), shadows=False)
        A.model(s, parent, 'Lamp lenses', A.prop(venue, 'StreetLenses', lenses), (0, 0, z),
                material=A.mat(venue, glow=(1, .8, .5), power=8), shadows=False)
        for x in (-10.2, 10.2):
            A.glow_card(s, parent, venue, 'Lamp glare', (x, 9.6, z), 1.6, (1, .75, .4), 2.5, (90, 0, 0))
            if -2 <= k <= 3:
                s.light('Pole light', parent, (x, 9.5, z), 'Spot', (1, .78, .5), 1500, 28, rot=(90, 0, 0), inner=32, outer=58)


def overpass(m):
    """A steel girder span with a concrete deck, crash barriers, bearings and flared piers.
    Everything across the camera corridor is at least 9.8 m above the road.
    """
    m.box((0, 11.42, 0), (68, .46, 9.6), 'post')
    m.box((0, 11.65, 0), (68, .04, 8.6), 'soot')
    for z in (-3.6, -.12, .12, 3.6):
        m.box((0, 11.68, z), (68, .02, .11), 'gold' if abs(z) < 1 else 'paper')
    for z in (-4, -2, 0, 2, 4):
        m.box((0, 10.7, z), (68, 1.05, .19), 'steel_dark')
        for y in (10.16, 11.14):
            m.box((0, y, z), (68, .12, .62), 'rail')
    for side in (-1, 1):
        x = 14.6 * side
        m.box((x, .46, 0), (1.58, 1.1, 8.8), 'post')
        for dz in (-2.7, 2.7):
            m.box((x, 4.3, dz), (1.28, 7.8, 1.33), 'post')
            m.box((x, 8.65, dz), (1.28, 1.25, 1.33), 'post', taper=1.65)
        m.box((x, 9.57, 0), (2.15, .72, 9.2), 'rail')
        for dz in (-4, -2, 0, 2, 4):
            m.box((x, 10, dz), (.83, .23, .68), 'rubber')
        # Abutments beyond the rails. Sloped wing walls carry the road into the woods.
        m.box((25.8 * side, 4.94, 0), (16.6, 10.34, 12.5), 'stone_dark', taper=.85)
        m.box((18.65 * side, 5, 0), (1.3, 10.2, 10.4), 'post')
        z = side * 4.52
        m.box((0, 11.94, z), (68, .64, .56), 'post')
        m.box((0, 12.56, z), (68, .13, .12), 'chrome')
        for i in range(-32, 33, 4):
            m.box((i, 12.4, z), (.09, .38, .09), 'steel')
            m.box((i, 10.67, side * 4.18), (.12, .91, .34), 'steel')
        m.box((-side * 5.45, 11.31, side * 4.94), (7.35, 2.72, .31), 'steel_dark')
    for x in (-7, 0, 7):
        m.box((x, 10, 0), (.62, .25, 6.25), 'steel_dark')


def bridges(s, parent, venue):
    def directions(m):
        panel(m, 'East', (5.45, 11.31, -5.12), 7.2, 2.6)
        panel(m, 'West', (-5.45, 11.31, 5.12), 7.2, 2.6, reverse=True)

    def lamps(m):
        for x in (-7, 0, 7):
            m.box((x, 9.85, 0), (.42, .10, 6), 'lamp')

    # 384 m loop. The middle span carries the moving pool of light through the pass.
    for k in (-1, 0, 1):
        at = (0, 0, k * 384 + 120)
        A.model(s, parent, 'Overpass', A.prop(venue, 'Overpass', overpass), at, shadows=False)
        signs(s, parent, venue, 'Directions', directions, at, glow=.95)
        A.model(s, parent, 'Bridge lamps', A.prop(venue, 'BridgeLamps', lamps), at,
                material=A.mat(venue, glow=(1, .93, .75), power=6.5), shadows=False)
        if k == 0:
            s.light('Bridge light', parent, (0, 9.6, at[2]), 'Point', (1, .92, .75), 1350, 19)


def roadside_sign(s, parent, venue, at, work=False):
    name = 'RoadWork' if work else 'MileMarker'
    w, h = (3, 3) if work else (.9, 1.2)

    def frame(m):
        m.box((0, -at[1] / 2, .16), (.105, at[1] + .15, .09), 'rail')
        if work:
            m.box((0, 0, .05), (2.14, 2.14, .09), 'steel', euler=(0, 0, 45))
            m.box((0, -at[1] + .065, .15), (1.15, .2, .93), 'rubber', taper=.8)
        else:
            m.box((0, 0, .05), (.94, 1.24, .09), 'steel')
        for dy in (-.27, .27):
            m.box((0, dy * h, .115), (.65 * w, .09, .05), 'post')
    A.model(s, parent, name + ' frame', A.prop(venue, name + 'Frame', frame), at, shadows=False)
    signs(s, parent, venue, name + 'Face', lambda m: panel(m, name, (0, 0, 0), w, h), at, glow=.95 if work else .65)


def billboard(s, parent, venue, at, face='Billboard', lamps=True):
    """A panel on a cantilevered steel frame. Three floodlights sit on the service walk."""
    def frame(m):
        m.box((0, 0, .19), (15.32, 7.52, .32), 'steel_dark')
        for x in (-5, 0, 5):
            m.lathe((x, 0, .7), [(.29, -at[1] - .18), (.29, -3.8), (.26, 3.7)], 'steel', 8)
            m.box((x, -3.87, -.62), (.12, .14, 3.32), 'steel')
            m.box((x, -3.66, -2.12), (.88, .43, .28), 'steel_dark', euler=(-24, 0, 0))
            m.box((x, -3.54, -1.98), (.78, .32, .12), 'lamp', euler=(-24, 0, 0))
        for y in (-3.6, 0, 3.6):
            m.box((0, y, .46), (15.36, .18, .28), 'rail')
        for i in range(-3, 3):
            m.tube([(i * 2.5, -3.5, .6), ((i + .5) * 2.5, 3.5, .6), ((i + 1) * 2.5, -3.5, .6)], .08, 'steel', 4, caps=False)
        m.box((0, -3.86, -.49), (15.6, .12, 1.47), 'post')

    yaw = 25
    body = 'BillboardFrame' if lamps else 'PassingBillboardFrame'
    A.model(s, parent, 'Billboard frame', A.prop(venue, body, frame), at, (0, yaw, 0), shadows=False)
    signs(s, parent, venue, face + 'Face', lambda m: panel(m, face, (0, 0, 0), 15, 7.2), at, yaw, 1.1 if lamps else 2.1)
    if lamps:
        for x in (-5, 0, 5):
            light = A.add(at, A.rot((x, -3.5, -1.83), (0, yaw, 0)))
            target = A.add(at, A.rot((x, 0, 0), (0, yaw, 0)))
            s.light('Billboard lamp', parent, light, 'Spot', (1, .95, .85), 300, 14, rot=look_rotation(light, target), inner=30, outer=55)
