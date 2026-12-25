"""Check the shipped stage spots and the band's appearances away from the stage."""
import json
from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parents[2]
CAMPAIGN = ROOT / 'Mods/Campaign/Assets'
QUARTET = {'Drummer', 'Guitar', 'Bass', 'Vocals'}


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def sets(path):
    data = read(path)
    return {s['Id']: s for s in data['Sets'] + data['ProposedSets']}


def role(seat):
    seat = seat.removeprefix('guest-')
    return {'drums': 'Drummer', 'electronics': 'Keys'}.get(seat, seat.capitalize())


def scene(folder):
    return read(folder / read(folder / 'venue.json')['Scene'])['Entities']


class VenueLineups(unittest.TestCase):
    def check_spots(self, folder, expected):
        spots, positions, doubles = [], set(), set()
        for entity in scene(folder):
            parts = {c['Type']: c for c in entity['Components']}
            if 'VenueFigure' in parts:
                doubles.add(parts['VenueFigure'].get('As', 'Own'))
            if 'VenueSpot' in parts:
                spot = parts['VenueSpot']
                # Event Horizon has a second mark for the singer at the console.
                spots.append((spot['Member'], spot.get('Flag', '')))
                if not spot.get('Flag'):
                    positions.add(tuple(parts['Transform']['Position']))
        self.assertCountEqual([member for member, flag in spots if not flag], expected)
        self.assertEqual(len(positions), len(expected))
        self.assertEqual(len(spots), len(set(spots)))
        self.assertLessEqual({member for member, _ in spots}, expected)
        self.assertLessEqual(doubles - {'Own'}, expected)

    def test_free_play(self):
        for manifest in (ROOT / 'Assets/Venues').glob('*/venue.json'):
            with self.subTest(venue=manifest.parent.name):
                self.check_spots(manifest.parent, QUARTET | {'Keys'})

    def test_campaign(self):
        design = sets(ROOT / 'Design/Story-Mode-Setlists.json')
        story = sets(CAMPAIGN / 'Progression/Story.json')
        checked = {}
        for key, gig in story.items():
            booking = design[key]
            lineup = booking['OnStage'] + booking.get('OptionalOnStage', [])
            for song in gig['Songs']:
                venue = song.get('Venue', gig['Venue'])
                expected = {role(seat) for seat in lineup}
                with self.subTest(venue=venue, song=song['Title']):
                    if 'campaign_finale' in song.get('Flags', []):
                        # The finale borrows the first booking's stage before visiting the rest.
                        opening = read(CAMPAIGN / 'Progression/StoryFinale.json')['Stops'][0]['Set']
                        self.assertEqual(venue, story[opening]['Venue'])
                        expected = {role(seat) for seat in design[opening]['OnStage'] + design[opening].get('OptionalOnStage', [])}
                    if venue not in checked:
                        self.check_spots(CAMPAIGN / 'Venues' / venue, expected)
                        checked[venue] = expected
                    self.assertEqual(checked[venue], expected)
                    guests = [role(g['Seat']) for g in song.get('GuestCast', [])]
                    self.assertCountEqual(guests, [role(s) for s in lineup if s.startswith('guest-')])
        self.assertEqual(set(checked), {p.parent.name for p in (CAMPAIGN / 'Venues').glob('*/venue.json')})

    def test_my_hero_patients(self):
        entities = {e['GUID']: e for e in scene(CAMPAIGN / 'Venues/StoryHeaven')}
        patients = []
        for entity in entities.values():
            parts = {c['Type']: c for c in entity['Components']}
            figure = parts.get('VenueFigure', {})
            member = figure.get('As', 'Own')
            if member == 'Own':
                continue
            parent = entities[entity['Parent']]
            if parent['Name'] == 'Body':
                parent = entities[parent['Parent']]
            name = parent['Name']
            if name not in ('Gurney goes in', 'On the cot', 'Table') and not name.startswith(('Bed:', 'Gurney:')):
                continue
            patients.append((name, member))
            self.assertTrue(figure['TuckTail'])
            if name.startswith('Bed:'):
                self.assertEqual(figure['Stand'], 'Seated')
                for side in ('Left', 'Right'):
                    self.assertTrue(figure[side + 'Leg']['Reach'])
                # The singer keeps one hand behind their head.
                hands = sum(figure[arm].get('Reach', False) for arm in ('LeftArm', 'RightArm'))
                self.assertEqual(hands, 1 if member == 'Vocals' else 2)
            else:
                self.assertEqual(parts['Transform']['Rotation'][0], -90)
        self.assertCountEqual(patients, [
            ('Gurney goes in', 'Drummer'), ('On the cot', 'Drummer'),
            ('Table', 'Drummer'), ('Table', 'Guitar'),
            *((f'{kind}: {member.lower()}', member) for kind in ('Gurney', 'Bed') for member in QUARTET),
        ])


if __name__ == '__main__':
    unittest.main()
