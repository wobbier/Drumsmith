#!/usr/bin/env python3
"""Writes Assets/Progression/Story.json, the story mode the game loads, from the design manifest
Design/Story-Mode-Setlists.json (Docs/Hideout-and-Progression.md -> Story mode).

The manifest is the writers' copy: it carries the staging, the cues, the alternates and the
build notes. The game file keeps only what the game reads today. The manifest's ProposedSets (not
placed in the campaign yet) go to the game file's own ProposedSets, which nothing books or lists:
--gig <id> and the gig board's debug rows play them. Run it again whenever the manifest changes:

    python3 Tools/Story/make_story.py
"""
import json
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import content_paths  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SOURCE = os.path.join(ROOT, "Design", "Story-Mode-Setlists.json")
TARGET = content_paths.physical("Assets/Progression/Story.json")

# Each set's own venue scene, Assets/Venues/<Id>/ (Docs/Venue-Authoring.md). A set whose folder
# isn't there yet plays in its VenueBase room when that is one the game has, else the player's own.
VENUES = {
    "s01-basement": "StoryBasement",
    "s02-busking": "StorySubway",
    "s03-coffee-shop": "StoryCoffeeShop",
    "s04-dive-bar": "StoryDiveBar",
    "s05-legion": "StoryLegion",
    "s06-roller-rink": "StoryRollerRink",
    "s07-pledge-drive": "StoryRadioStation",
    "s08-food-court": "StoryFoodCourt",
    "s09-drive-in": "StoryDriveIn",
    "s10-steel-mill": "StorySteelMill",
    "s11-gardens": "StoryGardens",
    "s12-stadium": "StoryStadium",
    "s13-event-horizon": "StoryEventHorizon",
}
GIG_VENUES = {"Club", "Festival", "Arena"}
# A set's crowd meter tuning (CoreGame/CrowdMeter.h), per second of music. The game clamps each
# value and uses its own default for a key that is left out.
METER_KEYS = ("Start", "Danger", "Perfect", "Great", "Good", "Miss", "GraceSeconds")


def scene_there(scene):
    return bool(scene) and os.path.isfile(content_paths.assets("Venues", scene, "venue.json"))


def venue(entry):
    scene = entry.get("Venue") or VENUES.get(entry["Id"])
    if scene_there(scene):
        return scene
    return entry["VenueBase"] if entry.get("VenueBase") in GIG_VENUES else ""


def song(entry):
    out = {
        "Artist": entry["Artist"],
        "Title": entry["Title"],
        "Spotify": entry.get("Spotify", ""),
        "Flags": entry.get("StateAfter", []),
        "Cue": (entry.get("Cue") or {}).get("On", ""),
    }
    # A show's song can carry more cues, its own venue and the highway's rests.
    moments = []
    for m in entry.get("Moments", []):
        if not m.get("On") or not (m.get("StateAfter") or m.get("Caption")):
            continue
        moment = {"Cue": m["On"], "Flags": m.get("StateAfter", [])}
        if m.get("Caption"):
            moment["Caption"] = m["Caption"]
            if m.get("CaptionSeconds"):
                moment["CaptionSeconds"] = m["CaptionSeconds"]
        moments.append(moment)
    if moments:
        out["Moments"] = moments
    if scene_there(entry.get("Venue")):
        out["Venue"] = entry["Venue"]
    # A new scene can start a fresh sequence without inheriting earlier songs' destruction.
    if entry.get("ResetStage"):
        out["ResetStage"] = True
    # Hold the venue this long after the last note before results or the next song.
    if entry.get("OutroSeconds"):
        out["OutroSeconds"] = entry["OutroSeconds"]
    # The chart stops at this cue: no notes after it in this set (the player watches the rest).
    if entry.get("NotesUntil"):
        out["NotesUntil"] = entry["NotesUntil"]
    # Which chart of the song the set plays, for a song with several (a version id or a chart
    # kind: "sheetmusic", "chartgen", "original"). None: the player's preference, then the song's default.
    if entry.get("Version"):
        out["Version"] = entry["Version"]
    return out


def meter(entry):
    block = entry.get("Meter")
    if block is None:
        return {}
    if not isinstance(block, dict):
        sys.exit(f"{entry['Id']}: Meter must be an object of {', '.join(METER_KEYS)}")
    unknown = sorted(set(block) - set(METER_KEYS))
    if unknown:
        sys.exit(f"{entry['Id']}: Meter has no key {', '.join(unknown)} (it takes {', '.join(METER_KEYS)})")
    for key, value in block.items():
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
            sys.exit(f"{entry['Id']}: Meter's {key} must be a number, not {value!r}")
    return {key: block[key] for key in METER_KEYS if key in block}


