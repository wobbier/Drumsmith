"""Draws the Last Train Busking Pitch's textures into the campaign's StorySubway/Textures/ with
ImageMagick 7 (`magick`). Deterministic (fixed seeds, stripped metadata), so reruns give the same
bytes. Everything is drawn here: the subway tile, the terrazzo, the tactile edge, the station-name
band, the departure board's three states, the skyline mosaic and wayfinding, the posters,
the busker's cardboard sign and the handwritten cafe transfer. Bellwoods is a made-up station; no
real brands or logos.

    python3 Tools/Venues/story_subway_textures.py   (redraws all; make_story_subway.py draws only if any is missing)
"""
import glob
import os
import random
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import content_paths  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT = content_paths.assets("Venues", "StorySubway", "Textures")
TEX = "Assets/Venues/StorySubway/Textures/"
MARKER = os.path.join(ROOT, "Assets", "Fonts", "PermanentMarker-Regular.ttf")
HAND = os.path.join(ROOT, "Assets", "Fonts", "GochiHand-Regular.ttf")
HEAVY = "Noto-Sans-Black"
BOLD = "Noto-Sans-Bold"
MONO = "Liberation-Mono-Bold"

NAMES = ["WallTile", "BandTile", "NameWall", "Floor", "EdgeStrip", "Board1", "Board2", "Board3",
         "WayOut", "Flats", "Route", "Enamel", "Glint", "PitchSign", "AdNightLine", "AdGig", "LineMap", "CardSign",
         "Transfer", "Tunnel", "Lining"]


def _magick_bin():
    found = shutil.which("magick")
    if found:
        return found
    for cand in sorted(glob.glob("/nix/store/*imagemagick-7*/bin/magick")):
        return cand
    return None


MAGICK = _magick_bin()


def magick(*args):
    cmd = [MAGICK, *[str(a) for a in args]]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit(f"magick failed: {' '.join(cmd)}\n{r.stderr}")


def out(name):
    return os.path.join(OUT, name + ".png")


def tmp(name):
    return os.path.join(OUT, "_" + name + ".png")


def finish(name):
    magick(out(name), "-strip", "-define", "png:exclude-chunks=date,time", out(name))
    for t in glob.glob(os.path.join(OUT, "_*.png")):
        os.remove(t)


def grain(path, amount=0.25, seed=1):
    magick(path, "(", "+clone", "-seed", seed, "-attenuate", amount, "+noise", "Gaussian", "-colorspace", "gray", ")",
           "-compose", "overlay", "-composite", path)


def rgb(c):
    return "rgb(%d,%d,%d)" % tuple(int(max(0, min(255, v))) for v in c)


# ---- surfaces ---------------------------------------------------------------------------------

def tiles(name, w, h, cols, rows, base, var, grout, seed, bevel=True):
    """A grid of glazed tiles; each tile its own shade, a bright glaze lip on the top edge."""
    rnd = random.Random(seed)
    tw, th = w // cols, h // rows
    draws = []
    for r in range(rows):
        for c in range(cols):
            v = rnd.randint(-var, var)
            col = [base[i] + v + rnd.randint(-3, 3) for i in range(3)]
            x0, y0 = c * tw + 3, r * th + 3
            draws += ["-fill", rgb(col), "-draw", f"roundrectangle {x0},{y0} {x0 + tw - 6},{y0 + th - 6} 3,3"]
            if bevel:
                draws += ["-fill", rgb([min(255, k + 22) for k in col]), "-draw", f"rectangle {x0 + 3},{y0 + 1} {x0 + tw - 9},{y0 + 4}"]
    magick("-size", f"{w}x{h}", f"xc:{rgb(grout)}", *draws, out(name))


def wall_tile():
    """1.2 x 1.2 m of cream subway tile, 8 across and 16 down, grimy."""
    tiles("WallTile", 512, 512, 8, 16, (214, 208, 188), 9, (92, 90, 84), 3)
    magick(out("WallTile"), "(", "-size", "512x512", "-seed", 7, "plasma:fractal", "-colorspace", "gray", "-blur", "0x6",
           "-auto-level", "+level", "80%,100%", ")", "-compose", "multiply", "-composite", out("WallTile"))
    grain(out("WallTile"), 0.35, 4)
    finish("WallTile")


