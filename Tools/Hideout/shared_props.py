"""Props shared by several hideouts. Build in local space, then place in room space.
Stations, cameras and unlock markers belong to the room. make_prefabs.py registers
the builders and writes the linked assets before the rooms are built.
"""
import math

from hideoutgen import (BLACK, CHROME, GOLD, OFFWHITE, WHITE, WOOD, boombox_display, clock_hands, journey,
                        laptop_page, material, motion, prefab, rod, slot, textured, vec)


def _component(root, part_name, kind):
    """A room override on one named prefab child. Fail if the target is missing or ambiguous."""
    part, = [p for p in root.prefab_parts if p["Name"] == part_name]
    component, = [c for c in part["Components"] if c["Type"] == kind]
    return component


def laptop_pieces(s, base):
    base.add({"Type": "Model", "ModelPath": "Assets/Hideout/Models/LaptopDeck.obj"})
    screen = s.box("Laptop Screen", base, (0, 0.118, 0.133), (0.34, 0.22, 0.012), (1, 1, 1),
                   rot=(12, 0, 0), rough=0.2, shadows=False)
    laptop_page(textured(screen, "LaptopScreen", emissive=True, emissive_intensity=1.1))


def laptop(s, parent, pos, yaw=0.0, screen_offset=None):
    """Place the deck and its store screen together. Some lids sit a little farther back."""
    base = prefab(s, parent, "Laptop", pos, (0, yaw, 0))
    if screen_offset:
        screen = _component(base, "Laptop Screen", "Transform")
        screen["Position"] = vec(a + b for a, b in zip(screen["Position"], screen_offset))
    return base


def metronome_pieces(s, root):
    s.box("Metronome", root, (0, 0, 0), (0.1, 0.18, 0.08), (0.45, 0.12, 0.08), rough=0.6)
    arm = s.entity("Metronome Arm", root, (0, -0.06, -0.04))
    motion(arm, "Sway", amount=25.0, speed=0.0, axis=(1, 0, 0), music=True)
    s.box("Arm", arm, (0, 0.08, 0), (0.006, 0.16, 0.006), CHROME, metallic=0.9, shadows=False)


def metronome(s, parent, pos, sideways=False, arm_z=None):
    """Return the slot so the room can put its shelf or table under the same unlock."""
    met = slot(s, parent, "Metronome", "Metronome", pos, prop="Metronome")
    if sideways:
        _component(met, "Metronome Arm", "HideoutMotion")["Axis"] = [0.0, 0.0, 1.0]
    if arm_z is not None:
        _component(met, "Metronome Arm", "Transform")["Position"][2] = arm_z
    return met


def pad_stand_pieces(s, root):
    """The stand stays in the room even before the player earns the pad."""
    rod(s, root, "Pad Stand", (0, 0, 0), (0, 0.7, 0), 0.025, CHROME, metallic=0.9)
    for k in range(3):
        a = math.radians(120 * k)
        rod(s, root, f"Pad Stand Leg {k}", (0.25 * math.cos(a), 0, 0.25 * math.sin(a)),
            (0, 0.25, 0), 0.018, CHROME, metallic=0.9)


def plaque_pieces(s, root):
    """Small wooden plaque, centred on its backing and facing -x."""
    s.box("Plaque", root, (0, 0, 0), (0.03, 0.3, 0.24), WOOD, rough=0.6)
    s.box("Plate", root, (-0.02, 0, 0), (0.01, 0.16, 0.16), GOLD, metallic=0.9, rough=0.25)


def gold_record_pieces(s, root):
    s.box("Frame", root, (0, 0, 0), (0.03, 0.4, 0.34), BLACK, rough=0.5)
    s.box("Record", root, (-0.02, 0.02, 0), (0.26, 0.01, 0.26), GOLD, rot=(0, 0, 90),
          shape="Cylinder", metallic=1.0, rough=0.15)


def gold_record(s, parent, pos, labelled=False):
    rec = slot(s, parent, "Gold Record", "GoldRecord", pos, prop="GoldRecord")
    if labelled:
        # In the basement the disc and paper label sit in the middle of the frame.
        _component(rec, "Record", "Transform")["Position"][1] = 0.0
        s.box("Record Label", rec, (-0.026, 0, 0), (0.085, 0.002, 0.085), (0.27, 0.07, 0.05),
              rot=(0, 0, 90), shape="Cylinder")


def crt_pieces(s, body):
    """The portable TV playing the camcorder feed. The room supplies its stand and spill light."""
    s.prop("TV Housing", body, "Assets/Hideout/Models/PortableCRT.obj", (0, 0, 0))
    screen = s.box("Screen", body, (0, 0.012, 0.244), (0.42, 0.32, 0.01), (1, 1, 1), rough=0.1, shadows=False)
    feed = "Assets/Hideout/Camcorder.rendertexture"
    m = material(screen)
    m["Textures"] = {"Diffuse": {"Path": feed}, "Emissive": {"Path": feed}}
    m["EmissiveColor"] = [0.85, 0.9, 1.0]
    m["EmissiveIntensity"] = 1.3
    m["Tiling"] = [1.0, -1.0]
    m["Offset"] = [0.0, 1.0]
    motion(screen, "Flicker", amount=0.35, speed=3.0)
    for side in (-1, 1):
        rod(s, body, f"Rabbit Ear {side}", (0, 0.21, -0.05), (side * 0.22, 0.59, -0.08), 0.008, CHROME, metallic=0.9)


def portable_crt(s, parent, height, yaw, antenna_lift=0.0):
    body = prefab(s, parent, "PortableCRT", (0, height, 0), (0, yaw, 0))
    if antenna_lift:
        for side in (-1, 1):
            pos = _component(body, f"Rabbit Ear {side}", "Transform")["Position"]
            pos[1] = round(pos[1] + antenna_lift, 4)
    return body


