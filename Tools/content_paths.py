"""Where a game path lives on disk: in the game's own Assets, or in the campaign mod.

The game reads files by logical path ("Assets/Venues/StoryHell/StoryHell.lvl"), and the engine's VFS
finds each one in the game folder or in a mod laid over it (Engine/Docs/Modding.md). Story mode is
such a mod, Mods/Campaign, holding the same logical paths under its own folder. So a tool keeps writing
logical paths into scenes and JSON exactly as before, and asks physical() where to read or write the
file itself:

    import content_paths
    folder = content_paths.physical("Assets/Venues/StoryHell")     # .../Mods/Campaign/Assets/Venues/StoryHell

CAMPAIGN_OWNS is the one list of what the campaign holds (Docs/Hideout-and-Progression.md -> The campaign
mod); Tools/Campaign/split_campaign.py moved those paths, and the game's own content may not use them.

From a script in a folder under Tools:

    sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    import content_paths
"""
import os

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
CAMPAIGN = os.path.join(ROOT, "Mods", "Campaign")

# Logical prefixes the campaign mod owns. A prefix ending in "/" is a folder; one without matches any
# path starting with it ("Assets/Venues/Story" is every Story* venue).
CAMPAIGN_OWNS = (
    "Assets/Progression/Story.json",
    "Assets/Progression/StoryFinale.json",
    "Assets/Venues/Story",
    "Assets/DLC/Story/",
    "Assets/Models/CopCar/",
    "Assets/Models/Vehicles/",
    "Assets/Models/People/Demons/",
    "Assets/Models/People/Patrol/",
)


def _logical(path):
    return path.replace("\\", "/").strip("/")


def campaign_owns(logical):
    """True when the logical path ("Assets/...") is the campaign's."""
    logical = _logical(logical)
    for prefix in CAMPAIGN_OWNS:
        if prefix.endswith("/"):
            if logical == prefix[:-1] or logical.startswith(prefix):
                return True
        elif logical.startswith(prefix):
            return True
    return False


def physical(logical, *more):
    """The file or folder on disk for a logical path (joined with any further parts)."""
    logical = _logical("/".join([logical, *more]) if more else logical)
    base = CAMPAIGN if campaign_owns(logical) else ROOT
    return os.path.join(base, *logical.split("/"))


def assets(*parts):
    """physical() for os.path.join-style parts under Assets: assets("Venues", "StoryHell")."""
    return physical("/".join(("Assets",) + tuple(parts)))
