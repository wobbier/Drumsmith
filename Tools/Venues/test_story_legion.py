"""Verify the service and committal in the shipped campaign level."""

import json
import unittest
from pathlib import Path

CAMPAIGN = Path(__file__).resolve().parents[2] / 'Mods/Campaign'
VENUE = CAMPAIGN / 'Assets/Venues/StoryLegion'


class Funeral(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scene = json.loads((VENUE / 'StoryLegion.lvl').read_text())
        cls.entities = {e['GUID']: e for e in scene['Entities']}
        cls.parts = {e['GUID']: {c['Type']: c for c in e['Components']} for e in scene['Entities']}
        cls.cameras = {
            p['VenueCameraSpot']['Tag']: p['Transform'] for p in cls.parts.values() if 'VenueCameraSpot' in p
        }
        campaign = json.loads((CAMPAIGN / 'Assets/Progression/Story.json').read_text())
        cls.songs = next(gig['Songs'] for gig in campaign['Sets'] if gig['Venue'] == 'StoryLegion')

    def test_cuts_have_matching_song_cues_and_stay_in_their_sets(self):
        for index, flags in [
            (1, ['service', 'last_roses', 'churchyard', 'committal', 'back_to_kit']),
            (4, ['remembrance', 'winter_oaks']),
        ]:
            cues = {flag for moment in self.songs[index]['Moments'] for flag in moment['Flags']}
            for flag in flags:
                with self.subTest(flag=flag):
                    self.assertIn(flag, cues)
                    prefix = f'story/{flag}/'
                    (start,) = [tag for tag in self.cameras if tag.startswith(prefix) and not tag.endswith('/end')]
                    for tag in (start, prefix + 'end'):
                        x = self.cameras[tag]['Position'][0]
                        if flag == 'back_to_kit':
                            self.assertLess(abs(x), 9)
                        elif flag in ('churchyard', 'committal', 'winter_oaks'):
                            self.assertLess(x, -50)
                        else:
                            self.assertGreater(x, 50)

    def test_rain_falls_in_the_churchyard(self):
        (yard,) = [guid for guid, e in self.entities.items() if e['Name'] == 'The churchyard']
        rain = [guid for guid, e in self.entities.items() if e['Name'].startswith(('Rain over', 'Rain in'))]
        self.assertTrue(rain)
        for guid in rain:
            with self.subTest(name=self.entities[guid]['Name']):
                self.assertEqual(self.entities[guid]['Parent'], yard)
                transform = self.parts[guid]['Transform']
                self.assertGreater(transform['Position'][1], 0)
                self.assertLess(abs(transform['Rotation'][2] - 180), 30)
                drops = self.parts[guid]['ParticleSystem']
                self.assertGreater(min(drops['Speed']), 0)
                self.assertTrue(drops['Looping'])
                self.assertGreater(drops['CameraFadeDistance'], 0)

    def test_lowering_finishes_during_the_shot(self):
        (group,) = [p for p in self.parts.values() if p.get('VenueStory', {}).get('Flag') == 'committal']
        self.assertEqual(group['VenueStory']['Mode'], 'Play')
        sequence = group['Sequence']
        self.assertFalse(sequence['PlayOnStart'] or sequence['Loop'])
        self.assertIn(sequence['Bindings'][0]['Target'], self.parts)
        clip = json.loads((CAMPAIGN / sequence['Clip']).read_text())
        (move,) = clip['Tracks']
        self.assertEqual(move['Property'], 'Position')
        keys = move['Keys']
        self.assertEqual(keys[0]['Value'][1], 0)
        self.assertLess(group['Transform']['Position'][1] + keys[-1]['Value'][1], -1)
        (tag,) = [t for t in self.cameras if t.startswith('story/committal/') and not t.endswith('/end')]
        self.assertLessEqual(clip['DurationFrames'] / clip['FrameRate'], float(tag.split('/')[2]))
