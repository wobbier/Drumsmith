"""records_dress: the furniture the four hideout rooms keep the player's record collection in, and
their most-played walls (DRU-103; Docs/Hideout-and-Progression.md -> The room's record displays).

Every piece here wraps hideoutgen.record_display(): the HideoutRecords marker comes first and the
furniture goes under it, so a storage unit's crate, shoebox or shelf appears only once the unit is
in the room (Progression.json Collection.Storage) and an early collection looks sparse rather
than showing empty shelving. The rooms share these so the same kind of thing looks the same in
each room; what changes from room to room is which pieces a room uses (shabby in the basement,
excellent in the studio).

Call them from a room builder inside hideoutgen.later(), so the entities made before keep their
GUIDs. Room space as the rooms: metres, y up, the floor at 0.

Trap: anything you put under a display's marker (its crate, shoebox, shelf, extra pieces) is in
the marker's space: positions are relative to the marker's base, not room space (venuegen
transforms are local to the parent). The pieces here build their furniture that way; a room's own
extra furniture under a marker must subtract the marker's base first. Directions (Along, Out) on
the markers themselves are room space.

Directions: a wall is named by the way its pictures look ('-z' the back wall, '-x' the right wall,
'+x' the left wall, '+z' the front wall). Displays run left to right as the room sees them.
"""
import math

from hideoutgen import PEN, light, look_rotation, milk_crate, prefab, record_display, scrawl, textured

LP = (0.31, 0.31, 0.006)          # a 12" sleeve: across, high, thick
LP_CRATE = (0.3, 0.3, 0.006)      # a sleeve in a milk crate, as the library's crate has them
TAPE = (0.109, 0.069, 0.017)      # a cassette case (the builder's own size)

CARDBOARD = (0.62, 0.45, 0.28)
SHOEBOX_CAPACITY = 17
SHOEBOX_LABEL = "SIZE 10"
SHOEBOX_WALL = 0.005
SHOEBOX_SPACING = 0.022
SHOEBOX = (0.55, 0.16, 0.1)       # an orange-red trainer box
SHOEBOX_LID = (0.6, 0.18, 0.11)
CINDER = (0.5, 0.5, 0.48)
CINDER_HOLE = (0.16, 0.16, 0.16)
PLANK = (0.95, 0.86, 0.74)        # an offcut of pine: the Plywood texture, tinted
STEEL_SHELF = (0.33, 0.34, 0.36)  # boltless steel shelving
CHIPBOARD = (0.58, 0.47, 0.33)
WALNUT = (0.3, 0.19, 0.11)
BRASS_LAMP = (0.72, 0.56, 0.28)

# Which way is "right" along a wall, as the room sees it (left-handed: looking along +z, right is
# +x; looking along +x, right is -z).
RIGHT_OF = {"-z": (1.0, 0.0, 0.0), "-x": (0.0, 0.0, -1.0), "+x": (0.0, 0.0, 1.0), "+z": (-1.0, 0.0, 0.0)}
OUT_OF = {"-z": (0.0, 0.0, -1.0), "-x": (-1.0, 0.0, 0.0), "+x": (1.0, 0.0, 0.0), "+z": (0.0, 0.0, 1.0)}
YAW_OF = {"-z": 0.0, "-x": 90.0, "+x": -90.0, "+z": 180.0}   # turns a piece built facing -z to face the wall's way


def _add(a, b, k=1.0):
    return tuple(a[i] + b[i] * k for i in range(3))


def _yawed(yaw):
    a = math.radians(yaw)
    return (round(math.sin(a), 4), 0.0, round(math.cos(a), 4))


# ---- tapes ------------------------------------------------------------------------------------

def tape_pile(s, parent, name, base, unit="tape-stack", capacity=3):
    """A few tapes piled up wherever they were left (a shelf, a speaker): base is the surface under
    them. Nothing to appear with them but the tapes."""
    return record_display(s, parent, name, base, mode="Tapes", unit=unit, capacity=capacity, stack=True, spacing=0.018,
                          covers=0)


def shoebox(s, parent, name, base, unit="tape-shoebox", capacity=SHOEBOX_CAPACITY, yaw=0.0, label=SHOEBOX_LABEL):
    """The bottom of a trainer box, lid off beside it, the tapes standing in it front to back, J-cards
    to the front. base: the floor (or shelf) under the box's middle; yaw turns the box (0: the
    tapes face -z, at the camera)."""
    along = _yawed(yaw)
    # Fanned back like a hand flipping through them, so from above each J-card shows over the next.
    e = record_display(s, parent, name, _add(_add(base, (0.0, SHOEBOX_WALL, 0.0)), along, -0.01), mode="Tapes",
                       unit=unit, capacity=capacity, along=along, spacing=SHOEBOX_SPACING, lean=38.0, covers=0)
    pos = (along[0] * 0.01, -SHOEBOX_WALL, along[2] * 0.01)
    if capacity == SHOEBOX_CAPACITY and label == SHOEBOX_LABEL:
        prefab(s, e, "TapeShoebox", pos, (0, yaw, 0))
    else:
        shoebox_pieces(s, s.entity("Shoebox", e, pos, (0, yaw, 0)), capacity, label)
    return e


