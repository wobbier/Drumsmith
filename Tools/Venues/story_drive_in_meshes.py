"""The drive-in's prop shop: low-poly cars, speaker posts, the FM mast, the projector beam and the
screen's lattice, written as OBJs on one palette texture (Assets/Venues/StoryDriveIn/Textures/
Palette.png, drawn by story_drive_in_textures.py). All geometry is authored in venue metres with
the model's front toward +z and its pivot on the floor; mesh_file() mirrors z on the way out
because Assimp reflects it on the way in (the same as the Backyard's exporter).
"""
import json
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'Tools'))
import content_paths  # noqa: E402

VENUE = Path(content_paths.physical('Assets/Venues/StoryDriveIn'))
MODELS = VENUE / 'Models'
PALETTE_PNG = '../Textures/Palette.png'

# 8 x 8 swatches on a 256 px texture: name -> (column, row), colour (sRGB hex).
SWATCHES = [
    ('black', '#141416'), ('tyre', '#1d1d20'), ('chrome', '#b9bcc2'), ('steel', '#6c7077'),
    ('glass', '#1f2c3d'), ('glass_lit', '#3a5674'), ('head_lens', '#f2ecd0'), ('tail_lens', '#8a1414'),
    ('cream', '#e3d6b4'), ('teal', '#3f8a86'), ('maroon', '#7a2230'), ('mustard', '#c99a2e'),
    ('navy', '#27365c'), ('silver', '#9aa2ab'), ('olive', '#5e6b3a'), ('rust', '#b0532a'),
    ('powder', '#8fb5cf'), ('white', '#e8e8e4'), ('mint', '#9fcfb0'), ('plum', '#5b3a6b'),
    ('block', '#8d8a82'), ('block_dark', '#5d5b56'), ('roof', '#3b3a38'), ('wood', '#7a5434'),
    ('ply', '#b58c5c'), ('screen_back', '#5a5f66'), ('red_paint', '#b3262a'), ('signal', '#ff3a2a'),
    ('gravel', '#6e6658'), ('grass', '#2f3d27'), ('rubber', '#2b2b2b'), ('amber', '#ffb347'),
    ('bed', '#2a2622'), ('interior', '#3a3330'), ('canvas', '#c9c0a8'), ('orange', '#e06a1c'),
]
UV = {name: ((i % 8 + .5) / 8, 1 - (i // 8 + .5) / 8) for i, (name, _) in enumerate(SWATCHES)}
FLEET = json.loads(Path(__file__).with_name('story_vehicles.json').read_text())
CARS = {'Civic': ('mustard', 'powder', 'maroon'), 'Caprice': ('navy', 'cream', 'olive'),
        'Caravan': ('silver', 'plum', 'mint'), 'C10': ('rust', 'teal', 'white')}


def car_name(kind, paint, open_hatch=False):
    return 'Parked' + kind + paint.title() + ('Open' if open_hatch else '')


def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def unit(v):
    n = math.sqrt(dot(v, v))
    return tuple(x / n for x in v) if n > 1e-12 else (0, 1, 0)


class Mesh:
    """Faces are lists of venue-space points, counter-clockwise seen from outside."""
    def __init__(self, name, note):
        self.name, self.note, self.faces = name, note, []

    def face(self, pts, ink):
        self.faces.append((list(pts), ink))

    def quad(self, a, b, c, d, ink):
        self.face([a, b, c, d], ink)

    def box(self, lo, hi, ink, top=None):
        (x0, y0, z0), (x1, y1, z1) = lo, hi
        t = top or ink
        P = lambda x, y, z: (x, y, z)
        self.quad(P(x0,y0,z1), P(x1,y0,z1), P(x1,y1,z1), P(x0,y1,z1), ink)   # +z
        self.quad(P(x1,y0,z0), P(x0,y0,z0), P(x0,y1,z0), P(x1,y1,z0), ink)   # -z
        self.quad(P(x1,y0,z1), P(x1,y0,z0), P(x1,y1,z0), P(x1,y1,z1), ink)   # +x
        self.quad(P(x0,y0,z0), P(x0,y0,z1), P(x0,y1,z1), P(x0,y1,z0), ink)   # -x
        self.quad(P(x0,y1,z1), P(x1,y1,z1), P(x1,y1,z0), P(x0,y1,z0), t)     # +y
        self.quad(P(x0,y0,z0), P(x1,y0,z0), P(x1,y0,z1), P(x0,y0,z1), ink)   # -y

    def extrude_x(self, profile, x0, x1, ink, cap=None):
        """A convex side profile [(z, y), ...] (counter-clockwise seen from +x) swept from x0 to x1."""
        cap = cap or ink
        n = len(profile)
        side_p = [(x1, y, z) for z, y in profile]
        side_n = [(x0, y, z) for z, y in profile]
        self._oriented(side_p, (1, 0, 0), cap)
        self._oriented(side_n, (-1, 0, 0), cap)
        cz = sum(z for z, _ in profile) / n
        cy = sum(y for _, y in profile) / n
        for i in range(n):
            (za, ya), (zb, yb) = profile[i], profile[(i + 1) % n]
            quad = [(x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb)]
            mid = ((za + zb) / 2 - cz, (ya + yb) / 2 - cy)
            self._oriented(quad, (0, mid[1], mid[0]), ink)

    def _oriented(self, pts, outward, ink):
        n = cross(sub(pts[1], pts[0]), sub(pts[2], pts[0]))
        if dot(n, n) < 1e-14 and len(pts) > 3:
            n = cross(sub(pts[2], pts[0]), sub(pts[3], pts[0]))
        self.face(pts if dot(n, outward) >= 0 else pts[::-1], ink)

    def prism(self, centre, axis, radius, half, ink, sides=8, cap=None):
        """A cylinder of `sides` faces along axis 'x' | 'y' | 'z' (a wheel, a pole)."""
        cx, cy, cz = centre
        ring = []
        for i in range(sides):
            a = 2 * math.pi * (i + .5) / sides
            u, v = radius * math.cos(a), radius * math.sin(a)
            ring.append((u, v))
        def pt(u, v, h):
            if axis == 'x': return (cx + h, cy + u, cz + v)
            if axis == 'y': return (cx + u, cy + h, cz + v)
            return (cx + u, cy + v, cz + h)
        ax = {'x': (1, 0, 0), 'y': (0, 1, 0), 'z': (0, 0, 1)}[axis]
        self._oriented([pt(u, v, half) for u, v in ring], ax, cap or ink)
        self._oriented([pt(u, v, -half) for u, v in ring], tuple(-a for a in ax), cap or ink)
        for i in range(sides):
            (ua, va), (ub, vb) = ring[i], ring[(i + 1) % sides]
            q = [pt(ua, va, -half), pt(ub, vb, -half), pt(ub, vb, half), pt(ua, va, half)]
            mu, mv = (ua + ub) / 2, (va + vb) / 2
            self._oriented(q, sub(pt(mu, mv, 0), pt(0, 0, 0)), ink)

    def strut(self, a, b, w, ink):
        """A square bar from a to b, w across (lattice members, pipes)."""
        d = unit(sub(b, a))
        up = (0, 1, 0) if abs(d[1]) < .9 else (1, 0, 0)
        u = unit(cross(d, up)); v = unit(cross(u, d))
        h = w / 2
        corners = [(u[i]*h*su + v[i]*h*sv) for su, sv in ((1,1),(-1,1),(-1,-1),(1,-1)) for i in range(3)]
        offs = [tuple(corners[k*3:k*3+3]) for k in range(4)]
        A = [tuple(a[i] + o[i] for i in range(3)) for o in offs]
        B = [tuple(b[i] + o[i] for i in range(3)) for o in offs]
        for k in range(4):
            q = [A[k], A[(k+1) % 4], B[(k+1) % 4], B[k]]
            mid = tuple((offs[k][i] + offs[(k+1) % 4][i]) for i in range(3))
            self._oriented(q, mid, ink)
        self._oriented(A, tuple(-x for x in d), ink)
        self._oriented(B, d, ink)


def save(path, content):
    data = content.encode()
    if path.exists() and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    twin = path.with_name(path.name + '.assbin')
    if twin.exists():
        twin.unlink()   # stale cook: the game re-cooks it from the new OBJ


def mesh_file(mesh, mtl='Palette'):
    coords, normals, faces = {}, {}, []
    names = [n for n, _ in SWATCHES]
    for pts, ink in mesh.faces:
        xyz = [(round(x, 5) + 0.0, round(y, 5) + 0.0, round(-z, 5) + 0.0) for x, y, z in reversed(pts)]
        n = cross(sub(xyz[1], xyz[0]), sub(xyz[2], xyz[0]))
        if dot(n, n) < 1e-14:
            continue
        n = tuple(round(v, 5) + 0.0 for v in unit(n))
        ni = normals.setdefault(n, len(normals) + 1)
        ti = names.index(ink) + 1
        faces.append('f ' + ' '.join(f'{coords.setdefault(p, len(coords) + 1)}/{ti}/{ni}' for p in xyz))
    lines = [f'# {mesh.note}', f'mtllib {mtl}.mtl', 'o ' + mesh.name, 's off']
    lines += ['v %g %g %g' % p for p in coords]
    lines += ['vt %.6f %.6f' % UV[n] for n in names]
    lines += ['vn %g %g %g' % n for n in normals] + [f'usemtl {mtl}'] + faces
    save(MODELS / (mesh.name + '.obj'), '\n'.join(lines) + '\n')
    return 'Assets/Venues/StoryDriveIn/Models/' + mesh.name + '.obj'


def palette_mtl():
    save(MODELS / 'Palette.mtl', 'newmtl Palette\nKd 1 1 1\nKs 0 0 0\nNs 0\nillum 1\nmap_Kd ' + PALETTE_PNG + '\n')


def speaker_post():
    m = Mesh('SpeakerPost', 'Drive-in speaker post: pipe, junction box, two window speakers on hooks. 1.25 m.')
    m.prism((0, .62, 0), 'y', .045, .62, 'steel', sides=6)
    m.box((-.12, 1.0, -.07), (.12, 1.22, .07), 'steel')
    for sx in (-1, 1):
        m.strut((sx * .1, 1.15, 0), (sx * .26, 1.15, 0), .03, 'steel')
        m.box((sx * .26 - .09, .92, -.06), (sx * .26 + .09, 1.12, .06), 'roof')
        m.box((sx * .26 - .075, .94, .06), (sx * .26 + .075, 1.10, .065), 'black')
        # Cast louvres over the grille, a volume dial, and the lead looping down to the post.
        for i in range(5):
            y = .962 + i * .026
            m.box((sx * .26 - .062, y, .065), (sx * .26 + .062, y + .009, .072), 'silver')
        m.prism((sx * .26, .94, .069), 'z', .016, .009, 'chrome', sides=8)
        lead = [(sx * .26, .925, -.01), (sx * .25, .66, -.025), (sx * .20, .55, -.03),
                (sx * .14, .57, -.03), (sx * .09, .74, -.03), (sx * .075, 1.0, -.03)]
        for a, b in zip(lead, lead[1:]):
            m.strut(a, b, .012, 'rubber')
    m.box((-.18, 0, -.18), (.18, .06, .18), 'block_dark')
    return mesh_file(m)


def fm_mast(height=15.0):
    m = Mesh('FMMast', f'Triangular lattice FM mast, {height:g} m, three legs and zigzag bracing; base pivot.')
    r0, r1 = .55, .28
    legs = []
    for k in range(3):
        a = math.radians(90 + 120 * k)
        legs.append((math.cos(a), math.sin(a)))
    def at(k, t):
        r = r0 + (r1 - r0) * t
        return (legs[k][0] * r, height * t, legs[k][1] * r)
    for k in range(3):
        m.strut(at(k, 0), at(k, 1), .07, 'red_paint' if k == 0 else 'white')
    steps = 14
    for i in range(steps):
        t0, t1 = i / steps, (i + 1) / steps
        for k in range(3):
            j = (k + 1) % 3
            m.strut(at(k, t0), at(j, t1), .035, 'white' if i % 2 else 'red_paint')
            m.strut(at(k, t1), at(j, t1), .03, 'steel')
    m.prism((0, height + .6, 0), 'y', .035, .6, 'steel', sides=6)
    for h in (.55, .8):   # dipole arms
        m.strut((-.9, height * h, 0), (.9, height * h, 0), .04, 'steel')
    return mesh_file(m)


def beam(name='Beam'):
    """A unit light cone, a square frustum: apex 0.04 wide at the origin, 2 x 2 at z = 1."""
    m = Mesh(name, 'Unit beam frustum: near end at the origin, far end 2 x 2 at z = 1. Scale x/y for the spread, z for the throw.')
    n, f = .02, 1.0
    A = [(-n, -n, 0), (n, -n, 0), (n, n, 0), (-n, n, 0)]
    B = [(-f, -f, 1), (f, -f, 1), (f, f, 1), (-f, f, 1)]
    for k in range(4):
        q = [A[k], A[(k + 1) % 4], B[(k + 1) % 4], B[k]]
        m.face(q, 'white')
    return mesh_file(m)


def screen_lattice(width, height, base, depth=3.2):
    """The steel frame behind the screen face: columns, horizontal girts and back raking struts.
    Local: the face plane is z = 0 (the scene puts it just behind the picture), the frame is +z."""
    m = Mesh('ScreenLattice', f'Drive-in screen back frame for a {width:g} x {height:g} m face, {base:g} m legs.')
    cols = 9
    xs = [-width / 2 + width * i / (cols - 1) for i in range(cols)]
    top = base + height
    for x in xs:
        m.strut((x, 0, .25), (x, top + .3, .25), .26, 'screen_back')
        m.strut((x, 0, depth), (x, top * .82, depth), .2, 'screen_back')
        m.strut((x, top * .82, depth), (x, top + .3, .25), .16, 'screen_back')
        for t in (.2, .45, .7):
            y = top * t
            m.strut((x, y, .25), (x, y + top * .14, depth), .1, 'steel')
    for y in [base + height * t for t in (0, .25, .5, .75, 1)] + [base * .5]:
        m.strut((xs[0], y, .38), (xs[-1], y, .38), .14, 'screen_back')
    for i in range(cols - 1):
        m.strut((xs[i], base, .4), (xs[i + 1], top, .4), .08, 'steel')
    # The face boards between the picture and the frame: a pale skin a little bigger than the picture.
    m.box((-width / 2 - .6, base - .6, .05), (width / 2 + .6, top + .6, .2), 'block', top='block')
    return mesh_file(m)


def light_tower(height=9.0):
    m = Mesh('LightTower', f'Festival light tower: a square lattice column with a head bar, {height:g} m.')
    w = .32
    corners = [(-w, -w), (w, -w), (w, w), (-w, w)]
    for x, z in corners:
        m.strut((x, 0, z), (x, height, z), .05, 'steel')
    for i in range(int(height / .8)):
        y0, y1 = i * .8, (i + 1) * .8
        for k in range(4):
            a, b = corners[k], corners[(k + 1) % 4]
            m.strut((a[0], y0, a[1]), (b[0], y1, b[1]), .025, 'chrome')
    m.box((-1.6, height - .1, -.12), (1.6, height + .1, .12), 'black')
    m.box((-.7, 0, -.7), (.7, .25, .7), 'block_dark')
    return mesh_file(m)


def fence_run(length=40.0):
    m = Mesh('Fence', f'Post-and-wire lot fence, {length:g} m along x, posts every 4 m. 1.4 m tall.')
    n = int(length / 4)
    for i in range(n):
        x = -length / 2 + i * 4
        m.box((x - .06, 0, -.06), (x + .06, 1.4, .06), 'wood')
    for y in (.45, .9, 1.32):
        m.box((-length / 2, y - .015, -.015), (length / 2, y + .015, .015), 'steel')
    return mesh_file(m)


def booth_details():
    """The booth's projection hardware: a projector body with its lens and reels."""
    m = Mesh('Projector', 'Carbon-arc style projector on a pedestal, lens toward +z, two reels on top. 1.7 m tall.')
    m.box((-.18, 0, -.25), (.18, .9, .25), 'steel')
    m.box((-.3, .9, -.55), (.3, 1.35, .5), 'roof')
    m.prism((0, 1.12, .62), 'z', .13, .14, 'chrome', sides=10)
    for z, y, r in ((-.2, 1.62, .32), (.2, 1.58, .28)):
        m.prism((0, y, z), 'x', r, .03, 'steel', sides=12)
    m.box((-.32, 1.2, -.75), (.32, 1.32, -.55), 'black')
    return mesh_file(m)


def thermos():
    m = Mesh('Thermos', 'A tartan-free steel thermos, 0.32 m, with its cup on top.')
    m.prism((0, .14, 0), 'y', .05, .14, 'chrome', sides=10)
    m.prism((0, .3, 0), 'y', .052, .025, 'red_paint', sides=10)
    return mesh_file(m)


def quilt(roof):
    """Continuous patchwork over the roof gutters or the two seated knees.
    Parameterise the checks along the folds rather than stamping independent boxes."""
    name = 'RoofQuilt' if roof else 'LapQuilt'
    save(MODELS / 'Quilt.mtl', 'newmtl Quilt\nKd 1 1 1\nKs 0 0 0\nNs 0\nillum 1\nmap_Kd ../Textures/Quilt.png\n')
    lines = ['mtllib Quilt.mtl', 'o ' + name, 'usemtl Quilt', 's off']
    cols, rows = 24, 16
    for j in range(rows + 1):
        v = j / rows
        for i in range(cols + 1):
            u = i / cols
            fold = math.sin(31 * u + 2 * v) * .022 + math.cos(18 * v + 5 * u) * .011
            if roof:
                over = max(0, abs(i - cols / 2) - 6)
                x = math.copysign(min(.78, abs(u - .5) * 3.12) + over * .022, u - .5)
                y = 1.59 - .12 * over - .11 * x*x + fold
                z = .96 - 1.45 * v + .04 * math.cos(28*u)
            else:
                over = max(0, j - 8)
                x = (u - .5) * 1.39
                y = .99 - .19 * min(1, v*2) - .065 * over + fold + .03 * math.sin(4 * math.pi * u)
                z = .13 + .061 * min(8, j) + .008 * over + fold
            lines.append(f'v {x:.5f} {y:.5f} {-z:.5f}')
            lines.append(f'vt {u:.5f} {v:.5f}')
    for j in range(rows):
        for i in range(cols):
            a = j * (cols+1) + i + 1
            b = a + cols + 1
            # Roof runs toward -z, lap toward +z.
            face = (a, b, b+1, a+1)
            if not roof:
                face = tuple(reversed(face))
            lines.append('f ' + ' '.join(f'{k}/{k}' for k in face))
    save(MODELS / (name + '.obj'), '\n'.join(lines) + '\n')
    return 'Assets/Venues/StoryDriveIn/Models/' + name + '.obj'


def shadow(style):
    """Articulated outline on a cinema slide, drawn in strips from the waist up.
    Offset the wrist, sleeves and torso in depth so adjoining edges can overlap."""
    m = Mesh('Shadow' + style, 'Shadow cast on the drive-in screen. Waist pivot, lit side -z.')

    def strip(rows, depth):
        for (a, b, y), (c, d, h) in zip(rows, rows[1:]):
            # Mirroring the left sleeve flips the winding.
            m._oriented([(a, y, depth), (b, y, depth), (d, h, depth), (c, h, depth)], (0, 0, -1), 'black')

    strip([(-.19, .18, 0), (-.16, .16, .24), (-.23, .20, .47), (-.19, .21, .56),
           (-.07, .065, .61), (-.065, .07, .67), (-.105, .105, .735),
           (-.126, .12, .84), (-.09, .105, .92), (-.035, .056, .945)], 0)
    if style == 'Cap':
        strip([(-.215, .126, .831), (-.18, .13, .861), (-.105, .11, .885),
               (-.092, .08, .943), (-.055, .049, .96)], -.012)
    else:
        strip([(.065, .226, .55), (.028, .17, .71), (.034, .138, .86), (.051, .111, .933)], -.014)
    for side in (-1, 1):
        if style == 'Wave' and side == -1:
            strip([(-.35, -.26, .14), (-.325, -.23, .34), (-.247, -.14, .55)], -.019)
            continue
        tilt = .14 if style == 'Wave' else .045 if style == 'Cap' else .28
        elbow_x = .36 + tilt / 2
        wrist_x = elbow_x + tilt
        dx = lambda x: x * side
        strip([(dx(.19), dx(.14), .405), (dx(.3), dx(.156), .51),
               (dx(elbow_x + .05), dx(elbow_x - .088), .693),
               (dx(elbow_x + .057), dx(elbow_x - .065), .75),
               (dx(wrist_x + .034), dx(wrist_x - .037), 1.02),
               (dx(wrist_x + .059), dx(wrist_x - .058), 1.082),
               (dx(wrist_x + .04), dx(wrist_x - .051), 1.13)], -.018)
        if style != 'Cap':
            for k in (0, 1, 2, 3):
                fx = wrist_x + (k - 1.5) * .025
                tip = fx + (k - 1.5) * .038
                strip([(dx(fx-.012), dx(fx+.012), 1.106), (dx(tip-.008), dx(tip+.009), 1.2 - .012 * abs(k-1))], -.025)
    return mesh_file(m)


def stick():
    m = Mesh('Stick', 'Silhouette of a turned drumstick in a fist, tip at y = 1.')
    profile = [(-.08, .018), (0, .019), (.055, .069), (.095, .074), (.143, .058), (.15, .018),
               (.78, .016), (.947, .008), (.967, .013), (.991, .013), (1, .006)]
    for (a, r), (b, t) in zip(profile, profile[1:]):
        m.quad((-r, a, 0), (-t, b, 0), (t, b, 0), (r, a, 0), 'black')
    return mesh_file(m)
