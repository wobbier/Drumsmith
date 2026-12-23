"""Check visibility bindings and handoffs in the generated venue sequences."""
import json
import unittest
from functools import cache
from pathlib import Path

from venuegen import content_paths, venue_folder
from GpuLab.venue_visibility import audit


@cache
def clip(path):
    return json.loads(Path(content_paths.physical(path)).read_text())


class VenueVisibility(unittest.TestCase):
    def test_no_hidden_scale_in_levels_or_referenced_clips(self):
        for level in audit(Path(content_paths.ROOT))['levels']:
            with self.subTest(level=level['path']):
                self.assertFalse(level['warnings'])
                self.assertEqual(level['counts']['tinyTransforms'], 0)
                self.assertEqual(level['counts']['tinyScaleKeys'], 0)

    def switches(self, venue):
        """Read both inline and bound tracks and check the targets before sampling."""
        entities = json.loads(Path(venue_folder(venue, venue + '.lvl')).read_text())['Entities']
        markers = {e['GUID']: c['Shown'] for e in entities for c in e['Components'] if c['Type'] == 'VenueVisibility'}
        result = {}
        for entity in entities:
            for seq in entity['Components']:
                if seq['Type'] != 'Sequence':
                    continue
                data = clip(seq['Clip']) if seq.get('Clip') else seq
                slots = {b['Slot']: b['Target'] for b in seq.get('Bindings', [])}
                for track in data.get('Tracks', []):
                    if track['Component'] != 'VenueVisibility':
                        continue
                    self.assertEqual(track['Property'], 'Shown')
                    target = slots[track['Binding']] if slots else track['Target']
                    keys = track['Keys']
                    self.assertEqual(keys[0]['Frame'], 0)
                    self.assertEqual(keys[0]['Value'][0], markers.pop(target))
                    frames = [k['Frame'] for k in keys]
                    self.assertEqual(frames, sorted(set(frames)))
                    self.assertLessEqual(frames[-1], data['DurationFrames'])
                    for k in keys:
                        self.assertEqual(k['Interpolation'], 'Hold')
                        self.assertIn(k['Value'][0], (0, 1))
                    if seq.get('Loop'):
                        self.assertEqual(keys[0]['Value'], keys[-1]['Value'])
                    result[data['Name'], track.get('Binding', '')] = [(k['Frame'], k['Value'][0]) for k in keys]
        self.assertFalse(markers, 'Unbound visibility markers')
        return result

    def test_barrel_lamps_and_blast(self):
        tracks = self.switches('StoryHighway')
        self.assertEqual(tracks['Flasher0', 'Body'], [(0, 1), (12, 0), (24, 1)])
        self.assertEqual(tracks['Flasher1', 'Body'], [(0, 0), (12, 1), (24, 0)])
        self.assertEqual(tracks['Fireball', 'Body'], [(0, 0), (1, 1), (66, 0)])

    def test_lightning_and_impact(self):
        tracks = self.switches('StoryHell')
        self.assertEqual(tracks['BoltFirst', 'Body'], [(0, 1), (4, 0), (12, 1), (18, 0)])
        self.assertEqual(tracks['BoltAgain', 'Body'], [(0, 0), (6, 1), (11, 0)])
        self.assertEqual(tracks['ImpactFlash', 'Body'], [(0, 1), (18, 0)])
        self.assertEqual(tracks['KitImpactFlash', 'Body'], [(0, 1), (15, 0)])

    def test_subway_doubles(self):
        tracks = self.switches('StorySubway')
        self.assertEqual(set(tracks), {('Downstairs', slot) for slot in ('Watch', 'Body', 'Clap')})

    def test_ring_handoffs(self):
        tracks = self.switches('StoryEventHorizon')
        self.assertIn(('The black spreads', ''), tracks)
        pieces = [name.removesuffix(' works loose') for name, _ in tracks if name.endswith(' works loose')]
        self.assertEqual(len(pieces), 44)
        for piece in pieces:
            attached = tracks[piece + ' works loose', '']
            flying = tracks[piece + ', thrown off', '']
            self.assertEqual(attached, [(0, 1), (flying[1][0], 0)])
            self.assertEqual([shown for _, shown in flying], [0, 1, 0])
        for (name, _), keys in tracks.items():
            self.assertEqual(keys[-1][1], int(name == 'The black spreads'), name)


if __name__ == '__main__':
    unittest.main()