def shoebox_pieces(s, box, capacity=SHOEBOX_CAPACITY, label=SHOEBOX_LABEL):
    """The box and loose lid, measured from the floor under the box's centre."""
    length = capacity * SHOEBOX_SPACING + 0.08
    wide, high, wall = 0.15, 0.05, SHOEBOX_WALL
    s.box("Box Bottom", box, (0.0, wall / 2, 0.0), (wide, wall, length), SHOEBOX, rough=0.85)
    for side in (-1, 1):
        s.box(f"Box Side {side}", box, (side * (wide - wall) / 2, high / 2, 0.0), (wall, high, length), SHOEBOX, rough=0.85)
        s.box(f"Box End {side}", box, (0.0, high / 2, side * (length - wall) / 2), (wide, high, wall), SHOEBOX, rough=0.85)
    s.box("Box Label", box, (0.0, high * 0.5, -length / 2 - 0.0012), (0.07, 0.035, 0.0015), (0.93, 0.92, 0.88), rough=0.9, shadows=False)
    scrawl(s, box, "Box Label Text", (0.0, high * 0.5, -length / 2 - 0.0025), label, 0.014, (0.1, 0.1, 0.12), font=PEN)
    # The lid, upside down beside it.
    s.box("Lid Top", box, (wide + 0.03, 0.002, 0.02), (wide + 0.01, 0.004, length + 0.01), SHOEBOX_LID, rot=(0.0, 7.0, 0.0), rough=0.85)
    for side in (-1, 1):
        s.box(f"Lid Rim {side}", box, (wide + 0.03 + side * (wide / 2), 0.016, 0.02), (0.004, 0.028, length + 0.01), SHOEBOX_LID,
              rot=(0.0, 7.0, 0.0), rough=0.85)


def tape_run(s, parent, name, base, facing, unit, capacity, covers=8, lean=4.0):
    """Tapes standing in a row on a shelf against a wall (the tape rack's and tape wall's shelves),
    their white spines to the room: base is the shelf under the middle of a full run, facing the
    wall the shelf stands against, named as for a picture ('-x' the right wall). The run goes
    right to left as the room sees it (a tape's spine is on its J-card's right)."""
    r = RIGHT_OF[facing]
    return record_display(s, parent, name, base, mode="Tapes", unit=unit, capacity=capacity, along=(-r[0], 0.0, -r[2]),
                          spacing=0.02, lean=lean, covers=covers)


# ---- vinyl ------------------------------------------------------------------------------------

def record_milk_crate(s, parent, name, centre, unit, capacity=15, model="CrateRed", yaw=0.0, floor=0.0, lean=10.0,
                      run=15):
    """A milk crate of records on the floor (or on something at floor), their covers to the front
    (yaw 0: to -z). run: how many records the crate's run is laid out for (the unit may hold fewer,
    which then stand at the front)."""
    x, z = centre
    e = record_display(s, parent, name, (x, floor + 0.15, z), mode="Crate", unit=unit, capacity=max(capacity, run),
                       along=_yawed(yaw), spacing=0.02, sleeve=LP_CRATE, lean=lean, covers=6)
    crate = s.entity("Crate Turn", e, (0.0, -0.15, 0.0), (0.0, yaw, 0.0))
    milk_crate(s, crate, "Milk Crate", (0.0, 0.165, 0.0), (0.34, 0.33, 0.34), model)
    return e


def record_row(s, parent, name, base, along, unit, capacity, spacing=0.012, lean=3.0, covers=6, sleeve=LP):
    """Records standing in a row on a shelf, spines to the room (along runs along the shelf), the
    end one's cover showing."""
    return record_display(s, parent, name, base, mode="Shelf", unit=unit, capacity=capacity, along=along, spacing=spacing,
                          sleeve=sleeve, lean=lean, covers=covers)


def record_face_out(s, parent, name, base, facing, unit, capacity, spacing=0.016, lean=12.0, covers=4):
    """Records standing face out, front to back (a browser bin or a lean against the wall): facing
    is the wall the covers look away from, as for a picture."""
    out = OUT_OF[facing]
    along = (-out[0], 0.0, -out[2])
    return record_display(s, parent, name, base, mode="Shelf", unit=unit, capacity=capacity, along=along, spacing=spacing,
                          sleeve=LP, lean=lean, covers=covers)


