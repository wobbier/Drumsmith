"""Check the shipped Backyard and the camera/animation timing contract."""
import json
import math
import unittest

from backyard_cameras import ARRIVAL, PEAK
from backyard_drop import BEATS, FRAMES_PER_BEAT, PLAYERS, contact, flight
from backyard_meshes import MODELS, ROOT, geo


def read(path):
    return json.loads(path.read_text())


class BackyardTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.entities = {e['GUID']: e for e in read(MODELS.parent / 'Backyard.lvl')['Entities']}

    def components(self, kind):
        for e in self.entities.values():
            for c in e['Components']:
                if c['Type'] == kind:
                    yield e, c

    def test_cameras(self):
        _, info = next(self.components('VenueInfo'))
        # Guest-only coverage bypasses the accent cuts.
        self.assertEqual(info.get('Footage', 'Broadcast'), 'Broadcast')
        cameras = [c['Tag'] for _, c in self.components('VenueCameraSpot')]
        self.assertEqual(len(cameras), len(set(cameras)))
        self.assertEqual([t for t in cameras if t.startswith('cutaway/')],
                         ['cutaway/swim-up', 'cutaway/last-cup', 'cutaway/needle-drop', 'cutaway/rail'])
        self.assertEqual(sum(t.startswith('guest/') for t in cameras), 13)
        for prefix, path in [('arrival', ARRIVAL), ('peak', PEAK)]:
            self.assertEqual(sorted(t for t in cameras if t.startswith(prefix+'/')),
                             [f'{prefix}/{i+1:02}' for i in range(len(path))])

    def test_motion_bindings(self):
        for entity, seq in self.components('Sequence'):
            slots = {b['Slot']: b['Target'] for b in seq['Bindings']}
            self.assertEqual(len(slots), len(seq['Bindings']))
            for target in slots.values():
                ancestor = self.entities[target]
                while ancestor['GUID'] != entity['GUID']:
                    ancestor = self.entities[ancestor['Parent']]
            clip = read(ROOT / seq['Clip'])
            self.assertEqual(set(slots), {tr['Binding'] for tr in clip['Tracks']})
            for tr in clip['Tracks']:
                with self.subTest(clip=clip['Name'], slot=tr['Binding']):
                    keys = tr['Keys']
                    frames = [key['Frame'] for key in keys]
                    self.assertEqual(frames, sorted(set(frames)))
                    self.assertEqual((frames[0], frames[-1]), (0, clip['DurationFrames']))
                    for a, b in zip(keys[0]['Value'], keys[-1]['Value']):
                        self.assertAlmostEqual(a, b, places=5)

    def test_asset_references(self):
        paths = {c['ModelPath'] for _, c in self.components('Model')}
        paths.update(c['Clip'] for _, c in self.components('Sequence'))
        guids = set()
        for path in sorted(paths):
            if not path.startswith('Assets/Venues/Backyard/'):
                continue
            with self.subTest(path=path):
                self.assertTrue((ROOT / path).is_file())
                guid = read(ROOT / (path + '.meta'))['GUID']
                self.assertNotIn(guid, guids)
                guids.add(guid)

    def test_volley(self):
        cue, accent = next((e,c) for e,c in self.components('VenueAccent') if 'Beats' in c)
        self.assertEqual(accent['Beats'], BEATS)
        seq = next(c for c in cue['Components'] if c['Type']=='Sequence')
        tracks = read(ROOT / seq['Clip'])['Tracks']
        ball = next(tr for tr in tracks if tr['Binding']=='BeachBall' and tr['Property']=='Position')
        for i, player in enumerate(PLAYERS + PLAYERS[:1]):
            self.assertLess(math.dist(flight(2 + 3*i), contact(player, 152)), .001)
        # Test the actual clip. A change to a light run or the shot order
        # should not send the ball through a bulb or out of the 16:9 frame.
        bulbs = [c['Position'] for e,c in self.components('Transform') if e['Name'].startswith('Bulb ')]
        self.assertTrue(bulbs)
        for key in ball['Keys']:
            beat = key['Frame']/FRAMES_PER_BEAT
            pos = key['Value'][:3]
            self.assertLess(math.dist(pos, flight(beat)), .001)
            self.assertGreater(min(math.dist(pos,b) for b in bulbs), .65)
            eye, aim, fov, roll = PEAK[min(len(PEAK)-1, int(beat*len(PEAK)/BEATS))]
            forward = geo.unit(geo.sub(aim, eye))
            side = geo.unit(geo.cross((0,1,0), forward))
            up = geo.cross(forward, side)
            point = geo.sub(pos, eye)
            h = geo.dot(point, forward)*math.tan(math.radians(fov/2))
            x,y = geo.dot(point, side),geo.dot(point, up)
            a = math.radians(roll)
            self.assertLess(abs(x*math.cos(a)-y*math.sin(a))+.55, h*16/9)
            self.assertLess(abs(x*math.sin(a)+y*math.cos(a))+.55, h)


if __name__ == '__main__':
    unittest.main()
