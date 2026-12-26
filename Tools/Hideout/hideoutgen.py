"""hideoutgen: helpers for writing hideout rooms on top of Tools/Venues/venuegen.py (which this
only reads from): the hideout markers (Game/Source/Components/Hideout/HideoutMarkers.h), textured
primitives, posters, motions, lights that can be animated, and particles.

Textures are Assets/Hideout/Textures/<Name>.png (Tools/Hideout/make_textures.py writes them).
"""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "Venues"))
from venuegen import Scene, look_rotation, vec, _r  # noqa: E402,F401

TEX = "Assets/Hideout/Textures/"

BLACK = (0.04, 0.04, 0.045)
CHROME = (0.75, 0.75, 0.78)
STEEL = (0.42, 0.43, 0.45)
BRASS = (0.78, 0.6, 0.25)
GOLD = (1.0, 0.78, 0.3)
WHITE = (0.9, 0.9, 0.88)
OFFWHITE = (0.82, 0.8, 0.74)
WOOD = (0.45, 0.3, 0.18)
CORK = (0.62, 0.45, 0.28)


# ---- markers ---------------------------------------------------------------------------------

def station(s, parent, name, kind, pos, view_offset, fov=45.0, label="", label_at=None):
    """label_at: where the label (and hover light) sits, in room space, for a station whose camera
    looks at something the overview can't see (HideoutStation LabelOffset); None: on pos."""
    e = s.entity(name, parent, pos)
    comp = {"Type": "HideoutStation", "Station": kind, "ViewOffset": [round(v, 4) for v in view_offset],
            "FieldOfView": fov}
    if label:
        comp["Label"] = label
    if label_at is not None:
        comp["LabelOffset"] = [round(label_at[i] - pos[i], 4) for i in range(3)]
    e.add(comp)
    return e


def records_station(s, parent, pos, view_offset=(0.9, 0.55, -1.9), fov=48.0, label="", name="Records Station", label_at=None):
    """The records station (HideoutStation Records): its label opens the collection panel, the
    player's records as covers with three ways to play each (Docs/Hideout-and-Progression.md →
    The records station). pos is what the camera looks at: the middle of the room's record
    storage (the tape and vinyl displays from record_display()), so the records show beside the
    panel; view_offset is where the camera stands from it. Not under a unit's display: a station
    under a marker whose unit isn't in the room yet would go with it. Storage the overview can't
    see (behind its camera) needs label_at: a spot in the overview for the label, by something to
    do with records; the camera still frames pos."""
    return station(s, parent, name, "Records", pos, view_offset, fov, label, label_at)


def speaker(e, low_cut=20.0, high_cut=20000.0, honk=0.0, honk_at=1500.0, width=1.0, drive=0.0):
    """HideoutSpeaker on the radio's station: what the radio plays through, heard standing at it.
    The defaults are the song as it is; the radio gets better with the room."""
    e.add({"Type": "HideoutSpeaker", "LowCut": _r(low_cut), "HighCut": _r(high_cut), "Honk": _r(honk), "HonkAt": _r(honk_at),
           "Width": _r(width), "Drive": _r(drive)})
    return e


def slot(s, parent, name, slot_name, pos=(0, 0, 0), view=None, prop=None):
    """An item's place. view: where the new items' tour camera stands, from the middle of the
    item's pieces (None: worked out, back toward the doorway). For a prop with a
    grouping root, use that root as the slot. An extra transform below the slot
    would count as another piece when Hideout measures the tour camera target."""
    e = prefab(s, parent, prop, pos, instance_name=name) if prop else s.entity(name, parent, pos)
    comp = {"Type": "HideoutItemSlot", "Slot": slot_name}
    if view:
        comp["ViewOffset"] = [round(v, 4) for v in view]
    e.add(comp)
    return e


PREFABS = "Assets/Prefabs/Hideout/"


def prefab(s, parent, name, pos=(0, 0, 0), rot=(0, 0, 0), instance_name=None):
    """Place a shared prop from Assets/Prefabs/Hideout, with its local hierarchy and links."""
    root = s.prop_prefab(PREFABS + name + ".prefab", parent, pos, rot)
    if instance_name is not None:
        root.name = instance_name
    return root


def lava_lamp(s, parent, base):
    lamp = slot(s, parent, "Lava Lamp", "Lamp")
    return prefab(s, lamp, "LavaLamp", base)


def records(s, parent, name, base, mode="Shelf", along=(0, 0, 1), out=(-1, 0, 0), spacing=0.035, slots=13,
            sleeve=(0.31, 0.31, 0.006), slide_out=0.2, lift=0.03, lean=6.0, view=(-2.0, 0.75, -0.9), fov=40.0,
            screen_x=0.585, library=True, unit="", capacity=0):
    """HideoutRecords: where the room keeps records. base is the middle of the run, at the bottom of
    the records; along runs first to last, out is the way a hovered record comes out (into the
    room; up for a crate) before it is held up to the camera. With library, the song library fills
    it with its list, the camera at view (from base) with fov: back far enough to show the room
    around the run, the run low in the picture and the held record over it, both at screen_x
    across it (the middle of the gap in the library's page). Directions are room space."""
    e = s.entity(name, parent, base)
    comp = {"Type": "HideoutRecords", "Mode": mode, "Library": bool(library), "Along": vec(along), "Out": vec(out),
            "Spacing": _r(spacing), "Slots": int(slots), "Sleeve": vec(sleeve), "SlideOut": _r(slide_out), "Lift": _r(lift),
            "Lean": _r(lean), "ViewOffset": vec(view), "FieldOfView": _r(fov), "ScreenX": _r(screen_x)}
    if unit:
        comp["Unit"] = unit
        comp["Capacity"] = int(capacity)
    e.add(comp)
    return e


