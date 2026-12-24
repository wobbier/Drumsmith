"""Check the playable Steel Mill Tour against its campaign cues and generated assets."""
import json
import math
import unittest
from itertools import combinations
from pathlib import Path

from story_steel_mill_cameras import ARRIVAL, MOVES, SEEN_AFTER
from venuegen import content_paths, look_rotation, venue_folder


VENUE = Path(venue_folder("StorySteelMill"))


def read(path):
    return json.loads(Path(path).read_text())


def component(entity, kind):
    return next(c for c in entity["Components"] if c["Type"] == kind)


def transform(entity):
    return component(entity, "Transform")


class SteelMill(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        campaign = read(content_paths.assets("Progression", "Story.json"))
        cls.gig = next(g for g in campaign["Sets"] if g["Id"] == "s10-steel-mill")
        cls.scene = {e["GUID"]: e for e in read(VENUE/"StorySteelMill.lvl")["Entities"]}

    def components(self, kind):
        return [(e, c) for e in self.scene.values() for c in e["Components"] if c["Type"] == kind]

    def named(self, name):
        entity, = [e for e in self.scene.values() if e["Name"] == name]
        return entity

    def test_campaign(self):
        self.assertEqual(self.gig["Venue"], VENUE.name)
        self.assertEqual({p["Member"] for _, p in self.components("VenueSpot")}, {"Drummer", "Bass", "Guitar", "Vocals"})
        songs = self.gig["Songs"]
        self.assertEqual([s["Cue"] for s in songs], ["drums_in", "section:Chorus 1|first_chorus", "verse", "solo", "last_note"])
        for i, song in enumerate(songs, 1):
            for name in (f"Sheet {i}", f"Act lamp {i}"):
                self.assertEqual(component(self.named(name), "VenueStory")["Flag"], song["Flags"][-1])
            # A musician watching the next band keeps the clothes they played in.
            for guest in song["GuestCast"]:
                if i == 5:
                    continue
                prefix = f'Act {i} {guest["Seat"]}'
                actors = [e for e, _ in self.components("Sequence") if e["Name"].startswith(prefix)]
                self.assertEqual(len(actors), 2 if guest["Seat"] == "vocals" and i < 4 else 1)
                for actor in actors:
                    path = f'{guest["Body"].removeprefix("BodyType1_")}_{guest["Clothes"].removeprefix("PolygonTown_")}'
                    legs, = [m for e, m in self.components("Model") if e.get("Parent") == actor["GUID"] and e["Name"] == "Legs"]
                    self.assertEqual(Path(legs["ModelPath"]).parent.name, path)
        visits = {"cameo_" + c["Id"] for c in songs[1]["NotSelected"]}
        self.assertEqual(visits, {p["Flag"] for _, p in self.components("VenueStory") if p["Flag"].startswith("cameo_")})
        for case, visitor in [("CafeCase", "jules"), ("StrapCase", "ness")]:
            gate = self.scene[self.named(case)["Parent"]]
            self.assertEqual(component(gate, "VenueStory")["Flag"], "cameo_" + visitor)

    def test_coverage(self):
        cameras = self.components("VenueCameraSpot")
        tags = {c["Tag"]: e for e, c in cameras}
        self.assertEqual(len(tags), len(cameras))
        for tag, flag in SEEN_AFTER.items():
            gate = component(self.scene[tags[tag]["Parent"]], "VenueStory")
            self.assertEqual(gate["Flag"], flag)
            self.assertTrue(gate["WhenSet"])
        self.assertTrue({"peak/01", "peak/02"} <= tags.keys())
        seen = set()
        for song in self.gig["Songs"]:
            flag, = set(song["Flags"]) - seen
            seen.add(flag)
            style, path = MOVES[flag]
            suffixes = [style, *(f"w{i}" for i in range(1, len(path)-1)), "end"]
            for suffix, (eye, aim, fov) in zip(suffixes, path):
                camera = tags[f"story/{flag}/{suffix}"]
                self.assertLess(math.dist(transform(camera)["Position"], eye), .001)
                self.assertLess(math.dist(transform(camera)["Rotation"], look_rotation(eye, aim)), .001)
                self.assertEqual(component(camera, "VenueCameraSpot")["FieldOfView"], fov)
        self.assertEqual(seen, MOVES.keys())
        closing_move = MOVES["case_faces_house"][0]
        self.assertGreaterEqual(self.gig["Songs"][-1]["OutroSeconds"], float(closing_move.split("/")[0]))

    def test_aisle_and_crowd(self):
        areas = self.components("VenueCrowdArea")
        floor = [transform(e) for e, _ in areas if transform(e)["Position"][1] == 0]
        for a, b in combinations(floor, 2):
            self.assertTrue(any(abs(a["Position"][k] - b["Position"][k]) >= (a["Scale"][k]+b["Scale"][k])/2
                                for k in (0, 2)), "crowd areas overlap")
        self.assertEqual(component(self.named("Circle pit"), "VenueCrowdKeepOut")["Form"], "Round")
        self.assertEqual(transform(self.named("Coil gallery"))["Rotation"][1], 90)
        self.assertEqual(component(self.named("At the barricade"), "VenueCrowdArea")["Figures"], "Posed")
        aisle = transform(self.named("Mix aisle"))
        booth = transform(self.named("Mix platform"))
        bx, _, bz = transform(self.named("Front of house"))["Position"]
        for i, (eye, _, _) in enumerate(ARRIVAL, 1):
            self.assertEqual(transform(self.named(f"Arrival {i:02}"))["Position"], list(eye))
            x, y, z = eye
            if y < 2.6 and z >= -41:
                self.assertLess(abs(x-aisle["Position"][0]), aisle["Scale"][0]/2)
                self.assertLess(abs(z-aisle["Position"][2]), aisle["Scale"][2]/2)
            if abs(z-bz) <= booth["Scale"][2]/2 and y < 4.3:
                self.assertGreater(abs(x-bx), booth["Scale"][0]/2 + .5)

    def test_motion(self):
        presses = []
        for entity, sequence in self.components("Sequence"):
            clip = read(content_paths.physical(sequence["Clip"]))
            targets = {b["Slot"]: self.scene[b["Target"]] for b in sequence["Bindings"]}
            self.assertEqual(set(targets), {t["Binding"] for t in clip["Tracks"]})
            for track in clip["Tracks"]:
                keys = track["Keys"]
                frames = [key["Frame"] for key in keys]
                self.assertEqual(frames, sorted(set(frames)))
                self.assertEqual((frames[0], frames[-1]), (0, clip["DurationFrames"]))
                if sequence["Loop"] or clip["Name"] == "Pour":
                    self.assertEqual(keys[0]["Value"], keys[-1]["Value"])
            if sequence["Loop"]:
                beat = component(entity, "VenueBeat")
                self.assertTrue(beat["SyncSequence"])
                self.assertEqual(sequence["Speed"], 0)
                if clip["Name"] == "PressStroke":
                    presses.append((beat["Every"], beat["Phase"]))
                    self.assertEqual(targets["Die"]["Name"], "Hammer")
                    self.assertAlmostEqual(min(k["Value"][1] for k in keys), 2.77 + .2/2)
            else:
                self.assertFalse(sequence["PlayOnStart"])
        self.assertEqual(sorted(presses), [(2, 0), (2, 1)])
        self.assertEqual(component(self.named("Pour over the floor"), "VenueAccent")["Beats"], 8)
        turn = self.named("Turn the road case")
        self.assertEqual(self.named("DrumTrunk")["Parent"], self.named("Stencilled road case")["GUID"])
        self.assertEqual(component(self.scene[turn["Parent"]], "VenueStory")["Flag"], "sheet_four")
        gate = component(turn, "VenueStory")
        self.assertEqual((gate["Flag"], gate["Mode"]), ("case_faces_house", "Play"))
        rotation, roll = read(VENUE/"Motion/CaseTurn.sequence")["Tracks"]
        self.assertEqual(rotation["Keys"][-1]["Value"], [0, 0, 0, 1])
        self.assertLess(roll["Keys"][-1]["Value"][2], 0)

    def test_materials(self):
        for mtl in (VENUE/"Models/People").glob("*/Crowd.mtl"):
            path, = [line.split()[1] for line in mtl.read_text().splitlines() if line.startswith("map_Kd ")]
            self.assertTrue(path.startswith("Assets/Models/Venue/"))
            self.assertTrue(Path(content_paths.physical(path)).is_file())
        for asset in [*(VENUE/"Motion").glob("*.sequence"), *(VENUE/"Models").glob("*.obj")]:
            self.assertTrue(Path(str(asset) + ".meta").is_file(), asset.name)


if __name__ == "__main__":
    unittest.main()
