"""The running row of passes under the gig flyers. Run with ImageMagick 7 to print the atlas."""
import random

from hideoutgen import WHITE, journey, material, prefab, textured

# The ticket stock is 112 x 176 inside each 128 x 256 cell. Gutters keep the
# colours of neighbouring stubs out of the reduced textures in the overview.
W, H = 112, 176
ATLAS = (1024, 512)
PAPER = "#ffedc7"
PASSES = (
    ("s01-basement", "Basement", "#302535", "#f16040"),
    ("s02-busking", "Last Train", "#094058", "#5ad2d3"),
    ("s03-coffee-shop", "Coffee", "#582237", "#ffad38"),
    ("s04-dive-bar", "Dead End", "#152d28", "#44ca83"),
    ("s05-legion", "Legion", "#372149", "#ee7a86"),
    ("s06-roller-rink", "All Skate", "#45287c", "#ff8129"),
    ("s07-pledge-drive", "Night Shift", "#20244c", "#f73962"),
    ("s08-food-court", "Food Court", "#832e29", "#ffcb48"),
    ("s08b-savior", "Savior", "#201530", "#ff5992"),
    ("s09-drive-in", "Drive In", "#203550", "#ff7759"),
    ("s10-steel-mill", "Steel Mill", "#362c2e", "#fba026"),
    ("s11-gardens", "Gardens", "#193979", "#65baf2"),
    ("s12-stadium", "Stadium", "#4f1739", "#f4a442"),
    ("s13-event-horizon", "Horizon", "#141932", "#ad7cec"),
)


def origin(i):
    return i % 8 * 128 + 8, i // 8 * 256 + 40


def tour_passes(s, parent, center, yaw):
    """Center is on the cork face. Local +x follows the row and -z faces the room."""
    return prefab(s, parent, "TourPasses", center, (0, yaw, 0))


def tour_pass_pieces(s, row):
    """One pinned pass per story set, including the gates that reveal them."""
    rnd = random.Random(820)
    for i, (story, title, _, _) in enumerate(PASSES):
        at = ((i - (len(PASSES) - 1) / 2) * .094, rnd.uniform(-.003, .003), -.012)
        stub = journey(s.entity(title + " Pass", row, at, (0, 0, rnd.uniform(-3, 3))), story=story)
        ticket = s.box("Card", stub, (0, 0, 0), (.086, .136, .003), WHITE, shadows=False)
        x, y = origin(i)
        textured(ticket, "TourPasses", (W / ATLAS[0], H / ATLAS[1]), emissive=True, emissive_intensity=.13)
        material(ticket)["Offset"] = [x / ATLAS[0], (y + H) / ATLAS[1]]
        s.box("Drawing Pin", stub, (0, .061, -.002), (.011, .011, .008), (.8, .52, .15),
              shape="Sphere", metallic=.55, rough=.32, shadows=False)


