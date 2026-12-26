"""Check the playable stop and the shorter credits edit against the shipped scene."""
import json
from pathlib import Path
import unittest

from story_afterlife_mesh import rot
from venuegen import venue_folder


class Savior(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scene = json.loads(Path(venue_folder("StorySavior", "StorySavior.lvl")).read_text())
        cls.entities = {e["GUID"]: e for e in scene["Entities"]}
        cls.parts = {guid: {c["Type"]: c for c in e["Components"]} for guid, e in cls.entities.items()}

    def visible(self, guid, flags):
        while guid:
            story = self.parts[guid].get("VenueStory")
            if story:
                on = story["Flag"] in flags and story.get("Unless") not in flags
                if on != story["WhenSet"]:
                    return False
            guid = self.entities[guid].get("Parent")
        return True

    def test_curb_to_hall_and_back(self):
        def people(*flags):
            return sum(1 for guid, e in self.entities.items()
                       if e["Name"] == "Waiting" and self.visible(guid, flags))

        self.assertEqual(people("waiting"), 1)
        self.assertEqual(people("two_umbrellas"), 2)
        self.assertEqual(people("two_umbrellas", "two_drinks"), 0)
        self.assertEqual(people("two_umbrellas", "finale/tape/doorway"), 0)
        # The film omits the entire bar scene. No second drink hides them.
        self.assertEqual(people("two_umbrellas", "daybreak"), 0)
        (bench,) = [self.parts[g]["Transform"] for g, e in self.entities.items() if e["Name"] == "PlatformBench"]
        self.assertGreater(rot((0, 0, 1), bench["Rotation"])[2], 0)

    def test_shafts_meet_the_hands(self):
        people = [e for e in self.entities.values() if e["Name"] == "Waiting"]
        self.assertEqual(len(people), 2)
        for person in people:
            components = self.parts[person["GUID"]]
            pose = components["VenueFigure"]
            (arm,) = [pose[key] for key in ("LeftArm", "RightArm") if pose.get(key, {}).get("Reach")]
            grip = rot(arm["Hand"], components["Transform"]["Rotation"])
            (umbrella,) = [self.parts[g] for g, e in self.entities.items()
                           if e.get("Parent") == person["Parent"] and "Model" in self.parts[g]]
            for a, b in zip(grip, umbrella["Transform"]["Position"]):
                self.assertAlmostEqual(a, b, places=3)

    def test_people_clear_the_floor_for_the_letter(self):
        people = [g for g, e in self.entities.items() if e["Name"] in ("On the rail", "At the bar")]
        self.assertTrue(people)
        for g in people:
            self.assertIn("VenueFigure", self.parts[g])
            self.assertFalse(self.visible(g, {"message", "crowd_gone"}))
            self.assertTrue(self.visible(g, {"message", "crowd_gone", "crowd_back"}))
