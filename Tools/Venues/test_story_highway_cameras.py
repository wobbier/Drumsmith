"""Check the shipped highway's camera route, song cues and repeating forest without the DLC."""
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import re
import unittest


ASSETS = Path(__file__).resolve().parents[2] / 'Mods/Campaign/Assets'
SECTIONS = {'gtr_solo': 208.894, 'gtr_solo_a': 220.944, 'gtr_solo_b': 231.656,
            'gtr_solo_c': 242.367, 'ending': 253.246, 'big_rock_ending': 262.439}


def cue_time(cue, chart):
    choice = cue.split('|')[0 if chart else -1]
    mark, offset = re.fullmatch(r'([^+-]+)(.*)', choice).groups()
    if mark.startswith('at:'):
        at = float(mark[3:]) * 282
    elif mark == 'last_note':
        at = 284.158 if chart else 282
    else:
        at = SECTIONS[mark.removeprefix('section:')]
    return at + float(offset or 0)


class HighwayCameras(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        path = ASSETS / 'Venues/StoryHighway/StoryHighway.lvl'
        cls.spots, cls.holds, cls.forests = {}, {}, defaultdict(list)
        cls.lenses = {}
        story = json.loads((ASSETS / 'Progression/Story.json').read_text(encoding='utf-8'))
        chase = next(s for s in story['ProposedSets'] if s['Id'] == 'highway-afterlife')
        cls.cues = {f: m['Cue'] for m in chase['Songs'][0]['Moments'] for f in m['Flags']}
        for entity in json.loads(path.read_text(encoding='utf-8'))['Entities']:
            parts = {c['Type']: c for c in entity['Components']}
            transform = parts['Transform']
            if 'VenueCameraSpot' in parts:
                spot = parts['VenueCameraSpot']
                tag = spot['Tag']
                cls.spots[tag] = (spot['Shot'], transform['Position'])
                cls.lenses[tag] = spot['FieldOfView']
                if tag.startswith('story/'):
                    _, flag, hold, *_ = tag.split('/')
                    if hold[0].isdigit():
                        cls.holds[flag] = float(hold)
            model = parts.get('Model', {}).get('ModelPath', '')
            if model.endswith('.mtree'):
                cls.forests[entity['Parent']].append((model, transform))

    def test_moving_cameras_clear_the_treeline_and_spans(self):
        close = set()
        for tag, (kind, (x, y, _)) in self.spots.items():
            if tag.startswith(('story/wreck/', 'story/bodies/')):
                continue
            if tag.startswith(('story/heli_chase/', 'story/heli_again/')):
                self.assertGreaterEqual(y, 30, tag)
                continue
            self.assertLessEqual(abs(x), 9.5, tag)
            self.assertLessEqual(y, 8.5, tag)
            if kind == 'Close':
                close.add(tag.split('/')[1].split('_')[0])
        self.assertEqual(close, {'drums', 'vocals', 'bass', 'guitar'})
        self.assertTrue(any(k == 'Wide' and t.startswith('own/') for t, (k, _) in self.spots.items()))

    def test_helicopter_zooms_from_altitude_and_freight_pass_holds_on_driver(self):
        for flag in ['heli_chase', 'heli_again']:
            start, = [t for t in self.spots if t.startswith(f'story/{flag}/') and 'heli' in t.split('/')]
            end = f'story/{flag}/end'
            self.assertGreater(self.lenses[start], self.lenses[end])
        self.assertLessEqual(self.lenses['story/heli_chase/end'], 9)
        # The fourth waypoint ends the original six-second pan. The last
        # interval holds by the window instead of slowing the approach.
        self.assertAlmostEqual(self.holds['freight_pass'] * 4 / 5, 6)
        eye = self.spots['story/freight_pass/w4'][1]
        self.assertLess(math.dist(eye, self.spots['story/freight_pass/end'][1]), 0.3)

    def test_jump_camera_tracks_the_road_below_the_wheels(self):
        # The camera is relative to the rig. The road falls away and returns.
        path = ASSETS / 'Venues/StoryHighway/Motion/Jump.sequence'
        keys = json.loads(path.read_text(encoding='utf-8'))['Tracks'][0]['Keys']
        road = {k['Frame']: k['Value'][1] for k in keys}
        knots = {int(tag.split('/w')[1]): pos for tag, (_, pos) in self.spots.items()
                 if tag.startswith('story/big_air/w')}
        self.assertTrue(knots)
        self.assertLess(min(p[1] for p in knots.values()), 0)
        for i, (_, y, _) in knots.items():
            frame = round(i * self.holds['big_air'] * 30 / (len(knots) + 1))
            nearest = min(road, key=lambda f: abs(f - frame))
            self.assertGreater(y - road[nearest], 1, frame)

    def test_story_holds_cover_the_solo_to_the_last_hit(self):
        shots = ['heli_again', 'solo_lead', 'solo_call', 'roof_solo', 'solo_kit', 'solo_answer',
                 'solo_band', 'solo_bend', 'solo_fill', 'solo_response', 'solo_wide', 'solo_throw',
                 'last_driver', 'pedal_jammed', 'hood_surf', 'hood_wind', 'closing_chase', 'trailer_slews']
        for chart in (True, False):
            for a, b in zip(shots, shots[1:]):
                duration = cue_time(self.cues[b], chart) - cue_time(self.cues[a], chart)
                self.assertGreaterEqual(duration, 0.65 if a.startswith('solo_') else 2, a)
                self.assertLessEqual(duration, self.holds[a] + 0.001, a)
            for insert, underlying in [('solo_echo', 'heli_again'), ('solo_flash', 'roof_solo')]:
                offset = cue_time(self.cues[insert], chart) - cue_time(self.cues[underlying], chart)
                self.assertGreater(offset, 0)
                self.assertLess(offset + self.holds[insert], self.holds[underlying])
        self.assertGreaterEqual(self.holds['trailer_slews'], 5.5)
        self.assertGreaterEqual(self.holds['ramp_ahead'], 6)
        self.assertGreaterEqual(self.holds['big_air'], 4)

    def test_solo_exchanges_stop_before_the_unbroken_windscreen_reveal(self):
        for chart in (True, False):
            for call in [('solo_kit', 'solo_answer', 'solo_band', 'solo_bend'),
                         ('solo_fill', 'solo_response', 'solo_wide', 'solo_throw')]:
                for a, b in zip(call, call[1:]):
                    self.assertAlmostEqual(cue_time(self.cues[b], chart) - cue_time(self.cues[a], chart),
                                           0.67, delta=0.002)
            sequence = sorted((cue_time(cue, chart), flag) for flag, cue in self.cues.items()
                              if flag in self.holds and cue.startswith(('section:gtr_solo', 'section:ending')))
            self.assertEqual([flag for _, flag in sequence[-3:]], ['last_driver', 'pedal_jammed', 'hood_surf'])
        self.assertGreaterEqual(self.holds['pedal_jammed'], 10.9)
        self.assertLess(self.spots['story/pedal_jammed/w1'][1][1], 2.2)
        self.assertGreater(self.spots['story/pedal_jammed/end'][1][1], 2.5)

    def test_forest_repeats_without_species_or_scale_popping(self):
        moving = max(self.forests.values(), key=len)
        tiles = defaultdict(Counter)
        for model, t in moving:
            x, y, z = t['Position']
            self.assertGreaterEqual(abs(x), 18.5)
            tile = math.floor(z / 96)
            signature = (model, x, y, round(z - tile * 96, 3), tuple(t['Scale']), tuple(t['Rotation']))
            tiles[tile][signature] += 1
        self.assertEqual(len(tiles), 5)
        for tile in tiles.values():
            self.assertEqual(tile, tiles[0])


if __name__ == '__main__':
    unittest.main()
