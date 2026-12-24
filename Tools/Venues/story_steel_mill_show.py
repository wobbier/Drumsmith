"""Mechanical cues in Rolling Mill No. 3. Chart beats drive the works, story flags the changeover."""
import json
import os

from story_steel_mill_models import prop
from story_steel_mill_people import REL, VENUE, quat, save


def motion(cue, name, tracks, beat_loop=False):
    """Each binding owns one local transform channel. Keys are at 30 fps."""
    data, bindings = [], []
    for slot, node, channel, keys in tracks:
        values = [{'Frame': frame, 'Interpolation': 'SmoothStep',
                   'Value': quat(value) if channel == 'Rotation' else [*value, 0]}
                  for frame, value in keys]
        data.append({'Binding': slot, 'Component': 'Transform', 'Property': channel, 'Keys': values})
        bindings.append({'Slot': slot, 'Target': node.guid})
    end = max(t['Keys'][-1]['Frame'] for t in data)
    clip = {'Version': 1, 'Name': name, 'FrameRate': 30, 'DurationFrames': end, 'Tracks': data}
    filename = 'Motion/' + name + '.sequence'
    save(os.path.join(VENUE, filename), json.dumps(clip, indent=1) + '\n')
    sequence = {'Type': 'Sequence', 'Clip': REL + filename, 'PlayOnStart': beat_loop, 'Loop': beat_loop,
                'Bindings': bindings}
    if beat_loop:
        sequence['Speed'] = 0  # VenueBeat samples the clip from the chart clock.
    cue.add(sequence)


def ladle(s, crane, pos):
    hoist = s.group('Pour over the floor', crane, pos)
    prop(s, hoist, 'LadleYoke')
    pot = s.group('Pivot through the trunnions', hoist)
    prop(s, pot, 'TeemingLadle')
    heat = (1, .22, .018)
    # The surface stays level inside the vessel. The spill follows the spout.
    melt = s.box('Melt', hoist, (0, .82, 0), (2.86, .075, 2.86), heat, shape='Cylinder',
                 emissive=(1, .47, .03), emissive_intensity=5, shadows=False)
    s.box('Tongue of fire', pot, (1.9, 1.11, 0), (.92, .12, .53), heat, rot=(0, 0, -9),
          emissive=(1, .34, .025), emissive_intensity=4, shadows=False)
    s.box('Seam', pot, (0, -1.19, 0), (2.78, .048, 2.78), heat, shape='Cylinder',
          emissive=heat, emissive_intensity=3, shadows=False)
    s.light('Orange spill', pot, (2.45, 1, 0), 'Point', (1, .30, .045), 165, 12, fog=.14)
    s.light('Under the bowl', hoist, (0, -1.58, 0), 'Point', (1, .32, .065), 290, 12, fog=.45)
    hoist.add({'Type': 'VenueAccent', 'Beats': 8})
    motion(hoist, 'Pour', [
        ('Vessel', pot, 'Rotation', [(0, (0, 0, 0)), (18, (0, 0, -19)), (48, (0, 0, -24)),
                                     (90, (0, 0, 3)), (120, (0, 0, 0))]),
        ('Metal', melt, 'Position', [(0, (0, .82, 0)), (18, (.24, .51, 0)), (48, (.27, .36, 0)),
                                     (90, (-.05, .8, 0)), (120, (0, .82, 0))])])
    for peak in (False, True):
        sparks = s.entity('Pour' if peak else 'Drips', pot, (2.36, 1.04, 0), (0, 0, -114))
        if peak:
            sparks.add({'Type': 'VenueAccent', 'Beats': 8, 'Particles': 390})
        sparks.add({'Type': 'ParticleSystem', 'Simulation': 'CPU', 'SimulationSpace': 'World',
                    'Shape': 'Cone', 'ConeAngle': 28, 'ShapeRadius': .13, 'Lifetime': [.75, 1.42],
                    'Speed': [2, 5] if peak else [1, 2], 'Size': [.035, .079], 'StartColor': [1, .85, .34],
                    'StartColor2': [1, .45, .09], 'EndColor': [.85, .12, .012], 'Intensity': 4,
                    'Gravity': .85, 'Drag': .28, 'NoiseStrength': .24, 'EmissionRate': 0 if peak else 38,
                    'BurstCount': 0, 'MaxParticles': 420 if peak else 68, 'Alignment': 'Stretched',
                    'StretchFactor': .11, 'EndSize': .44, 'FadeIn': .015, 'SoftParticleDistance': 0})