def record_display(s, parent, name, base, mode="Crate", unit="", capacity=0, along=(0, 0, 1), out=(-1, 0, 0),
                   spacing=0.022, sleeve=(0.31, 0.31, 0.006), lean=8.0, covers=8, stack=False, rank=0, columns=0,
                   frame=None, crooked=0.0, gold_first=False):
    """A HideoutRecords display of the player's own collection (not the library's shelf), built as
    the room loads with each record's album art (Docs/Hideout-and-Progression.md → The room's
    record displays). Put the unit's furniture (the crate, the shoebox, the shelf) under the
    returned entity: with a unit, the entity and its children are taken out of the room until the
    unit is in it (Progression.json Collection.Storage: tape-stack, tape-shoebox, vinyl-crate...).

    mode Crate | Shelf | Tapes: records standing in a row from the front (-along) back, covers to
    the front, leaning back by lean degrees; base is the middle of a full run (capacity records,
    spacing apart), at the bottom of the records. covers: how many from the front are printed (0:
    all; the default 8 keeps a big unit from loading a cover for every record behind the front). stack: a pile instead, covers up, spacing apart going up from base (a tape's case is
    0.017 m thick), the top covers printed.
    mode Wall: the most played records from rank (0 the most played), capacity of them, facing
    out, in rows of columns along along (0: one row), spacing middle to middle; base is the middle
    of the grid. frame: the frames' colour (None: bare sleeves, hung up to crooked degrees off
    straight). gold_first: the gold pressings first. A wall with a unit waits for the unit.
    mode Turntable: a record on the platter at base (its top), spinning with the radio, the
    label the radio song's art; sleeve[0] is the record's width.
    Directions are room space. Tapes are always cassette sized; sleeve is a record's size."""
    e = s.entity(name, parent, base)
    comp = {"Type": "HideoutRecords", "Mode": mode, "Library": False, "Capacity": int(capacity), "Along": vec(along),
            "Out": vec(out), "Spacing": _r(spacing), "Sleeve": vec(sleeve), "Lean": _r(lean), "Covers": int(covers),
            "Stack": bool(stack), "Rank": int(rank), "Columns": int(columns), "Crooked": _r(crooked),
            "GoldFirst": bool(gold_first)}
    if unit:
        comp["Unit"] = unit
    if frame:
        comp["Frame"] = vec(frame)
    e.add(comp)
    return e


def milk_crate(s, parent, name, centre, size, model, inverted=False):
    # The deck carries equipment on an upside-down crate. Sleeves stand inside an upright one.
    entity = s.entity(name, parent, centre, (180 if inverted else 0, 0, 0),
                      (size[0] / 0.34, size[1] / 0.33, size[2] / 0.34))
    return entity.add({"Type": "Model", "ModelPath": f"Assets/Hideout/Models/{model}.obj"})


def record_crate(s, parent, name, slot_name, centre, model, view=(-0.25, 0.95, -2.3)):
    """A milk crate of records while the slot's shelf is locked (its stand-in), holding the song
    library's records (a Crate marker): their tops stand out of it, and the hovered one rises. It
    stands on open floor, its records facing the library's camera (along -z, the camera in front),
    with the kit behind it."""
    crate = stand_in(s, parent, name, slot_name)
    x, z = centre
    milk_crate(s, crate, "Record Crate", (x, 0.165, z), (0.34, 0.33, 0.34), model)
    records(s, crate, "Library Crate", (x, 0.15, z), mode="Crate", along=(0, 0, -1), out=(0, 1, 0), spacing=0.022, slots=11,
            sleeve=(0.3, 0.3, 0.006), slide_out=0.22, lift=0.0, lean=12.0, view=view)
    return crate


def menu_only(e):
    """The room's stand-in sleeves (HideoutWhen Menu): there only in a room without a library
    shelf, whose real records replace them."""
    e.add({"Type": "HideoutWhen", "Show": "Menu"})
    return e


def later(s, build):
    """Runs build() once the room is done (finish()): what it makes comes after everything else,
    so every entity made before keeps its GUID (venuegen hashes the entity count into each)."""
    if not hasattr(s, "_later"):
        s._later = []
    s._later.append(build)


def finish(s):
    """The builds later() put off, in order. make_hideout.py calls it before writing the room."""
    builds, s._later = getattr(s, "_later", []), []
    for build in builds:
        build()


def drummer(s, parent, pos, yaw=180.0, cast=0, energy=0.55, finish=None, metallic=0.0, roughness=0.4):
    """The player's drummer and kit (Band): pos is the throne, the kit is in front, yaw 180 faces -z.
    finish: the drum shells' lacquer (None keeps the kit's oxblood); the kit gets better with the room."""
    e = s.entity("Drummer", parent, pos)
    comp = {"Type": "HideoutDrummer", "Cast": int(cast), "Yaw": _r(yaw), "Energy": _r(energy)}
    if finish:
        comp.update({"Finish": vec(finish), "FinishMetallic": _r(metallic), "FinishRoughness": _r(roughness)})
    e.add(comp)
    return e


def member(s, parent, seat, pos, yaw=0.0, how="Lounge", seat_height=0.68, phone=False, look_at=None):
    """Where a hired band member hangs out (HideoutMember): nobody's here until the seat is filled.
    seat: bass | guitar | vocals | keys. pos: the feet standing, the hips' place on the seat
    sitting (y the floor under them). yaw 0 faces +z. how: Lounge (sat back on a couch) | Perch (sat
    forward) | Stand | Floor. look_at: what they glance at now and then (room space)."""
    e = s.entity(f"Hangout {seat.title()}", parent, pos)
    comp = {"Type": "HideoutMember", "Seat": seat, "How": how, "Yaw": _r(yaw), "SeatHeight": _r(seat_height), "Phone": bool(phone)}
    if look_at:
        comp["LookAt"] = vec(look_at)
    e.add(comp)
    return e


