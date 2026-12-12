"""The Hall's architecture and props as meshes (StoryEventHorizon). Venue metres throughout."""
import math
import random

from story_event_horizon_mesh import Mesh, add, cross, dot, mul, sub, unit

HALL_C = (0.0, 0.0, -2.0)   # the rotunda's centre on the floor
HALL_R = 27.0               # the wall's radius
WINDOW_HALF = 58.0          # degrees either side of +z that are glass (the back, behind the band)
TOP_Y = 34.0                # the ring beam the dome sits on
OCULUS_Y, OCULUS_R = 46.0, 7.0
STAGE_C, STAGE_R, STAGE_H = (0.0, 0.0, 6.0), 9.5, 0.6
RISER_C, RISER_R, RISER_H = (0.0, 0.0, 7.3), 2.7, 0.4
FLOOR_RINGS = (0.0, 9.0, 14.0, 19.5, HALL_R + 0.6)   # the floor's rings of tiles, as radii from HALL_C
WINDOW_STOREYS = (0.0, 12.0, 22.0, TOP_Y)           # the great window's transoms: its columns and mullions are in lengths between them


def at(theta_deg, r, y, c=HALL_C):
    t = math.radians(theta_deg)
    return (c[0] + r * math.sin(t), y, c[2] + r * math.cos(t))


def hall():
    """The rotunda as Contact pulls it apart (make_story_event_horizon,
    story_event_horizon_beyond): the floor and the shell. (The stage is stage().)"""
    floor = Mesh('HallFloor', 'The rotunda\'s floor, its brass inlay and the deck out to the window.')
    shell = Mesh('HallShell', 'The rotunda\'s shell: gallery walls, columns, window frame, dome ribs and the side galleries.')
    # Floor and its brass inlay. (In rings, FLOOR_RINGS: Contact breaks it up into tiles of them,
    # story_event_horizon_beyond.split_hall, and a face goes with the tile its middle is over.)
    m = floor
    m.tube((HALL_C[0], -0.4, HALL_C[2]), (HALL_C[0], 0.0, HALL_C[2]), HALL_R + 0.6, HALL_R + 0.6, 'marble_dark', 64, caps=False)
    for r0, r1 in zip(FLOOR_RINGS[:-1], FLOOR_RINGS[1:]):
        m.annulus((HALL_C[0], 0.0, HALL_C[2]), (0, 1, 0), r0, r1, 'marble_dark', 64, both=False)
        m.annulus((HALL_C[0], -0.4, HALL_C[2]), (0, -1, 0), r0, r1, 'marble_dark', 64, both=False)
    for r, w in ((6.0, 0.18), (12.5, 0.22), (19.0, 0.26), (24.5, 0.3)):
        m.annulus(add(HALL_C, (0, 0.012, 0)), (0, 1, 0), r, r + w, 'brass', 96, both=False)
    for k in range(16):  # compass spokes in the floor, a length to each ring of tiles
        for r0, r1 in ((6.2, 9.0), (9.0, 14.0), (14.0, 19.5), (19.5, 24.5)):
            a, b = at(k * 22.5, r0, 0.01), at(k * 22.5, r1, 0.01)
            d = unit(sub(b, a)); n = (d[2] * 0.06, 0, -d[0] * 0.06)
            m.face([add(a, n), sub(a, n), sub(b, n), add(b, n)], 'brass_dark', (0, 1, 0))
    # The deck behind the stage, out to the window.
    m = floor
    m.tube((0, 0, 14.5), (0, 0.3, 14.5), 10.5, 10.5, 'hull', 40)
    m = shell
    # Columns all the way round; between them a lower gallery wall except at the window.
    for k in range(24):
        th = -180 + k * 15 + 7.5
        if abs(th) < WINDOW_HALF:
            # (The window's columns in its storeys: Contact tears the window out a storey at a time.)
            for y0, y1 in zip(WINDOW_STOREYS[:-1], WINDOW_STOREYS[1:]):
                m.tube(at(th, HALL_R, y0), at(th, HALL_R, y1), 0.55 - 0.1 * y0 / TOP_Y, 0.55 - 0.1 * y1 / TOP_Y, 'hull_light', 10, caps=False)
        else:
            m.tube(at(th, HALL_R, 0), at(th, HALL_R, TOP_Y), 0.55, 0.45, 'hull', 10)
        m.tube(at(th, HALL_R, 0), at(th, HALL_R, 1.0), 0.8, 0.8, 'brass_dark', 10)
        m.tube(at(th, HALL_R, TOP_Y - 1.2), at(th, HALL_R, TOP_Y), 0.6, 0.85, 'brass', 10)
        m.tube(at(th, HALL_R, 7.6), at(th, HALL_R, 8.2), 0.62, 0.62, 'brass', 10)
    for k in range(48):
        a0, a1 = -180 + k * 7.5, -180 + (k + 1) * 7.5
        mid = (a0 + a1) / 2
        if abs(mid) < WINDOW_HALF:
            # Window: a low sill and transoms of the frame.
            seg(m, a0, a1, HALL_R, 0, 1.2, 0.5, 'hull')
            for y in (12.0, 22.0):
                seg(m, a0, a1, HALL_R, y, y + 0.35, 0.3, 'steel')
            mull = at(mid, HALL_R, 0)
            for y0, y1 in zip(WINDOW_STOREYS[:-1], WINDOW_STOREYS[1:]):
                m.tube(add(mull, (0, max(y0, 1.2), 0)), add(mull, (0, y1, 0)), 0.09, 0.09, 'steel', 6, caps=False)
        else:
            seg(m, a0, a1, HALL_R + 0.3, 0, 7.6, 0.6, 'hull')                 # gallery wall
            seg(m, a0, a1, HALL_R - 0.5, 7.4, 7.7, 0.9, 'brass_dark')          # parapet cap
            seg(m, a0, a1, HALL_R + 0.4, 7.7, 14.0, 0.3, 'navy')               # plaque wall
            seg(m, a0, a1, HALL_R, 14.0, 14.4, 0.5, 'brass_dark')
            for y in (20.0, 26.0):
                seg(m, a0, a1, HALL_R, y, y + 0.3, 0.3, 'steel')
    m.torus((HALL_C[0], TOP_Y + 0.4, HALL_C[2]), (0, 1, 0), HALL_R, 0.8, 0.45, 'brass', 96, inner_ink='brass_dark')
    # Dome ribs to the oculus.
    for k in range(24):
        th = -180 + k * 15 + 7.5
        prev = at(th, HALL_R, TOP_Y + 0.6)
        for i in range(1, 9):
            t = i / 8
            r = HALL_R + (OCULUS_R - HALL_R) * math.sin(t * math.pi / 2)
            y = TOP_Y + (OCULUS_Y - TOP_Y) * (1 - math.cos(t * math.pi / 2)) ** 0.8
            p = at(th, r, y)
            m.tube(prev, p, 0.28, 0.24, 'hull', 6)
            prev = p
    m.torus((HALL_C[0], OCULUS_Y, HALL_C[2]), (0, 1, 0), OCULUS_R, 0.6, 0.5, 'brass', 48)
    # Side galleries (the upper bowl) with stepped tiers for the inductees' guests.
    for side in (-1, 1):
        for x0, y in ((17.6, 3.2), (19.6, 4.0), (21.6, 4.8)):
            m.box((side * (x0 + 26.0) / 2, y / 2, -7.5), (26.0 - x0, y, 17.0), 'hull')
        m.box((side * 17.45, 3.75, -7.5), (0.25, 1.1, 17.0), 'brass_dark')
        m.box((side * 17.45, 4.33, -7.5), (0.4, 0.08, 17.1), 'brass')
    return [floor, shell]



