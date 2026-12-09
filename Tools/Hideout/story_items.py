"""The story mode's keepsakes in the hideout's rooms: one builder per item of
Assets/Progression/Story.json's Items (each set passed gives one), and place() to put one in a room
under its HideoutItemSlot (the slot is the item's id, as Story.json names it).

Each item is built in its own frame: the origin is where it stands (on the floor, or on the wall's
face for one that hangs), its front looking along local -z. place() turns it to face the room:
yaw 0 faces -z (on the back wall), 180 faces +z (the front wall), -90 faces +x (on the left
wall), 90 faces -x (the right wall). Every room from the one the item is won in on has a place for
it, so it comes along when the band moves.

Textures (Tools/Hideout/make_textures.py): RugBar, KickHeadSigned, FamilyPhoto, RequestSlip,
CafeTransfer, HeadlineTicket, MirrorTiles.
"""
import math

from hideoutgen import (BLACK, BRASS, CHROME, GOLD, MARKER, PEN, STEEL, WHITE, band_name_text, glow_light, light, milk_crate, motion,
                        prefab, readout, rod, scrawl, slot, textured)

ORANGE = (0.95, 0.42, 0.08)
STICK = (0.86, 0.72, 0.46)
ALU = (0.7, 0.72, 0.74)
FELT = (0.42, 0.07, 0.09)
LOONIE = (0.78, 0.6, 0.25)


def _pin(s, parent, name, pos, colour=(0.85, 0.12, 0.1)):
    s.box(name, parent, pos, (0.016, 0.016, 0.016), colour, shape="Sphere", shadows=False)


def _sheet(s, parent, name, texture, centre, width, height, tilt=0.0, thick=0.003):
    """A sheet of paper or card in the item's frame, its picture looking -z."""
    e = s.box(name, parent, centre, (width, height, thick), (1, 1, 1), rot=(0, 0, tilt), rough=0.85, shadows=False)
    return textured(e, texture)


# ---- the basement's: busking, the coffee shop ------------------------------------------------

def busking_crate(s, g):
    """s01: the milk crate the bucket kit travels in, upturned (a throne at the station), with the
    bucket upside down beside it, the sticks across it and the phone speaker on the crate; a
    cardboard TIPS sign leaning on them. About 0.75 m across."""
    milk_crate(s, g, "Upturned Crate", (-0.2, 0.165, 0.0), (0.34, 0.33, 0.34), "CrateRed", inverted=True)
    s.box("Bucket", g, (0.2, 0.19, 0.0), (0.3, 0.38, 0.3), ORANGE, shape="Cylinder", rough=0.55)
    s.box("Bucket Rim", g, (0.2, 0.012, 0.0), (0.32, 0.024, 0.32), (0.85, 0.35, 0.06), shape="Cylinder")
    s.box("Bucket Gaffer", g, (0.2, 0.381, 0.0), (0.2, 0.003, 0.05), (0.12, 0.12, 0.13), rot=(0, 30, 0), rough=0.6, shadows=False)
    rod(s, g, "Bucket Stick L", (0.08, 0.392, -0.08), (0.34, 0.392, 0.06), 0.014, STICK)
    rod(s, g, "Bucket Stick R", (0.1, 0.398, -0.04), (0.33, 0.4, 0.1), 0.014, STICK)
    s.box("Phone Speaker", g, (-0.22, 0.365, 0.03), (0.07, 0.17, 0.07), (0.08, 0.08, 0.09), rot=(0, 20, 90), shape="Capsule", rough=0.5)
    s.box("Speaker LED", g, (-0.22, 0.4, -0.004), (0.01, 0.01, 0.01), (0.2, 0.5, 1.0), shape="Sphere", emissive=(0.2, 0.5, 1.0),
          emissive_intensity=8.0, shadows=False)
    sign = s.entity("Tips Sign", g, (0.0, 0.16, -0.22), (-14.0, -8.0, 0.0))
    s.box("Cardboard", sign, (0.0, 0.0, 0.0), (0.3, 0.2, 0.006), (0.62, 0.48, 0.32), rough=0.95)
    scrawl(s, sign, "Tips", (0.0, 0.01, -0.004), "TIPS :)", 0.07, (0.1, 0.1, 0.12), font=MARKER)