# The Backyard sofa has a 60 cm seat and a 45 cm front overhang. The Town
# characters have 38 cm shins. Keep the full width for three, with a lower
# cushion and the knees past the piping so their soles can reach the floor.
CUSHION = 0.39
SOFA_SCALE = (1.0, CUSHION / 0.6, 0.82)


def couch(s, parent, pos):
    sofa = s.entity("Couch", parent, pos, (0, 90, 0), SOFA_SCALE)
    sofa.add({"Type": "Model", "ModelPath": "Assets/Venues/Backyard/Models/Sofa.obj"})
    return sofa


def couch_member(s, parent, seat, sofa, along, look_at, phone=False, perch=False):
    """The right-wall couch faces -x. Along is metres toward the far arm."""
    pos = (sofa[0] - (0.18 if perch else 0.13), sofa[1], sofa[2] + along)
    return member(s, parent, seat, pos, 270, "Perch" if perch else "Lounge",
                  seat_height=CUSHION + 0.115, phone=phone, look_at=look_at)


def view(s, parent, eye, target, fov, intro_eye=None, intro_target=None):
    """The overview camera; intro_eye / intro_target: where the session's first visit starts from."""
    e = s.entity("Overview", parent, eye, look_rotation(eye, target))
    comp = {"Type": "HideoutView", "FieldOfView": _r(fov)}
    if intro_eye:
        comp["IntroEye"] = vec(intro_eye)
        comp["IntroTarget"] = vec(intro_target or target)
    e.add(comp)
    return e


def zone(s, parent, zone_id, eye, target, fov=50.0):
    """A menu category's view (HideoutZone): while the category (Assets/UI/FrontEnd.json: "play",
    "collection", "arcade", "band", "settings") is highlighted or open, the camera stands at eye
    looking at target. Keep eye near the overview's eye (a head turn, not a flight) and leave the
    left of the picture for the menu's list: the props belong in its right two thirds. A zone
    without one is framed from its stations' label points (Game/Source/Hideout/ZoneFraming.h).
    Add zones through later(), so the entities before keep their GUIDs."""
    e = s.entity("Zone " + zone_id, parent, eye, look_rotation(eye, target))
    e.add({"Type": "HideoutZone", "Zone": zone_id, "FieldOfView": _r(fov)})
    return e


def motion(e, kind, amount=1.0, speed=1.0, axis=(0, 0, 1), phase=0.0, music=False):
    """HideoutMotion on an entity: Sway | Flicker | Pulse | Spin | Breathe | Blink | Bob."""
    e.add({"Type": "HideoutMotion", "Motion": kind, "Amount": _r(amount), "Speed": _r(speed), "Axis": vec(axis),
           "Phase": _r(phase), "Music": bool(music)})
    return e


# ---- surfaces --------------------------------------------------------------------------------

def material(e):
    for comp in e.components:
        if comp.get("Type") == "Mesh":
            return comp["Material"]
    raise ValueError("no mesh on " + e.name)


def textured(e, name, tile=(1.0, 1.0), emissive=False, emissive_intensity=1.0, tint=(1, 1, 1)):
    """Puts Assets/Hideout/Textures/<name>.png on a primitive, upright, repeated tile times."""
    m = material(e)
    m["DiffuseColor"] = vec(tint)
    m["Textures"] = {"Diffuse": {"Path": TEX + name + ".png"}}
    if emissive:
        m["Textures"]["Emissive"] = {"Path": TEX + name + ".png"}
        m["EmissiveColor"] = [1.0, 1.0, 1.0]
        m["EmissiveIntensity"] = _r(emissive_intensity)
    m["Tiling"] = [_r(tile[0]), _r(-tile[1])]
    m["Offset"] = [0.0, _r(tile[1])]
    return e


def laptop_page(e):
    """The laptop's screen shows the song store (Assets/UI/DLC.rml) on itself once the laptop station
    is open: a UISurface page on the box's -Z face, hidden (and costing nothing) until then. The
    DLCMenuController waits for the menu to open it (StandAlone false), so the catalogue isn't
    fetched before. 1600 x 1035 is the 0.34 x 0.22 screen's shape at about the pixels it covers once
    the camera frames it; DpRatio 1.25 lays the page out as it would on a 1280 x 828 screen."""
    e.add({"Type": "UIDocument", "FilePath": "Assets/UI/DLC.rml", "Visible": False, "SortOrder": 0})
    e.add({"Type": "UISurface", "Resolution": [1600.0, 1035.0], "Face": "-Z", "DpRatio": 1.25, "ClearColor": [0.086, 0.094, 0.125],
           "Interactive": True, "ShowOnDiffuse": True, "ShowOnEmissive": True})
    e.add({"Type": "DLCMenuController", "StandAlone": False})
    return e


def gig_board_page(cork, face="+X"):
    """The cork is the display. Its children are the papers visible between visits.
    Keep them in room units so the thin slab doesn't flatten the pins or lettering."""
    transform = cork.components[0]
    scale = transform["Scale"]
    width = scale[2] if face == "+X" else scale[0]
    height = round(1920 * scale[1] / width)
    textured(cork, "Cork")
    cork.add({"Type": "HideoutStation", "Station": "GigBoard", "FieldOfView": 45,
              "ViewOffset": [1.75, 0, -0.85] if face == "+X" else [0.3, 0.05, -1.7],
              "LabelOffset": [0.035, 0, 0] if face == "+X" else [0, 0, -0.025]})
    cork.add({"Type": "UIDocument", "FilePath": "Assets/UI/GigBoard.rml", "Visible": False})
    cork.add({"Type": "UISurface", "Resolution": [1920, height], "Face": face, "Interactive": False})
    return cork.scene.entity("Board Pins", cork, [-p / k for p, k in zip(transform["Position"], scale)],
                             scale=[1 / k for k in scale])


