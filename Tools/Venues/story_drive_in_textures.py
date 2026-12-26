"""The drive-in's pictures, drawn with ImageMagick 7 and librsvg:
the model palette, the FM station card on the big screen, the marquee, the quilt, gravel and
block. Deterministic (fixed seeds, metadata stripped), so a rerun gives the same bytes.
"""
import glob
import os
import shutil
import subprocess
import sys

from story_drive_in_meshes import SWATCHES, VENUE

OUT = VENUE / 'Textures'
MAGICK = shutil.which('magick') or (sorted(glob.glob('/nix/store/*imagemagick-7*/bin/magick')) or ['magick'])[-1]


def magick(*args):
    # Seeded noise otherwise uses a different random stream per worker.
    cmd = [MAGICK, '-limit', 'thread', '1', *[str(a) for a in args]]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(f"magick failed: {' '.join(cmd)}\n{r.stderr}")


def out(name):
    return str(OUT / (name + '.png'))


def finish(name):
    for twin in (out(name) + '.dds', out(name) + '.dds.d'):
        if os.path.exists(twin):
            os.remove(twin)   # the game prefers a cooked twin even when it is older
    magick(out(name), '-strip', '-define', 'png:exclude-chunks=date,time', out(name))


def palette():
    draws = []
    for i, (_, hexc) in enumerate(SWATCHES):
        x, y = (i % 8) * 32, (i // 8) * 32
        draws += ['-fill', hexc, '-draw', f'rectangle {x},{y} {x + 31},{y + 31}']
    magick('-size', '256x256', 'xc:#ff00ff', *draws, out('Palette')); finish('Palette')


def artwork(name, width, height, body):
    # SVG for crisp, hand-set lettering and tapered lines. Resolve the same
    # installed TeX Gyre fonts through fontconfig on Nix and desktop builds.
    render = shutil.which('rsvg-convert') or (sorted(glob.glob('/nix/store/*librsvg*/bin/rsvg-convert')) or [None])[-1]
    if not render:
        sys.exit('Install librsvg (rsvg-convert) to regenerate the drive-in signs.')
    svg = f'''<svg width="{width}" height="{height}" xmlns="http://www.w3.org/2000/svg">
    <defs>
      <linearGradient id="sky" x2="0" y2="1">
        <stop stop-color="#0a1935"/><stop offset="1" stop-color="#216071"/>
      </linearGradient>
      <linearGradient id="milk" x2="0" y2="1">
        <stop stop-color="#dfb677"/><stop offset=".42" stop-color="#fff1c2"/><stop offset="1" stop-color="#e2ba87"/>
      </linearGradient>
    </defs>
    <g text-anchor="middle" fill="#ffedc0" font-family="TeX Gyre Heros Cn, DejaVu Sans Condensed"
       font-weight="bold">{body}</g></svg>'''
    subprocess.run([render, '-o', out(name)], input=svg.encode(), check=True)
    finish(name)


def star(x, y, r, color='#f9d880'):
    # Long cardinal points with four short intermediate rays.
    return f'''<g transform="translate({x} {y}) scale({r / 100})" fill="{color}">
      <path d="M0 -100 L7 -16 42 -42 16 -7 88 0 16 7 42 42 7 16 0 100 -7 16 -42 42 -16 7 -88 0 -16 -7 -42 -42 -7 -16Z"/>
      <circle r="8" fill="#fffad8"/></g>'''


def fm_card():
    # An old intermission slide. The frequency sits high in the frame, clear
    # of the heads and the roofline from the back of the lot.
    stars = ''.join(star(x, y, r, '#8ae0d8' if r < 55 else '#ffbd55') for x, y, r in
                    [(143, 328, 110), (234, 379, 18), (391, 149, 60), (1673, 124, 26), (1827, 493, 37),
                     (303, 257, 24), (1734, 211, 92), (1817, 147, 31), (483, 475, 32), (1531, 143, 47)])
    scale = ''
    for i in range(121):
        x = 232 + i * 13.2
        h = 44 if i % 12 == 0 else 28 if i % 6 == 0 else 13
        scale += f'<path d="M{x},644 v{h}" stroke="#87d6cb" stroke-width="4"/>'
        if i % 12 == 0:
            scale += f'<text x="{x}" y="730" font-size="38">{88 + i // 6}</text>'
    artwork('FMCard', 2048, 872, f'''
      <rect width="2048" height="872" fill="url(#sky)"/>
      <rect x="56" y="52" width="1936" height="768" rx="145" fill="none" stroke="#78c6b8" stroke-width="5"/>
      <path d="M58 538 H412 L444 575 H56 M1992 538 H1636 L1604 575 H1992" fill="#ee694e"/>
      <path d="M60 516 H390 M1988 516 H1658" stroke="#f2ae51" stroke-width="16"/>
      {stars}
      <text x="1024" y="168" font-size="83" font-family="TeX Gyre Bonum, serif" font-style="italic">Tune your radio to</text>
      <g transform="translate(975 557) skewX(-10)">
        <g fill="#132445" font-size="476" letter-spacing="-9">
          <text x="-98" y="19">88.9</text><text x="477" y="19" font-size="206">FM</text>
        </g>
        <text x="-98" y="0" font-size="476" letter-spacing="-9" fill="url(#milk)">88.9</text>
        <text x="477" y="0" font-size="206" fill="#ff8b56" letter-spacing="-9">FM</text>
      </g>
      <rect x="160" y="625" width="1728" height="135" rx="45" fill="#0b2a3f"/>
      {scale}
      <path d="M303 610 V770 M289 612 L303 638 317 612Z" stroke="#ff7054" stroke-width="7" fill="#ff7054"/>''')


def marquee():
    artwork('Marquee', 1536, 364, f'''
      <rect width="1536" height="364" fill="#0a1e2b"/>
      <path d="M0 92 H370 L323 140 H0 M1536 92 H1166 L1213 140 H1536" fill="#ea4e3d"/>
      <path d="M0 156 H312 M1536 156 H1224" stroke="#f69f55" stroke-width="10"/>
      <path d="M0 182 H295 M1536 182 H1241" stroke="#f9d781" stroke-width="8"/>
      <g transform="translate(768 199) rotate(-3)" font-size="218" font-style="italic" font-family="TeX Gyre Bonum, serif">
        <text x="5" y="9" fill="#9d2445">Starlite</text>
        <text x="0" y="0" fill="#301d2a" stroke="#ff785f" stroke-width="11">Starlite</text>
        <text x="0" y="0" fill="#f96948" stroke="#ffe9ab" stroke-width="4">Starlite</text>
      </g>
      {star(283, 114, 101)}{star(1262, 114, 101)}
      <path d="M0 292 H474 M1536 292 H1062" stroke="#63d8ce" stroke-width="7"/>
      <text x="779" y="329" font-size="90" letter-spacing="24" fill="#93ede2">DRIVE-IN</text>''')


def signs():
    rails = ''.join(f'<rect x="0" y="{y}" width="1536" height="4" fill="#887c67"/>' for y in (12, 105, 198))
    artwork('Letterboard', 1536, 210, f'''
      <rect width="1536" height="210" fill="url(#milk)"/>
      {rails}
      <g font-size="78" letter-spacing="12" fill="#2b2423">
        <text x="774" y="88">MIDNIGHT SHOW</text>
        <text x="774" y="181">LIVE ON <tspan fill="#a02921">88.9 FM</tspan></text>
      </g>''')
    artwork('SnackBar', 1024, 216, f'''
      <rect width="1024" height="216" fill="#a53329"/>
      <path d="M0 14 H1024 M0 202 H1024" stroke="#ed9c4e" stroke-width="8"/>
      {star(93, 110, 74)}{star(931, 110, 74)}
      <text x="512" y="151" font-size="122" font-family="TeX Gyre Bonum, serif" font-style="italic">Snack Bar</text>''')
    rows = ''
    for i, (label, price) in enumerate([('BUTTERED POPCORN', '3.75'), ('FOOT LONG', '3.25'), ('FRIES', '2.50'),
                                        ('ORANGE POP', '1.25'), ('ROOT BEER FLOAT', '2.75')]):
        y = 103 + i * 80
        rows += f'''<text x="37" y="{y}" text-anchor="start">{label}</text>
                    <text x="480" y="{y}" text-anchor="end" fill="#ab3028">{price}</text>
                    <path d="M30 {y + 18} H482" stroke="#c88444" stroke-width="3"/>'''
    artwork('Menu', 512, 512, f'''
      <rect width="512" height="512" fill="url(#milk)"/>
      <rect x="12" y="12" width="488" height="488" fill="none" stroke="#ba4126" stroke-width="10"/>
      <g font-size="39" fill="#233240">{rows}</g>''')
    artwork('Exit', 512, 196, '''
      <rect width="512" height="196" fill="#15746c"/>
      <rect x="10" y="10" rx="10" width="492" height="176" fill="none" stroke="#ffedc0" stroke-width="8"/>
      <path d="M28 98 L107 37 V75 H184 V121 H107 V159Z"/>
      <text x="343" y="148" font-size="141" letter-spacing="9">EXIT</text>''')


def quilt():
    colours = ['#973432', '#ab5741', '#d9904a', '#e3ce9a', '#517777', '#25565e', '#7e9892', '#a94c33', '#e8b4a3', '#34545a']
    draws = []
    n, s = 8, 64
    for r in range(n):
        for c in range(n):
            a = colours[(r * 3 + c * 7) % len(colours)]
            b = colours[(r * 5 + c * 2 + 4) % len(colours)]
            x, y = c * s, r * s
            draws += ['-fill', a, '-draw', f'rectangle {x},{y} {x + s - 1},{y + s - 1}']
            if (r + c) % 3 != 1:
                tri = f'{x},{y} {x + s - 1},{y} {x},{y + s - 1}' if (r * c) % 2 else f'{x + s - 1},{y} {x + s - 1},{y + s - 1} {x},{y + s - 1}'
                draws += ['-fill', b, '-draw', f'polygon {tri}']
    stitch = []
    for k in range(1, n):
        stitch += ['-draw', f'line {k * s},0 {k * s},{n * s}', '-draw', f'line 0,{k * s} {n * s},{k * s}']
    magick('-size', f'{n * s}x{n * s}', 'xc:white', *draws, '-stroke', '#f8f1e0', '-strokewidth', '3', *stitch, out('Quilt'))
    finish('Quilt')


def gravel():
    magick('-size', '512x512', '-seed', '9', 'plasma:', '-colorspace', 'gray', '-blur', '0x1', '+level-colors', '#3e3931,#867c6a',
           '(', '-size', '512x512', '-seed', '11', 'xc:gray50', '+noise', 'Random', '-colorspace', 'gray', '-blur', '0x.6', '-level', '30%,70%', ')',
           '-compose', 'overlay', '-composite',
           '-depth', '8', out('Gravel'))
    finish('Gravel')


def block():
    W, H = 512, 512
    draws = ['-stroke', '#4a4743', '-strokewidth', '5']
    rows = 8
    for r in range(rows + 1):
        y = r * H / rows
        draws += ['-draw', f'line 0,{y:.0f} {W},{y:.0f}']
        if r < rows:
            off = 0 if r % 2 == 0 else W / 4
            for k in range(3):
                x = (off + k * W / 2) % W
                draws += ['-draw', f'line {x:.0f},{y:.0f} {x:.0f},{y + H / rows:.0f}']
    magick('-size', f'{W}x{H}', '-seed', '5', 'plasma:', '-colorspace', 'gray', '-blur', '0x2', '+level-colors', '#8a857b,#aaa498', *draws, out('Block'))
    finish('Block')


def main(names=()):
    OUT.mkdir(parents=True, exist_ok=True)
    for f in (palette, fm_card, marquee, signs, quilt, gravel, block):
        if not names or f.__name__ in names:
            f()


if __name__ == '__main__':
    sys.path.insert(0, os.path.dirname(__file__))
    main(sys.argv[1:])