def loonie_and_transfer(s, g):
    """s02: the café transfer pinned up, and the first tip, a loonie drilled through and hung on a
    red thread from a pin beside it (a tag under it says so). On a wall or a board."""
    _sheet(s, g, "Cafe Transfer", "CafeTransfer", (0.0, 0.0, -0.004), 0.15, 0.206, tilt=-4.0)
    _pin(s, g, "Transfer Pin", (0.006, 0.09, -0.01))
    thread_top = (0.13, 0.07, -0.01)
    coin = (0.13, -0.035, -0.012)
    _pin(s, g, "Loonie Pin", thread_top, (0.1, 0.35, 0.85))
    rod(s, g, "Thread", thread_top, (coin[0], coin[1] + 0.016, coin[2]), 0.0025, (0.8, 0.08, 0.08), shadows=False)
    s.box("Loonie", g, coin, (0.0265, 0.003, 0.0265), LOONIE, rot=(90, 0, 0), shape="Cylinder", metallic=0.85, rough=0.3)
    s.box("Loonie Hole", g, (coin[0], coin[1] + 0.009, coin[2] - 0.002), (0.004, 0.001, 0.004), (0.05, 0.05, 0.05), rot=(90, 0, 0), shape="Cylinder",
          shadows=False)
    s.box("Tag", g, (0.13, -0.085, -0.003), (0.07, 0.035, 0.002), (0.97, 0.96, 0.9), rot=(0, 0, 3.0), shadows=False)
    scrawl(s, g, "Tag Text", (0.13, -0.085, -0.005), "1st tip!", 0.018, (0.12, 0.16, 0.42), tilt=3.0)


def espresso_tin(s, g):
    """s03: the café's house brushes, handles up in a stained espresso tin. On a bench or shelf."""
    s.box("Tin", g, (0.0, 0.055, 0.0), (0.085, 0.11, 0.085), (0.5, 0.1, 0.08), shape="Cylinder", metallic=0.6, rough=0.45)
    s.box("Tin Band", g, (0.0, 0.07, 0.0), (0.087, 0.035, 0.087), (0.88, 0.8, 0.6), shape="Cylinder", metallic=0.3, rough=0.6)
    s.box("Tin Rim", g, (0.0, 0.109, 0.0), (0.087, 0.004, 0.087), (0.75, 0.75, 0.78), shape="Cylinder", metallic=0.9, rough=0.3)
    s.box("Coffee Stain", g, (0.03, 0.035, -0.032), (0.03, 0.05, 0.004), (0.22, 0.12, 0.06), rot=(0, 40, 0), rough=0.9, shadows=False)
    for i, (dx, dz, lean) in enumerate(((-0.012, 0.0, -9.0), (0.014, 0.008, 11.0))):
        brush = s.entity(f"Brush {i}", g, (dx, 0.02, dz), (0.0, 0.0, lean))
        rod(s, brush, "Rod", (0.0, 0.0, 0.0), (0.0, 0.3, 0.0), 0.006, CHROME, metallic=0.9)
        rod(s, brush, "Grip", (0.0, 0.17, 0.0), (0.0, 0.3, 0.0), 0.014, BLACK, rough=0.8)
        s.box("End Cap", brush, (0.0, 0.302, 0.0), (0.016, 0.008, 0.016), (0.85, 0.1, 0.1), shape="Cylinder")


# ---- the garage's: the dive bar, the legion, the roller rink ----------------------------------

def bar_rug(s, g, rolled=False):
    """s04: the bar's threadbare rug. Laid out under the kit (the origin is the rug's middle on the
    floor, 1.7 x 2.2 m; the garage key goes on its own, garage_key()), or rolled up later (a roll
    along x, tied, the key's tag on the string)."""
    if not rolled:
        textured(s.box("Bar Rug", g, (0.0, 0.006, 0.0), (1.7, 0.01, 2.2), (1, 1, 1), rough=1.0, shadows=False), "RugBar")
        return
    roll = s.box("Rolled Rug", g, (0.0, 0.11, 0.0), (0.22, 1.7, 0.22), (1, 1, 1), rot=(0, 0, 90), shape="Cylinder", rough=1.0)
    textured(roll, "RugBar", (1.0, 0.3))
    for x in (-0.5, 0.5):
        s.box(f"Tie {x}", g, (x, 0.11, 0.0), (0.012, 0.232, 0.232), (0.75, 0.66, 0.48), shape="Cylinder", rot=(0, 0, 90), rough=0.9)
    garage_key(s, g, (0.5, 0.12, -0.13), nail=False)