# ---- furniture --------------------------------------------------------------------------------

def cinder_block(s, parent, name, centre, yaw=0.0):
    """A 39 x 19 x 19 cm concrete block lying with its two holes to the front (yaw 0: to -z)."""
    return prefab(s, parent, "CinderBlock", centre, (0, yaw, 0), instance_name=name)


def cinder_block_pieces(s, b):
    s.box("Block", b, (0.0, 0.0, 0.0), (0.39, 0.19, 0.19), CINDER, rough=0.98)
    for dx in (-0.1, 0.1):
        s.box(f"Hole {dx}", b, (dx, 0.0, -0.0955), (0.13, 0.12, 0.002), CINDER_HOLE, rough=1.0, shadows=False)


def plank_shelf(s, parent, name, centre, length, facing="-z", levels=2, depth=0.24, block_gap=None):
    """Planks on cinder blocks against a wall: centre is the floor at the middle of the front of the
    blocks' footprint; levels of planks, a block either end under each (and one in the middle of a
    long run). Returns the top of each plank, as heights, for runs to stand on."""
    yaw = YAW_OF[facing]
    g = s.entity(name, parent, centre, (0.0, yaw, 0.0))
    tops = []
    y = 0.0
    ends = [-length / 2 + 0.24, length / 2 - 0.24] + ([0.0] if length > 1.3 else [])
    for level in range(levels):
        for k, x in enumerate(ends):
            cinder_block(s, g, f"Block {level}.{k}", (x + (0.02 if level % 2 else 0.0), y + 0.095, 0.0))
        y += 0.19
        plank = s.box(f"Plank {level}", g, (0.0, y + 0.012, 0.0), (length, 0.024, depth), (1, 1, 1), rot=(0.0, 0.0, 0.4 * (level - 0.5)),
                      rough=0.85)
        textured(plank, "Plywood", (length / 1.2, 0.25), tint=PLANK)
        y += 0.024
        tops.append(round(y, 4))
    return tops


# Shelf heights are also used to position the records themselves in rehearsal.py.
BAY_SHELVES = (0.1, 0.6, 0.95, 1.3)


def steel_bay_pieces(s, g):
    """The rehearsal room's steel bay, measured from the middle of its front edge."""
    wide, depth, top = 0.7, 0.4, BAY_SHELVES[-1] + 0.02
    # Built facing -z: the wall behind at +z (depth), the front edge at z = 0.
    for sx in (-1, 1):
        for sz in (0.015, depth - 0.015):
            s.box(f"Upright {sx} {sz}", g, (sx * (wide / 2 - 0.015), top / 2, sz), (0.03, top, 0.03), STEEL_SHELF, metallic=0.5, rough=0.5)
    for i, h in enumerate(BAY_SHELVES):
        s.box(f"Shelf {i}", g, (0.0, h - 0.009, depth / 2), (wide - 0.01, 0.018, depth - 0.01), CHIPBOARD, rough=0.85)
        s.box(f"Shelf Lip {i}", g, (0.0, h - 0.03, 0.006), (wide, 0.04, 0.012), STEEL_SHELF, metallic=0.5, rough=0.5)


# Cube dimensions and the height of each unit's plinth. Only the two-wide
# single row sits on another unit. The studio uses these to place the records.
CELL, BOARD = 0.36, 0.025
SHELF_PLINTH = 0.002
WALNUT_UNITS = {(1, 1): ("WalnutCube", 0.06), (2, 1): ("WalnutShelf", SHELF_PLINTH), (2, 3): ("WalnutWall", 0.06)}


def walnut_pieces(s, g, columns, rows):
    """The studio's open-front units, measured from their front edge."""
    cell, board, depth = CELL, BOARD, 0.38
    _, plinth = WALNUT_UNITS[columns, rows]
    wide = columns * cell + (columns + 1) * board
    high = rows * cell + (rows + 1) * board
    s.box("Plinth", g, (0.0, plinth / 2, depth / 2 + 0.02), (wide - 0.06, plinth, depth - 0.04), (0.06, 0.05, 0.045), rough=0.7)
    s.box("Back", g, (0.0, plinth + high / 2, depth - 0.006), (wide, high, 0.012), WALNUT, rough=0.55)
    for c in range(columns + 1):
        x = -wide / 2 + board / 2 + c * (cell + board)
        s.box(f"Side {c}", g, (x, plinth + high / 2, depth / 2), (board, high, depth), WALNUT, rough=0.5)
    for r in range(rows + 1):
        y = plinth + board / 2 + r * (cell + board)
        s.box(f"Board {r}", g, (0.0, y, depth / 2), (wide, board, depth), WALNUT, rough=0.5)


