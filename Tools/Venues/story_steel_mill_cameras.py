"""Shot list for the mill. Positions and targets are in venue space, lenses in vertical degrees."""

# The first three marks run up the right mix aisle. The crane lifts clear of
# raised hands before it sweeps left, with the ladle on the right of frame.
AISLE_X = 6.35
ARRIVAL = [
    ((7.85, 1.65, -44.8), (6, 6, -21), 56),
    ((AISLE_X, 1.72, -39.7), (7, 8, -18), 56),
    ((AISLE_X, 2.35, -34), (7.3, 8.2, -15), 56),
    ((AISLE_X, 4.25, -28), (4.8, 6.6, -10), 56),
    ((5.6, 6.55, -22), (1, 4.8, 4), 56),
    ((2.7, 6.2, -16.8), (-1.5, 4.6, 5), 56),
    ((-.5, 4.65, -11.5), (-1.25, 3.8, 5.5), 56),
    ((-2.6, 3.26, -6.35), (-.82, 3.25, 6.5), 56),
]

SHOTS = [
    ('mill-wide', 'Wide', (-6.4, 7.4, -23.45), (-2.2, 5.91, 3.7), 47),
    ('pit-wide', 'Wide', (3.7, 4.25, -18.2), (-1.7, 4.53, 5.7), 46),
    ('crane-over-the-pit', 'Crane', (13.1, 11.6, -12.3), (-2, 3.2, 5.5), 49),
    ('crane-from-the-wing', 'Crane', (-14.3, 9.1, -12.8), (-1.5, 3.6, 5.3), 49),
    ('foh-long-lens', 'Desk', (0, 4.72, -24.9), (-1.1, 3.52, 5.6), 24),
    ('mix-position', 'Desk', (-2.56, 2.48, -24.38), (.25, 3.19, 5), 19),
    ('kit-close', 'Close', (1.89, 3.82, 4.82), (0, 3.28, 7.45), 48),
    ('over-the-floor-tom', 'Close', (-1.68, 4.06, 5.86), (.18, 3.39, 7.56), 41),
    ('guitar-at-the-rail', 'Close', (-6.6, 2.59, .53), (-4.84, 2.78, 3.44), 36),
    ('bass-at-the-rail', 'Close', (6.75, 2.68, .18), (4.74, 2.71, 3.44), 35),
    ('from-the-wing', 'Custom', (-10.08, 3.78, 1.15), (-.12, 3.35, 7.5), 35),
    ('catwalk', 'Custom', (-22.7, 7.72, -17.9), (-1.66, 4.31, 4.92), 35),
    ('behind-the-kit', 'Custom', (1.13, 4.52, 9.61), (-1, 2.99, 1.3), 60),
    ('cutaway/rolling-line', 'Custom', (16.4, 3.12, -32), (20, 3.1, -14), 42),
    ('cutaway/the-wing-from-the-house', 'Custom', (-14.32, 3.61, -2.48), (-13.36, 2.91, 5.03), 36),
    ('cutaway/ladle-and-girders', 'Custom', (2.24, 6.1, -28.84), (8.42, 11.37, -16), 49),
    ('cutaway/the-sheets-and-the-case', 'Custom', (-6.48, 4.38, -.48), (-5.57, 2.54, 5.75), 51),
    ('peak/01', 'Custom', (15.75, 10.5, -23.55), (9.64, 8.75, -15.8), 48),
    ('peak/02', 'Custom', (-3.74, 4.22, -12.3), (-.54, 4.7, 5.8), 50),
]

SEEN_AFTER = {
    'cutaway/the-wing-from-the-house': 'sheet_two',
    'cutaway/the-sheets-and-the-case': 'sheet_four',
}

# Start the closer on the back of the case. The stencil locks into view
# before pulling back to include the returning singers and the house kit.
MOVES = {
    'sheet_one': ('5/calm/leadl', [
        ((-2.93, 2.31, 3.51), (-3.04, 1.98, 5.13), 34),
        ((-2.51, 2.98, 2.69), (-1.47, 2.72, 6.21), 42),
        ((-2.11, 3.92, 1.42), (-.1, 3.41, 7.35), 40)]),
    'sheet_two': ('5.8/calm/leadl', [
        ((-14.14, 4.25, -5.2), (-13.42, 3.1, 4.05), 41),
        ((-13.55, 3.84, -2.16), (-13.29, 2.86, 4.18), 37),
        ((-12.49, 3.22, .23), (-13.25, 2.69, 4.1), 35)]),
    'sheet_three': ('5.3/calm/leadl', [
        ((-8.68, 3.68, 1.94), (-12.55, 2.74, 4.5), 49),
        ((-8.32, 3.49, 3.96), (-12.31, 2.75, 5.74), 48),
        ((-8.61, 3.9, 5.72), (-12.71, 2.8, 6.9), 46)]),
    'sheet_four': ('5.4/calm/leadl', [
        ((-5.51, 3.64, .42), (-8.44, 2.87, 5.41), 45),
        ((-5.94, 3.39, .78), (-8.82, 2.77, 5.64), 42),
        ((-6.95, 3.12, 1.46), (-8.85, 2.76, 5.73), 41)]),
    'case_faces_house': ('5.6/calm/lights', [
        ((-8.04, 2.61, 2.49), (-8.35, 2.31, 5.53), 38),
        ((-8.23, 2.53, 2.53), (-8.13, 2.3, 4.85), 37),
        ((-7.7, 3.69, .14), (-6.26, 2.7, 5.91), 43),
        ((-6.07, 4.47, -4.15), (-3.74, 2.95, 5.47), 43),
        ((-4.28, 5.05, -9.26), (-2.91, 3.66, 5.1), 47)]),
}


def cameras(s, marks):
    crew = s.group('Mill cameras', marks)
    for tag, kind, eye, aim, fov in SHOTS:
        parent = s.story(tag + ' available', crew, SEEN_AFTER[tag], fade=0) if tag in SEEN_AFTER else crew
        s.camera_spot(tag, parent, eye, aim, kind, fov, tag)
    approach = s.group('Over the mix position', marks)
    for i, (eye, aim, fov) in enumerate(ARRIVAL, 1):
        s.camera_spot(f'Arrival {i:02}', approach, eye, aim, 'Custom', fov, f'arrival/glide/{i:02}')
    for flag, (style, path) in MOVES.items():
        move = s.group(flag, marks)
        for i, (eye, aim, fov) in enumerate(path):
            suffix = style if i == 0 else 'end' if i == len(path)-1 else f'w{i}'
            tag = f'story/{flag}/{suffix}'
            s.camera_spot(tag, move, eye, aim, 'Custom', fov, tag)
