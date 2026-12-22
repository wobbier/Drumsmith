"""Backyard coverage. Coordinates are in metres, lenses in vertical degrees."""

# Track beside the sofa, let the trampoline and pool come into view, then turn
# into the gap on the pool side. The director adds the last pan and crash zoom.
ARRIVAL = [
    ((-.15, 1.43, -25.00), (.04, 2.35, -22.20), 57),
    ((.16, 1.56, -23.28), (-.61, 1.48, -19.76), 61),
    ((.49, 1.46, -21.36), (-1.58, 1.12, -19.54), 55),
    ((1.32, 1.55, -20.02), (-1.06, 1.43, -18.29), 60),
    ((2.38, 1.68, -18.65), (-.53, 2.32, -8.31), 58),
    ((3.49, 1.88, -17.52), (3.05, 2.95, 2.64), 54),
    ((4.13, 2.15, -15.59), (6.82, 1.38, -5.59), 56),
    ((4.92, 2.93, -13.85), (4.97, 1.95, -3.79), 54),
]

# A four-bar cut on the same clock as the toss. See backyard_drop.volley.
PEAK = [
    ((5.51, 2.85, -16.69), (-.39, 2.82, -5.34), 55, -4),
    ((.46, 3.39, -13.59), (-4.30, 3.87, -6.80), 54, 3),
    ((8.77, 3.10, -1.20), (-2.64, 2.63, -5.32), 48, -4),
    ((7.48, 7.68, -18.86), (-.74, 2.37, -2.39), 53, 0),
]

# The crane travels 2 m into the shot and 2.2 m down. Keep both ends
# of each boom clear of the wires, canopy and rooftop crowd.
SHOTS = [
    ('back-gate', 'Wide', (3.40, 5.48, -18.90), (-.60, 2.35, 2.31), 50, 0),
    ('from-the-hedge', 'Wide', (-8.55, 4.01, -12.39), (1.01, 2.83, 2.56), 49, 2),
    ('roofline', 'Crane', (-8.84, 8.44, -16.80), (1.50, 1.79, -1.77), 49, 0),
    ('roof-party', 'Crane', (9.81, 8.53, 7.41), (-1.10, 1.95, -7.02), 59, 3),
    ('deep-end', 'Crane', (11.17, 6.88, -11.64), (-1.85, 1.73, -.96), 54, -2),
    ('taped-zoom', 'Desk', (3.71, 2.72, -13.66), (-.86, 2.19, 4.26), 28, -2),
    ('loft-zoom', 'Desk', (-7.04, 3.07, -10.26), (-.26, 2.12, 3.65), 30, 0),
    ('pool-lip', 'Custom', (11.35, 1.89, -8.17), (-1.70, 1.37, 3.0), 48, -3),
    ('drum-stool', 'Custom', (-.73, 2.52, 6.94), (.19, 1.76, -5.90), 64, 2),
    ('sticks', 'Close', (1.52, 2.49, 3.24), (-.10, 1.97, 5.32), 45, -4),
    ('through-hands', 'Custom', (-1.45, 2.06, -7.23), (-.59, 2.29, 3.4), 43, 3),
    ('tournament', 'Custom', (-7.18, 2.10, -13.50), (-10.45, 1.40, -12.97), 50, -2),
    ('crate-radio', 'Custom', (9.47, 1.67, -1.30), (6.74, 1.30, 2.13), 43, 3),
    ('sofa', 'Custom', (-1.44, 1.48, -16.53), (-1.72, 1.23, -19.49), 53, 0),
    ('at-the-mic', 'Close', (1.20, 1.44, -.83), (-.30, 1.79, .92), 46, 4),
    ('bass-side', 'Close', (5.37, 1.22, .58), (3.66, 1.69, 2.55), 49, -6),
    ('on-the-amp', 'Close', (-5.46, 1.75, .61), (-3.57, 1.57, 2.47), 44, 4),
    ('keys-corner', 'Close', (-6.35, 2.21, 3.28), (-4.87, 1.70, 5.24), 47, -2),
    # Short cutaways on group shots in the director's automatic edit.
    ('cutaway/swim-up', 'Custom', (10.32, 1.48, -10.74), (6.04, 1.22, -5.22), 48, -3),
    ('cutaway/last-cup', 'Custom', (-7.09, 2.21, -12.43), (-10.43, 1.37, -12.97), 51, 2),
    ('cutaway/needle-drop', 'Custom', (8.60, 2.31, .38), (7.19, 1.18, 2.0), 52, -4),
    ('cutaway/rail', 'Custom', (7.04, 7.10, 6.77), (8.60, 6.64, 9.32), 42, 2),
    ('balcony', 'Custom', (8.73, 7.01, 8.76), (-2.39, 1.36, -5.17), 52, -2),
]

# Alternate found footage mode (--venue-footage mixed). Reuse the same
# sightlines when the guest and the production camera can share a mark.
GUESTS = [
    ('front-rail@dv', (.5,1.78,-1.15), (-.3,1.6,.9), 46),
    ('over-heads@phone', (1.4,2.15,-7.4), (0,1.9,3.0), 46),
    ('amp-crush@dv', (-6.2,2.32,-4.1), (-3.7,1.45,2.4), 42),
    ('bass-side@phone', (4.8,1.65,-2.6), (3.7,1.4,2.6), 48),
    ('back-gate@dv', (3.4,1.95,-17.2), (-.5,1.8,3.0), 34),
    ('sofa@phone', (-1.9,1.05,-19.6), (-.4,1.9,2.0), 46),
    ('behind-kit@dv', (1.2,1.92,7.0), (-.5,1.5,-6.0), 50),
    ('keys-corner@dv', (-7.2,1.6,1.0), (-3.5,1.5,3.6), 46),
]


def cameras(s, marks):
    crew = s.group('In the yard', marks)
    for tag, kind, eye, aim, lens, roll in SHOTS:
        s.camera_spot(tag, crew, eye, aim, kind, lens, tag, roll)
    walk = s.group('Gate to pool', marks)
    for i, (eye, aim, lens) in enumerate(ARRIVAL, 1):
        s.camera_spot(f'Arrival {i:02}', walk, eye, aim, 'Custom', lens, f'arrival/{i:02}')
    chorus = s.group('Four bars over the crowd', marks)
    for i, (eye, aim, lens, roll) in enumerate(PEAK, 1):
        s.camera_spot(f'Peak {i:02}', chorus, eye, aim, 'Custom', lens, f'peak/{i:02}', roll)
    guests = s.group('Guest cameras', marks)
    for tag, eye, aim, lens in GUESTS:
        s.camera_spot(tag, guests, eye, aim, 'Custom', lens, 'guest/'+tag)
    shared = {'pool-lip': 'pool-steps@dv', 'balcony': 'roof@phone', 'tournament': 'pong@phone',
              'crate-radio': 'pirate-radio@dv', 'sticks': 'sticks@dv'}
    for tag, _, eye, aim, lens, roll in SHOTS:
        if tag in shared:
            s.camera_spot(shared[tag], guests, eye, aim, 'Custom', lens, 'guest/'+shared[tag], roll)