def band_tile():
    """The line's colour band: deep teal tile with a mustard pinstripe top and bottom."""
    tiles("BandTile", 512, 128, 8, 2, (28, 104, 104), 8, (24, 40, 40), 5)
    magick(out("BandTile"), "-fill", rgb((196, 150, 46)), "-draw", "rectangle 0,0 512,9", "-draw", "rectangle 0,118 512,128",
           out("BandTile"))
    grain(out("BandTile"), 0.3, 6)
    finish("BandTile")


def name_wall():
    """Late ferry on the lake. A 24 x 6 m tile mosaic across both tracks."""
    w, h = 3072, 768
    rng = random.Random(33)
    art = []

    def draw(colour, shape):
        art.extend(("-fill", "#" + colour, "-draw", shape))

    def block(colour, x, y, dx, dy):
        draw(colour, f"rectangle {x},{y} {x+dx},{y+dy}")

    # The skyline reads even through the gap above the train. Give the
    # warm moon a cool halo and run the clouds straight across the face.
    for radius, ink in [(290, '175665'), (226, '287e83'), (154, 'ec7150'), (134, 'ffd189')]:
        draw(ink, f"circle 2310,280 {2310+radius},280")
    for x, y, width in [(85, 199, 532), (544, 131, 254), (964, 174, 396), (1873, 203, 322),
                        (2385, 183, 465), (2462, 156, 178), (2070, 256, 178)]:
        draw('80bfaf', f"roundrectangle {x},{y} {x+width},{y+12} 6,6")
    for _ in range(82):
        x, y = rng.randrange(w), rng.randrange(32, 290)
        if abs(x-2310) > 280:
            block('fcd497', x, y, 5, 5)
    for layer, ink in enumerate(['36978e', '194856', '102c3c']):
        x = -32
        while x < w:
            width = rng.randint(44, 158)
            y = rng.randrange(220 + layer*86, 463)
            block(ink, x, y, width, 525-y)
            block(ink, x+width//4, y-16, width//2, 16)
            for row in range(y+14, 486, 21):
                for col in range(x+12, x+width-9, 17):
                    if rng.random() < .27:
                        block(rng.choice(['ffb864', 'f98356', '97d6be']), col, row, 9, 8)
            x += width + rng.randint(1, 18)
    # Tower and observation decks.
    draw('f2c28a', 'polygon 666,524 725,147 738,147 750,524')
    draw('c85439', 'polygon 712,524 731,147 741,147 785,524')
    block('ffe0a5', 729, 28, 7, 125)
    for y, width, colour in [(95, 22, 'e04c38'), (151, 93, 'faddae'), (163, 128, 'ff764c'),
                             (175, 112, '1b3440'), (187, 92, 'ffaf50')]:
        block(colour, 732-width//2, y, width, 12)
    # Broken reflections. One band of course tiles at the waterline.
    block('156777', 0, 515, w, 254)
    block('f59652', 0, 513, w, 7)
    for _ in range(330):
        x, y = rng.randrange(w), rng.randrange(534, h)
        lit = abs(x-2260) < rng.randrange(40, 225)
        ink = rng.choice(['ffd28a', 'ed7650'] if lit else ['103e51', '369e9c', '1a5164'])
        block(ink, x, y, rng.randrange(20, 162), rng.randrange(4, 12))
    draw('0f2837', 'polygon 430,582 787,582 743,620 469,620')
    for y, width in [(557, 247), (536, 180), (515, 90)]:
        block('ffd190', 605-width//2, y, width, 21)
        for x in range(613-width//2, 605+width//2-10, 22):
            block('143343', x, y+4, 15, 10)
    for i in range(3):
        x = 2500+i*80
        draw('f6c779', f'polygon {x},127 {x+26},134 {x+48},121 {x+27},143')
    # Enamel station cartouche, cream lettering and a double keyline.
    for margin, colour in [(0,'093343'), (11,'edb467'), (19,'14595f'), (30,'0a3844')]:
        block(colour, 895+margin, 264+margin, 1282-2*margin, 277-2*margin)
    grout = [f"line {x},0 {x},{h}" for x in range(0,w,16)]
    grout += [f"line 0,{y} {w},{y}" for y in range(0,h,16)]
    magick("-size", f"{w}x{h}", "xc:#10364b", *art, "-gravity", "center", "-font", HEAVY,
           "-pointsize", 182, "-fill", "#fff3d0", "-annotate", "+0+8", "BELLWOODS",
           "-stroke", "rgba(8,23,32,0.22)", "-strokewidth", 1, "-draw", " ".join(grout),
           "-depth", 8, "-strip", out("NameWall"))


def signs():
    """Matching enamel, backlit signs and overhead blades throughout the station."""
    def sign(name, size, *art):
        magick("-size", size, "xc:#0a222d", "-font", BOLD, "-gravity", "northwest",
               "-fill", "#ffefd3", *art, "-depth", 8, "-strip", out(name))

    sign("WayOut", "1280x200", "-fill", "#b32b27", "-draw", "rectangle 0,0 454,200",
         "-fill", "#fff4dc", "-pointsize", 119, "-annotate", "+26+52", "Exit",
         "-draw", "polygon 275,84 367,84 330,47 365,47 418,100 365,153 330,153 367,116 275,116",
         "-pointsize", 96, "-annotate", "+497+59", "Bellwoods Ave")
    sign("Flats", "1280x200", "-draw", "polygon 155,84 80,84 116,47 84,47 31,100 84,153 116,153 80,116 155,116",
         "-pointsize", 96, "-annotate", "+203+62", "Tickets   /   Transfers")
    sign("Route", "1280x200", "-fill", "#d64832", "-draw", "circle 100,100 182,100",
         "-fill", "#089e97", "-draw", "circle 746,100 828,100", "-fill", "#fff1d9",
         "-font", HEAVY, "-pointsize", 104, "-annotate", "+69+63", "1", "-annotate", "+716+63", "2",
         "-font", BOLD, "-pointsize", 96, "-annotate", "+213+28", "Harbour", "-annotate", "+852+73", "Westway")
    sign("Enamel", "1024x224", "-fill", "#106367", "-draw", "rectangle 0,0 1024,224",
         "-fill", "#efbb62", "-draw", "rectangle 0,12 1024,19 rectangle 0,205 1024,212",
         "-gravity", "center", "-font", HEAVY, "-pointsize", 139, "-fill", "#fff4dd", "-annotate", "+0-6", "BELLWOODS")


def glint():
    """Feather each window at the edges and break up its reflection."""
    rng = random.Random(634)
    flashes = []
    for i in range(52):
        y = rng.randrange(15, 222)
        x = rng.randrange(30, 108)
        flashes.append(f"rectangle {x},{y} {x+rng.randrange(16,94)},{y+1}")
    magick("-size", "256x256", "xc:black", "-fill", "#989898",
           "-draw", "rectangle 55,33 201,164", "-blur", "0x19", "-fill", "#aaaaaa",
           "-draw", " ".join(flashes), "-blur", "0x1.4", "-colorspace", "sRGB",
           "-type", "TrueColor", "-depth", 8, "-strip", out("Glint"))


def floor():
    """2 x 2 m of worn terrazzo in 0.5 m squares, darker where the feet go."""
    s = 512
    magick("-size", f"{s}x{s}", "xc:rgb(112,110,104)", "(", "-size", f"{s}x{s}", "-seed", 12, "plasma:fractal", "-colorspace", "gray",
           "-blur", "0x4", "-auto-level", "+level", "72%,100%", ")", "-compose", "multiply", "-composite", out("Floor"))
    rnd = random.Random(13)
    chips = []
    for _ in range(900):
        x, y, r = rnd.randint(0, s), rnd.randint(0, s), rnd.choice((1, 1, 2, 2, 3))
        c = rnd.choice(((170, 166, 156), (58, 56, 52), (140, 120, 96), (190, 186, 176)))
        chips += ["-fill", rgb(c), "-draw", f"circle {x},{y} {x + r},{y}"]
    joints = []
    for k in range(1, 4):
        joints += ["-draw", f"line {k * 128},0 {k * 128},{s}", "-draw", f"line 0,{k * 128} {s},{k * 128}"]
    magick(out("Floor"), *chips, "-stroke", "rgb(60,58,54)", "-strokewidth", 3, *joints, out("Floor"))
    grain(out("Floor"), 0.5, 14)
    finish("Floor")


def edge_strip():
    """The platform edge: safety yellow with raised tactile dots."""
    s = 256
    magick("-size", "32x32", "xc:rgb(214,170,24)", "-fill", "rgb(236,196,52)", "-draw", "circle 16,16 16,24",
           "-fill", "rgb(150,116,14)", "-draw", "arc 8,8 24,24 20,110",
           "-write", "mpr:dot", "+delete", "-size", f"{s}x{s}", "tile:mpr:dot", out("EdgeStrip"))
    grain(out("EdgeStrip"), 0.45, 15)
    finish("EdgeStrip")


def tunnel():
    """Sooty concrete of the tunnel and track bed."""
    s = 256
    magick("-size", f"{s}x{s}", "xc:rgb(40,38,36)", "(", "-size", f"{s}x{s}", "-seed", 16, "plasma:fractal", "-colorspace", "gray",
           "-blur", "0x2", "-auto-level", "+level", "55%,100%", ")", "-compose", "multiply", "-composite", out("Tunnel"))
    grain(out("Tunnel"), 0.7, 17)
    finish("Tunnel")


def lining():
    """Crushed red plush for the inside of the open case."""
    s = 128
    magick("-size", f"{s}x{s}", "xc:rgb(122,14,30)", "(", "-size", f"{s}x{s}", "-seed", 18, "plasma:fractal", "-colorspace", "gray",
           "-blur", "0x1", "-auto-level", "+level", "65%,100%", ")", "-compose", "multiply", "-composite", out("Lining"))
    finish("Lining")


# ---- the departure board ----------------------------------------------------------------------

def board(name, rows, seed):
    """Amber dot-matrix on black, three rows; a glow under the letters."""
    w, h = 1024, 320
    text = []
    for i, (left, right) in enumerate(rows):
        y = 34 + i * 96
        text += ["-gravity", "northwest", "-annotate", f"+40+{y}", left]
        if right:
            text += ["-gravity", "northeast", "-annotate", f"+40+{y}", right]
    font = ["-font", MONO, "-pointsize", 68]
    magick("-size", f"{w}x{h}", "xc:rgb(6,6,8)", "(", "-size", f"{w}x{h}", "xc:none", *font, "-fill", "rgb(255,150,30)", *text,
           "-blur", "0x7", ")", "-compose", "screen", "-composite", *font, "-fill", "rgb(255,176,60)", *text, out(name))
    # The dot matrix: a black grid laid over everything breaks the strokes into LEDs.
    magick("-size", "8x8", "xc:black", "-fill", "white", "-draw", "circle 4,4 4,7", "-write", "mpr:led", "+delete",
           "-size", f"{w}x{h}", "tile:mpr:led", tmp("led"))
    magick(out(name), tmp("led"), "-compose", "multiply", "-composite", out(name))
    magick(out(name), "-fill", "rgb(70,70,76)", "-draw", f"rectangle 0,0 {w},6", "-draw", f"rectangle 0,{h - 6} {w},{h}",
           "-draw", "rectangle 0,0 6,320", "-draw", f"rectangle {w - 6},0 {w},{h}", out(name))
    finish(name)


def boards():
    board("Board1", [("BELLWOODS", "23:52"), ("1 EASTBOUND", "NOW"), ("2 WESTBOUND", "9 MIN")], 21)
    board("Board2", [("BELLWOODS", "00:07"), ("2 WESTBOUND", "1 MIN"), ("LAST TRAIN", "TONIGHT")], 22)
    board("Board3", [("BELLWOODS", "00:31"), ("SERVICE ENDED", ""), ("FIRST TRAIN", "05:58")], 23)


def pitch_sign():
    """The enamel plate on the pillar that makes this a licensed pitch."""
    s = 512
    magick("-size", f"{s}x{s}", "xc:rgb(26,104,106)", "-fill", "none", "-stroke", "rgb(232,224,200)", "-strokewidth", 14,
           "-draw", "roundrectangle 18,18 494,494 30,30", "-stroke", "none", "-fill", "rgb(232,224,200)",
           "-draw", "circle 256,214 256,92", "-fill", "rgb(26,104,106)",
           "-draw", "ellipse 226,262 40,28 0,360", "-draw", "rectangle 254,140 268,262",
           "-draw", "polygon 268,140 318,170 318,196 268,168",
           "-gravity", "south", "-font", HEAVY, "-pointsize", 66, "-fill", "rgb(232,224,200)",
           "-annotate", "+0+92", "BUSKING", "-font", BOLD, "-pointsize", 46, "-annotate", "+0+40", "PITCH 4", out("PitchSign"))
    grain(out("PitchSign"), 0.25, 41)
    finish("PitchSign")


def ad_night_line():
    """A transit poster: the night bus line, sodium orange on navy."""
    w, h = 512, 768
    rnd = random.Random(42)
    stars = []
    for _ in range(40):
        x, y = rnd.randint(0, w), rnd.randint(0, 360)
        stars += ["-draw", f"point {x},{y}"]
    magick("-size", f"{w}x{h}", "gradient:rgb(18,24,58)-rgb(52,30,70)", "-fill", "rgb(240,220,180)", *stars,
           "-fill", "rgb(250,170,60)", "-draw", "circle 360,200 360,140",
           "-fill", "rgb(20,18,30)", "-draw", "polygon 0,470 60,420 120,440 160,380 230,400 300,350 380,390 440,360 512,400 512,768 0,768",
           "-fill", "rgb(250,170,60)", "-draw", "rectangle 0,560 512,572",
           "-gravity", "north", "-font", HEAVY, "-pointsize", 70, "-fill", "rgb(250,190,90)", "-annotate", "+0+600", "NIGHT LINE",
           "-font", BOLD, "-pointsize", 30, "-fill", "rgb(230,226,214)", "-annotate", "+0+690", "every 30 min after the last train",
           out("AdNightLine"))
    grain(out("AdNightLine"), 0.4, 43)
    finish("AdNightLine")


def ad_gig():
    """A made-up band's gig poster, half torn."""
    w, h = 512, 768
    magick("-size", f"{w}x{h}", "xc:rgb(222,58,46)", "-fill", "rgb(30,20,26)", "-draw", "circle 256,300 256,120",
           "-fill", "rgb(222,58,46)", "-draw", "circle 256,300 256,200", "-fill", "rgb(30,20,26)", "-draw", "circle 256,300 256,280",
           "-gravity", "north", "-font", HEAVY, "-pointsize", 76, "-fill", "rgb(250,236,210)", "-annotate", "+0+30", "PAPER",
           "-annotate", "+0+520", "LANTERNS", "-font", BOLD, "-pointsize", 34, "-fill", "rgb(30,20,26)",
           "-annotate", "+0+630", "LIVE AT THE BACK ROOM", "-annotate", "+0+680", "SAT 14 DEC",
           out("AdGig"))
    magick(out("AdGig"), "-fill", "rgb(214,208,188)", "-draw", "polygon 380,768 420,700 470,720 512,650 512,768", out("AdGig"))
    grain(out("AdGig"), 0.5, 44)
    finish("AdGig")


def line_map():
    """The line map: one teal line, made-up stops, Bellwoods ringed."""
    w, h = 1024, 384
    stops = ["HARBOUR", "MARKET", "LINDEN", "BELLWOODS", "GRANGE", "ASHDALE", "MAPLE", "WESTWAY"]
    dots, labels = [], []
    for i, n in enumerate(stops):
        x = 70 + i * 116
        big = n == "BELLWOODS"
        dots += ["-fill", "white", "-stroke", "rgb(20,20,24)", "-strokewidth", 6, "-draw", f"circle {x},190 {x + (22 if big else 14)},190"]
        labels += ["-stroke", "none", "-fill", "rgb(196,40,30)" if big else "rgb(20,20,24)", "-annotate", f"-30x-30+{x - 8}+{150}", n]
    magick("-size", f"{w}x{h}", "xc:rgb(238,234,222)", "-fill", "rgb(26,110,112)", "-draw", "rectangle 60,180 900,200", *dots,
           "-font", BOLD, "-pointsize", 26, *labels, "-gravity", "northwest", "-font", HEAVY, "-pointsize", 40, "-fill", "rgb(20,20,24)",
           "-annotate", "+40+300", "LINE 2  WESTBOUND", "-fill", "rgb(196,40,30)", "-font", BOLD, "-pointsize", 28,
           "-annotate", "+560+312", "YOU ARE HERE: BELLWOODS", out("LineMap"))
    grain(out("LineMap"), 0.3, 45)
    finish("LineMap")


def card_sign():
    """Cardboard torn off a box, propped against the bucket."""
    w, h = 512, 384
    magick("-size", f"{w}x{h}", "xc:rgb(168,126,80)", "(", "-size", "64x384", "-seed", 51, "plasma:fractal", "-colorspace", "gray",
           "-resize", f"{w}x{h}!", "-motion-blur", "0x6+90", "-auto-level", "+level", "80%,100%", ")", "-compose", "multiply",
           "-composite", "-gravity", "center", "-font", MARKER, "-pointsize", 62, "-fill", "rgb(20,18,16)",
           "-annotate", "-4x-4+0-80", "FIRST TIME", "-annotate", "-3x-3+0+0", "BUSKING!", "-pointsize", 40,
           "-fill", "rgb(170,30,30)", "-annotate", "-2x-2+0+90", "thank you :)", out("CardSign"))
    grain(out("CardSign"), 0.5, 52)
    finish("CardSign")


def transfer():
    """A paper transfer with a cafe's name and a time written across it by hand."""
    w, h = 256, 512
    magick("-size", f"{w}x{h}", "xc:rgb(238,226,200)", "-fill", "rgb(196,60,50)", "-draw", "rectangle 0,0 256,70",
           "-gravity", "north", "-font", HEAVY, "-pointsize", 44, "-fill", "rgb(250,240,220)", "-annotate", "+0+10", "TRANSFER",
           "-font", MONO, "-pointsize", 22, "-fill", "rgb(80,70,60)", "-annotate", "+0+86", "LINE 2  00:14",
           "-font", HAND, "-pointsize", 52, "-fill", "rgb(30,40,110)", "-annotate", "-8x-8+0+170", "Cafe Lune",
           "-pointsize", 44, "-annotate", "-6x-6+0+250", "Fri 9pm", "-annotate", "-6x-6+0+320", "ask for Ruth",
           "-pointsize", 40, "-annotate", "-4x-4+0+410", "you're good -M", out("Transfer"))
    grain(out("Transfer"), 0.4, 61)
    finish("Transfer")


DRAW = {"WallTile": wall_tile, "BandTile": band_tile, "NameWall": name_wall, "Floor": floor, "EdgeStrip": edge_strip,
        "Board1": boards, "WayOut": signs, "Glint": glint, "PitchSign": pitch_sign, "AdNightLine": ad_night_line, "AdGig": ad_gig,
        "LineMap": line_map, "CardSign": card_sign, "Transfer": transfer, "Tunnel": tunnel, "Lining": lining}


def make_all(force=False):
    """Draws every texture; without magick it keeps what is on disk (and fails if any is missing)."""
    os.makedirs(OUT, exist_ok=True)
    if MAGICK is None:
        missing = [n for n in NAMES if not os.path.exists(out(n))]
        if missing:
            sys.exit("magick not found and textures missing: " + ", ".join(missing))
        print("magick not found; keeping the textures on disk")
        return
    missing = [n for n in NAMES if not os.path.exists(out(n))]
    if not force and not missing:
        return
    for fn in DRAW.values():
        fn()
    # The game prefers a cooked .dds twin even when the .png is newer: drop them so they re-cook.
    for n in NAMES:
        for twin in (out(n) + ".dds", out(n) + ".dds.d"):
            if os.path.isdir(twin):
                shutil.rmtree(twin)
            elif os.path.exists(twin):
                os.remove(twin)


if __name__ == "__main__":
    make_all(force=True)
    print("wrote", OUT)
