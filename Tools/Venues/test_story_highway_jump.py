"""Check Kickstart's shipped stunt clips against the road and song without requiring DLC."""
import json
import math
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / 'Mods/Campaign/Assets'
VENUE = ASSETS / 'Venues/StoryHighway'
# Harmonix section times, in seconds. The stand-in has no sections.
SECTIONS = {'postchorus_1': 87.155, 'postchorus_2': 148.773, 'chorus_3': 199.522}
STUNTS = {'cruiser_flips', 'roadblock', 'ramp_ahead', 'big_air', 'jump_clear'}


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def cues(path, flag_key, cue_key):
    story = next(s for s in read(path)['ProposedSets'] if s['Id'] == 'highway-afterlife')
    song = next(s for s in story['Songs'] if s['Title'] == 'Kickstart My Heart')
    return {flag: m[cue_key] for m in song['Moments'] for flag in m[flag_key] if flag in STUNTS}


def track(name, prop='Position'):
    clip = read(VENUE / 'Motion' / (name + '.sequence'))
    keys = next(t['Keys'] for t in clip['Tracks'] if t['Property'] == prop)
    return {k['Frame']: k['Value'] for k in keys}


class JumpTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.cues = cues(ASSETS / 'Progression/Story.json', 'Flags', 'Cue')
        cls.chart, cls.stub = {}, {}
        for flag, cue in cls.cues.items():
            section, fallback = cue.split('|')
            key, delta = re.fullmatch(r'section:([a-z_0-9]+)(.*)', section).groups()
            cls.chart[flag] = SECTIONS[key] + float(delta or 0)
            share, delta = re.fullmatch(r'at:([0-9.]+)(.*)', fallback).groups()
            cls.stub[flag] = 282 * float(share) + float(delta or 0)
        cls.clocks = {}
        for e in read(VENUE / 'StoryHighway.lvl')['Entities']:
            parts = {c['Type']: c for c in e['Components']}
            if e['Name'] == 'Road works' and 'VenueStory' in parts:
                cls.works = parts['Transform']['Position'][2]
            if 'Sequence' in parts and 'VenueStory' in parts:
                seq, marker = parts['Sequence'], parts['VenueStory']
                cls.clocks[Path(seq['Clip']).stem] = (marker['Flag'], marker['Mode'], seq['Loop'])
        run = track('RoadWorksRun')
        cls.step = -run[max(run)][2] / max(run)
        cls.ramp = cls.works - (cls.chart['big_air'] - cls.chart['ramp_ahead']) * 30 * cls.step

    def test_stunt_cues(self):
        self.assertEqual(self.cues, cues(ROOT / 'Design/Story-Mode-Setlists.json', 'StateAfter', 'On'))
        for at in (self.chart, self.stub):
            self.assertLess(at['cruiser_flips'], at['roadblock'])
            self.assertLess(at['roadblock'], at['ramp_ahead'])
            self.assertAlmostEqual(at['big_air'] - at['ramp_ahead'], 6)
            self.assertAlmostEqual(at['jump_clear'] - at['big_air'], 4)
        self.assertAlmostEqual(self.chart['cruiser_flips'], SECTIONS['postchorus_1'])
        impact = next(f for f, v in track('RoadblockFlash').items() if v[1] == 0)
        self.assertAlmostEqual(self.chart['roadblock'] + impact / 30, SECTIONS['postchorus_2'], delta=.001)
        self.assertAlmostEqual(self.chart['big_air'], 196.842, delta=.001)

    def test_clips_follow_the_same_clock_on_seek(self):
        self.assertEqual(self.clocks['CruiserFlips'], ('cruiser_flips', 'Clock', False))
        self.assertEqual(self.clocks['FreightPass'], ('freight_pass', 'Clock', False))
        self.assertEqual(self.clocks['Slew'], ('trailer_slews', 'Clock', False))
        for clip in ['RoadblockRun', 'RoadblockHit', 'RoadblockFlash',
                     *(k for k in self.clocks if k.startswith('Flung_'))]:
            self.assertEqual(self.clocks[clip], ('roadblock', 'Clock', False), clip)
        self.assertEqual(self.clocks['RoadWorksRun'], ('ramp_ahead', 'Clock', False))
        for clip in ['Jump', 'JumpLanding', 'TractorLoaded', 'TrailerLoaded', 'CruiserHop',
                     *(f'AxleTravel{i}' for i in range(5))]:
            self.assertEqual(self.clocks[clip], ('big_air', 'Clock', False), clip)

    def test_axles_follow_the_ramp_and_land_on_the_crash(self):
        self.assertAlmostEqual(self.step, 1.6)
        road = track('Jump')
        touchdown = []
        for i, z in enumerate((14.22, 9.41, 8.12, 3.37, 2.08)):
            height = {f: v[1] - road[f][1] for f, v in track(f'AxleTravel{i}').items()}
            entry = (self.ramp - z) / self.step
            self.assertEqual(height[math.floor(entry)], 0)
            for f in range(math.ceil(entry), math.ceil(entry + 12 / self.step)):
                self.assertAlmostEqual(height[f], (z - self.ramp + f * self.step) * 1.7 / 12, delta=.001)
            touchdown.append(min(f for f in height if f > entry + 10 and height[f] == 0))
        self.assertEqual(touchdown, sorted(touchdown))
        self.assertGreater(touchdown[-1], touchdown[0])
        self.assertGreater(-min(v[1] for v in road.values()), 3.5)
        spark = next(f for f, v in track('JumpLanding').items() if v[1] == 0)
        for f in (touchdown[0], spark):
            self.assertAlmostEqual(self.chart['big_air'] + f / 30, SECTIONS['chorus_3'], delta=1 / 30)

    def test_cruiser_waits_for_the_same_ramp(self):
        car = read(Path(__file__).with_name('story_vehicles.json'))['PatrolCruiser']
        hop, pitch = track('CruiserHop'), track('CruiserHop', 'Rotation')
        for wheel in ('WheelFront', 'WheelRear'):
            z = car[wheel][2]
            entry = (self.ramp + 13 - z) / self.step
            for f in range(math.ceil(entry), math.ceil(entry + 12 / self.step)):
                angle = 2 * math.asin(pitch[f][0])
                self.assertAlmostEqual(hop[f][1] - math.tan(angle) * z, (f - entry) * self.step * 1.7 / 12, delta=.001)
        landing = (SECTIONS['chorus_3'] - self.chart['big_air']) * 30
        self.assertGreater(hop[min(hop, key=lambda f: abs(f - landing))][1], 3)
        self.assertEqual(hop[max(hop)][1], 0)
        self.assertLess(max(hop) / 30, self.chart['jump_clear'] - self.chart['big_air'])


if __name__ == '__main__':
    unittest.main()
