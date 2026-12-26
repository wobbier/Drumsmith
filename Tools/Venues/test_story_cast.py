"""Check the animated cast, material paths and live camera cues in the shipped rooms."""
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
MOD = ROOT / 'Mods/Campaign'
VENUES = MOD / 'Assets/Venues'


def load(path):
    return json.loads(path.read_text(encoding='utf-8'))


def room(name):
    level = load(VENUES / name / (name + '.lvl'))
    return {e['GUID']: e for e in level['Entities']}


def component(entity, kind):
    return next((c for c in entity['Components'] if c['Type'] == kind), None)


class CampaignCast(unittest.TestCase):
    def test_shared_textures_resolve_from_the_campaign(self):
        for material in VENUES.glob('Story*/**/*.mtl'):
            for line in material.read_text(encoding='utf-8').splitlines():
                fields = line.split(maxsplit=1)
                if fields and fields[0] == 'map_Kd':
                    texture = fields[1].strip()
                    # A relative reference stays in the campaign. Assets/ can
                    # access the base game through the virtual filesystem.
                    roots = (MOD, ROOT) if texture.startswith('Assets/') else (material.parent,)
                    self.assertTrue(any((base / texture).is_file() for base in roots),
                                    f'{material.relative_to(MOD)} cannot load {texture}')

    def test_story_bodies_and_clothes_exist(self):
        for level in VENUES.glob('Story*/Story*.lvl'):
            for entity in load(level)['Entities']:
                actor = component(entity, 'VenueFigure')
                if actor:
                    for prop in ('Character', 'Atlas'):
                        if actor.get(prop):
                            path = actor[prop]
                            self.assertTrue((ROOT / path).is_file() or (MOD / path).is_file(),
                                            f"{level.stem}/{entity['Name']} cannot load {path}")

    def test_external_clips_have_metadata_and_local_targets(self):
        for level in VENUES.glob('Story*/Story*.lvl'):
            entities = load(level)['Entities']
            guids = {e['GUID'] for e in entities}
            for entity in entities:
                motion = component(entity, 'Sequence')
                if not motion or not motion.get('Clip'):
                    continue
                path = MOD / motion['Clip']
                if not path.exists():
                    path = ROOT / motion['Clip']
                self.assertTrue(path.is_file(), path)
                self.assertTrue(path.with_suffix('.sequence.meta').is_file(), path)
                for binding in motion.get('Bindings', []):
                    self.assertIn(binding['Target'], guids, f"{level.stem}/{entity['Name']}")

    def test_performer_motion_drives_a_skeleton(self):
        for name in ('StoryCoffeeShop', 'StoryDiveBar', 'StorySubway', 'StoryRollerRink'):
            entities = room(name)
            animated = set()
            for entity in entities.values():
                motion = component(entity, 'Sequence')
                if not motion:
                    continue
                bindings = {b['Slot']: b['Target'] for b in motion.get('Bindings', [])}
                path = MOD / motion['Clip']
                for track in load(path if path.exists() else ROOT / motion['Clip'])['Tracks']:
                    if track['Component'] != 'VenueFigure':
                        continue
                    target = bindings[track['Binding']]
                    self.assertIsNotNone(component(entities[target], 'VenueFigure'), motion['Clip'])
                    animated.add(target)
            self.assertTrue(animated, name)

    def test_rink_camera_rides_the_learner_until_the_circle_opens(self):
        entities = room('StoryRollerRink')
        booking = 's06-roller-rink'
        story = load(MOD / 'Assets/Progression/Story.json')
        songs = next(s['Songs'] for s in story['Sets'] if s['Id'] == booking)
        finale = load(MOD / 'Assets/Progression/StoryFinale.json')
        stop = next(s for s in finale['Stops'] if s.get('Set') == booking)
        flags = {f for song in songs[:stop['Through']] for f in song['Flags']}
        self.assertIn('three_abreast', flags)
        self.assertNotIn('circle_open', flags)
        self.assertEqual(stop['Shots'][-1]['Land'], 'circle_open')
        tag = stop['Shots'][0]['Tag']
        self.assertTrue(tag.startswith('finale/ride/'))
        cameras = [e for e in entities.values() if (component(e, 'VenueCameraSpot') or {}).get('Tag') == tag]
        self.assertEqual(len(cameras), 1)
        pivot = entities[cameras[0]['Parent']]
        sequence = component(entities[pivot['Parent']], 'Sequence')
        bindings = {b['Slot']: b['Target'] for b in sequence['Bindings']}
        self.assertEqual(bindings['Lap'], pivot['GUID'])
        self.assertIsNotNone(component(entities[bindings['Body']], 'VenueFigure'))
        self.assertTrue(any((component(e, 'VenueCameraSpot') or {}).get('Shot') == 'Wide'
                            for e in entities.values()), 'Reduced motion needs a wide spot')

    def test_impact_flash_leaves_before_the_band_plays_in_hell(self):
        entities = room('StoryHell')
        flash = next(e for e in entities.values()
                     if (component(e, 'Sequence') or {}).get('Clip', '').endswith('/ImpactFlash.sequence'))
        gate = component(flash, 'VenueStory')
        while not gate or gate.get('Mode', 'Show') != 'Show':
            flash = entities[flash['Parent']]
            gate = component(flash, 'VenueStory')
        self.assertEqual(gate['Flag'], 'fell')
        self.assertEqual(gate['Unless'], 'landed')
        self.assertTrue(gate['Cull'])
