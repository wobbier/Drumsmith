"""Bake Signs.png with ImageMagick 7, then run make_story_afterlife.py.

The game uses a single sheet for both directions of the overpass, the work
zone, mile marker and billboards. The panel rectangles in story_afterlife_road
are in pixels on this sheet. Only this optional art step needs ImageMagick.
"""
import glob
from pathlib import Path
import random
import shutil
import subprocess

HERE = Path(__file__).resolve().parent
BOLD = HERE.parents[2] / 'Engine/Assets/Fonts/Inter-Bold.ttf'
MARKER = HERE.parents[2] / 'Assets/Fonts/PermanentMarker-Regular.ttf'


def paint(colour, path, stroke='none', width=1):
    return ['-fill', colour, '-stroke', stroke, '-strokewidth', width, '-draw', path]


def text(x, baseline, size, colour, label, face=BOLD):
    return ['-font', face, '-pointsize', size, '-stroke', 'none', '-fill', colour, '-annotate', f'+{x}+{baseline}', label]


def highway(direction):
    # Route shield, cardinal direction and a through arrow.
    return ['-size', '500x180', 'gradient:#086956-#044239',
            *paint('none', 'roundrectangle 7,7 492,172 14,14', '#f4fcf5', 6),
            *paint('#163b79', "path 'M35,41 Q65,28 95,40 Q125,28 155,41 Q173,126 95,154 Q17,126 35,41 Z'", 'white', 6),
            *paint('#b6322b', "path 'M38,43 Q65,31 95,44 Q125,31 152,43 L154,62 L36,62 Z'"),
            *paint('white', 'rectangle 35,62 155,65 polygon 434,35 391,85 423,75 423,142 445,142 445,75 477,85'),
            *text(53, 120, 65, 'white', '66'), *text(180, 113, 65, 'white', direction)]


def work():
    return ['-size', '252x252', 'xc:#ff7920',
            *paint('none', 'polygon 126,9 242,126 126,242 9,126', '#231a13', 6),
            *text(87, 103, 27, '#160f09', 'ROAD'), *text(72, 137, 34, '#160f09', 'WORK'),
            *text(83, 165, 24, '#160f09', 'AHEAD')]


def heaven():
    return ['-size', '752x360', 'gradient:#0e1d43-#e46239',
            *paint('#faa444', 'circle 148,198 244,198'),
            *paint('#ffcc74', 'circle 148,198 218,198'),
            *paint('#77354a', 'polygon 0,190 50,159 89,208 155,181 209,221 271,154 327,184 360,360 0,360'),
            *paint('#341c38', 'polygon 0,260 98,199 136,235 215,194 248,203 300,160 332,360 0,360'),
            *paint('#101830', 'polygon 0,283 107,236 157,228 243,256 272,232 335,299 363,360 0,360 '
                               'rectangle 140,85 156,243 rectangle 104,124 192,139 '
                               'polygon 293,0 751,0 751,359 227,359'),
            *text(312, 102, 64, '#ffd181', 'PREPARE TO'),
            *text(285, 189, 79, '#fff7e2', 'MEET GOD'),
            *paint('#ffbe45', 'roundrectangle 286,226 703,306 6,6'),
            *text(320, 286, 57, '#191320', 'NEXT EXIT'),
            *paint('#191320', 'polygon 627,282 658,251 644,251 644,241 675,241 675,272 665,272 665,258 634,289'),
            *paint('none', 'rectangle 10,10 741,349', '#ffdf90', 3)]


def hell():
    rng = random.Random(66)
    out = ['-size', '752x360', 'gradient:#100d14-#330d0c']
    for y, fire in ((325, '#771409'), (358, '#bb2d10'), (382, '#f87718')):
        edge = ' '.join(f'{i},{y - rng.randrange(90 if i % 2 else 30)}' for i in range(0, 768, 17))
        out += paint(fire, 'polygon 0,360 ' + edge + ' 752,360')
    return [*out, *text(109, 177, 207, '#ff5425', 'HELL', MARKER),
            *text(187, 273, 102, '#fff3d4', 'IS REAL'),
            *paint('none', 'rectangle 10,10 741,349', '#ff9a50', 3)]


def main():
    magick = shutil.which('magick') or (sorted(glob.glob('/nix/store/*imagemagick-7*/bin/magick')) or ['magick'])[-1]
    args = [magick, '-size', '1024x1024', 'xc:#0c1a21']
    mile = ['-size', '198x264', 'xc:#07553b',
            *paint('none', 'roundrectangle 7,7 190,256 20,20', 'white', 7),
            *text(29, 85, 56, 'white', 'MILE'), *text(26, 210, 111, 'white', '66')]
    for x, y, art in ((4, 4, heaven()), (4, 376, hell()), (768, 4, work()), (789, 320, mile),
                      (4, 760, highway('EAST')), (520, 760, highway('WEST'))):
        args += ['(', *art, ')', '-geometry', f'+{x}+{y}', '-composite']
    subprocess.run([str(a) for a in args] + ['-strip', '-depth', '8', 'PNG24:' + str(HERE / 'Signs.png')], check=True)


if __name__ == '__main__':
    main()