# ---- the stage, in the layers it comes apart in --------------------------------------------
DECK_RINGS = (0.0, 3.3, 6.5, STAGE_R - 0.35)     # the deck's rings of tiles, as radii from STAGE_C
DECK_TILES = (6, 10, 14)                         # tiles round each ring
RIM_ARCS = 14
JOISTS = 14
FOOTING = ((STAGE_R - 0.1, STAGE_R - 2.2, -0.05, -1.1, 'steel_dark', 8), (STAGE_R - 2.2, STAGE_R - 5.6, -1.1, -2.6, 'marble_dark', 7),
           (STAGE_R - 5.6, 0.6, -2.6, -4.4, 'steel_dark', 5))


def _arc(m, c, a0, a1, r0, r1, y0, y1, ink, steps=3, top=None, under=None):
    """A solid slice of a ring about the vertical through c: bearings a0 to a1 (degrees from +z),
    radii r0 to r1, heights y0 to y1."""
    pts = lambda r, y: [at(a0 + (a1 - a0) * i / steps, r, y, c) for i in range(steps + 1)]
    lo0, lo1, hi0, hi1 = pts(r0, y0), pts(r1, y0), pts(r0, y1), pts(r1, y1)
    for i in range(steps):
        if r0 > 0:
            m.face([hi0[i], hi0[i + 1], hi1[i + 1], hi1[i]], top or ink, (0, 1, 0))
            m.face([lo0[i], lo0[i + 1], lo1[i + 1], lo1[i]], under or ink, (0, -1, 0))
            mid = at((a0 + a1) / 2, (r0 + r1) / 2, 0, c)
            m.face([lo0[i], lo0[i + 1], hi0[i + 1], hi0[i]], under or ink, sub((c[0], 0, c[2]), (mid[0], 0, mid[2])))
        else:
            m.face([hi0[0], hi1[i], hi1[i + 1]], top or ink, (0, 1, 0))
            m.face([lo0[0], lo1[i], lo1[i + 1]], under or ink, (0, -1, 0))
        mid = at((a0 + a1) / 2, r1, 0, c)
        m.face([lo1[i], lo1[i + 1], hi1[i + 1], hi1[i]], ink, sub((mid[0], 0, mid[2]), (c[0], 0, c[2])))
    for a, sign in ((a0, -1), (a1, 1)):
        side = [at(a, r0, y0, c), at(a, r1, y0, c), at(a, r1, y1, c), at(a, r0, y1, c)]
        t = math.radians(a)
        m.face(side, under or ink, (sign * math.cos(t), 0, -sign * math.sin(t)))