def garage_key(s, g, key_at=(0.0, 0.0, 0.0), nail=True):
    """The garage key the door take paid for, its tag saying so, on a nail (or tied to the rug)."""
    if nail:
        _pin(s, g, "Key Nail", (key_at[0], key_at[1] + 0.04, key_at[2]), STEEL)
    ring = (key_at[0], key_at[1] + 0.012, key_at[2])
    s.box("Key Ring", g, ring, (0.028, 0.003, 0.028), CHROME, rot=(90, 0, 0), shape="Cylinder", metallic=0.9, rough=0.3)
    s.box("Key", g, (key_at[0], key_at[1] - 0.025, key_at[2]), (0.022, 0.05, 0.003), BRASS, metallic=0.85, rough=0.35)
    s.box("Key Tag", g, (key_at[0] + 0.03, key_at[1] - 0.02, key_at[2] - 0.002), (0.045, 0.028, 0.002), (0.95, 0.85, 0.3), rot=(0, 0, -12),
          shadows=False)
    scrawl(s, g, "Key Tag Text", (key_at[0] + 0.03, key_at[1] - 0.02, key_at[2] - 0.004), "GARAGE", 0.011, (0.1, 0.1, 0.12), tilt=-12.0,
           font=MARKER)


def family_photo(s, g):
    """s05: the request slip folded round the photo of the cousins dancing, pinned up together."""
    _sheet(s, g, "Request Slip", "RequestSlip", (0.07, -0.01, -0.003), 0.1, 0.125, tilt=8.0)
    _sheet(s, g, "Photo", "FamilyPhoto", (-0.02, 0.0, -0.006), 0.18, 0.13, tilt=-3.0, thick=0.002)
    _pin(s, g, "Photo Pin L", (-0.1, 0.055, -0.01))
    _pin(s, g, "Photo Pin R", (0.11, 0.045, -0.01), (0.95, 0.8, 0.15))


def mirror_ball(s, g):
    """s06: the roller rink's mirror ball, dented, turning under the ceiling on its motor, a pin
    spot on it and three spots of light thrown off it going round the room. The origin is on the
    ceiling."""
    rod(s, g, "Chain", (0.0, 0.0, 0.0), (0.0, -0.3, 0.0), 0.008, STEEL, metallic=0.8, shadows=False)
    s.box("Motor", g, (0.0, -0.33, 0.0), (0.08, 0.06, 0.08), (0.12, 0.12, 0.13), shape="Cylinder", metallic=0.5)
    spin = s.entity("Ball Spin", g, (0.0, -0.53, 0.0))
    motion(spin, "Spin", speed=24.0, axis=(0, 1, 0))
    ball = s.box("Mirror Ball", spin, (0.0, 0.0, 0.0), (0.3, 0.29, 0.3), (1, 1, 1), shape="Sphere", metallic=0.95, rough=0.12)
    textured(ball, "MirrorTiles", (2.0, 1.0))
    s.box("Dent", spin, (0.1, -0.06, -0.09), (0.09, 0.07, 0.03), (0.3, 0.3, 0.32), rot=(20, 45, 0), metallic=0.9, rough=0.4)
    for k in range(3):
        a = math.radians(120 * k + 15)
        aim = (math.sin(a), 0.35 - 0.3 * k, math.cos(a))
        light(s, spin, f"Speck {k}", (0.0, 0.0, 0.0), kind="Spot", color=(1.0, 0.96, 0.9), intensity=5.0, range_=5.0,
              rot=[math.degrees(math.atan2(-aim[1], math.hypot(aim[0], aim[2]))), math.degrees(math.atan2(aim[0], aim[2])), 0.0],
              inner=2.0, outer=4.0)
    can = (0.45, -0.05, -0.35)
    s.box("Pin Spot", g, can, (0.07, 0.12, 0.07), BLACK, rot=(-50, 135, 0), shape="Cylinder", metallic=0.5)
    target = (0.0, -0.53, 0.0)
    dx, dy, dz = (target[i] - can[i] for i in range(3))
    light(s, g, "Pin Spot Light", can, kind="Spot", color=(1.0, 0.95, 0.85), intensity=6.0, range_=2.0,
          rot=[math.degrees(math.atan2(-dy, math.hypot(dx, dz))), math.degrees(math.atan2(dx, dz)), 0.0], inner=6.0, outer=10.0)


