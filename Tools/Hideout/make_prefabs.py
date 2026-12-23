"""Write the shared hideout props to Assets/Prefabs/Hideout/<File>.prefab.

make_hideout.py runs this before it places the instances in the rooms. Run this
script alone to refresh just the prefabs. LavaLamp.prefab is hand-authored.
"""
from functools import partial

import records_dress
import shared_props
import story_items
from hideoutgen import (PREFABS, Scene, cat_pieces, kick_logo_pieces, setlist_pieces,
                        slot_machine_pieces, tally_pieces)
from tour_passes import tour_pass_pieces

# File name -> (root's name, builder(s, root)).
PROPS = {
    **{file: story_items.BUILDERS[item] for item, file in story_items.PREFABS.items()},
    "Tally": ("Tally", tally_pieces),
    "Setlist": ("Setlist", setlist_pieces),
    "KickLogo": ("Kick Head Logo", kick_logo_pieces),
    "TourPasses": ("Tour Passes", tour_pass_pieces),
    "SlotMachine": ("Slot Machine", slot_machine_pieces),
    "TapeShoebox": ("Shoebox", records_dress.shoebox_pieces),
    "CinderBlock": ("Cinder Block", records_dress.cinder_block_pieces),
    "SteelBay": ("Steel Bay", records_dress.steel_bay_pieces),
    "PictureLight": ("Picture Light", records_dress.picture_light_pieces),
    **{file: (f"Walnut {cols}x{rows}", partial(records_dress.walnut_pieces, columns=cols, rows=rows))
       for (cols, rows), (file, _) in records_dress.WALNUT_UNITS.items()},
    "Cat": ("Cat", cat_pieces),
    "Laptop": ("Laptop Base", shared_props.laptop_pieces),
    "Metronome": ("Metronome", shared_props.metronome_pieces),
    "PracticePadStand": ("Practice Pad Stand", shared_props.pad_stand_pieces),
    "Plaque": ("Plaque", shared_props.plaque_pieces),
    "GoldRecord": ("Gold Record", shared_props.gold_record_pieces),
    "PortableCRT": ("TV Body", shared_props.crt_pieces),
    "Boombox": ("Boombox", shared_props.boombox_pieces),
    "BoomboxSpeaker": ("Speaker", shared_props.speaker_pieces),
    "StickBag": ("Stick Bag", shared_props.stick_bag_pieces),
    "MicSleeve": ("Mic Sleeve", shared_props.mic_sleeve_pieces),
    "Gobo": ("Gobo", shared_props.gobo_pieces),
    "PATop": ("PA Top", shared_props.pa_top_pieces),
    "WallClock": ("Wall Clock", shared_props.clock_pieces),
    "LargeWallClock": ("Large Wall Clock", partial(shared_props.clock_pieces, large=True)),
}


def build_prefab(asset, name, build):
    scene = Scene("prefab:" + asset)
    build(scene, scene.entity(name))
    return scene


def main():
    for file, (name, build) in PROPS.items():
        asset = PREFABS + file + ".prefab"
        build_prefab(asset, name, build).write_prefab(asset)
    print("wrote", len(PROPS), "prefabs in", PREFABS)


if __name__ == "__main__":
    main()