def stage():
    """The stage dais and the drum riser as the pieces Contact tears them into, layer under
    layer: the rim, the deck's tiles, the joists and ring beams under them, what is stored under
    the stage, its footings, and the riser. Returns (meshes, pieces): each piece is
    (mesh file, layer, pivot, radius, bearing from STAGE_C, its distance out from it), the mesh
    in venue space where it stands."""
    meshes, pieces = [], []
    sx, _, sz = STAGE_C

    def piece(m, layer, pivot, radius):
        meshes.append(m)
        pieces.append((m.name + '.obj', layer, tuple(round(v, 3) for v in pivot), radius,
                       math.degrees(math.atan2(pivot[0] - sx, pivot[2] - sz)), math.hypot(pivot[0] - sx, pivot[2] - sz)))

    # The rim: the dais's wall and its two brass bands, in arcs.
    for k in range(RIM_ARCS):
        a0, a1 = k * 360.0 / RIM_ARCS, (k + 1) * 360.0 / RIM_ARCS
        m = Mesh(f'StageRim_{k:02}', 'An arc of the stage dais\'s rim.')
        _arc(m, STAGE_C, a0, a1, STAGE_R - 0.35, STAGE_R, 0.0, STAGE_H, 'hull', top='brass_dark')
        _arc(m, STAGE_C, a0, a1, STAGE_R - 0.04, STAGE_R + 0.1, STAGE_H - 0.1, STAGE_H + 0.03, 'brass')
        _arc(m, STAGE_C, a0, a1, STAGE_R - 0.03, STAGE_R + 0.13, 0.0, 0.16, 'brass_dark')
        piece(m, 'rim', at((a0 + a1) / 2, STAGE_R - 0.15, STAGE_H / 2, STAGE_C), 2.3)
    # The deck: navy boards over a steel pan, in three rings of tiles.
    for ring, (r0, r1) in enumerate(zip(DECK_RINGS[:-1], DECK_RINGS[1:])):
        n = DECK_TILES[ring]
        for k in range(n):
            a0, a1 = k * 360.0 / n + 11.0 * ring, (k + 1) * 360.0 / n + 11.0 * ring
            m = Mesh(f'StageDeck_{ring}_{k:02}', 'A tile of the stage\'s deck.')
            _arc(m, STAGE_C, a0, a1, r0, r1, STAGE_H - 0.09, STAGE_H + 0.004, 'steel_dark', top='navy', under='steel_dark')
            piece(m, f'deck{ring}', at((a0 + a1) / 2, (r0 + r1) / 2 if r0 > 0 else r1 * 0.6, STAGE_H - 0.04, STAGE_C), 0.55 * (r1 - r0) + 0.9)
    # Under the deck: joists out from a hub, in two lengths, and two ring beams in arcs.
    for k in range(JOISTS):
        a = (k + 0.5) * 360.0 / JOISTS
        for part, (r0, r1) in enumerate(((0.9, 4.9), (4.9, STAGE_R - 0.4))):
            m = Mesh(f'StageJoist_{part}_{k:02}', 'A joist under the stage\'s deck.')
            p0, p1 = at(a, r0, STAGE_H - 0.22, STAGE_C), at(a, r1, STAGE_H - 0.22, STAGE_C)
            d = unit(sub(p1, p0)); n = (d[2] * 0.07, 0, -d[0] * 0.07)
            for dy, w in ((0.11, 1.6), (0.0, 0.45), (-0.11, 1.6)):   # an I-beam: flange, web, flange
                h = 0.02 if w > 1 else 0.1
                quad = lambda y0, y1, wd: [(q[0], q[1] + y, q[2]) for q, y in ((add(p0, mul(n, wd)), y0), (add(p1, mul(n, wd)), y0), (add(p1, mul(n, wd)), y1), (add(p0, mul(n, wd)), y1))]
                for sgn in (1, -1):
                    m.face(quad(dy - h, dy + h, sgn * w), 'steel', mul(n, sgn))
                m.face([add(add(p0, mul(n, w)), (0, dy + h, 0)), add(add(p1, mul(n, w)), (0, dy + h, 0)), add(sub(p1, mul(n, w)), (0, dy + h, 0)), add(sub(p0, mul(n, w)), (0, dy + h, 0))], 'steel', (0, 1, 0))
                m.face([add(add(p0, mul(n, w)), (0, dy - h, 0)), add(add(p1, mul(n, w)), (0, dy - h, 0)), add(sub(p1, mul(n, w)), (0, dy - h, 0)), add(sub(p0, mul(n, w)), (0, dy - h, 0))], 'steel_dark', (0, -1, 0))
            piece(m, f'joist{part}', mul(add(p0, p1), 0.5), 0.5 * (r1 - r0) + 0.2)
    for ring, r in enumerate((4.9, STAGE_R - 0.5)):
        for k in range(8):
            a0, a1 = k * 45.0, (k + 1) * 45.0
            m = Mesh(f'StageBeam_{ring}_{k}', 'An arc of a ring beam under the stage.')
            _arc(m, STAGE_C, a0, a1, r - 0.09, r + 0.09, STAGE_H - 0.42, STAGE_H - 0.1, 'steel', steps=4)
            piece(m, f'beam{ring}', at((a0 + a1) / 2, r, STAGE_H - 0.26, STAGE_C), 0.42 * r + 0.3)
    m = Mesh('StageHub', 'The hub the stage\'s joists meet at.')
    m.tube((sx, 0.0, sz), (sx, STAGE_H - 0.1, sz), 0.9, 0.9, 'steel_dark', 12)
    piece(m, 'hub', (sx, 0.25, sz), 1.2)
    # Stored under the stage: road cases, sub cabinets, cable drums, a spare kick, lighting truss.
    rnd = random.Random(2207)
    stored = []
    for k in range(18):
        for _ in range(40):
            a, r = rnd.uniform(0, 360), rnd.uniform(2.0, STAGE_R - 1.7)
            p = at(a, r, 0.0, STAGE_C)
            if all(math.dist(p, q) > 1.5 for q in stored):
                stored.append(p)
                break
    for k, p in enumerate(stored):
        kind = k % 4
        m = Mesh(f'StageStore_{k:02}', 'Something stored under the stage.')
        yaw = rnd.uniform(0, 90)
        if kind == 0:      # a road case: black, brass corners and catches
            w, h, d = rnd.uniform(0.7, 1.2), 0.42, rnd.uniform(0.5, 0.8)
            m.box(add(p, (0, h / 2 + 0.02, 0)), (w, h, d), 'black', yaw)
            for ex in (-1, 1):
                m.box(add(p, (0, h / 2 + 0.02, 0)), (w + 0.02, 0.05, d + 0.02), 'steel', yaw)
            m.box(add(p, (0, h + 0.03, 0)), (w * 0.3, 0.02, d * 0.2), 'brass', yaw)
            size = 0.8
        elif kind == 1:    # a sub cabinet on its side
            m.box(add(p, (0, 0.24, 0)), (1.0, 0.46, 0.6), 'rubber', yaw)
            m.box(add(p, (0, 0.24, 0)), (0.82, 0.36, 0.62), 'steel_dark', yaw)
            size = 0.75
        elif kind == 2:    # a cable drum lying flat
            m.tube(add(p, (0, 0.02, 0)), add(p, (0, 0.08, 0)), 0.42, 0.42, 'walnut', 12)
            m.tube(add(p, (0, 0.08, 0)), add(p, (0, 0.34, 0)), 0.28, 0.28, 'rubber', 12)
            m.tube(add(p, (0, 0.34, 0)), add(p, (0, 0.4, 0)), 0.42, 0.42, 'walnut', 12)
            size = 0.6
        else:              # a length of lighting truss
            t = math.radians(yaw)
            d = (math.sin(t), 0, math.cos(t))
            for ox, oy in ((-0.13, 0.08), (0.13, 0.08), (-0.13, 0.34), (0.13, 0.34)):
                o = (d[2] * ox, oy, -d[0] * ox)
                m.tube(add(add(p, o), mul(d, -0.9)), add(add(p, o), mul(d, 0.9)), 0.025, 0.025, 'hull_light', 5)
            for i in range(6):
                q = add(p, mul(d, -0.9 + 0.36 * i))
                m.tube(add(q, (d[2] * -0.13, 0.08, d[0] * 0.13)), add(add(q, mul(d, 0.36 if i < 5 else 0)), (d[2] * 0.13, 0.34, -d[0] * 0.13)), 0.014, 0.014, 'hull_light', 4)
            size = 1.0
        piece(m, 'store', add(p, (0, 0.25, 0)), size)
    # The footings, out of sight until the floor is pulled from round the dais: three tiers of
    # them, torn, in sectors.
    for tier, (r_top, r_bottom, y_top, y_bottom, ink, n) in enumerate(FOOTING):
        for k in range(n):
            a0, a1 = k * 360.0 / n + 17.0 * tier, (k + 1) * 360.0 / n + 17.0 * tier
            m = Mesh(f'StageFooting_{tier}_{k}', 'A piece of the footing under the stage dais.')
            steps = 2
            for i in range(steps):
                b0, b1 = a0 + (a1 - a0) * i / steps, a0 + (a1 - a0) * (i + 1) / steps
                top0, top1 = at(b0, r_top, y_top, STAGE_C), at(b1, r_top, y_top, STAGE_C)
                bot0, bot1 = at(b0, r_bottom, y_bottom, STAGE_C), at(b1, r_bottom, y_bottom, STAGE_C)
                mid = at((b0 + b1) / 2, 1.0, 0, STAGE_C)
                m.face([top0, top1, bot1, bot0], ink, sub((mid[0], 0, mid[2]), (sx, 0, sz)))
                m.face([(sx, y_top, sz), top0, top1], ink, (0, 1, 0))
                m.face([(sx, y_bottom, sz), bot0, bot1], 'black', (0, -1, 0))
            for a in (a0, a1):
                m.quad2([(sx, y_top, sz), at(a, r_top, y_top, STAGE_C), at(a, r_bottom, y_bottom, STAGE_C), (sx, y_bottom, sz)], 'marble_dark')
            piece(m, f'footing{tier}', at((a0 + a1) / 2, (r_top + r_bottom) / 3, (y_top + y_bottom) / 2, STAGE_C), 0.5 * r_top + 0.6)
    # The drum riser: its carpet in wedges, its wall in arcs, the frame under it.
    rx, _, rz = RISER_C
    top = STAGE_H + RISER_H
    for k in range(6):
        a0, a1 = k * 60.0, (k + 1) * 60.0
        m = Mesh(f'StageRiserTop_{k}', 'A wedge of the drum riser\'s top.')
        _arc(m, RISER_C, a0, a1, 0.0, RISER_R - 0.08, top - 0.06, top + 0.004, 'steel_dark', top='carpet', under='steel_dark', steps=4)
        piece(m, 'riser_top', at((a0 + a1) / 2, RISER_R * 0.6, top - 0.03, RISER_C), 1.6)
        m = Mesh(f'StageRiserRim_{k}', 'An arc of the drum riser\'s wall.')
        _arc(m, RISER_C, a0, a1, RISER_R - 0.08, RISER_R, STAGE_H, top, 'steel_dark', steps=4)
        _arc(m, RISER_C, a0, a1, RISER_R - 0.03, RISER_R + 0.07, top - 0.07, top + 0.03, 'brass', steps=4)
        piece(m, 'riser_rim', at((a0 + a1) / 2, RISER_R - 0.04, STAGE_H + RISER_H / 2, RISER_C), 1.5)
    m = Mesh('StageRiserFrame', 'The frame under the drum riser.')
    for k in range(6):
        p = at(k * 60.0 + 30.0, RISER_R - 0.5, STAGE_H, RISER_C)
        m.tube(p, add(p, (0, RISER_H - 0.07, 0)), 0.05, 0.05, 'steel', 6)
        q = at((k + 1) * 60.0 + 30.0, RISER_R - 0.5, STAGE_H, RISER_C)
        m.tube(add(p, (0, RISER_H - 0.1, 0)), add(q, (0, RISER_H - 0.1, 0)), 0.035, 0.035, 'steel', 5)
        m.tube(add(p, (0, RISER_H - 0.1, 0)), (rx, STAGE_H + RISER_H - 0.1, rz), 0.035, 0.035, 'steel', 5)
    piece(m, 'riser_frame', (rx, STAGE_H + RISER_H / 2, rz), 2.4)
    return meshes, pieces


