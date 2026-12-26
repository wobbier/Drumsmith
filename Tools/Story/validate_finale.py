#!/usr/bin/env python3
"""Validate the campaign finale against the shipped bookings and live venue scenes.

    python3 -B Tools/Story/validate_finale.py [draft.json]

Reads only the campaign JSON and the venue markers. No local song library is needed.
"""
import argparse
import json
import math
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import content_paths  # noqa: E402


STORY = Path(content_paths.assets("Progression", "Story.json"))
EDIT = Path(content_paths.assets("Progression", "StoryFinale.json"))
PROGRESSION = Path(content_paths.assets("Progression", "Progression.json"))
SEATS = {"drums": "Drummer", "bass": "Bass", "guitar": "Guitar", "vocals": "Vocals", "keys": "Keys"}
TEXT = {"Tag", "Land", "Credit", "Label", "Name", "Seat", "Tape"}
SWITCHES = {"Right", "Wide", "Band", "Silent", "End"}
# Each recording needs its own room, a fallback camera and a place for its lead.
TAPES = {
    "knee-drums": ("Hideout", "garage", "hideout/overview", "bass"),
    "pile-in": ("Hideout", "rehearsal", "hideout/band", "vocals"),
    "pool-dare": ("Gig", "backyard-party", "pool-lip", "vocals"),
    "last-cup": ("Gig", "backyard-party", "tournament", "bass"),
    "crash-in": ("Gig", "backyard-party", "drum-stool", "drums"),
    "soundcheck": ("Set", "s08-food-court", "over-the-kit", "guitar"),
    "doorway": ("Set", "s08b-savior", "finale/streetcar", "bass"),
    "stick-check": ("Set", "s09-drive-in", "kit-and-pads", "drums"),
    "hood-selfie": ("Set", "highway-afterlife", "story/hood_surf", "vocals"),
}


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def text(value):
    return isinstance(value, str) and bool(value.strip())


def number(value):
    return type(value) in (float, int) and math.isfinite(value)


def venue_markers(venue):
    folder = Path(content_paths.assets("Venues", venue))
    scene = read(folder / read(folder / "venue.json")["Scene"])
    return [part for entity in scene["Entities"] for part in entity["Components"]
            if part["Type"] in ("VenueCameraSpot", "VenueStory", "VenueSpot")]


def hideout_markers(tier):
    scene = read(Path(content_paths.physical(tier["Scene"])))
    parts = [part for entity in scene["Entities"] for part in entity["Components"]]
    for kind in ("HideoutView", "HideoutDrummer"):
        require(sum(part["Type"] == kind for part in parts) == 1, f"{tier['Scene']} needs one {kind}")
    cameras = [{"Type": "VenueCameraSpot", "Shot": "Wide", "Tag": "hideout/overview"}]
    cameras.extend({"Type": "VenueCameraSpot", "Shot": "Custom", "Tag": "hideout/" + p["Zone"]}
                   for p in parts if p["Type"] == "HideoutZone")
    return cameras + [p for p in parts if p["Type"] == "HideoutMember"]


def story_camera(camera, flag):
    # Director::SetStoryShots needs a Custom start. A waypoint or end alone cannot play.
    parts = camera.get("Tag", "").split("/")
    return (camera.get("Shot") == "Custom" and parts[:2] == ["story", flag]
            and not any(p == "end" or re.match(r"w[0-9.]", p) for p in parts[2:]))


def campaign_rooms(sets):
    """One visit per change of venue. The credits song itself returns to the opening room."""
    for booking in sets:
        previous = None
        for number_, song in enumerate(booking["Songs"], 1):
            if "campaign_finale" in song.get("Flags", []):
                continue
            venue = song.get("Venue") or booking["Venue"]
            if venue != previous:
                yield booking, number_, venue
                previous = venue


