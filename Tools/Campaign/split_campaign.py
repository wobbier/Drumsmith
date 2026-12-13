"""Moves story mode out of the game's Assets into the campaign mod, Mods/Campaign.

Every path Tools/content_paths.py says the campaign owns (CAMPAIGN_OWNS) is moved from <repo>/<path>
to Mods/Campaign/<path>, keeping its logical layout, and Mods/Campaign/mod.json is written. The engine
lays the mod over the game (Engine/Docs/Modding.md), so the game and the editor still find every file
by the same path; run the game with --no-mods to see it without the campaign.

Whole folders are moved with os.rename (ignored caches beside the sources, .dds and .assbin, go
with them). A path already in the mod and gone from the game is skipped, so the script can be run
again after something new lands in the game's copy: it then merges file by file and refuses to
overwrite a file the mod already has. It never touches git; stage the move afterwards with
`git add -A <old paths> Mods/Campaign`.

    python3 Tools/Campaign/split_campaign.py [--dry-run]
"""
import argparse
import glob
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import content_paths  # noqa: E402

MANIFEST = {
    "id": "drumsmith.campaign",
    "name": "Story mode",
    "version": "1.0.0",
    "engine": "*",
}


def owned_sources():
    """(logical, game path) for everything in the game's own folder that the campaign owns."""
    out = []
    for prefix in content_paths.CAMPAIGN_OWNS:
        if prefix.endswith("/"):
            matches = [prefix[:-1]]
        elif prefix.endswith(".json"):
            matches = [prefix]
        else:
            # A name prefix: every sibling starting with it ("Assets/Venues/Story" -> Story*).
            parent, stem = prefix.rsplit("/", 1)
            matches = [parent + "/" + os.path.basename(p)
                       for p in sorted(glob.glob(os.path.join(content_paths.ROOT, *parent.split("/"), stem + "*")))]
        for logical in matches:
            game = os.path.join(content_paths.ROOT, *logical.split("/"))
            if os.path.exists(game):
                out.append((logical, game))
    return out


def merge(src, dst, dry):
    """Moves src into dst file by file; refuses to overwrite. Returns the files it refused."""
    clashes = []
    for folder, _, files in os.walk(src):
        rel = os.path.relpath(folder, src)
        for name in files:
            target = os.path.normpath(os.path.join(dst, rel, name))
            if os.path.exists(target):
                clashes.append(target)
                continue
            if not dry:
                os.makedirs(os.path.dirname(target), exist_ok=True)
                os.rename(os.path.join(folder, name), target)
    if not dry and not clashes:
        shutil.rmtree(src)
    return clashes


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--dry-run", action="store_true", help="say what would move, move nothing")
    args = parser.parse_args()

    clashes = []
    for logical, game in owned_sources():
        mod = content_paths.physical(logical)
        if not os.path.exists(mod):
            print(f"move  {logical}")
            if not args.dry_run:
                os.makedirs(os.path.dirname(mod), exist_ok=True)
                os.rename(game, mod)
        elif os.path.isdir(game) and os.path.isdir(mod):
            print(f"merge {logical}")
            clashes += merge(game, mod, args.dry_run)
        else:
            clashes.append(mod)

    manifest = os.path.join(content_paths.CAMPAIGN, "mod.json")
    if not os.path.exists(manifest):
        print("write Mods/Campaign/mod.json")
        if not args.dry_run:
            os.makedirs(content_paths.CAMPAIGN, exist_ok=True)
            with open(manifest, "w", newline="\n") as f:
                json.dump(MANIFEST, f, indent=4)
                f.write("\n")

    for clash in clashes:
        print(f"kept both (the mod's copy wins): {os.path.relpath(clash, content_paths.ROOT)}", file=sys.stderr)
    return 1 if clashes else 0


if __name__ == "__main__":
    sys.exit(main())
