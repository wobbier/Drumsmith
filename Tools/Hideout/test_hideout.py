"""Run with python3 Tools/Hideout/test_hideout.py. Builds rooms in memory only."""
from itertools import islice
import json
from pathlib import Path
import re
import struct
import sys
import unittest
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import content_paths
import make_hideout
import make_prefabs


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

    def test_generated_prefabs(self):
        # The room builders read the files on disk. Check those files against
        # their builders too, so a stale prefab and room can't pass together.
        guids = set()
        for file, (name, build) in make_prefabs.PROPS.items():
            asset = make_prefabs.PREFABS + file + ".prefab"
            with self.subTest(asset=asset):
                data = json.loads(Path(content_paths.physical(asset)).read_text(encoding="utf-8"))
                guid = data.pop("AssetGUID")
                self.assertTrue(guid)
                self.assertNotIn(guid, guids)
                guids.add(guid)
                expected = make_prefabs.build_prefab(asset, name, build).to_json()
                self.assertTrue(data == expected, "Regenerate with python3 Tools/Hideout/make_hideout.py")

    def test_prefab_instances(self):
        sources = {}
        for room, entities in self.rooms.items():
            with self.subTest(room=room):
                self.assertEqual(len({e["GUID"] for e in entities}), len(entities))
                remaining = iter(entities)
                for root in remaining:
                    link = root.get("Prefab")
                    if not link:
                        continue
                    asset = link["Asset"]
                    if asset not in sources:
                        path = Path(content_paths.physical(asset))
                        sources[asset] = json.loads(path.read_text(encoding="utf-8"))["Entities"]
                    first, *children = sources[asset]
                    self.assertEqual(link["Source"], first["GUID"])
                    # Scene.prop_prefab emits each instance together in source order.
                    # Compare the links and parents, allowing room-specific overrides.
                    parts = list(islice(remaining, len(children)))
                    self.assertEqual(len(parts), len(children))
                    ids = {first["GUID"]: root["GUID"]}
                    for original, part in zip(children, parts):
                        self.assertEqual(part.get("Prefab"), {"Asset": asset, "Source": original["GUID"]})
                        self.assertEqual(part["Parent"], ids[original["Parent"]])
                        ids[original["GUID"]] = part["GUID"]

    def test_interactive_props(self):
        # A cabinet can be dimmed without dimming the playable display.
        screens = {"SlotMachine": "SlotMachineController", "Laptop": "DLCMenuController"}
        for file, controller in screens.items():
            asset = make_prefabs.PREFABS + file + ".prefab"
            source = json.loads(Path(content_paths.physical(asset)).read_text(encoding="utf-8"))["Entities"]
            for room, entities in self.rooms.items():
                with self.subTest(room=room, asset=asset):
                    screen, = [e for e in entities if any(c["Type"] == controller for c in e["Components"])]
                    self.assertEqual(screen["Prefab"]["Asset"], asset)
                    original, = [e for e in source if e["GUID"] == screen["Prefab"]["Source"]]
                    self.assertEqual(screen["Components"][1:], original["Components"][1:])

    def test_bar_rug_forms(self):
        for room, entities in self.rooms.items():
            with self.subTest(room=room):
                slots = [e for e in entities if any(c.get("Slot") == "bar-rug" for c in e["Components"])]
                if room == "garage":
                    self.assertEqual([e["Name"] for e in slots], ["Bar Rug", "Garage Key"])
                    self.assertTrue(all("Prefab" not in e for e in slots))
                elif room in ("rehearsal", "studio"):
                    rug, = slots
                    self.assertEqual(rug["Prefab"]["Asset"], "Assets/Prefabs/Hideout/RolledBarRug.prefab")
                    self.assertTrue(any(e["Name"] == "Key" and e.get("Parent") == rug["GUID"] for e in entities))

    def test_mirror_ball(self):
        for room, entities in self.rooms.items():
            with self.subTest(room=room):
                parts = [e for e in entities if e.get("Prefab", {}).get("Asset") == "Assets/Prefabs/Hideout/MirrorBall.prefab"]
                spins = [e for e in entities if e["Name"] == "Ball Spin"]
                if room == "basement":
                    self.assertFalse(parts or spins)
                    continue
                self.assertTrue(parts)
                self.assertTrue(any(c.get("Slot") == "mirror-ball" and c.get("RequireDefinition")
                                    for c in parts[0]["Components"]))
                spin, = spins
                self.assertIn(spin, parts)
                self.assertTrue(any(c.get("Motion") == "Spin" for c in spin["Components"]))
                specks = [e for e in parts if e.get("Parent") == spin["GUID"]
                          and any(c.get("LightType") == "Spot" for c in e["Components"])]
                self.assertEqual(len(specks), 3)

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

    def test_gig_board_surface(self):
        for room, entities in self.rooms.items():
            with self.subTest(room=room):
                board, = [e for e in entities if any(c.get("Station") == "GigBoard" for c in e["Components"])]
                page, = [e for e in entities if any(c.get("FilePath") == "Assets/UI/GigBoard.rml"
                                                    for c in e["Components"])]
                self.assertIs(page, board)
                parts = {c["Type"]: c for c in board["Components"]}
                self.assertFalse(parts["UIDocument"]["Visible"])
                surface = parts["UISurface"]
                self.assertFalse(surface["Interactive"])
                material = parts["Mesh"]["Material"]
                self.assertEqual(material["Textures"]["Diffuse"]["Path"], "Assets/Hideout/Textures/Cork.png")
                # The surface and cursor share the mesh UVs. Repeating the cork would repeat the menu.
                self.assertEqual(material["Tiling"], [1, -1])
                self.assertEqual(material["Offset"], [0, 1])
                x, y, z = parts["Transform"]["Scale"]
                self.assertEqual(surface["Face"], "+X" if x < z else "-Z")
                self.assertEqual(surface["Resolution"], [1920, round(1920 * y / max(x, z))])

                # Only the pin group switches off. The frame stays up and individual
                # papers keep their own story, membership and item conditions.
                pins, = [e for e in entities if e.get("Parent") == board["GUID"]]
                self.assertEqual(pins["Name"], "Board Pins")
                pinned = [e for e in entities if e.get("Parent") == pins["GUID"]]
                self.assertIn("Tour Passes", {e["Name"] for e in pinned})
                for name in ("FlyerA", "FlyerB", "FlyerC"):
                    slots = [c for e in pinned for c in e["Components"] if c.get("Slot") == name]
                    self.assertCountEqual([c.get("WhenLocked", False) for c in slots], [False, True])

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

    def test_gig_board_prints(self):
        plates = Path(__file__).resolve().parent / "Posters"
        textures = Path(content_paths.assets("UI", "img", "gigs"))
        gigs = self.story["Sets"] + self.story.get("ProposedSets", []) + self.progression["Gigs"]
        names = {gig["Venue"] for gig in gigs} | {"Audition", "Campaign", "OpenCall"}
        self.assertEqual(names, {plate.stem for plate in plates.glob("*.svg")})
        for name in sorted(names):
            with self.subTest(name=name):
                source = ET.parse(plates / (name + ".svg")).getroot()
                self.assertEqual(source.get("viewBox"), "0 0 600 800")
                self.assertEqual(len(source.findall("{*}defs/{*}g[@id='spot']")), 1)
                for suffix in (".png", "Light.png"):
                    with (textures / (name + suffix)).open("rb") as png:
                        header = png.read(26)
                    self.assertEqual(header[:8], b"\x89PNG\r\n\x1a\n")
                    self.assertEqual(struct.unpack(">II", header[16:24]), (600, 800))
                    if suffix == "Light.png":
                        self.assertEqual(header[25], 6)  # RGBA, clear outside the lights


if __name__ == "__main__":
    unittest.main()