# ---- the rehearsal space's: the pledge drive, the food court, the drive-in, the steel mill -----

def on_air_lamp(s, g):
    """s07: the radio station's red ON AIR lamp, wired up over a door, and the tape of the shift on
    a little shelf under it. On a wall."""
    s.box("Lamp Housing", g, (0.0, 0.0, -0.045), (0.46, 0.15, 0.09), (0.08, 0.08, 0.09), metallic=0.5, rough=0.4)
    face = s.box("Lamp Face", g, (0.0, 0.0, -0.092), (0.42, 0.12, 0.004), (0.8, 0.05, 0.04), emissive=(1.0, 0.08, 0.05),
                 emissive_intensity=3.5, shadows=False)
    glow_light(face, color=(1.0, 0.12, 0.08), intensity=1.5, range_=2.2)
    scrawl(s, g, "On Air", (0.0, -0.002, -0.096), "ON AIR", 0.075, (1.0, 0.92, 0.88), lit=False)
    rod(s, g, "Lamp Cord", (0.22, 0.0, -0.02), (0.3, -0.45, -0.01), 0.008, BLACK, shadows=False)
    s.box("Shelf", g, (0.0, -0.22, -0.07), (0.36, 0.02, 0.14), (0.45, 0.3, 0.18), rough=0.8)
    for x in (-0.14, 0.14):
        s.box(f"Bracket {x}", g, (x, -0.25, -0.03), (0.02, 0.05, 0.06), STEEL, metallic=0.7)
    s.box("Tape Box", g, (-0.04, -0.12, -0.07), (0.19, 0.19, 0.025), (0.85, 0.82, 0.74), rot=(0, 0, 4), rough=0.8)
    scrawl(s, g, "Tape Label", (-0.04, -0.1, -0.084), "PLEDGE DRIVE\n3 AM SHIFT\nthe drummer", 0.018, (0.12, 0.16, 0.42), tilt=4.0)
    s.box("Reel", g, (0.1, -0.15, -0.075), (0.1, 0.012, 0.1), (0.7, 0.72, 0.74), rot=(90, 0, 0), shape="Cylinder", metallic=0.7)


def signed_kick_head(s, g):
    """s08: the food court's kick head, signed by the crowd, hung on a nail. On a wall."""
    s.box("Hoop", g, (0.0, 0.0, -0.012), (0.6, 0.02, 0.6), (0.08, 0.08, 0.09), rot=(90, 0, 0), shape="Cylinder", metallic=0.4)
    head = s.box("Signed Head", g, (0.0, 0.0, -0.024), (0.56, 0.004, 0.56), (1, 1, 1), rot=(90, 0, 0), shape="Cylinder", rough=0.6, shadows=False)
    textured(head, "KickHeadSigned")
    _pin(s, g, "Nail", (0.0, 0.31, -0.01), STEEL)


