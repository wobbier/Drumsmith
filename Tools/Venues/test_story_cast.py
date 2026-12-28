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

    def test_cafe_chair_is_in_place_before_the_guest_arrives(self):
        entities = room('StoryCoffeeShop')
        by_name = {e['Name']: e for e in entities.values()}
        chair = by_name['Spare chair']
        guest = by_name['The new regular']
        chair_group = entities[chair['Parent']]
        guest_group = entities[guest['Parent']]
        for a, b in ((chair_group, guest_group), (chair, guest)):
            self.assertEqual(component(a, 'Transform')['Position'], component(b, 'Transform')['Position'])
        self.assertEqual(chair_group['Parent'], guest_group['Parent'])
        move = component(chair_group, 'VenueStory')['Flag']
        fill = component(guest_group, 'VenueStory')['Flag']
        booking = 's03-coffee-shop'
        story = load(MOD / 'Assets/Progression/Story.json')
        songs = next(s['Songs'] for s in story['Sets'] if s['Id'] == booking)
        for song in songs:
            if fill in song['Flags']:
                self.assertIn(move, song['Flags'])
        finale = load(MOD / 'Assets/Progression/StoryFinale.json')
        stop = next(s for s in finale['Stops'] if s.get('Set') == booking)
        flags = set(stop.get('Flags', []))
        for song in songs[:stop['Through']]:
            flags.update(song['Flags'])
        for shot in stop['Shots']:
            if shot.get('Land') == fill:
                self.assertIn(move, flags)
                break
            flags.add(shot.get('Land'))
        else:
            self.fail('Missing spare chair cue')

    def test_cafe_seats_and_held_cups(self):
        entities = room('StoryCoffeeShop')
        cups = 0
        for entity in entities.values():
            actor = component(entity, 'VenueFigure')
            if not actor:
                continue
            anchor = entities[entity['Parent']]
            label = anchor['Name']
            height = .80 if label.startswith('Window') else .65 if label.startswith('Banquette') else .53
            self.assertEqual(actor['Stand'], 'Seated', label)
            self.assertAlmostEqual(actor['SeatHeight'], height, msg=label)
            self.assertEqual(component(anchor, 'Transform')['Position'][1], 0, label)
            sequence = component(anchor, 'Sequence')
            slots = {b['Slot']: b['Target'] for b in sequence['Bindings']}
            self.assertEqual(slots['Body'], entity['GUID'])
            if 'Handle' in slots:
                cups += 1
                self.assertEqual(entities[slots['Handle']]['Parent'], anchor['GUID'])
                tracks = {(t['Binding'], t['Property']): t['Keys'] for t in load(MOD / sequence['Clip'])['Tracks']}
                self.assertTrue(actor['RightArm']['Reach'])
                self.assertEqual(tracks['Body', 'RightArm.Hand'], tracks['Handle', 'Position'], label)
        self.assertEqual(cups, 3)

    def test_bar_props_follow_the_grip_in_both_rooms(self):
        entities = room('StoryDiveBar')
        for name, slot, offset in (('Bartender wiping', 'Rag', (0, -.03, 0)),
                                   ('Shooter (back to the band)', 'Cue', (0, -.017, .17))):
            actors = [e for e in entities.values() if e['Name'] == name]
            self.assertEqual(len(actors), 2)
            paths = []
            for entity in actors:
                seq = component(entity, 'Sequence')
                bindings = {b['Slot']: b['Target'] for b in seq['Bindings']}
                self.assertEqual(entities[bindings[slot]]['Parent'], entity['GUID'])
                tracks = load(MOD / seq['Clip'])['Tracks']
                hand = next(t['Keys'] for t in tracks if t['Property'].endswith('.Hand'))
                prop = next(t['Keys'] for t in tracks if t['Binding'] == slot)
                self.assertEqual([k['Frame'] for k in hand], [k['Frame'] for k in prop])
                for h, p in zip(hand, prop):
                    for axis, distance in enumerate(offset):
                        self.assertAlmostEqual(p['Value'][axis] - h['Value'][axis], distance)
                paths.append([k['Value'][0] for k in prop])
            self.assertEqual(paths[0], [-x for x in paths[1]])

    def test_small_room_loops_close_and_reaches_are_enabled(self):
        for venue in ('StoryCoffeeShop', 'StorySubway', 'StoryDiveBar'):
            entities = room(venue)
            for entity in entities.values():
                seq = component(entity, 'Sequence')
                if not seq or not seq.get('Loop'):
                    continue
                slots = {b['Slot']: entities[b['Target']] for b in seq['Bindings']}
                clip = load(MOD / seq['Clip'] if (MOD / seq['Clip']).exists() else ROOT / seq['Clip'])
                if not any(t['Component'] == 'VenueFigure' for t in clip['Tracks']):
                    continue
                for t in clip['Tracks']:
                    keys = t['Keys']
                    self.assertEqual((keys[0]['Frame'], keys[-1]['Frame']), (0, clip['DurationFrames']), seq['Clip'])
                    self.assertEqual(keys[0]['Value'], keys[-1]['Value'], seq['Clip'])
                    if t['Property'].endswith('.Hand'):
                        figure = component(slots[t['Binding']], 'VenueFigure')
                        self.assertTrue(figure[t['Property'].split('.')[0]]['Reach'], seq['Clip'])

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