def illustration(i):
    """Spot-colour cuts, in the order of the gigs. Each is printed on the dark field."""
    # The same small set of inks across the images reads at a distance. A = accent, P = paper, D = dark.
    return (
        # Kick, cymbals and the sticks in the air.
        "P polygon 18,32 24,28 74,83 70,86 polygon 87,29 92,35 39,86 36,82 "
        "A ellipse 23,54 17,5 0,360 ellipse 89,54 17,5 0,360 rectangle 22,57 24,102 rectangle 88,57 90,102 "
        "circle 56,80 56,48 D circle 56,80 56,53 P circle 56,80 56,58 "
        "D polygon 63,61 46,81 55,81 49,99 69,76 59,76",
        # Last train out.
        "P polygon 39,91 44,91 31,111 22,111 polygon 67,91 72,91 90,111 81,111 "
        "A roundrectangle 24,28 88,96 12,12 D roundrectangle 33,45 79,70 3,3 rectangle 43,33 69,39 "
        "A rectangle 54,44 58,72 P circle 38,82 43,82 circle 74,82 79,82",
        # Espresso and saucer.
        "A ellipse 56,99 40,6 0,360 circle 82,71 98,71 D circle 82,71 92,71 "
        "P roundrectangle 22,55 80,94 18,18 rectangle 22,54 80,72 D ellipse 51,58 24,5 0,360 "
        "A polygon 34,47 41,36 37,28 46,35 43,47 polygon 53,48 59,38 54,26 65,36 62,48",
        # The eight ball under the green lamp.
        "A polygon 40,27 72,27 90,45 22,45 polygon 24,50 88,50 102,108 10,108 "
        "D circle 56,80 85,80 P circle 56,75 73,75 D circle 56,69 63,69 circle 56,80 64,80 "
        "P circle 56,69 59,69 circle 56,80 60,80",
        # The rainy walk to the Legion.
        "A ellipse 56,70 42,31 0,360 D rectangle 13,70 99,102 "
        "P rectangle 54,34 58,97 roundrectangle 40,90 58,106 8,8 D rectangle 45,89 53,100 "
        "P polygon 24,29 27,30 19,45 16,44 polygon 90,27 93,28 85,44 82,43 "
        "polygon 76,81 80,81 69,101 66,100 polygon 29,78 33,79 24,96 21,95",
        # Orange quad skate, with cream trucks.
        "A polygon 25,32 56,32 63,62 90,73 94,86 24,86 "
        "P rectangle 25,38 56,44 rectangle 48,51 61,54 rectangle 48,58 64,61 rectangle 22,85 95,89 "
        "circle 36,99 47,99 circle 78,99 89,99 D circle 36,99 40,99 circle 78,99 82,99",
        # The campus station's antenna.
        "A circle 56,58 91,58 D circle 56,58 85,58 P circle 56,58 77,58 D circle 56,58 71,58 "
        "polygon 56,58 27,110 85,110 P polygon 56,52 36,108 76,108 D polygon 56,75 48,101 64,101 "
        "A circle 56,58 65,58",
        # Last slice at the mall.
        "A polygon 16,42 94,42 56,110 P roundrectangle 15,32 96,48 7,7 "
        "D circle 42,57 50,57 circle 69,60 76,60 circle 54,80 62,80 "
        "P polygon 31,27 23,17 39,23 polygon 73,26 88,17 81,28",
        # The broken heart on the club marquee.
        "A polygon 56,106 14,62 14,44 28,30 43,30 56,43 69,30 84,30 98,44 98,62 "
        "D polygon 56,39 41,70 58,70 49,101 74,60 56,60 66,30 "
        "P polygon 59,28 45,67 63,67 52,93 71,63 52,63 65,28",
        # Drive-in screen and tail lights.
        "P rectangle 15,28 97,84 D rectangle 19,32 93,79 A circle 56,66 80,66 "
        "D rectangle 22,59 90,61 rectangle 17,69 94,72 rectangle 13,79 99,87 "
        "P polygon 21,89 31,87 40,74 72,74 81,87 91,89 91,105 21,105 "
        "D polygon 37,87 44,78 68,78 75,87 A rectangle 25,93 39,99 rectangle 73,93 87,99",
        # The mill roof and two stacks.
        "A circle 47,57 76,57 P polygon 64,76 68,36 76,36 79,76 polygon 82,75 85,26 91,26 96,75 "
        "D polygon 13,76 42,57 42,74 65,57 65,75 96,67 96,107 13,107 "
        "P polygon 13,84 42,68 42,84 65,68 65,84 96,76 96,107 13,107 "
        "D rectangle 25,90 34,99 rectangle 48,90 57,99 rectangle 71,90 80,99",
        # The Gardens maple leaf on home ice.
        "A rectangle 10,87 102,94 rectangle 10,98 102,102 "
        "P polygon 56,24 66,42 75,37 70,63 84,50 86,57 99,54 93,68 99,71 72,88 77,94 58,91 "
        "58,109 53,109 53,91 35,94 40,88 13,71 19,68 13,54 26,57 28,50 42,63 37,37 46,42",
        # Stadium bowl, open roof and the two banks of floodlights.
        "A polygon 22,43 50,38 49,47 12,63 12,54 polygon 90,43 62,38 63,47 100,63 100,54 "
        "P rectangle 17,29 37,36 rectangle 75,29 95,36 rectangle 25,35 29,68 rectangle 83,35 87,68 "
        "A ellipse 56,84 43,22 0,360 P ellipse 56,74 45,19 0,360 D ellipse 56,74 36,12 0,360 "
        "A ellipse 56,79 22,5 0,360",
        # A last orbit.
        "A circle 56,70 88,70 P circle 56,70 83,70 D circle 56,70 78,70 "
        "P polygon 7,90 38,73 105,51 74,68 A polygon 6,95 38,78 103,57 78,69 "
        "P polygon 24,26 27,35 35,38 27,40 24,50 22,40 13,38 22,35 circle 85,31 88,31 circle 89,95 91,95"
    )[i]


def print_atlas():
    from make_textures import MARKER, magick, out

    rnd = random.Random(129)
    args = []
    for i, (story, name, dark, accent) in enumerate(PASSES):
        x, y = origin(i)
        art = illustration(i).replace("P ", f"fill '{PAPER}' ").replace("D ", f"fill '{dark}' ").replace("A ", f"fill '{accent}' ")
        # Perforations, hand lettering, the little admission barcode and a bent corner.
        drawing = [f"translate {x},{y} fill '{accent}' rectangle -5,-6 117,182",
                   f"fill '{dark}' rectangle 4,16 107,114 circle 56,8 60,8", art,
                   f"fill '{PAPER}' rectangle 0,141 111,176 fill '{dark}'"]
        drawing += [f"rectangle {a},140 {a+3},142" for a in range(2, 109, 7)]
        drawing += [f"rectangle {a},149 {a+rnd.randint(0,2)},168" for a in range(7, 70, 4)]
        drawing += [f"fill '{accent}' polygon 111,160 111,176 96,176"]
        for _ in range(28):
            a, b = rnd.randrange(5, 103), rnd.randrange(15, 113)
            drawing += [f"fill '#ffedc77e' rectangle {a},{b} {a+rnd.randrange(3)},{b}"]
        left = x - ATLAS[0] // 2
        args += ["-draw", " ".join(drawing), "-fill", dark, "-pointsize", 14, "-annotate",
                 f"{left+W//2:+d}+{y+121}", name.upper(), "-pointsize", 18, "-annotate", f"{left+87:+d}+{y+151}", story.split("-")[0][1:].upper()]
    magick("-size", f"{ATLAS[0]}x{ATLAS[1]}", f"xc:{PAPER}", "-font", MARKER, "-gravity", "North",
           *args, "-depth", 8, "-strip", "-colors", 256, "-define", "png:exclude-chunks=date,time", out("TourPasses"))


if __name__ == "__main__":
    print_atlas()
