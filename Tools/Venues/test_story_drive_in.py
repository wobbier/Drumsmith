"""Drive-in coverage, continuity and duplicate geometry in the shipped campaign."""
from collections import defaultdict
from itertools import combinations
import json
from pathlib import Path
import unittest


ASSETS = Path(__file__).resolve().parents[2] / 'Mods/Campaign/Assets'
VENUE = ASSETS / 'Venues/StoryDriveIn'


class DriveIn(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scene = json.loads((VENUE / 'StoryDriveIn.lvl').read_text())
        cls.entities = {e['GUID']: e for e in scene['Entities']}
        cls.parts = {key: {c['Type']: c for c in e['Components']} for key, e in cls.entities.items()}

    def test_story_and_finale_spots(self):
        tags = [c['VenueCameraSpot']['Tag'] for c in self.parts.values() if 'VenueCameraSpot' in c]
        story = json.loads((ASSETS / 'Progression/Story.json').read_text())
        gig = next(g for g in story['Sets'] if g['Id'] == 's09-drive-in')
        for song in gig['Songs']:
            prefix = 'story/' + song['Flags'][-1] + '/'
            self.assertIn(prefix + 'end', tags)
            self.assertEqual(sum(t.startswith(prefix) and not t.endswith('/end') for t in tags), 1)
        film = json.loads((ASSETS / 'Progression/StoryFinale.json').read_text())
        stop = next(s for s in film['Stops'] if s.get('Set') == gig['Id'])
        for shot in stop['Shots']:
            if 'Tag' in shot:
                self.assertEqual(tags.count(shot['Tag']), 1)

    def test_pair_leave_the_hatch_together_with_the_quilt(self):
        pair = defaultdict(list)
        for guid, parts in self.parts.items():
            if 'VenueFigure' not in parts:
                continue
            group = self.parts[self.entities[guid]['Parent']].get('VenueStory', {})
            flag = group.get('Flag')
            if flag not in ('quilt_at_hatch', 'quilt_on_roof'):
                continue
            person = parts['VenueFigure']
            pair[flag].append((person['Character'], person['Atlas']))
            self.assertEqual(group['FadeSeconds'], 0)
            if flag == 'quilt_at_hatch':
                self.assertEqual(group['Unless'], 'quilt_on_roof')
                self.assertEqual(person['Stand'], 'Seated')
            else:
                self.assertTrue(parts['VenueBeat']['SyncSequence'])
            self.assertEqual(parts['Sequence']['Bindings'][0]['Target'], guid)
        self.assertEqual(len(pair['quilt_at_hatch']), 2)
        self.assertCountEqual(pair['quilt_at_hatch'], pair['quilt_on_roof'])

    def test_no_coincident_sibling_cube_faces(self):
        # Comparing same-facing faces in parent space catches lapped wall,
        # roof and stair pieces without rejecting abutting edges.
        planes = defaultdict(list)
        for guid, parts in self.parts.items():
            if parts.get('Mesh', {}).get('MeshType') != 'Cube':
                continue
            placement = parts['Transform']
            if any(placement['Rotation']):
                continue
            pos, size = placement['Position'], placement['Scale']
            entity = self.entities[guid]
            for axis in range(3):
                extent = [(p - s, p + s) for i, (p, s) in enumerate(zip(pos, size)) if i != axis]
                for side in (-1, 1):
                    depth = round(pos[axis] + side * size[axis], 4)
                    planes[entity['Parent'], axis, side, depth].append((entity['Name'], extent))
        for plane, faces in planes.items():
            for (a, left), (b, right) in combinations(faces, 2):
                overlap = [min(h, v) - max(l, u) for (l, h), (u, v) in zip(left, right)]
                self.assertLessEqual(min(overlap), .0002, (plane, a, b))

    def test_no_double_faces_in_parking_models_or_beam(self):
        for model in (VENUE / 'Models').glob('*.obj'):
            with self.subTest(model=model.name):
                faces = [tuple(sorted(v.split('/')[0] for v in line.split()[1:]))
                         for line in model.read_text().splitlines() if line.startswith('f ')]
                self.assertEqual(len(faces), len(set(faces)))


if __name__ == '__main__':
    unittest.main()