def slot_machine(s, parent, pos, yaw=0.0, name="Slot Machine", glow=1.0, station_parent=None, label_at=None):
    """DRUM ROLL, the slot machine (Docs/Hideout-and-Progression.md → The slot machine): a cabinet
    standing on the floor at pos, its front facing -Z turned yaw degrees, and its station. The
    screen is a UISurface page (Assets/UI/Slots.rml, 1280 x 960 on a 0.48 x 0.36 screen) with the
    SlotMachineController that plays it; hidden, it shows the attract card (SlotAttract.png).
    glow: how bright the marquee and bulbs are (a dim room wants less). Textures and sounds are
    Tools/Hideout/make_slots.py's. station_parent: an unturned group (the room's stations) to put
    the station under at its room-space place, so a test can sum positions up the chain; None
    keeps it under the turned cabinet (the rooms not yet re-dressed for the front-end menu).
    label_at (with station_parent): where its tag and hover light go, in room space (over the
    cabinet's top, say, so the tag doesn't cover the screen); None: on the screen."""
    root = prefab(s, parent, "SlotMachine", pos, (0, yaw, 0), instance_name=name)
    if glow != 1.0:
        # The basement dims the cabinet lighting. The interactive screen stays
        # equally bright everywhere, including its attract card.
        for part in root.prefab_parts:
            if any(c["Type"] == "UISurface" for c in part["Components"]):
                continue
            for c in part["Components"]:
                if c["Type"] == "Light":
                    c["Intensity"] = _r(c["Intensity"] * glow)
                if c["Type"] == "Mesh" and "EmissiveIntensity" in c["Material"]:
                    mat = c["Material"]
                    mat["EmissiveIntensity"] = _r(mat["EmissiveIntensity"] * glow)
    if station_parent is None:
        station(s, root, name + " Station", "Slots", (0, 1.16, -0.19), (0.15, 0.25, -1.3), 40)
    else:
        # The screen's middle in room space: the cabinet's local (0, 1.16, -0.19) turned by yaw
        # (left-handed, y up: local +z turns toward +x). The view offset is room space either way.
        a = math.radians(yaw)
        at = (pos[0] - 0.19 * math.sin(a), pos[1] + 1.16, pos[2] - 0.19 * math.cos(a))
        station(s, station_parent, name + " Station", "Slots", at, (0.15, 0.25, -1.3), 40, label_at=label_at)
    return root