def boombox_pieces(s, root):
    root.add({"Type": "Model", "ModelPath": "Assets/Hideout/Models/CassetteRadio.obj"})
    boombox_display(s, root, (-0.112, 0.095, 0), "-x")
    rod(s, root, "Boombox Handle", (0, 0.17, -0.22), (0, 0.17, 0.22), 0.02, CHROME, metallic=0.9)


def speaker_pieces(s, cone):
    motion(cone, "Bob", amount=0.012, speed=2.0, axis=(-1, 0, 0), music=True)
    s.box("Cone", cone, (0, 0, 0), (0.18, 0.012, 0.18), (0.06, 0.06, 0.06),
          rot=(0, 0, 90), shape="Cylinder", rough=0.7)


def boombox(s, parent, pos, detailed=False):
    """The cassette radio. Only the basement has the handle mounts and dust caps."""
    radio = slot(s, parent, "Radio", "Radio")
    body = prefab(s, radio, "Boombox", pos)
    if detailed:
        for dz in (-0.22, 0.22):
            rod(s, body, f"Handle Mount {dz}", (0, 0.13, dz), (0, 0.17, dz), 0.02, CHROME, metallic=0.9)
    for i, z in enumerate((-0.2, 0.2)):
        cone = prefab(s, body, "BoomboxSpeaker", (-0.112, -0.01, z), instance_name=f"Speaker {i}")
        if detailed:
            s.box("Dust Cap", cone, (-0.008, 0, 0), (0.06, 0.012, 0.06), (0.2, 0.2, 0.2), rot=(0, 0, 90), shape="Cylinder")


def clock_pieces(s, root, large=False):
    """A wall clock centred on its face, looking along +x."""
    diameter, ticks, hands = (0.32, 0.13, 0.15) if large else (0.3, 0.125, 0.14)
    s.box("Clock", root, (0, 0, 0), (diameter, 0.03, diameter), OFFWHITE, rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    s.box("Clock Rim", root, (-0.005, 0, 0), (diameter + 0.03, 0.02, diameter + 0.03), BLACK,
          rot=(0, 0, 90), shape="Cylinder", rough=0.5)
    for k in range(12):
        a = math.radians(k * 30)
        s.box(f"Clock Tick {k}", root, (0.016, ticks * math.cos(a), -ticks * math.sin(a)),
              (0.003, 0.02 if k % 3 == 0 else 0.01, 0.006), BLACK, rot=(-k * 30, 0, 0), shadows=False)
    clock_hands(s, root, (0.016, 0, 0), "+x", hands)


def wall_clock(s, parent, pos, large=False, yaw=0.0, rim_x=None):
    clock = prefab(s, parent, "LargeWallClock" if large else "WallClock", pos, (0, yaw, 0))
    if rim_x is not None:
        _component(clock, "Clock Rim", "Transform")["Position"][0] = rim_x
    return clock


def stick_bag_pieces(s, root):
    s.box("Bag", root, (0, 0, 0), (0.06, 0.42, 0.15), (0.1, 0.1, 0.12), rough=0.9)
    for i in range(4):
        z = -0.05 + i * 0.03
        rod(s, root, f"Bag Stick {i}", (0, 0.05, z), (0, 0.3, z), 0.014, (0.86, 0.72, 0.46))


def stick_bag(s, parent, pos, leather=False):
    bag = slot(s, parent, "Stick Bag", "StickBag", pos, prop="StickBag")
    if leather:
        _component(bag, "Bag", "Mesh")["Material"].update(DiffuseColor=[0.35, 0.2, 0.1], Roughness=0.8)


def mic_sleeve_pieces(s, root):
    colour = (0.98, 0.57, 0.1)
    rod(s, root, "Grip Tape", (0, 1.486, -0.001), (0, 1.513, -0.075), 0.054, colour)
    rod(s, root, "Stand Tape", (0, 0.885, 0), (0, 1.013, 0), 0.025, colour)


def mic_sleeves(s, parent, pos, yaw, kit_colour):
    """The singer's grip and matching tape on the stand. Kit's red varies with the room."""
    for singer in ("kit", "sol"):
        sleeve = journey(prefab(s, parent, "MicSleeve", pos, (0, yaw, 0)), seat="vocals", candidate=singer)
        if singer == "kit":
            for part in ("Grip Tape", "Stand Tape"):
                _component(sleeve, part, "Mesh")["Material"]["DiffuseColor"] = vec(kit_colour)


def gobo_pieces(s, root):
    """The studio's rolling acoustic screen."""
    textured(s.box("Gobo Panel", root, (0, 0.955, 0), (1.05, 1.58, 0.1), (1, 1, 1), rough=1.0), "FabricTeal")
    textured(s.box("Gobo Frame", root, (0, 0.955, 0), (1.15, 1.68, 0.08), WHITE, rough=0.6), "WoodDark")
    for dx in (-0.45, 0.45):
        s.box(f"Gobo Wheel {dx}", root, (dx, 0.06, 0), (0.1, 0.04, 0.1), BLACK, rot=(0, 0, 90), shape="Cylinder")


def pa_top_pieces(s, root):
    s.prop("Box", root, "Assets/Hideout/Models/RoadPA.obj", (0, 0, 0), yaw=180)
    s.box("Power LED", root, (0.17, -0.32, 0.222), (0.012, 0.012, 0.006), (0.1, 1.0, 0.2),
          shape="Sphere", emissive=(0.1, 1.0, 0.2), emissive_intensity=10.0, shadows=False)