def seg(m, a0, a1, r, y0, y1, depth, ink):
    """A wall panel between two angles around the hall (a flat chord), depth thick."""
    p0, p1 = at(a0, r, 0), at(a1, r, 0)
    mid = mul(add(p0, p1), 0.5)
    inward = unit(sub((HALL_C[0], 0, HALL_C[2]), mid))
    q0, q1 = add(p0, mul(inward, depth)), add(p1, mul(inward, depth))
    c = (mid[0] + inward[0] * depth / 2, (y0 + y1) / 2, mid[2] + inward[2] * depth / 2)
    quads = [[(p0[0], y0, p0[2]), (p1[0], y0, p1[2]), (p1[0], y1, p1[2]), (p0[0], y1, p0[2])],
             [(q0[0], y0, q0[2]), (q1[0], y0, q1[2]), (q1[0], y1, q1[2]), (q0[0], y1, q0[2])],
             [(p0[0], y1, p0[2]), (p1[0], y1, p1[2]), (q1[0], y1, q1[2]), (q0[0], y1, q0[2])],
             [(p0[0], y0, p0[2]), (p1[0], y0, p1[2]), (q1[0], y0, q1[2]), (q0[0], y0, q0[2])],
             [(p0[0], y0, p0[2]), (q0[0], y0, q0[2]), (q0[0], y1, q0[2]), (p0[0], y1, p0[2])],
             [(p1[0], y0, p1[2]), (q1[0], y0, q1[2]), (q1[0], y1, q1[2]), (p1[0], y1, p1[2])]]
    for q in quads:
        mq = mul(tuple(map(sum, zip(*q))), 0.25)
        m.face(q, ink, sub(mq, c))


# ---- outside the window: what the hole takes first -----------------------------------------
BOOM_ROOT = (17.5, 1.5, 21.5)                # where a boom is footed, outside the window wall (x mirrored for the other)
BOOM_TIP = (25.0, 17.0, 62.0)                # ...and its tip, out toward the hole
BOOM_BAYS = 8
BOOM_PANELS = (2, 3, 4, 5, 6, 7)             # the bays that carry a radiator panel
BOOM_TANKS = (1, 4)                          # ...and a tank slung under them
WALK_ARCS = 9                                # the walkway round the outside of the sill, in arcs


def boom_frame(side):
    """A boom's root and tip, its axis, and two unit vectors square to it: outboard and up."""
    root = (side * BOOM_ROOT[0], BOOM_ROOT[1], BOOM_ROOT[2])
    tip = (side * BOOM_TIP[0], BOOM_TIP[1], BOOM_TIP[2])
    axis = unit(sub(tip, root))
    out = unit(cross((0.0, 1.0, 0.0), axis))
    if out[0] * side < 0:
        out = mul(out, -1.0)
    up = unit(cross(axis, out))
    if up[1] < 0:
        up = mul(up, -1.0)
    return root, tip, axis, out, up


def boom_beacon_at(side):
    """Where the beacon at the end of a boom's mast is."""
    _, tip, axis, _, _ = boom_frame(side)
    return add(tip, mul(axis, 4.7))


def boom_beacon():
    m = Mesh('BoomBeacon', 'The beacon at the end of a boom\'s mast (at the origin: placed, and lit, by the generator).')
    m.sphere((0.0, 0.0, 0.0), 0.15, 'amber', 8, 5)
    return m


