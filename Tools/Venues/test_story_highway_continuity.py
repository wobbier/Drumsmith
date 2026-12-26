"""Check the shipped road loops and the transition from Kickstart to Free Bird."""
from copy import deepcopy
import json
import math
from pathlib import Path
import unittest

import make_story_afterlife as build


ASSETS = Path(__file__).resolve().parents[2] / 'Mods/Campaign/Assets'


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def scene(name):
    return read(ASSETS / 'Venues' / name / (name + '.lvl'))['Entities']


def component(entity, kind='Transform'):
    return next(c for c in entity['Components'] if c['Type'] == kind)


def named(entities, name):
    entity, = [e for e in entities if e['Name'] == name]
    return entity


class HighwayContinuity(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.highway = scene('StoryHighway')
        cls.hell = scene('StoryHell')
        cls.children = {}
        for entity in cls.highway:
            cls.children.setdefault(entity.get('Parent'), []).append(entity)

    def descendants(self, root):
        for child in self.children.get(root['GUID'], []):
            yield child
            yield from self.descendants(child)

    def test_moving_road_banks_as_one_surface(self):
        nodes = {e['GUID']: e for e in self.highway}
        self.assertFalse({'Town light', 'Road bed'} & {e['Name'] for e in self.highway})
        for e in self.highway:
            if e['Name'] not in ('Asphalt', 'Shoulder', 'Field', 'Lines', 'Guardrail'):
                continue
            ancestors = set()
            while 'Parent' in e:
                e = nodes[e['Parent']]
                ancestors.add(e['Name'])
            if 'Road stopped' not in ancestors:
                self.assertIn('Swerve', ancestors)

    def test_lamp_loop_extends_into_fog_at_both_ends(self):
        info = component(named(self.highway, 'VenueInfo'), 'VenueInfo')
        self.assertGreaterEqual(info['FogStartDistance'], 40)
        self.assertEqual(info['FogMaxOpacity'], 1)
        poles = component(named(self.highway, 'Poles'), 'Sequence')
        body = poles['Bindings'][0]['Target']
        zs = [component(e)['Position'][2] for e in self.highway
              if e.get('Parent') == body and e['Name'] == 'Street lights']
        step = read(ASSETS.parent / poles['Clip'])['Tracks'][0]['Keys'][-1]['Value'][2]
        self.assertEqual(min(zs), -(max(zs) + step))
        # Use the weakest show haze at lens height. Even from the cab, the
        # farthest lamp has lost over 90% of its brightness before the wrap.
        density = 0.016 * 0.45 * info['Haze'] * math.exp(-0.02 * 10)
        visible = math.exp(-density * (-min(zs) - 16 - info['FogStartDistance']))
        self.assertLess(visible, 0.1)

    def test_wind_follows_the_scrolling_road_and_shaft(self):
        story = next(s for s in read(ASSETS / 'Progression/Story.json')['Sets']
                     if s['Id'] == 'highway-afterlife')
        for entities, venue, clip, song, start, stop in (
                (self.highway, 'StoryHighway', 'RoadDashes', 'Kickstart My Heart', '', 'wreck'),
                (self.hell, 'StoryHell', 'DeepShaft', 'Free Bird', 'apex', 'landed')):
            info = component(named(entities, 'VenueInfo'), 'VenueInfo')
            motion = read(ASSETS / 'Venues' / venue / 'Motion' / (clip + '.sequence'))
            end = motion['Tracks'][0]['Keys'][-1]
            for axis in range(3):
                velocity = end['Value'][axis] * motion['FrameRate'] / end['Frame']
                self.assertAlmostEqual(info['WindDirection'][axis] * info['WindSpeed'], velocity, delta=0.5)
            self.assertTrue(0 < info['WindGust'] < 1)
            self.assertEqual((info['WindFrom'], info['WindUntil']), (start, stop))
            track = next(s for s in story['Songs'] if s['Title'] == song)
            flags = set(track['Flags']).union(*(m['Flags'] for m in track['Moments']))
            self.assertTrue({start, stop} - {''} <= flags)

    def test_only_the_cab_shelters_the_band(self):
        spots = {c['Member']: c.get('WindExposure', 1.0) for e in self.highway for c in e['Components']
                 if c['Type'] == 'VenueSpot'}
        self.assertEqual(spots, {'Drummer': 1, 'Guitar': 1, 'Vocals': 0.1, 'Bass': 0.4})
        singer, = [c for e in self.highway if e['Name'] == 'Singer on the bonnet'
                   for c in e['Components'] if c['Type'] == 'VenueFigure']
        self.assertEqual(singer['As'], 'Vocals')

    def test_the_credits_lens_rides_in_the_singers_left_hand(self):
        phone = named(self.highway, 'Singer phone')
        singer = next(e for e in self.highway if e['GUID'] == phone['Parent'])
        self.assertEqual(singer['Name'], 'Singer on the bonnet')
        figure = component(singer, 'VenueFigure')
        self.assertEqual(figure['As'], 'Vocals')
        self.assertTrue(figure['LeftArm']['Reach'])
        case = component(phone)
        edge = build.add3(case['Position'], build.A.rot((0.092, -0.052, -0.012), case['Rotation']))
        self.assertLess(math.dist(edge, figure['LeftArm']['Hand']), 0.001)
        lens = named(self.children[phone['GUID']], 'Front lens')
        self.assertEqual(component(lens, 'VenueCameraSpot')['Tag'], 'finale/hood-phone')
        gate, = [e for e in self.highway if e['Name'] == singer['Name'] and e != singer]
        self.assertEqual(component(gate, 'VenueStory')['Flag'], 'pedal_jammed')
        self.assertIn(singer, self.descendants(gate))
        self.assertIn('Hand mic', [e['Name'] for e in self.descendants(gate)])

    def test_finale_keeps_one_officer_in_the_lead_cruiser(self):
        edit = read(ASSETS / 'Progression/StoryFinale.json')
        chase = next(s for s in edit['Stops'] if s.get('Set') == 'highway-afterlife' and s.get('Song') == 1)
        flags = set(chase.get('Flags', [])) - {s.get('Land') for s in chase['Shots']}
        parents = {e['GUID']: e for e in self.highway}
        officers = [e for e in self.descendants(named(self.highway, 'The cop'))
                    if any(c['Type'] == 'VenueFigure' for c in e['Components'])]

        def visible(actor):
            while actor:
                for gate in actor['Components']:
                    if gate['Type'] == 'VenueStory' and gate.get('Mode', 'Show') == 'Show':
                        active = gate['Flag'] in flags and gate.get('Unless') not in flags
                        if active != gate['WhenSet']:
                            return False
                actor = parents.get(actor.get('Parent'))
            return True

        for shot in chase['Shots']:
            if 'Land' in shot:
                flags.add(shot['Land'])
            takes = [component(cop, 'VenueStory')['Flag'] for cop in officers if visible(cop)]
            self.assertEqual(len(takes), 1, (shot, takes))
            if shot.get('Land') == 'cop_nods':
                self.assertEqual(takes, ['cop_nods'])

    def test_vehicle_visibility_follows_the_road_cues(self):
        for name, flag, when_set, unless, model in (
                ('Outside the work zone', 'ramp_ahead', False, 'jump_clear', 'Caprice'),
                ('Freight pass', 'freight_pass', True, None, 'FreightCabover'),
                ('Band rig (until wreck)', 'wreck', False, None, 'BandTrailer'),
                ('Cruiser chasing (until wreck)', 'wreck', False, None, 'PatrolCruiser'),
                ('Helicopter (until wreck)', 'wreck', False, None, 'JetRanger')):
            with self.subTest(group=name):
                root = named(self.highway, name)
                marker = component(root, 'VenueStory')
                self.assertEqual((marker['Flag'], marker['WhenSet'], marker.get('Unless')), (flag, when_set, unless))
                self.assertEqual(marker.get('Mode', 'Show'), 'Show')
                self.assertFalse(marker.get('Cull'))
                self.assertTrue(any(c.get('Compact') and Path(c['ModelPath']).stem == model
                                    for e in self.descendants(root) for c in e['Components'] if c['Type'] == 'Model'))

    def test_hidden_police_models_keep_their_animation_and_light_parents_live(self):
        reference = build.Scene('Police visibility')

        for name, after, before, fade, cars, loop in (
                ('Pursuit, pulled up', 'wreck', None, 0.2, 5, 'LightbarSpin'),
                ('Close cruiser', None, 'cruiser_flips', 0.01, 1, 'WeaveClose'),
                ('Flipped cruiser', 'cruiser_flips', None, 0.01, 1, 'FireLight'),
                ('Roadblock', 'roadblock', None, 0.01, 2, 'LightbarSpin')):
            with self.subTest(group=name):
                gate = build.P.between(reference, None, name, after, before, fade).parent
                root = named(self.highway, gate.name)
                marker = component(root, 'VenueStory')
                self.assertEqual(marker, component(gate.to_json(), 'VenueStory'))
                self.assertFalse(marker.get('Cull'))
                parts = [c for e in self.descendants(root) for c in e['Components']]
                vehicles = [c for c in parts if c['Type'] == 'Model' and
                            Path(c['ModelPath']).stem in ('PatrolCruiser', 'TrailDuster', 'Ranger')]
                self.assertEqual(len(vehicles), cars)
                self.assertTrue(all(c['Compact'] for c in vehicles))
                self.assertTrue(any(c['Type'] == 'Light' for c in parts))
                self.assertTrue(any(c['Type'] == 'Sequence' and c['PlayOnStart'] and c['Loop']
                                    and Path(c['Clip']).stem == loop for c in parts))
                self.assertFalse(any(c.get('Cull') for c in parts if c['Type'] == 'VenueStory'))

    def test_wreck_instances_include_every_part_and_rebind_the_flames(self):
        prefab = read(ASSETS.parent / build.MILE_66)
        self.assertTrue(prefab['AssetGUID'])
        source = prefab['Entities']
        names = {e['Name'] for e in source}
        self.assertTrue({'Overturned rig', 'Dropped Kick', 'Dropped Bass', 'Dropped Guitar',
                         'Guardrail, torn', 'BillboardFace', 'MileMarkerFace'} <= names)
        for entities in (self.highway, self.hell):
            parts = [e for e in entities if e.get('Prefab', {}).get('Asset') == build.MILE_66]
            self.assertEqual(len(parts), len(source))
            ids = {e['Prefab']['Source']: e['GUID'] for e in parts}
            self.assertEqual(len(set(ids.values())), len(source))
            self.assertEqual(component(parts[0]), component(named(entities, 'Crash site')))
            for original, placed in zip(source, parts):
                self.assertEqual(placed['GUID'], ids[original['GUID']])
                if 'Parent' not in original:
                    continue
                self.assertEqual(placed['Parent'], ids[original['Parent']])
                expected = deepcopy(original['Components'])
                for comp in expected:
                    if comp['Type'] == 'Sequence':
                        for b in comp['Bindings']:
                            b['Target'] = ids[b['Target']]
                self.assertEqual(placed['Components'], expected, placed['Name'])

    def test_hand_match_reaches_free_bird_before_the_outro_ends(self):
        song = next(s for s in read(ASSETS / 'Progression/Story.json')['Sets']
                    if s['Id'] == 'highway-afterlife')['Songs'][0]
        cue = next(m['Cue'] for m in song['Moments'] if 'bodies' in m['Flags'])
        remaining = song['OutroSeconds'] - float(cue.removeprefix('last_note+'))
        tag = component(named(self.highway, 'Story bodies'), 'VenueCameraSpot')['Tag']
        self.assertIn('/calm/', tag)
        hold = float(tag.split('/')[2])
        self.assertGreaterEqual(hold, remaining)
        self.assertLessEqual(hold, remaining + 0.1)
        self.assertEqual(named(self.highway, 'Drumstick')['Components'], named(self.hell, 'Drumstick')['Components'])
        last = named(self.highway, 'Story bodies end')
        first = named(self.hell, 'Story ghost_hand')
        self.assertIn('/calm/', component(first, 'VenueCameraSpot')['Tag'])
        start = component(named(self.highway, 'Mile 66'))['Position']
        eye = build.slewed(build.add3(start, component(first)['Position']))
        self.assertLess(math.dist(component(last)['Position'], eye), 0.001)
        pitch, yaw, roll = component(first)['Rotation']
        self.assertLess(math.dist(component(last)['Rotation'], (pitch, yaw + build.SLEW_YAW, roll)), 0.001)
        for key in ('FieldOfView', 'Tag'):
            a, b = (component(e, 'VenueCameraSpot')[key] for e in (last, first))
            if key == 'Tag':
                a, b = a.split('/')[-1], b.split('/')[-1]
            self.assertEqual(a, b)