def amber_lamp(s, g):
    """s09: the projectionist's amber count-in lamp on a stand, blinking with the beat. On the
    floor."""
    for k in range(3):
        a = math.radians(120 * k + 30)
        rod(s, g, f"Leg {k}", (0.22 * math.cos(a), 0.0, 0.22 * math.sin(a)), (0.0, 0.3, 0.0), 0.016, BLACK, metallic=0.5)
    rod(s, g, "Pole", (0.0, 0.3, 0.0), (0.0, 1.42, 0.0), 0.022, BLACK, metallic=0.5)
    s.box("Lamp Box", g, (0.0, 1.5, 0.0), (0.16, 0.16, 0.12), (0.16, 0.16, 0.17), metallic=0.5, rough=0.4)
    s.box("Hood", g, (0.0, 1.585, -0.08), (0.16, 0.01, 0.06), (0.16, 0.16, 0.17), rot=(-15, 0, 0), metallic=0.5)
    lens = s.box("Amber Lens", g, (0.0, 1.5, -0.062), (0.13, 0.01, 0.13), (1.0, 0.6, 0.1), rot=(90, 0, 0), shape="Cylinder",
                 emissive=(1.0, 0.55, 0.08), emissive_intensity=6.0, shadows=False)
    glow = light(s, g, "Amber Glow", (0.0, 1.5, -0.15), color=(1.0, 0.6, 0.15), intensity=2.5, range_=2.5)
    motion(glow, "Pulse", amount=0.9, speed=0.4, music=True)
    motion(lens, "Pulse", amount=0.12, speed=0.4, music=True)
    s.box("Toggle", g, (0.06, 1.44, -0.062), (0.015, 0.03, 0.02), CHROME, metallic=0.9)
    scrawl(s, g, "Count In", (0.0, 1.405, -0.061), "COUNT IN", 0.016, (0.9, 0.85, 0.7), lit=False)
    rod(s, g, "Cable", (0.0, 1.45, 0.06), (0.25, 0.0, 0.3), 0.008, BLACK, shadows=False)


TAPE_BANDS = (("THE DIMMERS", (0.95, 0.95, 0.92)), ("GLUE TRAP", (0.95, 0.82, 0.2)), ("HALF STACK", (0.85, 0.2, 0.18)),
              ("MONDAY SOCIETY", (0.25, 0.5, 0.85)), ("NO SOUNDCHECK", (0.35, 0.7, 0.35)))


def stencilled_case(s, g):
    """s10: the tour crew's road case, five bands' tape on its lid and the player's band name
    stencilled on its front. On the floor, 0.9 m wide."""
    w, h, d = 0.9, 0.62, 0.56
    s.box("Body", g, (0.0, h / 2, 0.0), (w, h, d), (0.06, 0.06, 0.065), rough=0.6)
    for y in (0.02, h - 0.02):
        s.box(f"Edge Front {y}", g, (0.0, y, -d / 2 - 0.004), (w + 0.01, 0.03, 0.012), ALU, metallic=0.8, rough=0.35)
        s.box(f"Edge Back {y}", g, (0.0, y, d / 2 + 0.004), (w + 0.01, 0.03, 0.012), ALU, metallic=0.8, rough=0.35)
    s.box("Lid Seam", g, (0.0, h * 0.7, -d / 2 - 0.005), (w + 0.01, 0.025, 0.012), ALU, metallic=0.8, rough=0.35)
    for dx in (-w / 2, w / 2):
        for dz in (-d / 2, d / 2):
            for y in (0.03, h - 0.03):
                s.box(f"Corner {dx} {dz} {y}", g, (dx, y, dz), (0.06, 0.06, 0.06), (0.8, 0.8, 0.82), shape="Sphere", metallic=0.8, rough=0.3)
    for dx in (-w / 4, w / 4):
        s.box(f"Latch {dx}", g, (dx, h * 0.7, -d / 2 - 0.012), (0.08, 0.05, 0.015), ALU, metallic=0.9, rough=0.3)
    for side in (-1, 1):
        s.box(f"Handle {side}", g, (side * (w / 2 + 0.01), h * 0.55, 0.0), (0.02, 0.04, 0.16), BLACK, metallic=0.5)
    # The tape on the lid, one strip a band, a little crooked.
    for i, (name, colour) in enumerate(TAPE_BANDS):
        z = -0.2 + i * 0.1
        yaw = (-3.0, 2.0, -1.0, 4.0, -2.5)[i]
        s.box(f"Tape {i}", g, (0.0, h + 0.002, z), (0.7, 0.003, 0.05), colour, rot=(0, yaw, 0), rough=0.6, shadows=False)
        scrawl(s, g, f"Tape Name {i}", (0.0, h + 0.0045, z), name, 0.03, (0.08, 0.08, 0.1), facing="up", spin=yaw, font=MARKER)
    # The band's name across the front: stencilled (the readout says BAND NAME TBD until there is one).
    readout(scrawl(s, g, "Stencil", (0.0, h * 0.4, -d / 2 - 0.006), "", 0.075, (0.95, 0.95, 0.92), font=MARKER), "BandName", max_letters=16,
            upper=True)
    scrawl(s, g, "Fragile", (0.0, h * 0.2, -d / 2 - 0.006), "HANDLE WITH CARE", 0.03, (0.95, 0.95, 0.92), font=MARKER)


