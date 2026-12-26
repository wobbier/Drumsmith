"""The campus switchboard and mall matinee should play their cues in both scene and credits."""
import json
from pathlib import Path
import unittest

from venuegen import repo_root, venue_folder


ROOT = Path(repo_root())
CAMPAIGN = ROOT/'Mods/Campaign'
SETS = {'s07-pledge-drive': 'StoryRadioStation', 's08-food-court': 'StoryFoodCourt'}


def load(path):
    return json.loads(path.read_text(encoding='utf-8'))


def scene(venue):
    path = Path(venue_folder(venue))
    return {e['GUID']: e for e in load(path/(venue+'.lvl'))['Entities']}


def part(entity, kind):
    return next((c for c in entity['Components'] if c['Type'] == kind), None)


def actors(entities, flags):
    """Count the rigged actors who will actually be on screen once a cue finishes."""
    def visible(entity):
        while entity:
            gate = part(entity, 'VenueStory')
            if gate and gate.get('Mode', 'Show') == 'Show':
                active = gate['Flag'] in flags and gate.get('Unless') not in flags
                if active != gate['WhenSet']:
                    return False
            entity = entities.get(entity.get('Parent'))
        return True
    return [e for e in entities.values() if part(e, 'VenueFigure') and visible(e)]


class NightShiftAndMatinee(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        story = load(CAMPAIGN/'Assets/Progression/Story.json')
        cls.sets = {s['Id']: s for s in story['Sets'] if s['Id'] in SETS}
        cls.rooms = {key: scene(venue) for key, venue in SETS.items()}

    def test_camera_for_each_cue(self):
        for key, room in self.rooms.items():
            tags = [spot['Tag'] for entity in room.values() if (spot := part(entity, 'VenueCameraSpot'))]
            self.assertEqual(len(set(tags)), len(tags))
            for song in self.sets[key]['Songs']:
                prefix = 'story/'+song['Flags'][-1]+'/'
                self.assertIn(prefix+'end', tags)
                self.assertEqual(sum(t.startswith(prefix) for t in tags), 2)
            self.assertTrue(any(tag.startswith('cutaway/') for tag in tags))

    def test_one_guard_and_one_skater(self):
        key = 's08-food-court'
        for song in self.sets[key]['Songs']:
            flags = song['Flags']
            cast = actors(self.rooms[key], flags)
            self.assertEqual(sum(e['Name'].startswith('Mall guard') for e in cast), 1)
            self.assertEqual(sum(e['Name'].startswith('Skate-shop kid') for e in cast), 1)
            self.assertEqual(len(cast), 14 + ('guard_drawn' in flags) + 8*('shutters_down' in flags))

    def test_phone_bank_swaps_poses_without_doubling_cast(self):
        key = 's07-pledge-drive'
        for i, song in enumerate(self.sets[key]['Songs']):
            cast = actors(self.rooms[key], song['Flags'])
            self.assertEqual(len(cast), (10, 11, 11, 14, 14)[i])
            self.assertEqual(sum(e['Name'] == 'Rent paid' for e in cast), 5 if i == 4 else 0)

    def test_rig_and_clothing_resolve_in_base_game(self):
        for room in self.rooms.values():
            for entity in room.values():
                figure = part(entity, 'VenueFigure')
                if not figure:
                    continue
                for field in ('Character', 'Atlas'):
                    self.assertTrue((ROOT/figure[field]).is_file(), figure[field])
                seq = part(entity, 'Sequence')
                self.assertEqual(seq['Bindings'], [{'Slot': 'Body', 'Target': entity['GUID']}])
                motion = load(CAMPAIGN/seq['Clip'])
                for track in motion['Tracks']:
                    self.assertEqual(track['Component'], 'VenueFigure')
                    self.assertEqual(track['Keys'][0]['Value'], track['Keys'][-1]['Value'])
                if not seq['Speed']:
                    self.assertTrue(part(entity, 'VenueBeat')['SyncSequence'])

    def test_grilles_run_once_from_their_own_lintels(self):
        room = self.rooms['s08-food-court']
        rollers = [e for e in room.values() if e['Name'] == 'Grille housing']
        self.assertEqual(len(rollers), 6)
        for entity in rollers:
            gate = part(room[entity['Parent']], 'VenueStory')
            self.assertEqual((gate['Mode'], gate['Flag']), ('Play', 'shutters_down'))
            seq = part(entity, 'Sequence')
            self.assertFalse(seq['Loop'] or seq['PlayOnStart'])
            panel = room[seq['Bindings'][0]['Target']]
            self.assertEqual(panel['Parent'], entity['GUID'])
            keys = load(CAMPAIGN/seq['Clip'])['Tracks'][0]['Keys']
            self.assertEqual(part(panel, 'Transform')['Scale'], keys[0]['Value'][:3])
            self.assertEqual(keys[-1]['Value'][:3], [1, 1, 1])


if __name__ == '__main__':
    unittest.main()
