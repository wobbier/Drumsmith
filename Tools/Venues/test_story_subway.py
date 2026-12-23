"""Check the built Bellwoods set against the campaign, clips and camera moves."""
import json
import math
from pathlib import Path
import unittest

from story_subway_cameras import ARRIVAL, MOVES, SEEN_AFTER
from venuegen import content_paths, look_rotation, venue_folder


VENUE = Path(venue_folder('StorySubway'))


def read(path):
    return json.loads(Path(path).read_text())


def component(entity, name):
    return next(part for part in entity['Components'] if part['Type'] == name)


class Bellwoods(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        entries = read(VENUE/'StorySubway.lvl')['Entities']
        cls.entities = {e['GUID']: e for e in entries}
        cls.tags = {p['Tag']: e for e, p in cls.components('VenueCameraSpot')}

    @classmethod
    def components(cls, kind):
        for entity in cls.entities.values():
            for part in entity['Components']:
                if part['Type'] == kind:
                    yield entity, part

    def descendants(self, ancestor):
        for node in self.entities.values():
            at = node
            while 'Parent' in at:
                at = self.entities[at['Parent']]
                if at == ancestor:
                    yield node
                    break

    def test_story_edit(self):
        campaign = read(content_paths.assets('Progression', 'Story.json'))
        gig = next(g for g in campaign['Sets'] if g['Id'] == 's02-busking')
        self.assertEqual(gig['Venue'], VENUE.name)
        self.assertEqual([c['Member'] for _, c in self.components('VenueSpot')], ['Drummer'])
        self.assertEqual(len(self.tags), len(list(self.components('VenueCameraSpot'))))
        seen = set()
        for song in gig['Songs']:
            flag, = set(song['Flags']) - seen
            seen.add(flag)
            style, path = MOVES[flag]
            self.assertIn('calm', style.split('/'))
            prefix = 'story/' + flag + '/'
            keys = [style, *(f'w{i}' for i in range(1, len(path)-1)), 'end']
            self.assertEqual({t for t in self.tags if t.startswith(prefix)}, {prefix+k for k in keys})
            for key, (eye, aim, fov) in zip(keys, path):
                cam = self.tags[prefix+key]
                transform = component(cam, 'Transform')
                self.assertLess(math.dist(eye, transform['Position']), .001)
                self.assertLess(math.dist(look_rotation(eye, aim), transform['Rotation']), .001)
                self.assertEqual(component(cam, 'VenueCameraSpot')['FieldOfView'], fov)
        self.assertEqual(seen, MOVES.keys())
        for tag, flag in SEEN_AFTER.items():
            gate = component(self.entities[self.tags[tag]['Parent']], 'VenueStory')
            self.assertEqual(gate['Flag'], flag)
            self.assertTrue(gate['WhenSet'])

    def test_platform_direction(self):
        # Passers-by have their own movements. A crowd area would add concert
        # reactions, even with the station lights held steady.
        self.assertFalse(list(self.components('VenueCrowdArea')))
        self.assertEqual({c['Kind'] for _, c in self.components('VenueShowLight')}, {'Static'})
        info, = [part for _, part in self.components('VenueInfo')]
        self.assertEqual(info.get('Footage', 'Broadcast'), 'Broadcast')
        self.assertFalse(any(tag.startswith('guest/') for tag in self.tags))
        self.assertTrue(all(not c.get('Roll') for _, c in self.components('VenueCameraSpot')))
        intro = sorted(t for t in self.tags if t.startswith('arrival/'))
        self.assertEqual(intro, [f'arrival/glide/{i+1:02}' for i in range(len(ARRIVAL))])
        self.assertEqual(len({component(self.tags[t], 'VenueCameraSpot')['FieldOfView'] for t in intro}), 1)
        for tag, (eye, aim, _) in zip(intro, ARRIVAL):
            transform = component(self.tags[tag], 'Transform')
            self.assertLess(math.dist(eye, transform['Position']), .001)
            self.assertLess(math.dist(look_rotation(eye, aim), transform['Rotation']), .001)

    def test_asset_paths(self):
        guids = set()
        for path in VENUE.rglob('*'):
            if path.suffix not in ('.obj', '.png', '.sequence'):
                continue
            with self.subTest(path=path.name):
                guid = read(str(path)+'.meta')['GUID']
                self.assertNotIn(guid, guids)
                guids.add(guid)
        for mtl in (VENUE/'Models').glob('*.mtl'):
            for line in mtl.read_text().splitlines():
                if line.startswith('map_Kd '):
                    tex = line[7:].strip()
                    file = Path(content_paths.physical(tex)) if tex.startswith('Assets/') else mtl.parent/tex
                    self.assertTrue(file.is_file(), f'{mtl.name} cannot load {tex}')

    def test_bindings_and_loops(self):
        for entity, seq in self.components('Sequence'):
            clip = read(content_paths.physical(seq['Clip']))
            with self.subTest(clip=clip['Name']):
                slots = {b['Slot']: b['Target'] for b in seq['Bindings']}
                self.assertEqual(len(slots), len(seq['Bindings']))
                self.assertEqual(set(slots), {t['Binding'] for t in clip['Tracks']})
                self.assertLessEqual(set(slots.values()), {e['GUID'] for e in self.descendants(entity)})
                for track in clip['Tracks']:
                    keys = track['Keys']
                    frames = [k['Frame'] for k in keys]
                    self.assertEqual(frames, sorted(set(frames)))
                    self.assertGreaterEqual(frames[0], 0)
                    self.assertLessEqual(frames[-1], clip['DurationFrames'])
                    if seq['Loop']:
                        self.assertEqual((frames[0], frames[-1]), (0, clip['DurationFrames']))
                        self.assertEqual(keys[0]['Value'], keys[-1]['Value'])
        for actor, beat in self.components('VenueBeat'):
            if beat.get('SyncSequence'):
                seq = component(actor, 'Sequence')
                self.assertTrue(seq['Loop'])
                self.assertEqual(seq['Speed'], 0)

    def one_shot(self, name, flag):
        cue, seq = next((e, c) for e, c in self.components('Sequence') if Path(c['Clip']).stem == name)
        story = component(cue, 'VenueStory')
        self.assertEqual((story['Flag'], story['Mode'], story['WhenSet']), (flag, 'Play', True))
        self.assertFalse(seq['Loop'] or seq['PlayOnStart'])
        return seq

    def test_departures(self):
        # Both cars and all their spill must translate on a single pivot.
        for route, flag, sign in [('Harbour', 'first_train_gone', 1), ('Westway', 'second_train_gone', -1)]:
            seq = self.one_shot(route, flag)
            binding, = seq['Bindings']
            pivot = self.entities[binding['Target']]
            names = [e['Name'] for e in self.descendants(pivot)]
            self.assertEqual(names.count('Bellwoods rapid transit'), 2)
            self.assertEqual(names.count('Window spill'), 6)
            self.assertEqual(names.count('Window reflection'), 8)
            clip = read(content_paths.physical(seq['Clip']))
            self.assertLessEqual(clip['DurationFrames']/clip['FrameRate'], float(MOVES[flag][0].split('/')[0]))
            track, = clip['Tracks']
            self.assertEqual(track['Property'], 'Position')
            xs = []
            for key in track['Keys']:
                x, y, z, _ = key['Value']
                self.assertEqual((y, z), (0, 0))
                self.assertEqual(key['Interpolation'], 'Linear')
                xs.append(x*sign)
            self.assertEqual(xs[0], 0)
            self.assertEqual(sorted(xs), xs)
            self.assertGreater(xs[-1], 15.3 + 11.6 + 8)  # tunnel cap + half train + light range
            self.assertLess(max(b-a for a,b in zip(xs,xs[1:])), 1.53)

    def test_stair_handoff(self):
        seq = self.one_shot('Downstairs', 'second_train_gone')
        clip = read(content_paths.physical(seq['Clip']))
        tracks = {(tr['Binding'],tr['Property']): tr['Keys'] for tr in clip['Tracks']}
        for frame in range(clip['DurationFrames']+1):
            # The eased loops flank a skinned walk. Never show two mums.
            visible = []
            for slot in ['Watch', 'Body', 'Clap']:
                key = next(k for k in reversed(tracks[slot,'Shown']) if k['Frame'] <= frame)
                self.assertEqual(key['Interpolation'], 'Hold')
                if key['Value'][0] > .5:
                    visible.append(slot)
            self.assertEqual(len(visible), 1)
            if frame in (0, 90, clip['DurationFrames']):
                self.assertEqual(visible[0], {0:'Watch', 90:'Body', clip['DurationFrames']:'Clap'}[frame])
        for when, actor in [(0,'Mum watching from the stairs'), (-1,'Mum clapping by the bucket')]:
            node = next(e for e in self.entities.values() if e['Name'] == actor)
            position = tracks['Carrier','Position'][when]['Value'][:3]
            self.assertLess(math.dist(position, component(node, 'Transform')['Position']), .01)


if __name__ == '__main__':
    unittest.main()
