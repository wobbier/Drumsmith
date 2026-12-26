"""Check the live edit and ensure edits that silently lose a shot or credit are caught."""
from copy import deepcopy
import unittest
from unittest.mock import patch
import wave

if __package__:
    from . import validate_finale as finale
else:
    import validate_finale as finale


class FinaleEdit(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.story = finale.read(finale.STORY)
        cls.original = finale.read(finale.EDIT)
        cls.rooms = {venue: finale.venue_markers(venue) for _, _, venue in finale.campaign_rooms(cls.story["Sets"])}
        cls.rooms["Backyard"] = finale.venue_markers("Backyard")

    def setUp(self):
        self.edit = deepcopy(self.original)
        self.stops = self.edit["Stops"]
        self.first = self.stops[0]["Shots"][0]
        self.last = self.stops[-1]["Shots"][-1]

    def check(self, rooms=None):
        return finale.validate(self.edit, self.story, (rooms or self.rooms).__getitem__)

    def test_shipped_edit(self):
        self.assertEqual(self.check(), sum(len(s["Shots"]) for s in self.stops))

    def test_tapes_can_fall_back_to_the_original_edit(self):
        tapes = [cut for stop in self.stops for cut in stop["Shots"] if "Tape" in cut]
        self.assertEqual([cut.pop("Tape") for cut in tapes], [
            "knee-drums", "pile-in", "pool-dare", "last-cup", "crash-in", "soundcheck", "doorway",
            "stick-check", "hood-selfie"
        ])
        self.check()

    def test_legion_returns_from_the_rain_to_the_family(self):
        stop = next(s for s in self.stops if s.get("Set") == "s05-legion")
        self.assertEqual([shot.get("Tag", shot.get("Land")) for shot in stop["Shots"]],
                         ["cutaway/nave", "cutaway/bell-tower", "committal", "portrait-piano", "dance-floor"])
        self.assertNotIn("committal", stop.get("Flags", []))
        self.assertTrue(any(m.get("Flag") == "committal" and m.get("Mode") == "Play"
                            for m in self.rooms["StoryLegion"]))

    def test_savior_doorway_follows_the_umbrellas_before_daybreak(self):
        savior = next(s for s in self.stops if s.get("Set") == "s08b-savior")
        first, tape, last = savior["Shots"]
        self.assertEqual((first["Land"], tape["Tape"], last["Land"]), ("two_umbrellas", "doorway", "daybreak"))
        parts = self.rooms["StorySavior"]
        for key, value in (("Tag", "finale/entrance"), ("Flag", "finale/tape/doorway"), ("Member", "Vocals")):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "Tape doorway"):
                self.check({**self.rooms, "StorySavior": [m for m in parts if m.get(key) != value]})

    def test_backyard_is_a_detour_between_rehearsal_and_food_court(self):
        self.assertEqual([s["Gig"] for s in self.stops if "Gig" in s], ["backyard-party"])
        i = next(i for i, s in enumerate(self.stops) if "Gig" in s)
        self.assertEqual(self.stops[i - 1]["Hideout"], "rehearsal")
        self.assertEqual(self.stops[i + 1]["Set"], "s08-food-court")
        party = self.stops[i]
        times = [cut["At"] for cut in party["Shots"]] + [self.stops[i + 1]["Shots"][0]["At"]]
        self.assertEqual(len(times), 4)
        for start, end in zip(times, times[1:]):
            self.assertGreaterEqual(end - start, 2.3 - 1e-6)
        for changes in ({"Song": 1}, {"Set": "s08-food-court"}, {"Flags": []}, {"Through": 0}):
            with self.subTest(changes=changes), patch.dict(party, changes):
                with self.assertRaisesRegex(ValueError, "only Gig and Shots"):
                    self.check()
        with patch.dict(party, Gig="unknown"):
            with self.assertRaisesRegex(ValueError, "invalid Gig"):
                self.check()
        self.stops.pop(i)
        self.check()  # Removing this insert leaves the campaign order intact.

    def test_tapes_require_their_own_room_and_fallback_without_other_directions(self):
        garage = next(s["Shots"][0] for s in self.stops if s.get("Hideout") == "garage")
        for changes in ({"Tape": "unknown"}, {"Tape": True}, {"Tape": ""}, {"Tag": "hideout/band"},
                        {"Seat": "bass"}, {"Name": "A title"}, {"Wide": False}, {"Land": "flag"},
                        {"Credit": "home"}, {"Delay": 0}, {"Focus": 1}):
            with self.subTest(changes=changes), patch.dict(garage, changes):
                with self.assertRaisesRegex(ValueError, "Tape"):
                    self.check()
        studio = next(s["Shots"][0] for s in self.stops if s.get("Hideout") == "studio")
        studio["Tape"] = "knee-drums"  # Same fallback camera, wrong room.
        with self.assertRaisesRegex(ValueError, "requires Hideout garage"):
            self.check()
        studio.pop("Tape")
        garage.pop("Tag")
        with self.assertRaisesRegex(ValueError, "Tag hideout/overview"):
            self.check()

    def test_tape_needs_the_lead_marker_even_with_a_valid_fallback(self):
        for venue, lead in (("StoryFoodCourt", "Guitar"), ("StoryDriveIn", "Drummer"), ("Backyard", "Bass")):
            rooms = {**self.rooms, venue: [m for m in self.rooms[venue] if m.get("Member") != lead]}
            with self.assertRaisesRegex(ValueError, f"needs VenueSpot {lead}"):
                self.check(rooms)
        markers = finale.hideout_markers
        for seat in ("bass", "vocals"):
            def without_lead(tier):
                return [m for m in markers(tier) if m.get("Seat") != seat]

            with patch.object(finale, "hideout_markers", without_lead):
                with self.assertRaisesRegex(ValueError, f"needs HideoutMember {seat}"):
                    self.check()

    def test_opening_closeups_need_a_camera_and_a_focus_distance(self):
        self.assertEqual(self.stops[0]["Through"], 0)
        shots = self.stops[0]["Shots"]
        self.assertEqual([cut["Tag"] for cut in shots if cut["At"] < 0 and "Focus" in cut],
                         ["finale/earbuds", "finale/first-bucket", "finale/tally"])
        for value in (-1, 0.1, True, 201, "near", float("nan")):
            shots[1]["Focus"] = value
            with self.assertRaisesRegex(ValueError, "invalid Focus"):
                self.check()
        shots[1]["Focus"] = 0.75
        self.first["Focus"] = 1.0
        with self.assertRaisesRegex(ValueError, "invalid Focus"):
            self.check()

    def test_second_half_cuts_faster_before_the_final_hold(self):
        from statistics import median
        times = [cut["At"] for stop in self.stops for cut in stop["Shots"]]
        middle = self.edit["Duration"] / 2
        early = [b - a for a, b in zip(times, times[1:]) if b <= middle]
        late = [b - a for a, b in zip(times, times[1:]) if a >= middle]
        self.assertLess(median(late), median(early) * 0.6)

    def test_photos_have_time_after_the_last_note(self):
        story = deepcopy(self.story)
        song = story["Sets"][-1]["Songs"][-1]
        for outro in (None, 0, 3, "slow"):
            song["OutroSeconds"] = outro
            with self.assertRaisesRegex(ValueError, "last playable note"):
                finale.validate(self.edit, story, self.rooms.__getitem__)

    def test_lead_in_is_real_time_before_the_recording(self):
        self.assertGreaterEqual(self.edit["LeadIn"], 6)
        self.assertEqual(self.first["At"], -self.edit["LeadIn"])
        with patch.dict(self.stops[0]["Shots"][2], Land="tape_rolling"):
            with self.assertRaisesRegex(ValueError, "before zero"):
                self.check()
        for value in (-1, True, "slow", float("inf")):
            self.edit["LeadIn"] = value
            with self.assertRaisesRegex(ValueError, "LeadIn"):
                self.check()

    def test_take_byline_and_drummer_open_the_film_in_order(self):
        shots = self.stops[0]["Shots"]
        titles = [s.get("Credit") or s.get("Seat") for s in shots if "Credit" in s or "Seat" in s]
        self.assertEqual(list(dict.fromkeys(titles)), ["take", "creator", "drums"])
        self.assertTrue(all(s["At"] < 0 for s in shots if s.get("Credit") == "take"))
        self.assertEqual(next(s["At"] for s in shots if s.get("Land") == "tape_rolling"), 0)
        self.assertFalse(any(s.get("Credit") == "creator" for stop in self.stops[1:] for s in stop["Shots"]))

    def test_tv_has_its_own_sound_for_the_whole_lead_in(self):
        folder = finale.EDIT.parent.parent / "Venues" / "StoryBasement"
        scene = finale.read(folder / "StoryBasement.lvl")
        sound, = [c for e in scene["Entities"] if e["Name"] == "TV Body" for c in e["Components"]
                  if c["Type"] == "VenueSound" and c["Flag"] == "campaign_finale"]
        with wave.open(str(finale.content_paths.physical(sound["Sound"])), "rb") as audio:
            self.assertEqual(audio.getnchannels(), 2)
            seconds = audio.getnframes() / audio.getframerate()
            self.assertTrue(self.edit["LeadIn"] < seconds < self.edit["LeadIn"] + 3)

    def test_front_end_uses_each_rooms_own_framing(self):
        homes = [s for s in self.stops if "Hideout" in s]
        self.assertEqual([s["Hideout"] for s in homes], [t["Id"] for t in finale.read(finale.PROGRESSION)["Tiers"]])
        homes[0]["Shots"][0]["Tag"] = "hideout/missing"
        with self.assertRaisesRegex(ValueError, "missing camera Tag"):
            self.check()
        self.stops.remove(homes[0])
        with self.assertRaisesRegex(ValueError, "campaign order"):
            self.check()

    def test_reading_time_and_final_message(self):
        shots = [cut for stop in self.stops for cut in stop["Shots"]]
        for cut, following in zip(shots, shots[1:]):
            if (cut.get("Seat") and not cut.get("Silent")) or cut.get("Band"):
                self.assertGreaterEqual(following["At"] - cut["At"] - cut.get("Delay", 0), 8, cut)
        for key in ("creator", "thanks"):
            indices = [i for i, shot in enumerate(shots) if shot.get("Credit") == key]
            self.assertEqual(indices, list(range(indices[0], indices[-1] + 1)))
            self.assertEqual(len({shots[i].get("Right", False) for i in indices}), 1)
            self.assertGreaterEqual(shots[indices[-1] + 1]["At"] - shots[indices[0]]["At"], 9)
        self.assertEqual(self.last["Name"], "thanks for playing! <3")
        self.assertGreaterEqual(self.edit["Duration"] - self.last["At"] - self.last["Delay"], 6)

    def test_booking_order_and_coverage(self):
        self.stops[1], self.stops[2] = self.stops[2], self.stops[1]
        with self.assertRaisesRegex(ValueError, "campaign order"):
            self.check()
        self.stops.pop(1)
        with self.assertRaisesRegex(ValueError, "campaign order"):
            self.check()

    def test_opening_state_belongs_to_the_booking(self):
        self.stops[0]["Through"] = 0
        self.check()
        self.stops[0]["Through"] = 6
        with self.assertRaisesRegex(ValueError, "invalid Through"):
            self.check()

    def test_highway_follows_the_three_performance_rooms(self):
        visits = [s for s in self.stops if s.get("Set") == "highway-afterlife"]
        self.assertEqual([v["Song"] for v in visits], [1, 2, 3])
        visits[1]["Flags"].append("wreck")
        with self.assertRaisesRegex(ValueError, "StoryHell invalid starting Flags"):
            self.check()
        visits[1]["Flags"].pop()
        self.stops.remove(visits[1])
        with self.assertRaisesRegex(ValueError, "campaign order"):
            self.check()

    def test_highway_singer_and_jump(self):
        road = next(s for s in self.stops if s.get("Song") == 1 and s.get("Set") == "highway-afterlife")
        moves = {shot["Land"]: shot for shot in road["Shots"] if "Land" in shot}
        self.assertIn("pedal_jammed", road["Flags"])
        self.assertEqual(moves["hood_surf"]["Seat"], "vocals")
        self.assertEqual(moves["hood_surf"]["Tape"], "hood-selfie")
        for changes in ({"Seat": "bass"}, {"Land": "hood_wind"}, {"Tag": "own/tandem"}, {"Credit": "creator"}):
            with self.subTest(changes=changes), patch.dict(moves["hood_surf"], changes):
                with self.assertRaisesRegex(ValueError, "Tape hood-selfie"):
                    self.check()
        rooms = {**self.rooms, "StoryHighway": [m for m in self.rooms["StoryHighway"]
                                                if m.get("Tag") != "finale/hood-phone"]}
        with self.assertRaisesRegex(ValueError, "phone lens"):
            self.check(rooms)
        self.assertAlmostEqual(moves["big_air"]["At"] - moves["ramp_ahead"]["At"], 6)
        rooms = {**self.rooms, "StoryHighway": [m for m in self.rooms["StoryHighway"]
                                                if not finale.story_camera(m, "hood_surf")]}
        with self.assertRaisesRegex(ValueError, "hood_surf"):
            self.check(rooms)

    def test_tv_reveal(self):
        self.assertEqual(self.first.get("Land"), "campaign_finale")
        self.assertNotIn("Tag", self.first)
        room = self.rooms[self.story["Sets"][0]["Venue"]]
        path = {p["Tag"] for p in room if p["Type"] == "VenueCameraSpot" and p["Shot"] == "Custom"}
        self.assertIn("story/campaign_finale/w1", path)
        self.assertIn("story/campaign_finale/end", path)
        # Keep the couch and kit positions mutually exclusive. Only the finale starts with no picture.
        for flag, unless in [("crt_turned_toward_kit", "campaign_finale"), ("campaign_finale", "tape_rolling")]:
            gates = [p["WhenSet"] for p in room if p["Type"] == "VenueStory" and p["Flag"] == flag
                     and p.get("Unless") == unless]
            self.assertCountEqual(gates, [True, False])

    def test_shot_boundaries_cross_rooms(self):
        for value in (0.5, False, float("nan"), -self.edit["LeadIn"] - 1):
            self.first["At"] = value
            with self.assertRaisesRegex(ValueError, "invalid At"):
                self.check()
        self.first["At"] = -self.edit["LeadIn"]
        self.last["At"] = self.edit["Duration"]
        with self.assertRaisesRegex(ValueError, "invalid At"):
            self.check()
        self.stops[1]["Shots"][0]["At"] = self.stops[0]["Shots"][-1]["At"]
        with self.assertRaisesRegex(ValueError, "shot 1 invalid At"):
            self.check()

    def test_credit_or_portrait_would_disappear(self):
        self.last["Delay"] = self.edit["Duration"] - self.last["At"]
        with self.assertRaisesRegex(ValueError, "Delay hides"):
            self.check()
        self.last.pop("Delay")
        self.first["Credit"] = "missing"
        with self.assertRaisesRegex(ValueError, "unknown Credit"):
            self.check()
        self.first.pop("Credit")
        self.first["Seat"] = "bassist"
        with self.assertRaisesRegex(ValueError, "no VenueSpot"):
            self.check()

    def test_credit_must_be_used_and_named(self):
        self.edit["Credits"]["new"] = {"Label": "THANKS", "Name": "   "}
        with self.assertRaisesRegex(ValueError, "Label and Name"):
            self.check()
        self.edit["Credits"]["new"]["Name"] = "A friend"
        with self.assertRaisesRegex(ValueError, "unused Credits"):
            self.check()

    def test_optional_credit_lines_are_text(self):
        for field in ("Role", "Also"):
            with self.subTest(field=field):
                card = self.edit["Credits"]["thanks"]
                card[field] = ["not a line"]
                with self.assertRaisesRegex(ValueError, f"nonempty text for {field}"):
                    self.check()
                del card[field]
        self.check()

    def test_tag_and_story_flag_resolve_in_the_current_venue(self):
        shot = next(s for s in self.stops[0]["Shots"] if s["At"] > 0 and "Tag" in s)
        tag = shot["Tag"]
        shot["Tag"] = "missing-camera"
        with self.assertRaisesRegex(ValueError, "missing camera Tag"):
            self.check()
        shot["Tag"] = tag
        shot["Land"] = "missing-flag"
        with self.assertRaisesRegex(ValueError, "absent from the booking"):
            self.check()
        shot.pop("Land")
        venue = self.story["Sets"][0]["Venue"]
        rooms = {**self.rooms, venue: [m for m in self.rooms[venue] if m["Type"] != "VenueStory"]}
        with self.assertRaisesRegex(ValueError, "missing VenueStory"):
            self.check(rooms)

    def test_story_move_needs_a_custom_start(self):
        for kind, tag, expected in [
            ("Custom", "story/tip", True), ("Custom", "story/tip/4.5/calm", True),
            ("Wide", "story/tip", False), ("Custom", "story/tip_box/5", False),
            ("Custom", "story/tip/w1", False), ("Custom", "story/tip/end", False),
        ]:
            self.assertEqual(finale.story_camera({"Shot": kind, "Tag": tag}, "tip"), expected)
        stop, flag = next((s, cut["Land"]) for s in self.stops for cut in s["Shots"]
                          if "Land" in cut and not any(k in cut for k in ("Tag", "Seat", "Wide")))
        venue = next(s["Venue"] for s in self.story["Sets"] if s["Id"] == stop["Set"])
        rooms = {**self.rooms, venue: [m for m in self.rooms[venue] if not finale.story_camera(m, flag)]}
        with self.assertRaisesRegex(ValueError, f"story/{flag} camera start"):
            self.check(rooms)


if __name__ == "__main__":
    unittest.main()