def presses(s, stage, deck):
    for side in (-1, 1):
        forge = s.group('Forge left' if side < 0 else 'Forge right', stage, (side*8.34, deck, 9.8))
        prop(s, forge, 'ForgePress')
        # A two-beat stroke with a short dwell against the billet. Opposite phases
        # keep the blows alternating, including across tempo changes and seeks.
        ram = prop(s, forge, 'Hammer', (0, 4.22, 0))
        forge.add({'Type': 'VenueBeat', 'Every': 2, 'Phase': 0 if side < 0 else 1,
                   'Offset': [0, 0, 0], 'SyncSequence': True})
        motion(forge, 'PressStroke', [('Die', ram, 'Position', [
            (0, (0, 2.87, 0)), (2, (0, 2.87, 0)), (14, (0, 4.22, 0)),
            (23, (0, 4.22, 0)), (30, (0, 2.87, 0))])], beat_loop=True)
        for label, y, z, size in [('Firebox', 1.07, -1.012, (1.94, 1.51, .028)),
                                   ('Billet', 2.77, 0, (1.56, .2, 1.84))]:
            s.box(label, forge, (0, y, z), size, (1, .2, .028), emissive=(1, .19, .018),
                  emissive_intensity=2.7, shadows=False)
        s.light('Heat at the die', forge, (0, 3.1, -1.32), 'Point', (1, .22, .04), 85, 5, fog=.16)
        s.fx('Cutting sparks', forge, (0, 2.78, -.95), 'Sparks', 'Lift',
             rot=(-28, 0, -28*side), size=.68, housing=False)
        s.fx('Steam relief', forge, (0, 8.48, 0), 'CO2', 'Peak', size=.66, housing=False)
        for x in (3.05, 8.12):
            s.fx('Apron jets', stage, (side*x, deck, .48), 'Flame', 'Pyro',
                 rot=(0, 0, -9*side), size=.85 if x < 4 else 1.12, glow=False)


def trunk(s, story, deck, textured):
    # A single case stays on its wheels through both songs. Place it downstage
    # of the returning singers so their legs never cover the lettering.
    light = s.story('Case under the work lamp', story, 'sheet_four', fade=0, pos=(-8.48, deck, 5.84))
    turn = s.group('Turn the road case', light)
    turn.add({'Type': 'VenueStory', 'Mode': 'Play', 'Flag': 'case_faces_house', 'WhenSet': True})
    body = s.entity('Stencilled road case', turn, rot=(0, 180, 0))
    prop(s, body, 'DrumTrunk')
    textured('Stencil lid', body, (0, .709, -.574), (1.71, 1.018, .014), 'CaseStencil',
             (.65, .65, .65), emissive=(.28, .25, .19), emissive_tex=True)
    # Slight overrun on the casters before the brakes catch.
    motion(turn, 'CaseTurn', [
        ('Swivel', body, 'Rotation', [(0, (0, 180, 0)), (32, (0, -5, 0)), (39, (0, 0, 0))]),
        ('Roll', body, 'Position', [(0, (0, 0, 0)), (32, (.36, 0, -.47)), (39, (.35, 0, -.45))])])
    reveal = s.story('Name in the light', light, 'case_faces_house', fade=.36)
    s.light('Name light', reveal, (.44, 1.65, -2.3), 'Point', (1, .82, .57), 15, 3.6, fog=0)