# ---- most played --------------------------------------------------------------------------------

def taped_wall(s, parent, name, centre, facing, count=3, spacing=0.36, crooked=9.0):
    """The basement's: bare sleeves taped up on the wall, crooked. centre: on the wall's face, the
    middle of the row."""
    out = OUT_OF[facing]
    return record_display(s, parent, name, _add(centre, out, 0.004), mode="Wall", capacity=count, along=RIGHT_OF[facing], out=out,
                          spacing=spacing, crooked=crooked)


def ledge_wall(s, parent, name, ledge, facing, count=5, spacing=0.36, length=None):
    """Sleeves stood up on a plank ledge screwed to the wall: ledge is the wall's face at the
    middle of the ledge's top. The ledge comes with the wall, whatever is on it."""
    out = OUT_OF[facing]
    right = RIGHT_OF[facing]
    length = length or count * spacing + 0.12
    yaw = YAW_OF[facing]
    g = s.entity(name + " Ledge", parent, ledge, (0.0, yaw, 0.0))
    plank = s.box("Ledge Plank", g, (0.0, -0.012, -0.045), (length, 0.024, 0.09), (1, 1, 1), rough=0.85)
    textured(plank, "Plywood", (length / 1.2, 0.25), tint=PLANK)
    lip = s.box("Ledge Lip", g, (0.0, 0.006, -0.086), (length, 0.036, 0.012), (1, 1, 1), rough=0.85)
    textured(lip, "Plywood", (length / 1.2, 0.05), tint=PLANK)
    for k in (-1, 1):
        s.box(f"Ledge Bracket {k}", g, (k * (length / 2 - 0.15), -0.06, -0.012), (0.02, 0.09, 0.02), (0.2, 0.2, 0.21), metallic=0.5, rough=0.5)
    # The sleeves stand on the ledge a little off the wall (base: the middle of the row's covers).
    base = _add(_add(ledge, out, 0.03), (0.0, LP[1] / 2 + 0.002, 0.0))
    return record_display(s, parent, name, base, mode="Wall", capacity=count, along=right, out=out, spacing=spacing)


def framed_wall(s, parent, name, centre, facing, count, columns, frame, spacing=0.42, rank=0, gold_first=False):
    """Covers in frames on the wall (each a board in the frame's colour behind the sleeve): centre
    on the wall's face at the middle of the grid."""
    out = OUT_OF[facing]
    return record_display(s, parent, name, _add(centre, out, 0.003), mode="Wall", capacity=count, columns=columns, along=RIGHT_OF[facing],
                          out=out, spacing=spacing, frame=frame, rank=rank, gold_first=gold_first)


def picture_light(s, parent, name, at, facing, width=0.3, intensity=1.6, reach=0.7):
    """A brass picture light over a frame: at is on the wall's face where its arm meets the wall.
    Its bar glows and a spot washes down the frame under it."""
    yaw = YAW_OF[facing]
    out = OUT_OF[facing]
    if width == 0.3:
        prefab(s, parent, "PictureLight", at, (0, yaw, 0), instance_name=name)
    else:
        picture_light_pieces(s, s.entity(name, parent, at, (0, yaw, 0)), width)
    eye = _add(_add(at, out, 0.13), (0.0, 0.02, 0.0))
    target = _add(_add(at, out, 0.0), (0.0, -reach, 0.0))
    return light(s, parent, name + " Spot", eye, kind="Spot", color=(1.0, 0.86, 0.66), intensity=intensity, range_=1.4,
                 rot=look_rotation(eye, target), inner=30.0, outer=58.0)


def picture_light_pieces(s, g, width=0.3):
    s.box("Mount", g, (0.0, 0.0, -0.008), (0.05, 0.04, 0.016), BRASS_LAMP, metallic=0.6, rough=0.35)
    s.box("Arm", g, (0.0, 0.025, -0.06), (0.012, 0.012, 0.1), BRASS_LAMP, rot=(-25.0, 0.0, 0.0), metallic=0.6, rough=0.35)
    s.box("Hood", g, (0.0, 0.045, -0.115), (width, 0.035, 0.05), BRASS_LAMP, metallic=0.6, rough=0.35)
    s.box("Tube", g, (0.0, 0.026, -0.112), (width * 0.92, 0.008, 0.02), (1.0, 0.9, 0.7), emissive=(1.0, 0.82, 0.55),
          emissive_intensity=6.0, shadows=False)


def turntable_record(s, parent, name, top, across=0.3):
    """The record on a turntable's platter, wearing the radio song's art on its label: top is the
    platter's top at its spindle."""
    return record_display(s, parent, name, top, mode="Turntable", sleeve=(across, across, 0.006))
