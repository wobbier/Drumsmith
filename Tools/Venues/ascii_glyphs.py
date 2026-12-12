#!/usr/bin/env python3
"""Writes the font of the Ascii venue picture into its shader source.

    python3 Tools/Venues/ascii_glyphs.py        # then Tools/Venues/build_graphs.sh Ascii

Tools/Venues/graphs/Ascii.glsl picks a glyph by a code: two glyphs for each of ten brightness
levels (codes 0 to 19, dark to bright; the pass picks one of the pair per cell), then the four
outline strokes (20 | , 21 - , 22 / , 23 \\). Each glyph is 5 dots wide and 7 tall. This writes the
lines between the source's <glyphs> markers: for each code, the top four rows packed into one
number and the bottom three into another (five bits a row, the left column the high bit), which
is as many bits as a float holds exactly.
"""
import os

SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'graphs', 'Ascii.glsl')

FONT = {
    ' ': ['.....', '.....', '.....', '.....', '.....', '.....', '.....'],
    '.': ['.....', '.....', '.....', '.....', '.....', '.....', '..#..'],
    "'": ['..#..', '..#..', '.....', '.....', '.....', '.....', '.....'],
    ':': ['.....', '.....', '..#..', '.....', '.....', '..#..', '.....'],
    '-': ['.....', '.....', '.....', '.###.', '.....', '.....', '.....'],
    '=': ['.....', '.....', '.###.', '.....', '.###.', '.....', '.....'],
    '+': ['.....', '..#..', '..#..', '#####', '..#..', '..#..', '.....'],
    'c': ['.....', '.....', '.###.', '#....', '#....', '#....', '.###.'],
    '(': ['...#.', '..#..', '.#...', '.#...', '.#...', '..#..', '...#.'],
    'o': ['.....', '.....', '.###.', '#...#', '#...#', '#...#', '.###.'],
    's': ['.....', '.....', '.####', '#....', '.###.', '....#', '####.'],
    '*': ['.....', '..#..', '#.#.#', '.###.', '#.#.#', '..#..', '.....'],
    '3': ['####.', '....#', '....#', '.###.', '....#', '....#', '####.'],
    'S': ['.####', '#....', '#....', '.###.', '....#', '....#', '####.'],
    '5': ['#####', '#....', '####.', '....#', '....#', '#...#', '.###.'],
    '8': ['.###.', '#...#', '#...#', '.###.', '#...#', '#...#', '.###.'],
    '%': ['##..#', '##.#.', '...#.', '..#..', '.#...', '.#.##', '#..##'],
    '#': ['.#.#.', '.#.#.', '#####', '.#.#.', '#####', '.#.#.', '.#.#.'],
    '@': ['.###.', '#...#', '#.###', '#.#.#', '#.###', '#....', '.####'],
    '|': ['..#..', '..#..', '..#..', '..#..', '..#..', '..#..', '..#..'],
    '_': ['.....', '.....', '.....', '#####', '.....', '.....', '.....'],
    '/': ['....#', '....#', '...#.', '..#..', '.#...', '#....', '#....'],
    '\\': ['#....', '#....', '.#...', '..#..', '...#.', '....#', '....#'],
}

# Codes 0 to 19: a pair for each brightness, dark to bright. 20 to 23: the outline's strokes.
CODES = "  .':-=+c(os*3S58%#@" + '|_/\\'


def packed(rows):
    bits = [int(row.replace('.', '0').replace('#', '1'), 2) for row in rows]
    return (bits[0] << 15) | (bits[1] << 10) | (bits[2] << 5) | bits[3], (bits[4] << 10) | (bits[5] << 5) | bits[6]


def main():
    lines = []
    for code, glyph in enumerate(CODES):
        hi, lo = packed(FONT[glyph])
        if hi == 0 and lo == 0:
            continue
        lines.append(f'{"if" if not lines else "else if"} (code > {code - 0.5} && code < {code + 0.5}) {{ hi = {hi}.0; lo = {lo}.0; }}')
    with open(SOURCE) as f:
        source = f.read()
    head, rest = source.split('// <glyphs>\n')
    tail = rest.split('// </glyphs>\n')[1]
    with open(SOURCE, 'w', newline='\n') as f:
        f.write(head + '// <glyphs>\n' + '\n'.join(lines) + '\n// </glyphs>\n' + tail)
    print(f'Ascii.glsl: {len(lines)} glyphs')


if __name__ == '__main__':
    main()
