"""Bellwoods camera blocking. Each move is in metres and vertical degrees."""

# Follow the rail, letting the kit come into view while still on the stairs.
# A single lens keeps the distance covered by the camera easy to read.
ARRIVAL = [
    ((10.46,5.02,-2.59), (6.11,1.68,-2.64), 53),
    ((9.06,4.32,-2.70), (4.20,1.43,-2.08), 53),
    ((7.67,3.42,-2.78), (2.34,1.27,-.48), 53),
    ((6.23,2.60,-2.75), (.40,1.40,1.02), 53),
    ((4.81,1.80,-2.60), (-.65,1.56,2.02), 53),
    ((3.27,1.62,-2.51), (-.56,1.40,2.34), 53),
    ((1.83,1.59,-2.39), (-.23,1.24,2.60), 53),
    ((.72,1.58,-2.19), (.03,1.15,2.71), 53),
]

# Level horizons. Close cuts stay on the platform, within earshot of the kit.
SHOTS = [
    ('platform-wide', 'Wide', (-.07,3.08,-7.52), (.08,1.42,2.72), 45),
    ('yellow-line', 'Wide', (-2.88,1.58,-3.02), (.73,1.52,2.92), 49),
    ('over-the-turnstiles', 'Crane', (-7.13,3.88,-5.66), (.31,.87,2.07), 47),
    ('stair-landing', 'Crane', (3.37,3.23,-4.85), (-.56,.89,2.31), 48),
    ('booth-long-lens', 'Desk', (-.46,2.30,-9.68), (.13,1.28,2.64), 21),
    ('waiting-for-the-train', 'Desk', (3.79,1.65,-8.37), (-.13,1.12,2.51), 23),
    ('own/sticks-and-bucket', 'Close', (2.69,1.26,.23), (.74,.99,2.51), 42),
    ('own/backbeat', 'Close', (-1.79,1.52,.82), (.06,1.09,2.69), 38),
    ('own/bench-end', 'Close', (3.82,1.37,3.37), (.02,1.14,2.80), 32),
    ('from-the-stairs', 'Custom', (8.59,3.68,-2.63), (-.38,1.36,2.07), 43),
    ('along-the-train', 'Custom', (-6.44,1.39,3.78), (.24,1.16,3.02), 37),
    ('drum-stool', 'Custom', (-.86,1.89,4.48), (.39,1.01,.08), 57),
    ('cutaway/night-owl', 'Custom', (2.89,1.51,-6.95), (1.94,1.71,-11.56), 47),
    ('cutaway/night-shift', 'Custom', (-4.91,1.52,-.25), (-7.30,1.21,-1.68), 48),
    ('cutaway/last-stop', 'Custom', (5.67,1.30,.55), (7.32,.95,2.70), 41),
    ('board-and-pillar', 'Custom', (-1.95,1.45,-3.71), (-3.46,2.32,.35), 42),
    ('commuter', 'Custom', (-1.78,1.45,-1.34), (-3.69,1.38,.13), 35),
    ('family', 'Custom', (1.18,1.31,1.96), (3.24,.89,1.10), 48),
    ('tip-case', 'Custom', (1.63,.69,.086), (1.69,.13,.35), 32),
]

# Let the passing windows provide the motion. For the second departure
# leave space at right for Mum to join the children during the pullback.
MOVES = {
    'commuter_at_pillar': ('5.4/leadl/calm', [
        ((-1.85,1.85,-2.81), (-3.22,2.92,.20), 42),
        ((-1.48,1.56,-1.81), (-3.58,1.47,.04), 38),
        ((-1.80,1.44,-1.04), (-3.72,1.37,.14), 37)]),
    'first_train_gone': ('6.5/calm', [
        ((-2.68,1.46,-1.26), (.55,1.28,2.79), 49),
        ((-1.97,1.52,-1.84), (.36,1.28,2.78), 49),
        ((-1.17,1.61,-2.50), (.15,1.24,2.73), 49),
        ((-.41,1.69,-3.11), (-.02,1.23,2.70), 49)]),
    'family_at_pitch': ('5.2/leadr/calm', [
        ((1.10,1.59,2.46), (2.87,.96,1.25), 53),
        ((1.18,1.32,2.01), (3.24,1.04,1.12), 49),
        ((1.25,1.20,1.70), (3.20,1.01,1.12), 48)]),
    'second_train_gone': ('7.5/calm', [
        ((-1.98,1.48,-1.44), (1.43,1.16,2.50), 48),
        ((-1.46,1.62,-2.41), (1.28,1.22,2.59), 48),
        ((-.76,1.70,-3.74), (.82,1.28,2.69), 47),
        ((-.16,1.77,-5.03), (.35,1.32,2.88), 46)]),
    'tip_in_case': ('4.6/calm', [
        ((2.02,.98,-.41), (1.78,.20,.51), 40),
        ((1.69,.78,.04), (1.70,.13,.36), 35),
        ((1.64,.62,.25), (1.68,.13,.35), 34)]),
}

# Never cut to an empty patch of platform before a character has arrived.
SEEN_AFTER = {'commuter': 'commuter_at_pillar', 'family': 'family_at_pitch', 'tip-case': 'tip_in_case'}


def cameras(s, marks):
    crew = s.group('Platform cameras', marks)
    for tag, kind, eye, target, fov in SHOTS:
        parent = s.story(tag + ' available', crew, SEEN_AFTER[tag], fade=0) if tag in SEEN_AFTER else crew
        s.camera_spot(tag, parent, eye, target, kind, fov, tag)
    stairs = s.group('From the street', marks)
    for i, (eye, target, fov) in enumerate(ARRIVAL, 1):
        s.camera_spot(f'Arrival {i:02}', stairs, eye, target, 'Custom', fov, f'arrival/glide/{i:02}')
    for flag, (style, path) in MOVES.items():
        move = s.group(flag, marks)
        for i, (eye, target, fov) in enumerate(path):
            suffix = style if i == 0 else 'end' if i == len(path)-1 else f'w{i}'
            tag = f'story/{flag}/{suffix}'
            s.camera_spot(tag, move, eye, target, 'Custom', fov, tag)
