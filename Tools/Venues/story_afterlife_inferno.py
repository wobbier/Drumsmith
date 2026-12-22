"""Blender kit for the descent. See Art/Venues/StoryHell/export_inferno.py.

Keep the local rig and its key poses separate from the moving terrace, the
song-clock paths and the player's live accent/miss response.
"""
from functools import cache
import json
import math
from pathlib import Path

import story_afterlife_art as A
import story_afterlife_people as P
from story_afterlife_mesh import Mesh


@cache
def kit():
    path = Path(__file__).resolve().parents[2] / 'Art/Venues/StoryHell/Inferno.json'
    return json.loads(path.read_text())


@cache
def mesh(name, cloth='steel', skin='marble_shade', trim='brass'):
    """Shared read-only mesh. The shades have three interchangeable swatches."""
    model = kit()['meshes'][name]
    vertices = [tuple(p) for p in model['vertices']]
    palette = {'steel': cloth, 'marble_shade': skin, 'brass': trim}
    inks = [palette.get(ink, ink) for ink in model['inks']]
    result = Mesh(name)
    for swatch, a, b, c in model['triangles']:
        result.tri(vertices[a], vertices[b], vertices[c], inks[swatch])
    return result


def heading(a, yaw=0, pitch=0):
    return (pitch, math.degrees(math.atan2(-math.cos(a), -math.sin(a))) + yaw, 0)


def action_tracks(name, take=None):
    """The launch key ends the watch and begins the dive. Only the final full
    stride repeats. No loop ever returns the running dog to a crouch."""
    rig = kit()['rigs'][name]
    end = rig['stops'][-1]
    if take:
        _, launch, stride, end = rig['stops']
        start, duration = (0, launch) if take == 'Watch' else (launch, 0)
        if take == 'Chase':
            repeats = math.ceil((take_length() - (stride - launch)) / (end - stride))
            duration = stride - launch + repeats * (end - stride)
    else:
        start, duration = 0, end
    tracks = []
    for slot, prop, samples in rig['tracks']:
        if take == 'Chase':
            keys = [(f - start, v) for f, v in samples if start <= f < stride]
            for i in range(repeats):
                keys.extend((f - start + i * (end - stride), v) for f, v in samples if stride <= f < end)
            keys.append((duration, samples[-1][1]))
        else:
            keys = [(f, v) for f, v in samples if f <= duration]
        # A fixed channel needs just its initial key (e.g. the paws before
        # lift-off). Use quaternions directly, including across +/-180 degrees.
        if all(v == keys[0][1] for _, v in keys):
            keys = keys[:1]
        frames = [{'Frame': f, 'Value': v if prop == 'Rotation' else v + [0],
                   'Interpolation': 'Linear'} for f, v in keys]
        tracks.append({'Binding': slot, 'Component': 'Transform', 'Property': prop, 'Keys': frames})
    return duration, tracks


def take_length():
    from story_afterlife_circles import TRAVEL, lasts, cerberus_times
    return (lasts(3) - cerberus_times()[1] + TRAVEL + 1) * 30


def build_rig(s, parent, venue, name, solid, light, *, take=None, cue=None, speed=1, beat=None, mood=None):
    """The mounting transform carries the beat. The animation only writes
    to the bound descendants, so it cannot overwrite the live displacement."""
    from story_afterlife_circles import _markers
    parts = kit()['rigs'][name]['parts']
    length, tracks = action_tracks(name, take)
    clip = P.clip(venue, 'Inferno' + name + (take or ''), length, tracks)
    nodes = {None: parent}
    if name == 'Heave':
        orderly = mood['Show'] == 'Good'
        delta, trigger = (.36, 'Accent') if orderly else (-.42, 'Miss')
    for slot, part in parts.items():
        anchor = nodes[part['parent']]
        source = part['mesh']
        position = part['position']
        if name == 'Heave' and slot == 'Advance':
            anchor = _markers(s.entity('Push' if orderly else 'Slide', anchor),
                              {'Offset': (0, 0, delta), 'Trigger': trigger}, None)
        if name == 'Heave' and slot == 'Axle':
            # The same live delta in distance and angle keeps the contact
            # patch still. The keyed weight shift is layered below it.
            anchor = _markers(s.entity('Roll on contact', anchor, position),
                              {'Turn': (math.degrees(delta / .97), 0, 0), 'Trigger': trigger}, None)
            position = (0, 0, 0)
        if name == 'Heave' and not orderly and slot == 'Porters':
            anchor = _markers(s.entity('Stumble', anchor, position),
                              {'Turn': (-12., 0., 4.), 'Trigger': 'Miss'}, None)
            position = (0, 0, 0)
        if source:
            path = A.prop(venue, 'Inferno' + source, lambda m: m.merge(mesh(source)))
            node = A.model(s, anchor, slot, path, position, part['rotation'], part['scale'],
                           light if part['glow'] else solid, shadows=False)
        else:
            node = s.entity(slot, anchor, position, part['rotation'], part['scale'])

        if slot == 'Heat':
            _markers(node, None, {'Show': 'Bad'})
        nodes[slot] = node
    bound = dict.fromkeys(t['Binding'] for t in tracks)
    parent.add({'Type': 'Sequence', 'Clip': clip, 'PlayOnStart': cue is None,
                'Loop': take is None, 'Speed': 0. if beat and beat.get('SyncSequence') else speed,
                'Bindings': [{'Slot': key, 'Target': nodes[key].guid} for key in bound]})
    if cue:
        parent.add({'Type': 'VenueStory', 'Flag': cue, 'WhenSet': True, 'FadeSeconds': 0.,
                    'Mode': 'Clock', 'Speed': 1.})
    _markers(parent, beat, mood)
    return nodes