def slot_machine_pieces(s, root):
    """The cabinet, animated lighting and playable screen. The room owns the station."""
    name = root.name
    body = (0.17, 0.1, 0.3)
    trim = (0.95, 0.74, 0.2)
    s.box(name + " Plinth", root, (0, 0.03, 0), (0.68, 0.06, 0.6), BLACK, rough=0.6)
    s.box(name + " Base", root, (0, 0.42, 0.02), (0.62, 0.72, 0.52), body, rough=0.55)
    s.box(name + " Head", root, (0, 1.2, 0.08), (0.62, 0.84, 0.4), body, rough=0.55)
    for side, x in (("L", -0.312), ("R", 0.312)):
        textured(s.box(f"{name} Side {side}", root, (x, 0.83, 0.05), (0.004, 1.5, 0.44), (1, 1, 1), rough=0.5, shadows=False), "SlotSide")
    # The deck the buttons are on, and the tray the winnings never actually land in.
    s.box(name + " Deck", root, (0, 0.81, -0.13), (0.66, 0.06, 0.34), (0.1, 0.09, 0.12), rough=0.35, metallic=0.4)
    s.box(name + " Deck Trim", root, (0, 0.81, -0.303), (0.66, 0.065, 0.008), trim, rough=0.3, metallic=0.9)
    motion(s.box(name + " Spin Button", root, (0.0, 0.85, -0.2), (0.13, 0.03, 0.13), (1, 0.82, 0.25), shape="Cylinder", rough=0.3,
                 emissive=(1, 0.75, 0.15), emissive_intensity=1.2, shadows=False), "Pulse", 0.5, 1.0, music=True)
    for i, colour in enumerate(((1, 0.25, 0.3), (0.3, 1, 0.55), (0.35, 0.6, 1))):
        s.box(f"{name} Button {i}", root, (-0.24 + i * 0.075, 0.848, -0.2), (0.05, 0.02, 0.05), colour, shape="Cylinder", rough=0.3,
              emissive=colour, emissive_intensity=0.7, shadows=False)
    s.box(name + " Tray", root, (0, 0.5, -0.27), (0.34, 0.05, 0.12), (0.08, 0.08, 0.09), rough=0.3, metallic=0.7)
    s.box(name + " Tray Lip", root, (0, 0.53, -0.327), (0.34, 0.06, 0.008), trim, rough=0.3, metallic=0.9)
    for i, (dx, dz) in enumerate(((-0.08, -0.26), (0.03, -0.285), (0.09, -0.25))):
        s.box(f"{name} Coin {i}", root, (dx, 0.53, dz), (0.03, 0.004, 0.03), GOLD, shape="Cylinder", rough=0.3, metallic=1.0, shadows=False)
    # The lever, for show: the button does the work.
    s.box(name + " Lever Hub", root, (0.34, 0.95, -0.02), (0.06, 0.1, 0.1), CHROME, rough=0.25, metallic=1.0)
    rod(s, root, name + " Lever", (0.375, 0.95, -0.02), (0.375, 1.3, -0.12), 0.022, CHROME, metallic=1.0, rough=0.25)
    s.box(name + " Lever Ball", root, (0.375, 1.32, -0.126), (0.075, 0.075, 0.075), (0.9, 0.08, 0.1), shape="Sphere", rough=0.25)
    # The screen, leant back a little in a dark bezel.
    # (Leaning back takes its top edge 3 cm toward the cabinet, so it stands that far proud of the head's face.)
    s.box(name + " Bezel", root, (0, 1.16, -0.16), (0.54, 0.43, 0.03), (0.03, 0.03, 0.04), rot=(8, 0, 0), rough=0.4)
    # The picture is all its own light (a black face, the page in the emissive slot only), so it
    # reads the same in every room and no lamp washes it out (and matt: a glossy face put a
    # lamp's highlight over a corner of the page).
    screen = textured(s.box(name + " Screen", root, (0, 1.16, -0.185), (0.48, 0.36, 0.012), (1, 1, 1), rot=(8, 0, 0), rough=1.0, shadows=False),
                      "SlotAttract", emissive=True, emissive_intensity=0.85, tint=(0, 0, 0))
    screen.add({"Type": "UIDocument", "FilePath": "Assets/UI/Slots.rml", "Visible": False, "SortOrder": 0})
    screen.add({"Type": "UISurface", "Resolution": [1280.0, 960.0], "Face": "-Z", "DpRatio": 1.0, "ClearColor": [0.078, 0.059, 0.149],
                "Interactive": True, "ShowOnDiffuse": False, "ShowOnEmissive": True})
    screen.add({"Type": "SlotMachineController"})
    # The marquee, lit from behind, its bulbs chasing; a little of its light on the cabinet's front.
    motion(textured(s.box(name + " Marquee", root, (0, 1.535, -0.15), (0.6, 0.15, 0.02), (1, 1, 1), rough=0.4, shadows=False),
                    "SlotMarquee", emissive=True, emissive_intensity=1.5), "Pulse", 0.25, 1.0, music=True)
    s.box(name + " Cap", root, (0, 1.64, 0.04), (0.66, 0.05, 0.5), trim, rough=0.3, metallic=0.9)
    for i in range(7):
        bulb = s.box(f"{name} Bulb {i}", root, (-0.27 + i * 0.09, 1.635, -0.225), (0.035, 0.035, 0.035), (1, 0.9, 0.6), shape="Sphere", rough=0.3,
                     emissive=(1, 0.8, 0.35), emissive_intensity=2.2, shadows=False)
        motion(bulb, "Blink", 1.0, 1.6, phase=i / 7.0)
    motion(s.light(name + " Glow", root, (0, 1.72, -0.5), color=(1.0, 0.55, 0.7), intensity=0.5, range_=2.2), "Pulse", 0.3, 1.0, music=True)


def poster(s, parent, name, texture, center, width, height, facing, tilt=0.0, glow=0.0, thick=0.004):
    """A sheet of paper on a wall. facing: the way the picture looks, '+x' | '-x' | '+z' | '-z'
    (a poster on the back wall looks '-z', at the room). tilt: degrees off level, taped crooked."""
    if facing in ("+x", "-x"):
        size = (thick, height, width)
        rot = (tilt, 0, 0)
    else:
        size = (width, height, thick)
        rot = (0, 0, tilt)
    e = s.box(name, parent, center, size, (1, 1, 1), rot=rot, rough=0.85, shadows=False)
    textured(e, texture, emissive=glow > 0, emissive_intensity=glow)
    return e


def plank(s, parent, name, a, b, thick, width, color, texture=None, tile=(1, 1)):
    """A box from point a to point b (a rail, a pipe run, a stair stringer)."""
    dx, dy, dz = (b[i] - a[i] for i in range(3))
    length = math.sqrt(dx * dx + dy * dy + dz * dz)
    centre = tuple((a[i] + b[i]) / 2 for i in range(3))
    rot = look_rotation(a, b)    # local +Z along a->b
    e = s.box(name, parent, centre, (width, thick, length), color, rot=rot)
    if texture:
        textured(e, texture, tile)
    return e


def rod(s, parent, name, a, b, diameter, color, metallic=0.0, rough=0.6, emissive=None, emissive_intensity=1.0, shadows=True):
    """A cylinder from a to b (a pipe, a stick, a cable)."""
    dx, dy, dz = (b[i] - a[i] for i in range(3))
    length = math.sqrt(dx * dx + dy * dy + dz * dz)
    centre = tuple((a[i] + b[i]) / 2 for i in range(3))
    pitch, yaw, _ = look_rotation(a, b)
    # The cylinder's axis is local +Y; tip it forward 90 so it lies along the look direction.
    return s.box(name, parent, centre, (diameter, length, diameter), color, rot=(pitch + 90.0, yaw, 0.0), shape="Cylinder",
                 metallic=metallic, rough=rough, emissive=emissive, emissive_intensity=emissive_intensity, shadows=shadows)


# ---- light and air ---------------------------------------------------------------------------

def light(s, parent, name, pos, kind="Point", color=(1, 1, 1), intensity=1.0, range_=6.0, rot=(0, 0, 0), inner=20.0,
          outer=30.0, shadows=False, volumetric=0.0, length=None, radius=None, rect=None):
    e = s.light(name, parent, pos, kind, color, intensity, range_, rot=rot, inner=inner, outer=outer, shadows=shadows)
    comp = e.components[-1]
    comp["VolumetricMultiplier"] = _r(volumetric)
    if length is not None:
        comp["Length"] = _r(length)
    if radius is not None:
        comp["Radius"] = _r(radius)
    if rect is not None:
        comp["RectangleWidth"] = _r(rect[0])
        comp["RectangleHeight"] = _r(rect[1])
    return e