def stage_cast(entry, song_data, characters, seats):
    """Export stand-ins for open seats. The Drive In's electronics rig uses the keys spot."""
    for role, name in entry.get("GuestCast", {}).items():
        seat = "keys" if role == "guest-electronics" else role.removeprefix("guest-")
        if seat not in ("bass", "guitar", "vocals", "keys"):
            sys.exit(f"{entry['Title']}: unsupported guest role {role}")
        look = characters[name]["Look"]
        song_data.setdefault("GuestCast", []).append({
            "Id": name, "Seat": seat, "Body": look["Body"], "Clothes": look["Clothes"]})
    for cameo in entry.get("Cameos", []):
        name = cameo["Character"]
        if cameo["If"] != "not_selected" or name not in seats:
            sys.exit(f"{entry['Title']}: expected a not_selected audition candidate for {name}")
        song_data.setdefault("NotSelected", []).append({"Id": name, "Seat": seats[name]})


def story_set(entry, characters, seats):
    reward = entry.get("Reward") or {}
    requires = entry.get("Requires") or {}
    out = {
        "Id": entry["Id"],
        "Act": entry.get("Act", 0),
        "Name": entry["Title"],
        "Description": entry.get("Premise", ""),
        "Venue": venue(entry),
        "VenueBase": entry.get("VenueBase", ""),
        "PassAccuracy": round(entry.get("PassAccuracy", 0.7) * 100.0, 1),
    }
    if meter(entry):
        out["Meter"] = meter(entry)
    out["Requires"] = {"StorySets": requires.get("Sets", []), "Members": requires.get("Members", [])}
    out["Songs"] = [song(s) for s in entry["Songs"]]
    # Opt in per set. Some venues still supply their own baked-in guest musicians.
    if entry.get("StageCast"):
        for source, target in zip(entry["Songs"], out["Songs"]):
            stage_cast(source, target, characters, seats)
    out["Rewards"] = [reward["Item"]] if reward.get("Item") else []
    for key in ("Credits", "PostCredits", "OneSitting", "Continuous"):
        if entry.get(key):
            out[key] = True
    if reward.get("MovesInto"):
        out["MovesInto"] = reward["MovesInto"]
    if entry.get("AuditionAfter"):
        out["Audition"] = entry["AuditionAfter"]
    return out


def item(entry):
    reward = entry["Reward"]
    return {"Id": reward["Item"], "Name": reward["Name"], "Description": reward.get("Description", ""), "Slot": reward["Item"]}


def audition(entry):
    return {
        "Id": entry["Id"],
        "Seat": entry["Seat"],
        "After": entry.get("After", ""),
        "Optional": bool(entry.get("Optional", False)),
        "Description": entry.get("Scene", ""),
        "Candidates": [
            {
                "Id": c["Id"],
                "Name": c["Name"],
                "Description": c.get("Personality", ""),
                "Leans": c.get("Leans", ""),
                "Pitch": c.get("Pitch", ""),
                "Body": (c.get("Look") or {}).get("Body", ""),
                "Clothes": (c.get("Look") or {}).get("Clothes", ""),
            }
            for c in entry.get("Candidates", [])
        ],
    }


def main():
    with open(SOURCE, encoding="utf-8") as f:
        manifest = json.load(f)
    sets = manifest["Sets"]
    characters = {c["Id"]: c for c in manifest.get("Characters", [])}
    seats = {}
    for audition_data in manifest.get("Auditions", []):
        for candidate in audition_data.get("Candidates", []):
            characters[candidate["Id"]] = candidate
            seats[candidate["Id"]] = audition_data["Seat"]
    out = {
        "Generated": "by Tools/Story/make_story.py from Design/Story-Mode-Setlists.json: edit those, not this",
        "Sets": [story_set(s, characters, seats) for s in sets],
        "ProposedSets": [story_set(s, characters, seats) for s in manifest.get("ProposedSets", [])],
        "Auditions": [audition(a) for a in manifest.get("Auditions", [])],
        "Items": [item(s) for s in sets if (s.get("Reward") or {}).get("Item")],
    }
    with open(TARGET, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=1, ensure_ascii=False)
        f.write("\n")
    print(f"{os.path.relpath(TARGET, ROOT)}: {len(out['Sets'])} sets, {len(out['ProposedSets'])} proposed, {len(out['Auditions'])} auditions, {len(out['Items'])} items")
    return 0


if __name__ == "__main__":
    sys.exit(main())