def exterior():
    """What is outside the great window, as the pieces the hole strips off before anything
    inside the Hall moves (Contact): two booms reaching from under the window toward the hole
    (a truss in bays, tapering; radiator panels standing off it; tanks slung under it; a beacon
    mast at the tip), and a walkway round the outside of the sill. Returns (meshes, pieces): each
    piece is (mesh file, kind, pivot, radius, side, order): side -1 or 1 for a boom's (0: the
    walkway), order counting in from the boom's tip (the walkway: out from its middle)."""
    meshes, pieces = [], []

    def piece(m, kind, pivot, radius, side, order):
        meshes.append(m)
        pieces.append((m.name + '.obj', kind, tuple(round(v, 3) for v in pivot), radius, side, order))

    for side in (-1, 1):
        tag = 'L' if side < 0 else 'R'
        root, tip, axis, out, up = boom_frame(side)
        length = math.dist(root, tip)
        bay = length / BOOM_BAYS
        girth = lambda t: 1.5 - 0.7 * t / length                        # the truss tapers to its tip
        corner = lambda t, k: add(add(root, mul(axis, t)), add(mul(out, girth(t) * math.cos(math.radians(90 + 120 * k))), mul(up, girth(t) * math.sin(math.radians(90 + 120 * k)))))
        on_axis = lambda t: add(root, mul(axis, t))
        order = 0
        # The mast: past the tip, a yard across it; the beacon at its end is the generator's.
        m = Mesh(f'Boom{tag}_Mast', 'The mast at a boom\'s tip.')
        m.tube(tip, add(tip, mul(axis, 4.6)), 0.14, 0.06, 'hull_light', 6)
        yard = add(tip, mul(axis, 2.2))
        m.tube(add(yard, mul(out, -1.3)), add(yard, mul(out, 1.3)), 0.04, 0.04, 'steel', 5)
        m.tube(add(yard, mul(up, -0.9)), add(yard, mul(up, 0.9)), 0.04, 0.04, 'steel', 5)
        for k in range(3):
            m.tube(corner(length, k), add(tip, mul(axis, 1.2)), 0.07, 0.07, 'steel', 5)
        piece(m, 'mast', add(tip, mul(axis, 2.3)), 2.6, side, order)
        for k in reversed(range(BOOM_BAYS)):
            t0, t1 = k * bay, (k + 1) * bay
            mid = on_axis((t0 + t1) / 2)
            if k in BOOM_PANELS:
                # A radiator panel standing off the truss, outboard, tipped up and down by turns.
                order += 1
                tilt = math.radians(32.0 if k % 2 else -28.0)
                d = add(mul(out, math.cos(tilt)), mul(up, math.sin(tilt)))
                span, wide = 0.84 * bay, 4.2
                c = add(mid, mul(d, girth(t0) + 0.7 + wide / 2))
                pts = [add(c, add(mul(axis, a * span / 2), mul(d, b * wide / 2))) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                n = unit(cross(axis, d))
                m = Mesh(f'Boom{tag}_Panel{k}', 'A radiator panel on a boom.')
                m.face([add(q, mul(n, 0.04)) for q in pts], 'teal', n)
                m.face([add(q, mul(n, -0.04)) for q in pts], 'steel_dark', mul(n, -1.0))
                for a, b in zip(pts, pts[1:] + pts[:1]):
                    m.tube(a, b, 0.06, 0.06, 'hull_light', 5)
                for a in (-0.33, 0.0, 0.33):                                 # ribs across it, and the struts that carry it
                    m.tube(add(c, add(mul(axis, a * span), mul(d, -wide / 2))), add(c, add(mul(axis, a * span), mul(d, wide / 2))), 0.035, 0.035, 'brass', 4)
                for a in (-0.3, 0.3):
                    m.tube(add(mid, mul(axis, a * span)), add(c, add(mul(axis, a * span), mul(d, -wide / 2))), 0.05, 0.05, 'steel', 5)
                piece(m, 'panel', c, 0.5 * math.hypot(span, wide), side, order)
            if k in BOOM_TANKS:
                order += 1
                c = add(mid, mul(up, -(girth(t0) * 0.5 + 0.85)))
                m = Mesh(f'Boom{tag}_Tank{k}', 'A tank slung under a boom.')
                a, b = add(c, mul(axis, -0.32 * bay)), add(c, mul(axis, 0.32 * bay))
                m.tube(a, b, 0.62, 0.62, 'ivory', 12)
                for q in (add(c, mul(axis, -0.2 * bay)), add(c, mul(axis, 0.2 * bay))):
                    m.tube(add(q, mul(axis, -0.06)), add(q, mul(axis, 0.06)), 0.66, 0.66, 'brass', 12)
                    m.tube(q, add(q, mul(up, 0.95)), 0.04, 0.04, 'steel', 5)
                piece(m, 'tank', c, 0.36 * bay + 0.5, side, order)
            order += 1
            m = Mesh(f'Boom{tag}_Bay{k}', 'A bay of a boom\'s truss.')
            for c3 in range(3):
                m.tube(corner(t0, c3), corner(t1, c3), 0.13, 0.13, 'hull_light', 6)
                m.tube(corner(t1, c3), corner(t1, (c3 + 1) % 3), 0.08, 0.08, 'steel', 5)
                m.tube(corner(t0, c3), corner(t1, (c3 + 1) % 3), 0.07, 0.07, 'steel', 5)
                node = corner(t1, c3)
                m.tube(add(node, mul(axis, -0.18)), add(node, mul(axis, 0.18)), 0.22, 0.22, 'brass', 6)
            piece(m, 'bay', mid, bay / 2 + 0.7, side, order)
        # The foot: a bracket on the hull under the window, and a stay back to the wall.
        order += 1
        m = Mesh(f'Boom{tag}_Foot', 'The bracket a boom is footed on.')
        m.box(add(root, (0.0, -0.4, -0.6)), (2.6, 2.4, 3.0), 'hull', -side * 36.0)
        m.box(add(root, (0.0, 0.95, -0.6)), (2.8, 0.2, 3.2), 'brass_dark', -side * 36.0)
        m.tube(add(root, (0.0, 0.6, -1.0)), at(side * 38.0, HALL_R + 0.5, 6.0), 0.12, 0.12, 'steel', 6)
        piece(m, 'foot', add(root, (0.0, -0.2, -0.6)), 2.6, side, order)
    # The walkway round the outside of the sill: a deck on brackets, a rail.
    span = 2 * (WINDOW_HALF - 4.0) / WALK_ARCS
    for k in range(WALK_ARCS):
        a0 = -(WINDOW_HALF - 4.0) + k * span
        a1, mid = a0 + span, a0 + span / 2
        m = Mesh(f'Walkway_{k}', 'An arc of the walkway outside the great window.')
        seg(m, a0, a1, HALL_R + 3.4, -0.3, -0.05, 2.5, 'hull')
        seg(m, a0, a1, HALL_R + 3.4, -0.05, 0.0, 2.5, 'steel_dark')
        seg(m, a0, a1, HALL_R + 3.35, 1.0, 1.08, 0.08, 'brass')
        seg(m, a0, a1, HALL_R + 3.35, 0.5, 0.54, 0.05, 'brass_dark')
        for a in (a0 + 0.4, mid, a1 - 0.4):
            m.tube(at(a, HALL_R + 3.3, 0.0), at(a, HALL_R + 3.3, 1.0), 0.045, 0.045, 'brass_dark', 5)
        m.tube(at(mid, HALL_R + 3.0, -0.3), at(mid, HALL_R + 0.5, -1.9), 0.09, 0.09, 'steel', 6)
        piece(m, 'walk', at(mid, HALL_R + 2.1, 0.2), 3.4, 0, abs(k - WALK_ARCS // 2))
    return meshes, pieces


# ---- rings ---------------------------------------------------------------------------------
RING_R = [11.0, 9.3, 7.6, 5.9, 4.2]          # first (outermost) .. fifth (innermost, over the kit)
RING_W = [0.42, 0.38, 0.33, 0.29, 0.25]      # radial half-width
RING_D = [0.30, 0.27, 0.24, 0.21, 0.18]      # half-depth


RING_ARCS = (12, 10, 8, 8, 6)                # the pieces each ring is bolted together from (and breaks into: Contact)


def _ring_point(t, r, z):
    return (r * math.cos(t), r * math.sin(t), z)


def _ring_block(m, t, r, along, across, z0, z1, ink):
    """A block on a ring at angle t: along the ring by across it, from z0 to z1."""
    c, s = math.cos(t), math.sin(t)
    corner = lambda i, j, z: (c * (r + j * across / 2) - s * i * along / 2, s * (r + j * across / 2) + c * i * along / 2, z)
    mid = (c * r, s * r, (z0 + z1) / 2)
    square = ((-1, -1), (1, -1), (1, 1), (-1, 1))
    quads = [[corner(i, j, z) for i, j in square] for z in (z0, z1)]
    quads += [[corner(i, a, z0 if b < 0 else z1) for a, b in square] for i in (-1, 1)]
    quads += [[corner(a, j, z0 if b < 0 else z1) for a, b in square] for j in (-1, 1)]
    for quad in quads:
        m.face(quad, ink, sub(mul(tuple(map(sum, zip(*quad))), 0.25), mid))


def _ring_arc(m, k, mid):
    """One piece of ring k (0-based), its middle at angle mid round the ring: a stretch of the
    band with a pale edge, a coil housing at its middle, two tick blocks and a bolted flange at
    each end, where it joins the next."""
    R, w, d, n = RING_R[k], RING_W[k], RING_D[k], RING_ARCS[k]
    half = math.pi / n
    steps = max(4, round(96 / n))
    for band_r, band_w, band_d, ink, bore in ((R, w, d, 'brass', 'brass_dark'), (R + w + 0.05, 0.06, d * 0.6, 'brass_pale', 'brass_pale')):
        for i in range(steps):
            t0, t1 = mid - half + 2 * half * i / steps, mid - half + 2 * half * (i + 1) / steps
            out = (math.cos((t0 + t1) / 2), math.sin((t0 + t1) / 2), 0.0)
            corner = lambda t, rr, zz: _ring_point(t, band_r + rr * band_w, zz * band_d)
            m.face([corner(t0, 1, -1), corner(t1, 1, -1), corner(t1, 1, 1), corner(t0, 1, 1)], ink, out)
            m.face([corner(t0, -1, -1), corner(t1, -1, -1), corner(t1, -1, 1), corner(t0, -1, 1)], bore, mul(out, -1))
            m.face([corner(t0, 1, -1), corner(t1, 1, -1), corner(t1, -1, -1), corner(t0, -1, -1)], ink, (0, 0, -1))
            m.face([corner(t0, 1, 1), corner(t1, 1, 1), corner(t1, -1, 1), corner(t0, -1, 1)], ink, (0, 0, 1))
    # Where it breaks: the band's own section, dark, and a flange just inside each end.
    for end, sign in ((mid - half, -1), (mid + half, 1)):
        m.face([_ring_point(end, R + w, -d), _ring_point(end, R + w, d), _ring_point(end, R - w, d), _ring_point(end, R - w, -d)], 'brass_dark',
               (-sign * math.sin(end), sign * math.cos(end), 0.0))
        _ring_block(m, end - sign * 0.07 / R, R, 0.1, 2 * w + 0.14, -d - 0.05, d + 0.05, 'bronze')
    for off in (-0.5, 0.5):
        _ring_block(m, mid + off * half, R, 0.1, w * 0.9, -d - 0.07, -d + 0.01, 'brass_dark')
    c = _ring_point(mid, R, 0.0)
    m.tube((c[0], c[1], -d - 0.15), (c[0], c[1], d + 0.15), w * 1.6, w * 1.6, 'bronze', 8)


def ring(k):
    """Ring k (0-based) in local space: centred on the origin, axis +z (faces the crowd). All of
    its pieces in one mesh: the ring as it hangs adrift, before it swings into line."""
    m = Mesh(f'Ring{k+1}', f'Brass drive ring {k+1}: a flat band in {RING_ARCS[k]} bolted pieces, each with tick blocks and a coil housing.')
    for i in range(RING_ARCS[k]):
        _ring_arc(m, k, i * math.tau / RING_ARCS[k])
    return m


def ring_arc(k):
    """One piece of ring k, its middle on +x: the ring in line is this, RING_ARCS[k] times round
    (each on its own, so that Contact can break them off one at a time)."""
    m = Mesh(f'RingArc{k+1}', f'One of the {RING_ARCS[k]} pieces of brass drive ring {k+1}, its middle on +x.')
    _ring_arc(m, k, 0.0)
    return m


def ring_arc_glow(k):
    R, w, d = RING_R[k], RING_W[k], RING_D[k]
    half = math.pi / RING_ARCS[k]
    m = Mesh(f'RingArcGlow{k+1}', f'The lit strip on one piece of ring {k+1}: a thin stretch of annulus proud of its crowd face.')
    steps = max(4, round(96 / RING_ARCS[k]))
    for i in range(steps):
        t0, t1 = -half + 2 * half * i / steps, -half + 2 * half * (i + 1) / steps
        m.quad2([_ring_point(t0, R - w * 0.45, -d - 0.02), _ring_point(t1, R - w * 0.45, -d - 0.02),
                 _ring_point(t1, R + w * 0.45, -d - 0.02), _ring_point(t0, R + w * 0.45, -d - 0.02)], 'white')
    return m


def ring_nodes(k):
    R, d = RING_R[k], RING_D[k]
    m = Mesh(f'RingNodes{k+1}', f'Armed: the charge nodes on ring {k+1}, one where each two pieces join.')
    for i in range(RING_ARCS[k]):
        t = (i + 0.5) * math.tau / RING_ARCS[k]
        m.sphere((R * math.cos(t), R * math.sin(t), -d - 0.12), 0.22 + 0.03 * (5 - k), 'white', 8, 5)
    return m


def ring_clamps():
    """Third ring locked: brass clamps bridging rings two, three and four, at the diagonals."""
    m = Mesh('RingClamps', 'Lock clamps across rings two to four.')
    for i in range(4):
        t = math.radians(45 + 90 * i)
        u = (math.cos(t), math.sin(t), 0)
        a, b = mul(u, RING_R[3] - 0.3), mul(u, RING_R[1] + 0.3)
        m.tube(add(a, (0, 0, -0.35)), add(b, (0, 0, -0.35)), 0.2, 0.2, 'steel', 8)
        for r in (RING_R[1], RING_R[2], RING_R[3]):
            m.box(add(mul(u, r), (0, 0, -0.35)), (0.7, 0.7, 0.35), 'bronze', yaw=0)
    return m


def clamp_lamps():
    m = Mesh('ClampLamps', 'The lock lights on the clamps.')
    for i in range(4):
        t = math.radians(45 + 90 * i)
        u = (math.cos(t), math.sin(t), 0)
        for r in (RING_R[1], RING_R[2], RING_R[3]):
            m.box(add(mul(u, r), (0, 0, -0.55)), (0.34, 0.34, 0.06), 'white')
    return m


def pylons(c):
    """The two great arms that hold the first ring's pins, standing on the deck."""
    m = Mesh('RingPylons', 'Brass pylons either side of the stage holding the outer ring.')
    x = RING_R[0] + 1.3
    for s in (-1, 1):
        base = (s * x, 0, c[2])
        m.tube(base, (s * x, 0.8, c[2]), 1.2, 1.0, 'hull', 10)
        m.tube((s * x, 0.8, c[2]), (s * x * 1.0, c[1] - 0.6, c[2]), 0.55, 0.42, 'steel', 10)
        m.tube((s * x, c[1] - 0.8, c[2]), (s * x, c[1] + 0.8, c[2]), 0.75, 0.75, 'brass', 12)
        m.tube((s * x, c[1], c[2]), (s * (RING_R[0] + RING_W[0]), c[1], c[2]), 0.25, 0.25, 'brass_pale', 10)
        for y in (3, 6, 9):
            m.torus((s * x, y, c[2]), (0, 1, 0), 0.5, 0.06, 0.08, 'brass', 12)
    return m


# ---- the sky -------------------------------------------------------------------------------
def stars(hole_dir, eaten_deg=13.0):
    """Three star meshes (white, blue, warm) and one of dust along a galactic band."""
    rnd = random.Random(1313)
    out = {n: Mesh(n, 'Stars: tiny octahedra on a 230 m sphere.') for n in ('StarsWhite', 'StarsBlue', 'StarsWarm', 'StarsDust')}
    hd = unit(hole_dir)
    band = unit((0.35, 0.55, 0.76))  # the galactic plane's normal

    def place(mesh, d, size):
        if math.degrees(math.acos(max(-1, min(1, sum(a * b for a, b in zip(d, hd)))))) < eaten_deg:
            return
        if d[1] < -0.05:
            return
        p = mul(d, 230.0)
        p = (p[0], p[1], p[2] - 2)
        s = size
        pts = [add(p, o) for o in ((s, 0, 0), (-s, 0, 0), (0, s, 0), (0, -s, 0), (0, 0, s), (0, 0, -s))]
        for a, b, c in ((0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)):
            mesh.face([pts[a], pts[b], pts[c]], 'white', sub(mul(add(add(pts[a], pts[b]), pts[c]), 1 / 3), p))

    def rand_dir():
        while True:
            v = (rnd.uniform(-1, 1), rnd.uniform(-1, 1), rnd.uniform(-1, 1))
            l = math.sqrt(sum(x * x for x in v))
            if 0.1 < l <= 1:
                return mul(v, 1 / l)

    for _ in range(1500):
        place(out['StarsWhite'], rand_dir(), rnd.choice((0.45, 0.55, 0.7, 0.7, 0.9, 1.3)))
    for _ in range(420):
        place(out['StarsBlue'], rand_dir(), rnd.choice((0.6, 0.8, 1.1, 1.6)))
    for _ in range(320):
        place(out['StarsWarm'], rand_dir(), rnd.choice((0.6, 0.8, 1.0, 1.4)))
    n = 0
    while n < 2600:
        d = rand_dir()
        if abs(sum(a * b for a, b in zip(d, band))) < rnd.uniform(0.02, 0.16):
            place(out['StarsDust'], d, rnd.choice((0.35, 0.45, 0.55)))
            n += 1
    return list(out.values())


def night_sky(pole, centre, at=(0.0, 10.0, 0.0), radius=300.0):
    """The night sky on a dome round the Hall: the Milky Way round pole, its bright middle toward
    centre (venue directions; the VenueLens marker's SkyPole and SkyCentre, so that it is the
    sky the traced hole has). Drawn by the NightSky shader graph from its UV alone: UV.x the way
    round the pole from centre, UV.y from the pole's far side to the pole."""
    pole = unit(pole)
    centre = unit(sub(centre, mul(pole, dot(centre, pole))))
    side = cross(pole, centre)
    m = Mesh('NightSky', 'The night sky: a dome round the Hall, its UV the sky\'s own frame (the NightSky shader graph).')
    across, up = 48, 24

    def point(i, j):
        lon, lat = (i / across - 0.5) * math.tau, (j / up - 0.5) * math.pi
        d = (math.cos(lat) * math.sin(lon), math.sin(lat), math.cos(lat) * math.cos(lon))
        return add(at, mul(add(add(mul(side, d[0]), mul(pole, d[1])), mul(centre, d[2])), radius))

    for j in range(up):
        for i in range(across):
            quad = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
            if j == 0:
                quad = quad[1:]
            elif j == up - 1:
                quad = quad[:3]
            pts = [point(a, b) for a, b in quad]
            m.face(pts, 'white', sub(at, pts[0]), uvs=[(a / across, b / up) for a, b in quad])
    return m


def lensed_stars():
    m = Mesh('LensedStars', 'Bent starlight: one row of stars seen twice, above and below the shadow.')
    rnd = random.Random(77)
    for i in range(35):
        a = math.radians(22 + i * 4 + rnd.uniform(-1.5, 1.5))
        r = rnd.uniform(25.0, 31.0)
        size = rnd.uniform(0.07, 0.20)
        # Tangentially stretch each source and give it a smaller counterimage.
        # Both sit just behind the disk so opaque gas can occult either one.
        for radius, angle, width in ((r, a, size), (22.0 - (r - 25.0) * 0.4, a + math.pi, size * 0.60)):
            n = (math.cos(angle), math.sin(angle), 0)
            t = (-n[1], n[0], 0)
            p = add(mul(n, radius), (0, 0, 0.15))
            m.quad2([add(p, mul(t, 3.2 * width)), add(p, mul(n, width)),
                     sub(p, mul(t, 3.2 * width)), sub(p, mul(n, width))], 'white')
    return m


# ---- stage props ---------------------------------------------------------------------------
def music_stand():
    m = Mesh('MusicStand', 'One plain black music stand with a part open on it. Base at the origin, desk faces -z.')
    for i in range(3):
        t = i * math.tau / 3 + 0.3
        m.tube((0, 0.35, 0), (0.42 * math.cos(t), 0.0, 0.42 * math.sin(t)), 0.018, 0.018, 'rubber', 5)
    m.tube((0, 0.0, 0), (0, 1.12, 0), 0.02, 0.016, 'rubber', 6)
    desk = [(-0.27, 0.98, 0.08), (0.27, 0.98, 0.08), (0.27, 1.34, -0.04), (-0.27, 1.34, -0.04)]
    m.quad2(desk, 'rubber')
    m.box((0, 0.985, 0.04), (0.56, 0.03, 0.08), 'rubber')
    paper = [(-0.25, 1.0, 0.06), (0.0, 1.0, 0.07), (0.0, 1.33, -0.05), (-0.25, 1.33, -0.06)]
    m.face(paper, 'paper', (0, 0.3, -1))
    paper = [(0.005, 1.0, 0.07), (0.255, 1.0, 0.06), (0.255, 1.33, -0.06), (0.005, 1.33, -0.05)]
    m.face(paper, 'paper', (0, 0.3, -1))
    return m


def rehearsal_lamp():
    m = Mesh('RehearsalLamp', 'A warm rehearsal lamp: tripod foot, pole, bent arm and a cone shade. Base at origin.')
    for i in range(3):
        t = i * math.tau / 3
        m.tube((0, 0.3, 0), (0.35 * math.cos(t), 0.0, 0.35 * math.sin(t)), 0.02, 0.02, 'brass_dark', 5)
    m.tube((0, 0, 0), (0, 1.75, 0), 0.022, 0.02, 'brass_dark', 6)
    m.tube((0, 1.75, 0), (0.28, 1.95, -0.25), 0.018, 0.018, 'brass_dark', 6)
    return m


def lamp_shade():
    m = Mesh('LampShade', 'The lamp shade, lit from inside.')
    m.tube((0.28, 2.02, -0.25), (0.33, 1.78, -0.30), 0.06, 0.2, 'shade', 12)
    return m


def podium():
    m = Mesh('ConductorPodium', 'The house conductor\'s podium: octagonal walnut step, brass rail, score desk. Faces -z.')
    m.tube((0, 0, 0), (0, 0.32, 0), 0.85, 0.85, 'walnut', 8)
    m.torus((0, 0.3, 0), (0, 1, 0), 0.86, 0.05, 0.03, 'brass', 8, phase=math.pi / 8)
    m.annulus((0, 0.325, 0), (0, 1, 0), 0, 0.8, 'velvet', 8, both=False)
    for i in range(5):  # the rail round the back
        t = math.radians(200 + i * 35)
        m.tube((0.78 * math.cos(t), 0.32, 0.78 * math.sin(t)), (0.78 * math.cos(t), 1.25, 0.78 * math.sin(t)), 0.03, 0.03, 'brass', 6)
    for i in range(4):
        t0, t1 = math.radians(200 + i * 35), math.radians(200 + (i + 1) * 35)
        m.tube((0.78 * math.cos(t0), 1.25, 0.78 * math.sin(t0)), (0.78 * math.cos(t1), 1.25, 0.78 * math.sin(t1)), 0.035, 0.035, 'brass', 6)
    # Score desk in front.
    m.tube((0, 0.32, -0.62), (0, 1.15, -0.62), 0.04, 0.04, 'brass_dark', 6)
    m.box((0, 1.2, -0.66), (0.7, 0.04, 0.42), 'walnut')
    m.face([(-0.32, 1.23, -0.82), (0.32, 1.23, -0.82), (0.32, 1.24, -0.5), (-0.32, 1.24, -0.5)], 'paper', (0, 1, 0))
    return m


def conductor(pose):
    """A low-poly figure in tails, local space, feet at the origin, facing -z.
    pose: 'up' (baton raised), 'down' (stepped back, baton lowered), 'point' (baton at the drummer)."""
    m = Mesh(f'Conductor_{pose}', f'The house conductor, {pose}.')
    for s in (-1, 1):
        m.tube((s * 0.11, 0.0, 0), (s * 0.12, 0.92, 0), 0.075, 0.09, 'black', 6)
        m.box((s * 0.11, 0.04, -0.05), (0.12, 0.08, 0.28), 'black')
    m.tube((0, 0.88, 0), (0, 1.5, 0), 0.2, 0.25, 'black', 8)             # tailcoat
    m.face([(-0.2, 0.45, 0.13), (0.2, 0.45, 0.13), (0.22, 1.0, 0.16), (-0.22, 1.0, 0.16)], 'black', (0, 0, 1))
    m.box((0, 1.32, -0.2), (0.16, 0.34, 0.06), 'ivory')                  # shirt front
    m.box((0, 1.47, -0.21), (0.12, 0.05, 0.05), 'black')                 # bow tie
    m.tube((0, 1.5, 0), (0, 1.6, 0), 0.06, 0.06, 'cream', 6)             # neck
    m.sphere((0, 1.72, -0.01), 0.13, 'cream', 8, 6, squash=1.15)        # head
    m.sphere((0, 1.77, 0.03), 0.135, 'marble', 8, 5, squash=0.9)        # silver hair
    sh = 0.27
    if pose == 'up':
        r_el, r_hand, l_el, l_hand = (0.38, 1.6, -0.25), (0.33, 1.95, -0.38), (-0.35, 1.25, -0.2), (-0.3, 1.45, -0.42)
        tip = (0.28, 2.38, -0.55)
    elif pose == 'down':
        r_el, r_hand, l_el, l_hand = (0.33, 1.15, -0.05), (0.3, 0.9, -0.12), (-0.33, 1.15, -0.02), (-0.3, 0.9, -0.08)
        tip = (0.3, 0.55, -0.3)
    else:
        r_el, r_hand, l_el, l_hand = (0.36, 1.42, -0.32), (0.32, 1.5, -0.6), (-0.34, 1.2, -0.1), (-0.32, 1.05, -0.25)
        tip = (0.3, 1.62, -1.08)
    for s, el, hand in ((1, r_el, r_hand), (-1, l_el, l_hand)):
        m.tube((s * sh * 0.85, 1.43, 0), el, 0.06, 0.055, 'black', 6)
        m.tube(el, hand, 0.055, 0.045, 'black', 6)
        m.sphere(hand, 0.055, 'white', 6, 4)
    m.tube(r_hand, tip, 0.012, 0.008, 'white', 4)
    return m


def plaque(name, mtl, w=2.4, h=1.2, d=0.08):
    """A brass plate: the front (local -z) shows the whole texture; the edges take its border."""
    m = Mesh(name, f'Engraved plate, {w} x {h} m, texture {mtl}.')
    x, y, z = w / 2, h / 2, d / 2
    edge = [(0.01, 0.5)] * 4
    front = [(-x, -y, -z), (x, -y, -z), (x, y, -z), (-x, y, -z)]
    m.face(front, None, (0, 0, -1), uvs=[(0, 0), (1, 0), (1, 1), (0, 1)])
    for q, o in (([(-x, -y, z), (x, -y, z), (x, y, z), (-x, y, z)], (0, 0, 1)),
                 ([(-x, y, -z), (x, y, -z), (x, y, z), (-x, y, z)], (0, 1, 0)),
                 ([(-x, -y, -z), (x, -y, -z), (x, -y, z), (-x, -y, z)], (0, -1, 0)),
                 ([(-x, -y, -z), (-x, y, -z), (-x, y, z), (-x, -y, z)], (-1, 0, 0)),
                 ([(x, -y, -z), (x, y, -z), (x, y, z), (x, -y, z)], (1, 0, 0))):
        m.face(q, None, o, uvs=edge)
    return m


def pickups_and_leads(riser_top, ring_c):
    """The touring kit's five brass contact pickups and their leads to the pylons."""
    m = Mesh('KitLeads', 'Five brass contact pickups on the kit and braided leads back to the ring pylons.')
    y = riser_top
    for x, z, h in ((-0.55, 6.3, 0.62), (0.0, 6.0, 0.75), (0.55, 6.3, 0.62), (0.9, 6.9, 0.45), (0.25, 6.7, 0.4)):
        m.tube((x, y + h, z), (x, y + h + 0.03, z), 0.05, 0.05, 'gold', 8)
    for i, s in enumerate((-1, -1, 1, 1, 1)):
        x0 = (-0.9, -0.6, 0.6, 0.9, 1.2)[i]
        pts = [(x0, y + 0.02, 7.6), (x0 * 1.6, y + 0.02, 8.6), (s * (2.4 + 0.15 * i), 0.62, 9.2 + 0.1 * i),
               (s * (8.0 + 0.2 * i), 0.62, ring_c[2] - 0.6 + 0.12 * i), (s * (RING_R[0] + 0.5), 0.62, ring_c[2] - 0.4 + 0.12 * i)]
        for a, b in zip(pts, pts[1:]):
            m.tube(a, b, 0.03, 0.03, 'brass_dark', 5, caps=False)
    return m


def hat_loonie():
    m = Mesh('HatLoonie', 'The drilled loonie on the hi-hat stand.')
    m.tube((0, 0, -0.008), (0, 0, 0.008), 0.027, 0.027, 'gold', 11)
    return m