def dust(s, parent, name, center, box, count=220, rate=40.0):
    """Motes hanging in the air, lit by whatever light they drift through."""
    e = s.entity(name, parent, center)
    e.add({"Type": "ParticleSystem", "Looping": True, "EmissionRate": _r(rate), "MaxParticles": int(count),
           "SimulationSpace": "World", "Shape": "Box", "BoxSize": vec(box), "Lifetime": [6.0, 11.0], "Speed": [0.0, 0.03],
           "Size": [0.006, 0.014], "StartColor": [1.0, 0.95, 0.85], "StartColor2": [0.9, 0.9, 1.0], "StartAlpha": 0.55,
           "EndAlpha": 0.0, "FadeIn": 0.25, "Intensity": 1.0, "Gravity": -0.0015, "Drag": 0.5, "NoiseStrength": 0.04,
           "NoiseFrequency": 0.6, "Blend": "Alpha", "Lit": True, "Simulation": "CPU", "SoftParticleDistance": 0})
    return e


def glow_light(e, kind="Point", color=(1, 1, 1), intensity=1.0, range_=4.0, shadows=False, volumetric=0.0, length=None,
               radius=None, rot_light=None):
    """Adds a Light to a glowing mesh's own entity, so one HideoutMotion moves both together."""
    comp = {"Type": "Light", "LightType": kind, "Color": vec(color), "Intensity": _r(intensity), "Range": _r(range_),
            "VolumetricMultiplier": _r(volumetric)}
    if shadows:
        comp["CastShadows"] = True
    if length is not None:
        comp["Length"] = _r(length)
    if radius is not None:
        comp["Radius"] = _r(radius)
    e.add(comp)
    return e


def sound(s, parent, name, pos, clip, volume=0.5, near=0.5, far=6.0):
    """A looping 3D sound in the room (Assets/Hideout/Sounds/<clip>.wav): full volume within near
    metres, gone by far."""
    e = s.entity(name, parent, pos)
    e.add({"Type": "AudioSource", "FilePath": "Assets/Hideout/Sounds/" + clip + ".wav", "Bus": "SFX", "Volume": _r(volume),
           "PlayOnAwake": True, "Loop": True, "SpatialBlend": 1.0, "MinDistance": _r(near), "MaxDistance": _r(far),
           "Rolloff": "Linear", "Occlusion": False, "DopplerLevel": 0.0})
    return e


def band_name(e, when, fit=9):
    """HideoutBandName: shown only while the band is Unnamed, or only once it's Named."""
    e.add({"Type": "HideoutBandName", "Show": when, "FitLetters": int(fit)})
    return e


def band_name_text(s, parent, name, pos, size, colour, fit=9, weight=1, font=None):
    """The band's name as world text (TextRenderers facing -z), shown once the band has one, in
    marker (Permanent Marker); `weight` copies a hair apart make the strokes heavier still (a
    spray can's). Returns the group: rotate it to tilt the lot."""
    group = s.entity(name, parent, pos)
    offsets = [(0.0, 0.0)] + [(size * 0.012 * math.cos(k * 2.1), size * 0.012 * math.sin(k * 2.1)) for k in range(weight - 1)]
    for i, (dx, dy) in enumerate(offsets):
        e = s.entity(f"{name} {i}", group, (dx, dy, -0.0005 * i))
        e.add({"Type": "TextRenderer", "Text": "", "Size": _r(size), "Alignment": "Center", "Anchor": "Middle", "Color": vec(colour),
               "Opacity": 1.0, "Lit": True, "Font": font or MARKER})
        band_name(e, "Named", fit)
    return group


# ---- words in the room ------------------------------------------------------------------------

MARKER = "Assets/Fonts/PermanentMarker-Regular.ttf"     # a fat marker, spray paint, tape labels
PEN = "Assets/Fonts/GochiHand-Regular.ttf"              # a ballpoint: notes, lists, the setlist
FACING = {"-z": (0.0, 0.0), "+z": (0.0, 180.0), "+x": (0.0, -90.0), "-x": (0.0, 90.0), "up": (90.0, 0.0)}


def scrawl(s, parent, name, pos, text, size, colour, facing="-z", font=PEN, lit=True, align="Center", anchor="Middle",
           tilt=0.0, spin=0.0, spacing=1.0):
    """Writing in the room (a TextRenderer): facing is the way the words look ('-z' at the camera
    from the back wall, '+x' off the left wall, 'up' off the floor); tilt turns them on the
    surface, degrees; spin turns floor text about the vertical."""
    pitch, yaw = FACING[facing]
    if facing == "up":
        yaw = spin
    e = s.entity(name, parent, pos, (pitch, yaw, tilt))
    comp = {"Type": "TextRenderer", "Text": text, "Size": _r(size), "Alignment": align, "Anchor": anchor, "Color": vec(colour),
            "Opacity": 1.0, "Lit": bool(lit)}
    if font:
        comp["Font"] = font
    if spacing != 1.0:
        comp["LineSpacing"] = _r(spacing)
    e.add(comp)
    return e


def readout(e, show, line=0, item="", prefix="", max_letters=0, upper=False, scroll=0.0):
    """HideoutReadout on a scrawl: its words come from the player (the radio's song, the recent
    songs, a wishlist item, a count, the time)."""
    comp = {"Type": "HideoutReadout", "Show": show, "Line": int(line), "Prefix": prefix, "MaxLetters": int(max_letters),
            "Upper": bool(upper), "Scroll": _r(scroll)}
    if item:
        comp["Item"] = item
    e.add(comp)
    return e


