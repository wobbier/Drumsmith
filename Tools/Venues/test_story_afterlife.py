"""Check the campaign's Free Bird descent without regenerating the meshes or owning the DLC."""
import json
import math
from pathlib import Path
import re
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import story_afterlife_circles as circles  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / 'Mods/Campaign/Assets'
VENUE = ASSETS / 'Venues/StoryHell'


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def descent(path, key):
    story = next(s for s in read(path)['Sets'] if s['Id'] == 'highway-afterlife')
    song = next(s for s in story['Songs'] if s['Title'] == 'Free Bird')
    moments = song['Moments']
    start = next(i for i, m in enumerate(moments) if 'fell' in m[key])
    end = next(i for i, m in enumerate(moments) if 'landed' in m[key])
    return moments[start:end + 1]


def seconds(cue, duration=None):
    section, fallback = cue.split('|')
    key, delta = re.fullmatch(r'section:([a-z_]+)(.*)', section).groups()
    if duration is None:
        return circles.SECTIONS[key] + float(delta or 0)
    share, delta = re.fullmatch(r'at:([\d.]+)(.*)', fallback).groups()
    return duration * float(share) + float(delta or 0)


def clip(name):
    return read(VENUE / 'Motion' / (name + '.sequence'))


def height_keys(name):
    data = clip(name)
    track = next(t for t in data['Tracks'] if t['Property'] == 'Position')
    return [(key['Frame'] / data['FrameRate'], key['Value'][1]) for key in track['Keys']]


class DescentTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.moments = descent(ASSETS / 'Progression/Story.json', 'Flags')
        cls.eyes, cls.holds, cls.clocks, cls.glows = {}, {}, {}, []
        for e in read(VENUE / 'StoryHell.lvl')['Entities']:
            parts = {c['Type']: c for c in e['Components']}
            if e['Name'].endswith(', the depth'):
                cls.glows.append(parts['Transform']['Position'][1])
            if 'Sequence' in parts and 'VenueStory' in parts:
                seq = parts['Sequence']
                cls.clocks[Path(seq['Clip']).stem] = (parts['VenueStory'], seq['Loop'])
            tag = parts.get('VenueCameraSpot', {}).get('Tag', '').split('/')
            if tag[0] == 'story' and tag[1].startswith(('fell', 'circle_', 'in_circle_', 'out_of_ice', 'landed')):
                _, name, part, *options = tag
                if part[0].isdigit():
                    cls.holds[name] = float(part)
                    part = 'start'
                cls.eyes[name, part] = (parts['Transform'], parts['VenueCameraSpot']['FieldOfView'])

    def test_design_matches_campaign(self):
        design = descent(ROOT / 'Design/Story-Mode-Setlists.json', 'StateAfter')
        self.assertEqual([(m['On'], m['StateAfter']) for m in design],
                         [(m['Cue'], m['Flags']) for m in self.moments])
        self.assertEqual([(m['On'], m['StateAfter']) for m in circles.moments()],
                         [(m['Cue'], m['Flags']) for m in self.moments[1:-1]])
        self.assertEqual({m['Shot'][6:] for m in design if 'Shot' in m}, set(self.holds))
        self.assertEqual([m['Caption'] for m in self.moments if m.get('Caption')],
                         [row[1] for row in circles.CIRCLES])
        self.assertEqual([r['y'] for r in circles.VIEWS[8]], [114, 66])

    def test_crossings_and_landing_on_chart_and_stand_in(self):
        stand_in = read(ASSETS / 'DLC/Story/Lynyrd Skynyrd - Free Bird/TrackData.txt')
        for duration in (None, stand_in['Duration']):
            with self.subTest(duration=duration):
                timed = [(seconds(m['Cue'], duration), m) for m in self.moments]
                self.assertEqual([t for t, _ in timed], sorted(t for t, _ in timed))
                at = {flag: t for t, m in timed for flag in m['Flags']}
                self.assertAlmostEqual(at['circle_1'] - at['fell'], circles.IMPACT_LEAD)
                self.assertAlmostEqual(at['landed'] - at['band_playing'], 2.5)
                self.assertGreater(at['out_of_ice'] - at['in_circle_9_b'], 1.5)
                self.assertLessEqual(at['landed'] - at['out_of_ice'], self.holds['out_of_ice'])
                self.assertEqual(sum(f.startswith('in_circle_') for f in at), 19)
                for k in range(1, 10):
                    name = circles.flag(k)
                    i = next(i for i, (_, m) in enumerate(timed) if name in m['Flags'])
                    (t, start), (caption_at, caption), (resume, speed) = timed[i:i+3]
                    self.assertIn('rush_0!', start['Flags'])
                    self.assertAlmostEqual(caption_at - t, circles.CAPTION_AT)
                    self.assertEqual(caption['CaptionSeconds'], 4)
                    self.assertAlmostEqual(resume - t, circles.TRAVEL)
                    self.assertEqual(speed['Flags'], ['rush_100!'])
                    crossing = name if k > 1 else 'fell'
                    self.assertGreaterEqual(at[crossing] + self.holds[crossing] + 1e-6, resume)
                    self.assertGreater(at['in_' + name], resume)
                    if duration is None:
                        self.assertAlmostEqual(t, circles.starts(k))

    def test_lifts_move_together_and_match_the_loops(self):
        before = circles.SPEED[0]
        for k in range(1, 10):
            name = f'Circle{k}'
            for suffix in ('', 'Arrives', 'Above'):
                story, loop = self.clocks[name + suffix]
                self.assertEqual((story['Flag'], story['Mode']), (circles.flag(k), 'Clock'))
                self.assertEqual((loop, story.get('Rush', False)), (not suffix, not suffix))
            (_, low), (period, high) = height_keys(name)
            self.assertEqual(low, -high)
            speed = (high - low) / period
            incoming, outgoing = height_keys(name + 'Arrives'), height_keys(name + 'Above')
            self.assertEqual(incoming[-1], (circles.TRAVEL, 0))
            self.assertEqual([t for t, _ in incoming], [t for t, _ in outgoing])
            for (_, y), (_, other) in zip(incoming, outgoing):
                self.assertAlmostEqual(other - y, -incoming[0][1], places=4)
            self.assertAlmostEqual(outgoing[1][1] / outgoing[1][0], before, places=4)
            self.assertAlmostEqual(-incoming[-2][1] / (circles.TRAVEL - incoming[-2][0]), speed, places=4)
            for suffix in ('', '_b'):
                ride = 'in_' + circles.flag(k) + suffix
                if ride == 'in_circle_2_b':  # the hurricane orbits instead
                    continue
                y0, y1 = (self.eyes[ride, p][0]['Position'][1] for p in ('start', 'end'))
                self.assertAlmostEqual(y1 - y0, self.holds[ride] * speed, delta=.002, msg=ride)
            before = speed

    def test_camera_clearance_and_kick_match(self):
        self.assertEqual(len(self.glows), 9)
        for (name, _), (tr, _) in self.eyes.items():
            x, y, z = tr['Position']
            self.assertLess(math.hypot(x - circles.AXIS[0], z - circles.AXIS[2]), circles.WALL, name)
            self.assertGreater(y, max(self.glows), name)
        self.assertEqual(self.eyes['out_of_ice', 'end'], self.eyes['landed', 'start'])

    def test_cerberus_starts_his_dive_at_the_sitting_mark(self):
        times = {flag: seconds(m['Cue']) for m in self.moments for flag in m['Flags']}
        leap = times['in_circle_3_c'] - times['circle_3']
        self.assertAlmostEqual(times['in_circle_3_b'] + self.holds['in_circle_3_b'], times['in_circle_3_c'])
        (_, start), (length, end) = height_keys('CerberusSits')
        self.assertAlmostEqual(start + (end - start) * leap / length, height_keys('CerberusRuns')[0][1], delta=.03)



class InfernoRigTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.entities = {e['GUID']: e for e in read(VENUE / 'StoryHell.lvl')['Entities']}
        cls.parts = {guid: {c['Type']: c for c in e['Components']} for guid, e in cls.entities.items()}
        cls.rigs = {}
        for guid, parts in cls.parts.items():
            seq = parts.get('Sequence')
            if seq and Path(seq['Clip']).stem.startswith('Inferno'):
                cls.rigs.setdefault(Path(seq['Clip']).stem, []).append(guid)

    def test_bats_clear_the_encore_camera_and_throne(self):
        from story_afterlife_mesh import rot

        # Free Bird and the credits share this push towards the throne. Check
        # a full orbit so the test doesn't depend on when the camera arrives.
        eyes = [parts['Transform']['Position'] for parts in self.parts.values()
                if parts.get('VenueCameraSpot', {}).get('Tag', '').startswith('story/encore_called/')]
        self.assertGreaterEqual(len(eyes), 2)
        front = max(eye[2] for eye in eyes)
        layers = [guid for guid, parts in self.parts.items()
                  if parts.get('Model', {}).get('ModelPath', '').endswith('/Bats.obj')]
        self.assertTrue(layers)
        for guid in layers:
            radius = self.parts[guid]['Transform']['Scale'][0]
            layer = self.entities[guid]['Parent']
            height = self.parts[layer]['Transform']['Position'][1]
            hub = self.entities[layer]
            while hub['Name'] != 'Bats':
                hub = self.entities[hub['Parent']]
            orbit = self.parts[hub['GUID']]['Transform']
            _, y, z = orbit['Position']
            # Include the outer tips and the lowest point of the wing beat.
            for angle in map(math.radians, range(360)):
                tip = (1.02 * radius * math.cos(angle), height - 0.02 * radius, 1.02 * radius * math.sin(angle))
                _, dy, dz = rot(tip, orbit['Rotation'])
                if z + dz <= front:
                    self.assertGreater(y + dy, 26, 'bat between the lens and the top of the seated head')

    def test_wings_are_attached_to_their_bats(self):
        def vertices(name):
            lines = (VENUE / 'Models/Set' / (name + '.obj')).read_text().splitlines()
            return [tuple(map(float, line.split()[1:])) for line in lines if line.startswith('v ')]

        bodies = vertices('Bats')
        roots = [v for v in vertices('BatWings') if v[1] == 0]
        self.assertTrue(roots)
        for root in roots:
            self.assertLess(min(math.dist(root, body) for body in bodies), 0.01)

    def test_actions_match_blender_and_every_binding_resolves(self):
        import story_afterlife_inferno as kit
        names = set(kit.kit()['rigs']) - {'Cerberus'}
        names.update(('CerberusWatch', 'CerberusChase'))
        self.assertEqual(set(self.rigs), {'Inferno' + n for n in names})
        for name, guids in self.rigs.items():
            take = name[len('InfernoCerberus'):] if name.startswith('InfernoCerberus') else None
            frames, tracks = kit.action_tracks('Cerberus' if take else name[len('Inferno'):], take)
            data = clip(name)
            self.assertEqual(frames, data['DurationFrames'])
            self.assertEqual(tracks, data['Tracks'])
            for guid in guids:
                seq = self.parts[guid]['Sequence']
                slots = {b['Slot']: b['Target'] for b in seq['Bindings']}
                self.assertEqual(set(slots), {t['Binding'] for t in tracks})
                for slot, target in slots.items():
                    self.assertEqual(self.entities[target]['Name'], slot)
                    while target != guid:
                        target = self.entities[target]['Parent']
                if name in ('InfernoHeave', 'InfernoLash', 'InfernoJab', 'InfernoCleave', 'InfernoBoneDance'):
                    self.assertTrue(self.parts[guid]['VenueBeat']['SyncSequence'])
                    self.assertTrue(seq['PlayOnStart'])
                    self.assertEqual(seq['Speed'], 0)

    def test_loops_close_and_rotations_follow_the_short_arc(self):
        for name in self.rigs:
            data = clip(name)
            for t in data['Tracks']:
                with self.subTest(name=name, slot=t['Binding']):
                    keys = t['Keys']
                    self.assertEqual(keys[0]['Frame'], 0)
                    self.assertLessEqual(keys[-1]['Frame'], data['DurationFrames'])
                    if 'Cerberus' not in name:
                        self.assertLess(math.dist(keys[0]['Value'], keys[-1]['Value']), .0001)
                    for a, b in zip(keys, keys[1:]):
                        self.assertLess(a['Frame'], b['Frame'])
                        if t['Property'] == 'Rotation':
                            self.assertAlmostEqual(math.hypot(*a['Value']), 1., places=5)
                            self.assertGreater(abs(sum(u*v for u, v in zip(a['Value'], b['Value']))), .7)

    def test_one_pose_and_scale_across_the_launch(self):
        watch, chase = ('InfernoCerberus' + name for name in ('Watch', 'Chase'))
        def pose(name, index):
            return {(t['Binding'], t['Property']): t['Keys'][index]['Value'] for t in clip(name)['Tracks']}
        self.assertEqual(pose(watch, -1), pose(chase, 0))
        self.assertEqual(clip(watch)['DurationFrames'], round(sum(circles.CERBERUS_WATCH) * 30))
        for name, cue in ((watch, 'in_circle_3_b'), (chase, 'in_circle_3_c')):
            rig, = self.rigs[name]
            self.assertEqual(self.parts[rig]['Transform']['Scale'], [circles.CERBERUS_SIZE] * 3)
            self.assertEqual(self.parts[rig]['VenueStory']['Flag'], cue)
            self.assertFalse(self.parts[rig]['Sequence']['Loop'])
            self.assertGreaterEqual(len(self.parts[rig]['Sequence']['Bindings']), 27)

    def test_contact_response_has_separate_translation_and_roll(self):
        for guid in self.rigs['InfernoHeave']:
            parts = self.parts[guid]
            good = parts['VenueMood']['Show'] == 'Good'
            bound = {b['Slot']: b['Target'] for b in parts['Sequence']['Bindings']}
            shift, roll = [self.parts[self.entities[bound[k]]['Parent']]['VenueBeat'] for k in ('Advance', 'Axle')]
            self.assertEqual(shift['Trigger'], 'Accent' if good else 'Miss')
            self.assertEqual(shift['Trigger'], roll['Trigger'])
            self.assertAlmostEqual(shift['Offset'][2], .97 * math.radians(roll['Turn'][0]), places=5)


if __name__ == '__main__':
    unittest.main()