# ---- the studio's: the gardens, the stadium, the event horizon -------------------------------

def gardens_banner(s, g):
    """s11: a miniature of the arena's rafter banner: maroon felt, gold trim, the band's name and
    SOLD OUT, hung from the ceiling on two cords. The origin is the dowel's middle; the banner
    hangs 0.95 m below it."""
    rod(s, g, "Dowel", (-0.36, 0.0, 0.0), (0.36, 0.0, 0.0), 0.02, (0.5, 0.36, 0.2))
    for x in (-0.33, 0.33):
        rod(s, g, f"Cord {x}", (x, 0.0, 0.0), (x * 0.4, 0.7, 0.0), 0.004, GOLD, shadows=False)
    s.box("Felt", g, (0.0, -0.4, -0.012), (0.62, 0.78, 0.006), FELT, rough=0.95)
    for k, x in enumerate((-0.16, 0.16)):
        s.box(f"Tail {k}", g, (x, -0.8, -0.012), (0.22, 0.22, 0.006), FELT, rot=(0, 0, 45), rough=0.95)
    for y in (-0.04, -0.76):
        s.box(f"Trim {y}", g, (0.0, y, -0.016), (0.6, 0.012, 0.003), GOLD, metallic=0.7, rough=0.35, shadows=False)
    for x in (-0.29, 0.29):
        s.box(f"Trim Side {x}", g, (x, -0.4, -0.016), (0.012, 0.72, 0.003), GOLD, metallic=0.7, rough=0.35, shadows=False)
    scrawl(s, g, "Gardens", (0.0, -0.13, -0.017), "THE GARDENS", 0.045, GOLD, lit=True)
    readout(scrawl(s, g, "Band Name", (0.0, -0.36, -0.017), "", 0.07, (0.97, 0.95, 0.9), font=MARKER), "BandName", max_letters=14, upper=True)
    scrawl(s, g, "Sold Out", (0.0, -0.58, -0.017), "SOLD OUT\nHOMETOWN NIGHT", 0.035, GOLD, lit=True)


def headline_ticket(s, g):
    """s12: the hometown headline ticket, framed under glass with a brass plate. On a wall."""
    s.box("Frame", g, (0.0, 0.0, -0.015), (0.36, 0.2, 0.03), (0.08, 0.07, 0.07), rough=0.4)
    s.box("Mat", g, (0.0, 0.0, -0.031), (0.32, 0.16, 0.002), (0.92, 0.9, 0.86), shadows=False)
    _sheet(s, g, "Ticket", "HeadlineTicket", (0.0, 0.012, -0.033), 0.25, 0.1, thick=0.002)
    s.box("Plate", g, (0.0, -0.06, -0.033), (0.1, 0.018, 0.002), GOLD, metallic=0.9, rough=0.25, shadows=False)
    scrawl(s, g, "Plate Text", (0.0, -0.06, -0.035), "HOME", 0.01, (0.1, 0.08, 0.04), lit=True)