def when(e, show):
    """HideoutWhen: only by Day or Night (the player's clock), only MovingIn (the first visit
    after moving into the room) or only once Settled."""
    e.add({"Type": "HideoutWhen", "Show": show})
    return e


def journey(e, *, seat="", candidate="", story="", songs=0, gig="", invert=False):
    """Dress a room from saved progress. Nest groups to combine conditions.

    A story with no count needs the whole set. A seat can name a particular hire.
    Invert shows the earlier state, including in a game without the campaign.
    """
    if sum(bool(key) for key in (seat, story, gig)) != 1 or (candidate and not seat) or songs < 0 or (songs and not story):
        raise ValueError("Choose one seat (optional candidate), story (optional song count) or gig")
    when(e, "Member" if seat else "Story" if story else "Gig")
    marker = e.components[-1]
    marker["Id"] = seat or story or gig
    if songs:
        marker["Songs"] = songs
    if candidate:
        marker["Candidate"] = candidate
    if invert:
        marker["Invert"] = True
    return e


def stand_in(s, parent, name, slot_name, pos=(0, 0, 0)):
    """What's there until a slot's item is unlocked (an outline in tape, a note): the slot's
    WhenLocked side."""
    e = s.entity(name, parent, pos)
    e.add({"Type": "HideoutItemSlot", "Slot": slot_name, "WhenLocked": True})
    return e


def tape_outline(s, parent, name, centre, width, depth, facing="up", colour=(0.86, 0.8, 0.62), tape=0.024):
    """A rectangle of masking tape (where something will go): on a floor or bench ('up'), or on a
    wall facing '-z', '+x' or '-x'."""
    x, y, z = centre
    pieces = []
    if facing == "up":
        for dz in (-depth / 2, depth / 2):
            pieces.append(((x, y, z + dz), (width + tape, 0.002, tape)))
        for dx in (-width / 2, width / 2):
            pieces.append(((x + dx, y, z), (tape, 0.002, depth)))
    elif facing == "-z":
        for dy in (-depth / 2, depth / 2):
            pieces.append(((x, y + dy, z), (width + tape, tape, 0.002)))
        for dx in (-width / 2, width / 2):
            pieces.append(((x + dx, y, z), (tape, depth, 0.002)))
    else:
        for dy in (-depth / 2, depth / 2):
            pieces.append(((x, y + dy, z), (0.002, tape, width + tape)))
        for dz in (-width / 2, width / 2):
            pieces.append(((x, y, z + dz), (0.002, depth, tape)))
    for i, (p, size) in enumerate(pieces):
        s.box(f"{name} {i}", parent, p, size, colour, rough=0.9, shadows=False)


def clock_hands(s, parent, centre, facing, radius, colour=(0.05, 0.05, 0.05), second=True):
    """A clock's hands on the player's time (HideoutMotion Hour / Minute / Second), turning about
    the face's normal. facing: '-z', '+x' or '-x' (the way the face looks)."""
    normal = {"-z": (0, 0, -1), "+x": (1, 0, 0), "-x": (-1, 0, 0)}[facing]
    # Clockwise to someone looking at the face (the engine turns a positive angle clockwise
    # looking down its axis, so the axis is the face's own normal).
    axis = normal
    out = 0.004
    hands = (("Hour", 0.55, 0.012, 0), ("Minute", 0.85, 0.008, 1)) + ((("Second", 0.9, 0.003, 2),) if second else ())
    for kind, length, width, layer in hands:
        pivot = s.entity(f"{kind} Hand", parent, tuple(centre[k] + normal[k] * (out + 0.003 * layer) for k in range(3)))
        motion(pivot, kind, axis=axis)
        hand_colour = (0.75, 0.08, 0.06) if kind == "Second" else colour
        size = (width, radius * length, 0.003) if facing == "-z" else (0.003, radius * length, width)
        s.box(f"{kind} Hand Bar", pivot, (0.0, radius * length * 0.4, 0.0), size, hand_colour, shadows=False)


def setlist_pieces(s, g, songs=5):
    """The Setlist prefab: a setlist taped down (SetlistBlank, title only) with the last songs
    played written on it. The origin is the sheet's middle on the floor."""
    textured(s.box("Setlist Sheet", g, (0.0, 0.0, 0.0), (0.24, 0.002, 0.34), (1, 1, 1), shadows=False), "SetlistBlank")
    for i in range(songs):
        readout(scrawl(s, g, f"Setlist Song {i}", (-0.1, 0.002, 0.075 - i * 0.05), "", 0.034, (0.1, 0.1, 0.14), facing="up", align="Left",
                       font=MARKER), "RecentSong", line=i, prefix=f"{i + 1}. ", max_letters=13)
    for k, (dx, dz) in enumerate(((-0.1, 0.16), (0.1, 0.16), (-0.1, -0.16), (0.1, -0.16))):
        s.box(f"Setlist Tape {k}", g, (dx, 0.001, dz), (0.07, 0.002, 0.025), (0.86, 0.8, 0.62), rot=(0, 40 * (1 if k % 3 else -1), 0),
              shadows=False)


def setlist(s, parent, centre, yaw):
    """The setlist (Setlist prefab) on the floor at centre, turned by yaw."""
    return prefab(s, parent, "Setlist", centre, (0.0, yaw, 0.0))


