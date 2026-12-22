"""Run with python3 Tools/Hideout/test_hideout.py. Builds rooms in memory only."""
import json
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import content_paths
import make_hideout


def load_progression(name):
    return json.loads(Path(content_paths.assets("Progression", name)).read_text(encoding="utf-8"))


class HideoutTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.story = load_progression("Story.json")
        cls.progression = load_progression("Progression.json")
        cls.levels = {tier["Id"]: Path(content_paths.physical(tier["Scene"])).read_text(encoding="utf-8")
                      for tier in cls.progression["Tiers"]}
        cls.rooms = {room: json.loads(level)["Entities"] for room, level in cls.levels.items()}

    def test_generated_levels(self):
        for room, level in self.levels.items():
            with self.subTest(room=room):
                scene = getattr(make_hideout, "build_" + room)()
                make_hideout.finish(scene)
                # Avoid a multi-megabyte diff for a stale scene.
                self.assertTrue(level == json.dumps(scene.to_json(), indent=1) + "\n",
                                "Regenerate with python3 Tools/Hideout/make_hideout.py")

    def test_progression_gates(self):
        sets = {s["Id"]: len(s["Songs"]) for s in self.story["Sets"]}
        gigs = {g["Id"] for g in self.progression["Gigs"]}
        seats = {a["Seat"]: {c["Id"] for c in a["Candidates"]} for a in self.story["Auditions"]}
        sources = {"Story": sets, "Member": seats, "Gig": gigs}
        for room, entities in self.rooms.items():
            for entity in entities:
                for gate in entity["Components"]:
                    if gate["Type"] != "HideoutWhen" or gate["Show"] not in sources:
                        continue
                    with self.subTest(room=room, entity=entity["Name"], gate=gate):
                        key = gate["Id"]
                        self.assertIn(key, sources[gate["Show"]])
                        if "Songs" in gate:
                            self.assertEqual(gate["Show"], "Story")
                            self.assertIs(type(gate["Songs"]), int)
                            self.assertIn(gate["Songs"], range(1, sets[key] + 1))
                        if "Candidate" in gate:
                            self.assertEqual(gate["Show"], "Member")
                            self.assertIn(gate["Candidate"], seats[key])

    def test_tour_passes(self):
        expected = [s["Id"] for s in self.story["Sets"]]
        for room, entities in self.rooms.items():
            with self.subTest(room=room):
                row, = [e["GUID"] for e in entities if e["Name"] == "Tour Passes"]
                passes = []
                for entity in entities:
                    if entity.get("Parent") != row:
                        continue
                    components = {c["Type"]: c for c in entity["Components"]}
                    gate = components["HideoutWhen"]
                    self.assertEqual(gate["Show"], "Story")
                    self.assertFalse(gate.get("Invert") or gate.get("Songs"))
                    passes.append((components["Transform"]["Position"][0], gate["Id"]))
                self.assertEqual([key for x, key in sorted(passes)], expected)
                self.assertEqual(len({x for x, key in passes}), len(expected))

    def test_story_items_require_definition(self):
        slots = {item["Slot"] for item in self.story["Items"]}
        seen = set()
        for room, entities in self.rooms.items():
            for entity in entities:
                for item in entity["Components"]:
                    if item["Type"] == "HideoutItemSlot" and item["Slot"] in slots:
                        self.assertIs(item.get("RequireDefinition"), True, (room, entity["Name"]))
                        seen.add(item["Slot"])
        self.assertEqual(seen, slots)

    def test_hideout_assets_exist(self):
        for level in self.levels.values():
            for path in set(re.findall(r'"(Assets/Hideout/[^"]+)"', level)):
                self.assertTrue(Path(content_paths.physical(path)).is_file(), path)


if __name__ == "__main__":
    unittest.main()
