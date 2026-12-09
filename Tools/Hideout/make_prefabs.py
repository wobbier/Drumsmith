"""Writes the hideout props every room has the same as prefabs, Assets/Prefabs/Hideout/<File>.prefab,
from their builders, so the rooms place instances of them (hideoutgen.prefab()) rather than copies.
make_hideout.py runs it before writing the rooms; run it alone to refresh just the prefabs.

Each prefab is one root at its builder's origin, in the builder's own frame. A prefab keeps its
"AssetGUID" (the engine's asset identity) across rewrites; a new one gets one from its path.
LavaLamp.prefab is not written here.
"""
import hashlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "Venues"))
from venuegen import Scene, repo_root  # noqa: E402
from hideoutgen import PREFABS, kick_logo_pieces, setlist_pieces, tally_pieces  # noqa: E402
from story_items import busking_crate, espresso_tin, loonie_and_transfer  # noqa: E402

# File name -> (root's name, builder(s, root)).
PROPS = {
    "BuskingCrate": ("Busking Crate", busking_crate),
    "FirstTip": ("First Tip", loonie_and_transfer),
    "EspressoTin": ("Espresso Tin", espresso_tin),
    "Tally": ("Tally", tally_pieces),
    "Setlist": ("Setlist", setlist_pieces),
    "KickLogo": ("Kick Head Logo", kick_logo_pieces),
}


def asset_guid(path, asset):
    """The prefab's AssetGUID as it is on disk, else a new one from its path."""
    if os.path.exists(path):
        with open(path) as f:
            guid = json.load(f).get("AssetGUID")
        if guid:
            return guid
    h = hashlib.sha1(f"prefab:{asset}".encode()).hexdigest()[:16]
    return format(int(h, 16) & 0x7FFFFFFFFFFFFFFF, "016x")


def write_prefab(asset, name, build):
    path = os.path.join(repo_root(), asset)
    s = Scene("prefab:" + asset)
    build(s, s.entity(name))
    # AssetGUID first: the engine's asset scan reads only the top of a prefab for it.
    data = {"AssetGUID": asset_guid(path, asset), **s.to_json()}
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", newline="\n") as f:
        json.dump(data, f, indent=1)
        f.write("\n")


def main():
    for file, (name, build) in PROPS.items():
        write_prefab(PREFABS + file + ".prefab", name, build)
    print("wrote", len(PROPS), "prefabs in", PREFABS)


if __name__ == "__main__":
    main()
