"""Check Kickstart's built road, including the sign fronts and repeating lane details."""
import json
from pathlib import Path
import unittest
from unittest.mock import patch

import story_afterlife_art as art

VENUE = Path(__file__).resolve().parents[2] / 'Mods/Campaign/Assets/Venues/StoryHighway'


def mesh_rows(name, kind='v'):
    obj = (VENUE / 'Models/Set' / (name + '.obj')).read_text()
    return [tuple(map(float, row.split()[1:])) for row in obj.splitlines() if row.startswith(kind + ' ')]


class HighwayRoadTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.locations = {}
        for entity in json.loads((VENUE / 'StoryHighway.lvl').read_text(encoding='utf-8'))['Entities']:
            parts = {c['Type']: c for c in entity['Components']}
            if 'Model' in parts:
                name = Path(parts['Model']['ModelPath']).stem
                cls.locations.setdefault(name, []).append(parts['Transform'])

    def test_mitchtree_recipes_match_the_road_and_keep_other_forests_intact(self):
        def recipe(venue):
            with patch.object(art, 'save_bytes') as save:
                art.tree(venue, name, source, seed, art._forest_lods(venue, edit))
                return json.loads(save.call_args.args[1])

        with patch.dict(art._TREE_HEIGHT):
            for name, source, seed, _, edit in art.FOREST_TREES + art.FOREST_BRUSH:
                with self.subTest(tree=name):
                    road = recipe('StoryHighway')
                    self.assertEqual(road, json.loads((VENUE / 'Trees' / (name + '.mtree')).read_text()))
                    self.assertIn(name, self.locations)
                    other = recipe('StoryHell')
                    if road['Leaves']['Kind'] == 'Broadleaf':
                        self.assertLess(road['Leaves']['PerStem'], other['Leaves']['PerStem'])
                        self.assertLess(road['Leaves']['ParentCoverage'], other['Leaves']['ParentCoverage'])
                        for key in ('PerStem', 'ParentCoverage', 'Start'):
                            road['Leaves'][key] = other['Leaves'][key]
                    self.assertEqual(road, other)

    def test_span_and_street_lights_clear_the_crane(self):
        # Allow for +/- 2.1 m of swerve as the span passes over the kit.
        for name in ('Overpass', 'BridgeLamps', 'Directions', 'StreetLights', 'StreetLenses'):
            self.assertIn(name, self.locations)
            self.assertTrue(all(y >= 9.5 or abs(x) > 12 for x, y, z in mesh_rows(name)), name)

    def test_spans_and_lamps_wrap_at_road_speed(self):
        for body, model in [('Bridges', 'Overpass'), ('Poles', 'StreetLights')]:
            clip = json.loads((VENUE / 'Motion' / f'Road{body}.sequence').read_text())
            first, last = clip['Tracks'][0]['Keys']
            step = first['Value'][2] - last['Value'][2]
            self.assertAlmostEqual(step * clip['FrameRate'] / clip['DurationFrames'], 48)
            z = sorted(tr['Position'][2] for tr in self.locations[model])
            # Poles also have a second set of positions for the stopped road.
            self.assertEqual(sorted(set(b - a for a, b in zip(z, z[1:]) if a != b)), [step])

    def test_delineators_repeat_except_at_the_torn_guardrail(self):
        def posts(model, side):
            # OBJ mirrors z. The little lane studs stand much closer to the centre.
            return {round(-z) for x, y, z in mesh_rows(model) if side * x > 11}
        normal = set(range(8, 96, 16))
        torn, = self.locations['GuardrailTorn']
        section, = self.locations['Reflectors96Torn']
        gap = torn['Position'][2] - section['Position'][2]
        for side in (-1, 1):
            self.assertEqual(posts('Reflectors96', side), normal)
            self.assertEqual(posts('Reflectors96Torn', side), {z for z in normal if side < 0 or abs(z - gap) >= 10})

    def test_signs_face_traffic(self):
        # OBJ +z faces approaching traffic. Both driving directions get a sign.
        self.assertEqual({z for x, y, z in mesh_rows('Directions', 'vn')}, {-1, 1})
        for name in ('BillboardFace', 'BillboardHellFace', 'MileMarkerFace', 'RoadWorkFace'):
            self.assertEqual(mesh_rows(name, 'vn'), [(0, 0, 1)])
            for tr in self.locations[name]:
                yaw = tr['Rotation'][1]
                self.assertLess(abs(yaw), 90)
                if name.startswith('Billboard'):
                    self.assertGreater(tr['Position'][0] * yaw, 0)


if __name__ == '__main__':
    unittest.main()