def hall_of_fame_stand(s, g):
    """s13: the conductor's music stand, its brass face engraved with the band's name among the
    inductees, and the baton across it. On the floor."""
    for k in range(3):
        a = math.radians(120 * k + 90)
        rod(s, g, f"Leg {k}", (0.25 * math.cos(a), 0.0, 0.25 * math.sin(a)), (0.0, 0.32, 0.0), 0.018, BRASS, metallic=0.85, rough=0.3)
    rod(s, g, "Pole", (0.0, 0.32, 0.0), (0.0, 1.0, 0.0), 0.024, BRASS, metallic=0.85, rough=0.3)
    desk = s.entity("Desk", g, (0.0, 1.16, 0.0), (-22.0, 0.0, 0.0))
    s.box("Brass Face", desk, (0.0, 0.0, 0.0), (0.52, 0.36, 0.012), BRASS, metallic=0.55, rough=0.35)
    s.box("Lip", desk, (0.0, -0.185, -0.025), (0.52, 0.02, 0.05), BRASS, metallic=0.55, rough=0.35)
    ink = (0.18, 0.12, 0.05)
    scrawl(s, desk, "Hall Of Fame", (0.0, 0.13, -0.007), "DRUMMER HALL OF FAME", 0.024, ink, lit=True)
    scrawl(s, desk, "Inductees", (-0.12, 0.0, -0.007), "THE DIMMERS\nGLUE TRAP\nHALF STACK", 0.017, ink, lit=True)
    readout(scrawl(s, desk, "Engraved Name", (0.12, 0.0, -0.007), "", 0.024, ink, lit=True), "BandName", max_letters=14, upper=True)
    # A little light of its own, as a showcase has, so the brass reads in a dark room.
    light(s, g, "Showcase Light", (0.0, 1.75, -0.45), color=(1.0, 0.86, 0.62), intensity=1.6, range_=1.4)
    rod(s, desk, "Baton", (-0.22, -0.17, -0.04), (0.2, -0.16, -0.05), 0.008, WHITE, rough=0.4)
    s.box("Baton Grip", desk, (-0.2, -0.17, -0.04), (0.03, 0.025, 0.025), (0.6, 0.45, 0.3), shape="Sphere", rough=0.5)


BUILDERS = {
    "milk-crate": ("Busking Crate", busking_crate),
    "drilled-loonie": ("First Tip", loonie_and_transfer),
    "espresso-tin": ("Espresso Tin", espresso_tin),
    "bar-rug": ("Bar Rug", bar_rug),
    "family-photo": ("Family Photo", family_photo),
    "mirror-ball": ("Mirror Ball", mirror_ball),
    "on-air-lamp": ("On Air Lamp", on_air_lamp),
    "signed-kick-head": ("Signed Kick Head", signed_kick_head),
    "amber-lamp": ("Amber Lamp", amber_lamp),
    "stencilled-case": ("Stencilled Case", stencilled_case),
    "gardens-banner": ("Gardens Banner", gardens_banner),
    "headline-ticket": ("Headline Ticket", headline_ticket),
    "hall-of-fame-stand": ("Hall Of Fame Stand", hall_of_fame_stand),
}


# The items every room has the same, as Assets/Prefabs/Hideout/<file>.prefab (make_prefabs.py
# writes them from their builders above): item id -> prefab file name.
PREFABS = {
    "milk-crate": "BuskingCrate",
    "drilled-loonie": "FirstTip",
    "espresso-tin": "EspressoTin",
}


def place(s, parent, item, pos, yaw=0.0, view=None, key=None, key_yaw=0.0, **options):
    """item's keepsake at pos (room space), turned by yaw (see the module's note), under a
    HideoutItemSlot named for the item. view: the tour camera's place from the item's middle,
    for one the room hides from its doorway (a slot's ViewOffset); None works it out. key (the
    bar rug laid out): where the garage key hangs, in room space, facing key_yaw; it has a slot of
    its own, after the rug's, so the tour still frames the rug."""
    name, build = BUILDERS[item]
    e = slot(s, parent, name, item, pos, view)
    e.components[0]["Rotation"] = [0.0, round(yaw, 4), 0.0]
    if item in PREFABS and not options:
        prefab(s, e, PREFABS[item])
    else:
        build(s, e, **options)
    if key is not None:
        k = slot(s, parent, "Garage Key", item, key)
        k.components[0]["Rotation"] = [0.0, round(key_yaw, 4), 0.0]
        garage_key(s, k)
    return e


def place_all(s, parent, places):
    """places: item id -> (pos, yaw) or (pos, yaw, options dict)."""
    for item, spec in places.items():
        pos, yaw = spec[0], spec[1]
        options = spec[2] if len(spec) > 2 else {}
        view = options.pop("view", None) if options else None
        place(s, parent, item, pos, yaw, view, **options)
