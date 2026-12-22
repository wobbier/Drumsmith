"""The lead cruiser close-ups, generated in memory without loading the rest of the chase."""
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_story_afterlife as highway  # noqa: E402


class HighwayOfficer(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scene = highway.Scene('Officer')
        scene.venue = 'StoryHighway'
        clips = {}
        with patch.object(highway.P, 'save', lambda path, text: clips.update({path.name: json.loads(text)})):
            highway.pursuit_driver(scene, scene.group('Cruiser'))
        cls.takes = {}
        for actor in scene.entities:
            parts = {c['Type']: c for c in actor.components}
            if 'VenueFigure' not in parts:
                continue
            clip = clips[parts['Sequence']['Clip'].split('/')[-1]]
            tracks = {t['Property']: t['Keys'] for t in clip['Tracks']}
            cls.takes[parts['VenueStory']['Flag']] = parts, tracks

    def test_closeups_move_on_cue_with_the_left_hand_on_the_wheel(self):
        for cue, frames in [('cop_watching', 180), ('cop_radio', 135), ('cop_nods', 150)]:
            parts, tracks = self.takes[cue]
            self.assertEqual(parts['VenueStory']['Mode'], 'Clock')
            self.assertFalse(parts['Sequence']['PlayOnStart'])
            self.assertTrue(parts['VenueFigure']['LeftArm']['Reach'])
            self.assertNotIn('LeftArm.Hand', tracks)
            for prop in ('HeadTurn', 'Lean', 'Side'):
                keys = tracks[prop]
                values = {k['Value'][0] for k in keys if k['Frame'] <= frames}
                self.assertGreaterEqual(len(values), 3, (cue, prop))
                if parts['Sequence']['Loop']:
                    self.assertEqual(keys[0]['Value'], keys[-1]['Value'])
        nod, tracks = self.takes['cop_nods']
        self.assertGreater(nod['VenueBeat']['Nod'], 0)
        self.assertNotIn('Nod', tracks)

    def test_handset_follows_the_palm_then_the_hand_returns_to_the_wheel(self):
        parts, tracks = self.takes['cop_radio']
        self.assertFalse(parts['Sequence']['Loop'])
        self.assertIn('Radio', {b['Slot'] for b in parts['Sequence']['Bindings']})
        hand = tracks['RightArm.Hand']
        for key in tracks['Position'][1:-1]:
            self.assertIn(key, hand)
        self.assertGreater(max(k['Value'][1] for k in hand), hand[0]['Value'][1])
        self.assertEqual(hand[-1]['Value'][:3], parts['VenueFigure']['RightArm']['Hand'])
        self.assertLessEqual(hand[-1]['Frame'], 135)