def kick_logo_pieces(s, g):
    """The KickLogo prefab: what's on the kit's kick head, the logo while the band is Unnamed, a
    blank head with the band's name on it once it's Named. The origin is the head's face; it faces
    -z, at the drummer's audience."""
    head = textured(s.box("Kick Logo", g, (0.0, 0.0, 0.0), (0.56, 0.56, 0.0001), (1, 1, 1), rough=0.7, shadows=False), "KickHead",
                    emissive=True, emissive_intensity=0.25)
    head.components[-1]["Material"]["AlphaCutoff"] = 0.5
    band_name(head, "Unnamed")
    blank = textured(s.box("Kick Logo Blank", g, (0.0, 0.0, -0.001), (0.56, 0.56, 0.0001), (1, 1, 1), rough=0.7, shadows=False),
                     "KickHeadBlank", emissive=True, emissive_intensity=0.25)
    blank.components[-1]["Material"]["AlphaCutoff"] = 0.5
    band_name(blank, "Named")
    band_name_text(s, g, "Band Name On The Kick", (0.0, 0.03, -0.008), 0.07, (0.08, 0.08, 0.1), fit=9)


def kick_logo(s, parent, pos):
    """The kick head's logo (KickLogo prefab), pos on the head's face."""
    return prefab(s, parent, "KickLogo", pos)


def boombox_display(s, parent, centre, facing="-x", width=0.24):
    """A radio's display (a green LCD) scrolling the song it's playing (HideoutReadout NowPlaying)."""
    size = (0.004, 0.034, width) if facing in ("-x", "+x") else (width, 0.034, 0.004)
    s.box("Display", parent, centre, size, (0.02, 0.05, 0.03), emissive=(0.05, 0.25, 0.12), emissive_intensity=1.0, shadows=False)
    out = {"-x": (-0.004, 0, 0), "+x": (0.004, 0, 0), "-z": (0, 0, -0.004)}[facing]
    p = tuple(centre[k] + out[k] for k in range(3))
    readout(scrawl(s, parent, "Now Playing", p, "", 0.024, (0.55, 1.0, 0.7), facing=facing, font="Assets/Fonts/JetBrainsMono-Regular.ttf",
                   lit=False), "NowPlaying", max_letters=int(width / 0.0172), upper=True, scroll=0.22)


def tally_pieces(s, g, ink=(0.12, 0.16, 0.42)):
    """The Tally prefab: the counts on a scrap of paper, songs played, full combos, gigs
    (HideoutReadout). The origin is the paper's middle on the wall; it faces -z."""
    s.box("Tally Paper", g, (0.0, 0.0, 0.0), (0.3, 0.22, 0.003), (0.98, 0.97, 0.92), rot=(0, 0, -2), rough=0.9, shadows=False)
    for i, (source, prefix) in enumerate((("SongsPlayed", "songs: "), ("FullCombos", "full combos: "), ("GigsPlayed", "gigs: "))):
        readout(scrawl(s, g, f"Tally {source}", (-0.13, 0.06 - i * 0.058, -0.003), "", 0.04, ink, align="Left", tilt=-2.0, font=MARKER), source,
                prefix=prefix)


def tally(s, parent, centre, facing="-x"):
    """The tally (Tally prefab) on a wall at centre, facing '-z', '+z', '-x' or '+x'."""
    return prefab(s, parent, "Tally", centre, (0.0, FACING[facing][1], 0.0))


def cat(s, parent, pos, yaw=0.0):
    """The cat, asleep (breathing, its tail flicking). It moves with the band from room to room.
    pos: where it lies; yaw turns it (0: its head toward -z)."""
    return prefab(s, parent, "Cat", pos, (0, yaw, 0))


def cat_pieces(s, group):
    fur = (0.85, 0.48, 0.2)
    stripes = (0.6, 0.3, 0.1)
    body = s.box("Cat Body", group, (0.0, 0.08, 0.0), (0.3, 0.17, 0.44), fur, shape="Sphere", rough=0.95)
    motion(body, "Breathe", amount=0.07, speed=0.22, axis=(0.3, 1.0, 0.0))
    s.box("Cat Head", group, (0.02, 0.1, -0.24), (0.17, 0.14, 0.15), fur, shape="Sphere", rough=0.95)
    for side in (-1, 1):
        s.box(f"Cat Ear {side}", group, (0.02 + side * 0.05, 0.18, -0.25), (0.05, 0.05, 0.02), tuple(c * 0.94 for c in fur), rot=(0, 0, 45),
              rough=0.95)
    tail = s.entity("Cat Tail Root", group, (-0.05, 0.03, 0.2))
    motion(tail, "Sway", amount=14.0, speed=0.13, axis=(0, 1, 0))
    rod(s, tail, "Cat Tail", (0.0, 0.0, 0.0), (0.17, -0.01, 0.12), 0.04, tuple(c * 0.94 for c in fur))
    s.box("Cat Stripes", group, (0.0, 0.15, 0.05), (0.2, 0.04, 0.3), stripes, shape="Sphere", rough=0.95, shadows=False)


def flyer_name(s, parent, centre, facing, tilt=0.0, ink=(0.7, 0.06, 0.08)):
    """The band's name scrawled along the bottom of a gig's flyer once it's been played
    ("feat. THE RIMSHOTS"): centre is the flyer's (0.27 x 0.36 m, as gig_board makes them)."""
    out = {"+x": (0.004, 0.0, 0.0), "-x": (-0.004, 0.0, 0.0), "-z": (0.0, 0.0, -0.004)}[facing]
    p = (centre[0] + out[0], centre[1] - 0.135, centre[2] + out[2])
    readout(scrawl(s, parent, "Band On The Flyer", p, "", 0.02, ink, facing=facing, font=MARKER, tilt=tilt - 4.0), "BandName", prefix="feat. ",
            max_letters=16, upper=True)