def validate(edit, story, markers=venue_markers):
    """Raise ValueError at the first broken reference. Return the total number of shots."""
    require(isinstance(edit, dict), "expected a finale object")
    duration = edit.get("Duration")
    require(number(duration) and duration > 0, "Duration must be finite and positive")
    lead = edit.get("LeadIn", 0)
    require(number(lead) and lead >= 0, "LeadIn must be finite and nonnegative")
    credits = edit.get("Credits")
    require(isinstance(credits, dict) and credits, "expected Credits with named cards")
    for key, card in credits.items():
        require(text(key) and isinstance(card, dict) and text(card.get("Name")) and text(card.get("Label")),
                f"Credits[{key!r}] needs a Label and Name")
        for field in ("Role", "Also"):
            if field in card:
                require(text(card[field]), f"Credits[{key!r}] needs nonempty text for {field}")
    sets, stops = story["Sets"], edit.get("Stops")
    require(isinstance(stops, list) and stops and all(isinstance(s, dict) for s in stops), "expected nonempty Stops")
    progression = read(PROGRESSION)
    tiers = progression["Tiers"]
    hideouts = {tier["Id"]: tier for tier in tiers}
    gigs = {gig["Id"]: gig.get("Venue") for gig in progression["Gigs"]}
    rooms = []
    for booking in sets:
        rooms.extend(campaign_rooms([booking]))
        home = tiers[0]["Id"] if booking is sets[0] else booking.get("MovesInto")
        if home:
            rooms.append((None, 1, home))
    # The side gig borrows a venue between bookings. It cannot replace any campaign stop.
    for stop in stops:
        if "Gig" in stop:
            require(stop.keys() == {"Gig", "Shots"}, "a side gig requires only Gig and Shots")
            require(text(stop["Gig"]) and text(gigs.get(stop["Gig"])), f"invalid Gig {stop['Gig']!r}")
    expected = [(booking["Id"] if booking else "Hideout/" + venue, first) for booking, first, venue in rooms]
    order = [(stop.get("Set") if "Set" in stop else "Hideout/" + str(stop.get("Hideout")),
              stop.get("Song", 1)) for stop in stops if "Gig" not in stop]
    require(all(type(first) is int for _, first in order), "Song must be a one-based song number")
    require(order == expected, f"Stops must follow campaign order {expected}, got {order}")
    require([s["Hideout"] for s in stops if "Hideout" in s] == list(hideouts),
            "cover the front-end tiers once each in order")
    last = sets[-1]["Songs"][-1]
    require(sets[-1].get("Credits") and "campaign_finale" in last["Flags"] and last.get("ResetStage")
            and last.get("Venue") == sets[0]["Venue"], "the closer must start the finale in the first venue with a fresh stage")
    require(number(last.get("OutroSeconds")) and last["OutroSeconds"] >= 7.25,
            "leave at least 7.25 seconds after the last playable note for the photos and sign-off")

    used, portraits = set(), set()
    times = []
    campaign = iter(rooms)
    for stop in stops:
        if "Gig" in stop:
            venue = gigs[stop["Gig"]]
            parts = markers(venue)
            authored = set()
        elif "Hideout" in stop:
            _, _, venue = next(campaign)
            require(stop.keys() == {"Hideout", "Shots"}, f"{venue} requires only Hideout and Shots")
            parts = hideout_markers(hideouts[venue])
            authored = set()
        else:
            booking, _, venue = next(campaign)
            require("Song" in stop or venue == booking["Venue"], f"{venue} needs a Song override")
            through = stop.get("Through", 0 if "Song" in stop else len(booking["Songs"]))
            require(type(through) is int and 0 <= through <= len(booking["Songs"]), f"{venue} invalid Through")
            parts = markers(venue)
            authored = {flag for song in booking["Songs"] if (song.get("Venue") or booking["Venue"]) == venue
                        for cue in [song, *song.get("Moments", [])]
                        for flag in cue.get("Flags", [])}
        shots = stop.get("Shots")
        require(isinstance(shots, list) and shots, f"{venue} has no Shots")
        cameras = [m for m in parts if m["Type"] == "VenueCameraSpot"]
        spots = {m["Member"] for m in parts if m["Type"] == "VenueSpot" and not m.get("Flag")}
        flags = {m.get("Flag") for m in parts if m["Type"] == "VenueStory"}
        initial = stop.get("Flags", [])
        require(isinstance(initial, list) and all(text(f) and f in authored and f in flags for f in initial),
                f"{venue} invalid starting Flags")
        landed = set()
        for i, shot in enumerate(shots, 1):
            where = f"{stop.get('Set', stop.get('Gig', 'Hideout'))} / {venue} shot {i}"
            require(isinstance(shot, dict), f"{where} must be an object")
            unknown = shot.keys() - TEXT - SWITCHES - {"At", "Delay", "Focus"}
            require(not unknown, f"{where} unknown fields {sorted(unknown)}")
            for key in TEXT & shot.keys():
                require(text(shot[key]), f"{where} needs nonempty text for {key}")
            for key in SWITCHES & shot.keys():
                require(isinstance(shot[key], bool), f"{where} needs a boolean for {key}")

            at, delay = shot.get("At"), shot.get("Delay", 0)
            require(number(at) and at < duration and (at > times[-1][0] if times else at in (-lead, 0)),
                    f"{where} invalid At {at!r}, start at -LeadIn or 0 and increase across stops within Duration")
            require(at >= 0 or (stop is stops[0] and (not times or "Land" not in shot)),
                    f"{where} only the opening shot can change rooms or land a flag before zero")
            require(number(delay) and delay >= 0, f"{where} invalid Delay {delay!r}")
            times.append((at, delay, where))

            seat, tag, flag = shot.get("Seat"), shot.get("Tag"), shot.get("Land")
            if "Tape" in shot:
                tape = shot["Tape"]
                require(tape in TAPES, f"{where} unknown Tape {tape}")
                kind, room, fallback, subject = TAPES[tape]
                if tape == "hood-selfie":
                    require(shot.keys() - {"Right"} == {"At", "Tape", "Seat", "Label", "Land"}
                            and stop.get(kind) == room and stop.get("Song") == 1 and seat == subject
                            and f"story/{flag}" == fallback and "pedal_jammed" in initial,
                            f"{where} Tape {tape} needs the highway hood_surf vocals portrait")
                    require(any(c.get("Tag") == "finale/hood-phone" for c in cameras),
                            f"{where} Tape {tape} needs the phone lens")
                else:
                    require(shot.keys() <= {"At", "Tag", "Right", "Tape"},
                            f"{where} Tape allows only At, Tag, Right and Tape")
                    require(stop.get(kind) == room and tag == fallback,
                            f"{where} Tape {tape} requires {kind} {room} and Tag {fallback}")
                    if tape == "doorway":
                        require(any(c.get("Tag") == "finale/entrance" for c in cameras)
                                and "finale/tape/doorway" in flags and "Vocals" in spots,
                                f"{where} Tape doorway needs the entrance, door group and singer")
                if kind == "Hideout":
                    require(any(p["Type"] == "HideoutMember" and p.get("Seat") == subject for p in parts),
                            f"{where} Tape {tape} needs HideoutMember {subject}")
                else:
                    require(SEATS[subject] in spots, f"{where} Tape {tape} needs VenueSpot {SEATS[subject]}")
            if "Focus" in shot:
                focus = shot["Focus"]
                require(tag and not seat and number(focus) and 0.3 <= focus <= 200, f"{where} invalid Focus")
            if seat:
                require(seat in SEATS and SEATS[seat] in spots, f"{where} no VenueSpot for Seat {seat}")
                require(not shot.get("Wide"), f"{where} Wide would override the portrait")
                if not shot.get("Silent"):
                    portraits.add(seat)
            if tag:
                require(any(c.get("Tag") == tag for c in cameras), f"{where} missing camera Tag {tag}")
            if shot.get("Wide") and not tag:
                require(any(c.get("Shot") == "Wide" for c in cameras), f"{where} missing Wide camera")
            if flag:
                # The closer's start cue belongs to its opening venue, the first booking's room.
                require(flag in authored or ("Set" in stop and len(times) == 1 and flag == "campaign_finale"),
                        f"{where} Land {flag} is absent from the booking")
                # A stunt double can have its own camera cue without another visibility
                # change. Its seat identifies the credit, the cue supplies the framing.
                require(flag in flags or (seat and not tag and any(story_camera(c, flag) for c in cameras)),
                        f"{where} missing VenueStory for {flag}")
                require(flag not in landed, f"{where} duplicate Land {flag}")
                landed.add(flag)
            if not (tag or shot.get("Wide")) and (flag or not seat):
                require(flag and any(story_camera(c, flag) for c in cameras),
                        f"{where} needs a Tag or a story/{flag} camera start")

            credit = shot.get("Credit")
            if credit:
                require(credit in credits, f"{where} unknown Credit {credit}")
                used.add(credit)
            sources = sum(bool(s) for s in (credit, seat, shot.get("Name"), shot.get("Band")))
            require(sources <= 1 and not (credit and "Label" in shot), f"{where} conflicting name or credit sources")
            require(not shot.get("Silent") or seat, f"{where} Silent requires a Seat")
            if "Label" in shot or delay:
                require(sources and not shot.get("Silent"), f"{where} Label or Delay without a visible name")
            if shot.get("End"):
                require(stop is stops[-1] and i == len(shots), f"{where} End must be the last shot")

    for (at, delay, where), end in zip(times, [t[0] for t in times[1:]] + [duration]):
        require(at + delay < end, f"{where} Delay hides the card past the next cut")
    require(stops[-1]["Shots"][-1].get("End"), "missing End on the final shot")
    require(used == credits.keys(), f"unused Credits {sorted(credits.keys() - used)}")
    require(portraits == SEATS.keys(), f"missing named portraits {sorted(SEATS.keys() - portraits)}")
    return len(times)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("edit", type=Path, nargs="?", default=EDIT)
    args = parser.parse_args()
    try:
        edit = read(args.edit)
        count = validate(edit, read(STORY))
    except (OSError, ValueError, KeyError, TypeError, IndexError, OverflowError) as error:
        print(f"{args.edit.name}: {error}", file=sys.stderr)
        return 1
    print(f"{args.edit.name}: {len(edit['Stops'])} rooms, {count} shots, {len(edit['Credits'])} credits, "
          f"{edit['Duration']:.3f} s. All venue references resolved.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
