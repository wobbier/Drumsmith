#!/usr/bin/env python3
"""Builds Assets/Venues/StoryEventHorizon/: set 13, The Drummer Hall of Fame at the Event Horizon.

    python3 Tools/Venues/make_story_event_horizon.py

An orbital Hall of Fame rotunda beside a black hole. Five brass drive rings hang behind and over the
band, jumbled like a gyroscope; across the five songs each one swings into line until all five
stand concentric around the black disc seen through the great window, the Wide shot looking right
down their axis. Story flags (s13-event-horizon):

  first_ring_turning   the outer ring swings into line; amber light runs round its face
  second_ring_aligned  the second ring snaps in; a row of stars appears twice round the black disc
  third_ring_locked    the third ring locks; brass clamps with cyan lamps bridge rings 2-4;
                       the conductor steps back from the desk
  fourth_ring_charged  the fourth ring glows white; the black disc swells to fill the window; the
                       hall's house lights go down; the conductor turns to the drummer
  fifth_ring_armed     the innermost ring swings in above the kit; charge nodes light on every ring,
                       a beam joins the rings' centre to the hole, the clamps let go and the
                       array starts to turn, ring inside ring, like a gyroscope

Contact, the last song, has the singer at the ring drive desk at the front of the stage
(story_event_horizon_desk: nothing to sing after the opening lines), who turns the drive up to
eleven just before the Hall starts to go. It then has the Hall sucked into the hole piece by piece, and takes the band
through its horizon, down a wormhole and out into the multiverse (tremor, falling_in, tearing,
breaking, hall_torn, rings_taken, horizon, last_light, wormhole, multiverse, tv_off), the rings
turning faster all the way until they throw themselves apart from the outside in: that is
story_event_horizon_beyond.py, and everything of the Hall here hangs under a rig of its that
tears it off (Wreck.tear). The show lights go out as the dome they hang from goes (tearing).

Deterministic: rerun = same bytes. Helpers: story_event_horizon_{mesh,props,textures,beyond}.py.
"""
import math
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from venuegen import Scene, look_rotation, repo_root, write_venue_json  # noqa: E402
import story_event_horizon_mesh as em  # noqa: E402
import story_event_horizon_props as pr  # noqa: E402
import story_event_horizon_textures as tx  # noqa: E402
import story_event_horizon_beyond as by  # noqa: E402
import story_event_horizon_desk as dk  # noqa: E402

VID = 'StoryEventHorizon'
FOLDER = os.path.join(repo_root(), 'Assets', 'Venues', VID)
MODELS = os.path.join(FOLDER, 'Models')
TEXTURES = os.path.join(FOLDER, 'Textures')
LOCAL = f'Assets/Venues/{VID}/Models/'
SET = 's13-event-horizon'

EYE = (0.0, 4.5, -20.0)          # the Wide shot: it looks straight down the rings' axis
HOLE = by.HOLE                   # the black hole, far outside the window
RING_C = (0.0, 13.8, 11.0)       # the rings' common centre (on the line EYE -> HOLE)
TILTS = [(68, 0, 0), (0, 62, 0), (38, -34, 18), (-52, 22, 0), (24, 70, -12)]

AMBER = (1.0, 0.55, 0.18)
GOLD = (1.0, 0.78, 0.38)
WHITE = (1.0, 0.97, 0.92)
CYAN = (0.35, 0.85, 1.0)
WARM = (1.0, 0.72, 0.42)
BRASS = (0.85, 0.62, 0.28)


def glow(scene, name, parent, obj, color, power, pos=(0, 0, 0), rot=(0, 0, 0), scale=1.0):
    """A Model whose single part is overridden with an emissive material."""
    e = scene.entity(name, parent, pos, rot, (scale,) * 3 if isinstance(scale, (int, float)) else scale)
    mat = {'Type': 'StandardMaterial', 'DiffuseColor': list(color),
           'Roughness': 0.9, 'EmissiveColor': list(color), 'EmissiveIntensity': power, 'FaceMode': 2}
    e.add({'Type': 'Model', 'ModelPath': LOCAL + obj, 'Compact': True,
           'Parts': {em.part(obj, obj[:-4]): {'CastShadows': False, 'Material': mat}}})
    return e


def model(scene, name, parent, obj, pos=(0, 0, 0), rot=(0, 0, 0), scale=1.0):
    e = scene.entity(name, parent, pos, rot, (scale,) * 3)
    e.add({'Type': 'Model', 'ModelPath': LOCAL + obj})
    return e


def meshes():
    """Write every OBJ/MTL/texture; returns nothing (files are referenced by name)."""
    os.makedirs(MODELS, exist_ok=True)
    em.palette_png(os.path.join(MODELS, 'EH_Palette.png'))
    em.write_mtl(MODELS, 'EH', 'EH_Palette.png')
    tx.make_all(TEXTURES)
    by.speck_png(os.path.join(TEXTURES, 'MouthSpeck.png'))
    for name in ('Plaque_1', 'Plaque_2', 'Plaque_3', 'Plaque_4', 'Plaque_Blank', 'Frieze', 'FriezeBack'):
        em.write_mtl(MODELS, name, f'../Textures/{name}.png')
    floor, shell = pr.hall()
    stage, _ = pr.stage()
    outside, _ = pr.exterior()
    dk.write_textured(MODELS, TEXTURES)
    out = [*dk.meshes(), *stage, *outside, pr.boom_beacon(), *by.split_hall(floor, shell, pr.FLOOR_RINGS), *by.meshes(), pr.pylons(RING_C), pr.ring_clamps(), pr.clamp_lamps(), pr.music_stand(),
           pr.rehearsal_lamp(), pr.lamp_shade(), pr.podium(), pr.hat_loonie(),
           pr.pickups_and_leads(pr.STAGE_H + pr.RISER_H, RING_C)]
    out += [pr.conductor(p) for p in ('up', 'down', 'point')]
    for k in range(5):
        out += [pr.ring(k), pr.ring_arc(k), pr.ring_arc_glow(k), pr.ring_nodes(k)]
    out += pr.stars(tuple(h - e for h, e in zip(HOLE, EYE)))
    out.append(pr.night_sky(*by.sky_frame(HOLE, by.BAND)))
    out.append(pr.lensed_stars())
    for m in out:
        m.write(MODELS, 'EH')
    # The rotunda used to be one mesh, then three: it is now the pieces it breaks into.
    # (And the floor's ten wedges are its tiles, HallTile_*; the dais is its layers, Stage*.)
    for stale in ('Hall', 'HallShell', 'HallFloor', 'HallDais') + tuple(f'HallPiece_f_{i:02}' for i in range(10)) + by.STALE:
        for ext in ('.obj', '.obj.meta', '.obj.assbin'):
            if os.path.exists(os.path.join(MODELS, stale + ext)):
                os.remove(os.path.join(MODELS, stale + ext))
    # (Whatever piece of the shell the last cut made and this one does not; and the baked guests:
    # the house is the game's own crowd now, taken a guest at a time by the song's taken_ flags.)
    written = {m.name for m in out}
    for name in os.listdir(MODELS):
        if name.startswith('HallPiece_') and name.split('.')[0] not in written:
            os.remove(os.path.join(MODELS, name))
    people = os.path.join(MODELS, 'People')
    if os.path.isdir(people) and all(name.startswith('Guest_') or not name.endswith('.obj') for name in os.listdir(people)):
        shutil.rmtree(people)
    for i in range(1, 5):
        pr.plaque(f'Plaque{i}', f'Plaque_{i}').write(MODELS, f'Plaque_{i}')
    pr.plaque('PlaqueBlank', 'Plaque_Blank').write(MODELS, 'Plaque_Blank')
    pr.plaque('Frieze', 'Frieze', 16.0, 2.0, 0.15).write(MODELS, 'Frieze')
    pr.plaque('FriezeBack', 'FriezeBack', 16.0, 2.0, 0.15).write(MODELS, 'FriezeBack')


def black_hole(s, parent):
    # The story cue enlarges the same image about the hole's centre, keeping the
    # beam, the lensed stars and the rotating gas registered through the transition.
    g = s.entity('Black hole', parent, HOLE, look_rotation(EYE, HOLE), (1.35,) * 3)
    g.add({'Type': 'VenueStory', 'Flag': 'fourth_ring_charged', 'WhenSet': True, 'Mode': 'Play'})
    g.add({'Type': 'Sequence', 'Name': 'Hole fills the window', 'FrameRate': 30, 'DurationFrames': 90,
           'PlayOnStart': False, 'Loop': False, 'Tracks': [
               {'Target': g.guid, 'Component': 'Transform', 'Property': 'Scale', 'Keys': [
                   {'Frame': f, 'Value': [size, size, size, 0], 'Interpolation': 'SmoothStep'}
                   for f, size in ((0, 1.35), (90, 2.2))]}]})
    # Plane local X/Z are the image axes. Three venue metres per gravitational radius.
    image = s.entity('Accretion disk', g, rot=(-90, 0, 0), scale=(69, 1, 39))
    image.add({'Type': 'Mesh', 'MeshType': 'Plane', 'CastShadows': False,
               'Material': {'Type': 'ShaderGraphMaterial', 'Graph': 'Assets/ShaderGraphs/Venue/KerrDisk.shadergraph'}})
    bent = s.story('Bent starlight', g, 'second_ring_aligned', True, 1.5)
    glow(s, 'A row of stars, twice', bent, 'LensedStars.obj', (0.80, 0.88, 1.0), 2.2)
    return g


def build():
    meshes()
    s = Scene(seed='story-event-horizon-v1')
    root = s.group('The Drummer Hall of Fame at the Event Horizon')
    # Everything of the Hall and the space it hangs in is one place, gone once Contact takes the
    # band through the horizon. Before that the hole takes it apart: every piece of the rotunda,
    # every plaque, lamp and prop hangs under a rig of its own that rattles it, snaps it off and
    # tumbles it into the hole at its moment in the song (story_event_horizon_beyond.Wreck).
    place = s.story('The Hall at the event horizon', root, 'wormhole', False, 0.0, cull=True)
    # The Hall's own picture of the sky and the hole: a plane and four meshes of stars, right
    # from where the Hall stands. Contact's tremor swaps them, while the camera is on the wall,
    # for the hole itself (by.gravity: traced, right from anywhere, all the way in).
    space = s.story('Space outside, as the Hall has it', place, 'tremor', False, 0.0, cull=True)
    hall = s.group('Rotunda', place)
    house = s.group('House', place)
    wreck = by.Wreck(s, HOLE)
    by.keep_clear(wreck, RING_C, pr.RING_R[0])
    rings = s.group('Five brass rings', place)
    dress = s.group('Stage dressing', place)
    lamps = s.group('Show lights', root)
    marks = s.group('Venue markers', root)

    # ---- space: stars and the hole ---------------------------------------------------------
    for obj, col, p in (('StarsWhite.obj', (0.95, 0.97, 1.0), 5.0), ('StarsBlue.obj', (0.55, 0.72, 1.0), 6.0),
                        ('StarsWarm.obj', (1.0, 0.78, 0.55), 5.0), ('StarsDust.obj', (0.7, 0.72, 0.95), 1.6)):
        glow(s, obj[:-4], space, obj, col, p)
    # Behind them the night sky itself, the Milky Way across it: the sky the traced hole has,
    # star for star (the NightSky graph is GravityLens's own sky, on a dome).
    sky = s.entity('Night sky', space)
    sky.add({'Type': 'Model', 'ModelPath': LOCAL + 'NightSky.obj', 'Compact': True, 'Parts': {em.part('NightSky.obj', 'NightSky'): {
        'CastShadows': False, 'Material': {'Type': 'ShaderGraphMaterial', 'Graph': 'Assets/ShaderGraphs/Venue/NightSky.shadergraph',
                                           'Params': {'Stars': [1.0] * 4, 'Milky': [1.8] * 4}, 'Textures': {}}}}})
    black_hole(s, space)
    by.gravity(s, root, HOLE, by.BAND)

    # ---- outside the window ----------------------------------------------------------------
    # The hole takes the outside of the Hall before anything in it: two booms that reach toward
    # the hole from under the window, and the walkway round the sill (by.exterior: from the
    # tremor on). Each mast ends in a beacon.
    _, outside = pr.exterior()

    def beacon(under, side):
        glow(s, 'Boom beacon', under, 'BoomBeacon.obj', (1.0, 0.3, 0.14), 3.0, pr.boom_beacon_at(side))
    by.exterior(s, wreck, hall, outside, beacon)

    # ---- the rotunda -----------------------------------------------------------------------
    # In the pieces it breaks into (by.CHUNKS: the shell's twelve sectors in three bands, the
    # window in smaller ones, the floor's tiles). The window is torn out first, from its head
    # down, once the booms outside it have gone (falling_in); then the dome (tearing), the
    # columns and the gallery walls from the hole's side round (breaking), and what is left,
    # with the floor, at once (hall_torn).
    dome = [c for c in by.CHUNKS if c[2] == 2]
    glass = [c for c in by.CHUNKS if c[2] >= 3]
    walls = [c for c in by.CHUNKS if c[2] == 1]
    low = sorted((c for c in by.CHUNKS if c[2] == 0), key=lambda c: -wreck.exposure(c[1]))
    tiles = [c for c in by.CHUNKS if c[2] == -1]
    pivot = lambda c: c[1]
    going = (wreck.spread(glass, 'falling_in', *by.WINDOW_GOES, key=pivot) + wreck.spread(dome, 'tearing', 0.4, 14.8, key=pivot)
             + wreck.spread(walls, 'breaking', 0.4, 14.6, key=pivot) + wreck.spread(low[:len(low) // 2], 'breaking', 6.0, 15.0, key=pivot)
             + wreck.spread(low[len(low) // 2:], 'hall_torn', 0.1, 1.5, key=pivot) + wreck.spread(tiles, 'hall_torn', 0.3, 3.2, key=pivot))
    for (obj, at, band, _, radius), when in going:
        under = wreck.tear(hall, f'{obj[:-4]}, torn off', at, when, seconds=(2.3, 3.3) if band >= 0 else (2.0, 2.8), rattle=1.4,
                           shake=0.16 if band >= 0 else 0.1, spin=240.0 if band < 0 else 320.0 if band >= 3 else 150.0, size=radius)
        model(s, obj[:-4], under, obj)
    # The stage is the last thing to go: from under the band, a layer at a time, as the hole's
    # black takes the sky (by.stage: rim, deck, frame, what is stored under it, footings, riser).
    _, stage_pieces = pr.stage()
    by.stage(s, wreck, dress, stage_pieces)
    model(s, 'Ring pylons', wreck.tear(hall, 'Ring pylons, torn off', (0.0, 6.0, 12.0), ('hall_torn', 0.4), spin=90.0, size=7.0), 'RingPylons.obj')
    # The plates: the inductee plaques round the gallery, between the columns, facing the room; the
    # big plates either side of the window, high up (the names over the highway); the friezes.
    plates = []
    fr = pr.at(0, pr.HALL_R - 0.6, 29.0)
    plates.append((fr, 'Frieze over the window', 'Frieze.obj', (0, 180, 0), 1.0))
    back = pr.at(180, pr.HALL_R - 0.6, 11.0)
    plates.append((back, 'Frieze over the doors', 'FriezeBack.obj', (0, 0, 0), 1.0))
    k = 0
    for i in range(24):
        th = -180 + i * 15
        if abs(th) < pr.WINDOW_HALF + 4 or abs(th) > 170:
            continue
        for y in (9.4, 12.2):
            p = pr.at(th, pr.HALL_R - 0.25, y)
            plate = 'PlaqueBlank.obj' if (th, y) == (75, 9.4) else f'Plaque{k % 4 + 1}.obj'
            plates.append((p, f'Inductees {k+1:02}', plate, (0, th + 180, 0), 1.0))
            k += 1
    for side in (-1, 1):
        for j, y in enumerate((17.0, 24.0)):
            th = side * (pr.WINDOW_HALF - 2)
            p = pr.at(th, pr.HALL_R - 0.9, y)
            plates.append((p, f'Great plate {side:+d}/{j+1}', f'Plaque{(j * 2 + (side > 0)) % 4 + 1}.obj', (0, th + 180, 0), 2.0))
    # Nothing inside moves until the window is open (by.T_OPEN): from two seconds after that the
    # plates come off the walls, the ones beside the window first, one at a time and then in twos
    # and threes, until the Hall is torn.
    going = wreck.spread(plates, 'falling_in', by.T_OPEN - by.T_FALL + 2.0, 46.0, ease=0.6)
    for (p, name, obj, rot, size), when in going:
        under = wreck.tear(hall, f'{name}, torn off', p, when, seconds=(1.3, 2.1), rattle=0.8, shake=0.05, spin=700.0, stretch=3.0, size=1.3 * size)
        model(s, name, under, obj, p, rot, size)

    # ---- the rings -------------------------------------------------------------------------
    flags = ['first_ring_turning', 'second_ring_aligned', 'third_ring_locked', 'fourth_ring_charged', 'fifth_ring_armed']
    lit = [(AMBER, 1.5), (GOLD, 1.3), (CYAN, 1.4), (WHITE, 2.4), (GOLD, 1.4)]
    # Each ring hangs adrift until its own flag; from then it is in line, in the array (by.gyro):
    # which, from Contact's cue, turns like a gyroscope, runs away and throws itself apart.
    for k in range(5):
        adrift = s.story(f'Ring {k+1} adrift', rings, flags[k], False, 1.2, RING_C)
        model(s, f'Ring {k+1} (tilted)', adrift, f'Ring{k+1}.obj', (0, 0, 0), TILTS[k])
    by.gyro(s, wreck, rings, RING_C, pr.RING_R, pr.RING_ARCS, flags, lit, HOLE)
    # (The clamps hold rings two to four still: they let go as the array starts to turn.)
    locked = s.story('Clamps locked', rings, 'third_ring_locked', True, 1.0, RING_C, unless='fifth_ring_armed')
    model(s, 'Lock clamps', locked, 'RingClamps.obj')
    glow(s, 'Lock lamps', locked, 'ClampLamps.obj', CYAN, 3.0)

    # ---- stage dressing --------------------------------------------------------------------
    top = pr.STAGE_H + pr.RISER_H
    # What stands on the dais stays until the horizon comes: then it is torn off it, a thing at a
    # time, and the band is left with what they play.
    stays = dress

    def off_the_dais(name, at, after, **kw):
        return wreck.tear(stays, f'{name}, torn off the dais', at, ('horizon', after), seconds=(1.6, 2.4), rattle=1.0, shake=0.06, spin=600.0, stretch=3.0, size=0.9, **kw)
    # (The leads go with the rings they run to: a loop of cable dwindling into the middle of the
    # black disc at the horizon read as a ring round a second hole.)
    leads = wreck.tear(stays, 'Kit leads, torn off the dais', (0.0, top + 2.0, 8.0), ('rings_taken', 1.2), seconds=(1.6, 2.4), rattle=1.0, shake=0.06, spin=600.0, stretch=3.0)
    model(s, 'Kit leads and pickups', leads, 'KitLeads.obj')
    glow(s, 'Drilled loonie on the hat stand', off_the_dais('Loonie', (-0.95, top + 0.95, 6.55), 7.4), 'HatLoonie.obj', GOLD, 1.5, (-0.95, top + 0.95, 6.55), (0, 20, 0))
    model(s, 'One plain music stand', off_the_dais('Music stand', (1.75, top + 0.8, 6.6), 1.4), 'MusicStand.obj', (1.75, top, 6.6), (0, -25, 0))
    # (The lamp goes with the Hall: lit and alone on the raft it was a stage light left hanging in
    # the fall, and torn off later, one flying through it.)
    dress = wreck.tear(stays, 'Rehearsal lamp, torn off the dais', (-1.9, top + 1.0, 8.1), ('hall_torn', 1.6), seconds=(1.6, 2.4), rattle=1.0, shake=0.06, spin=600.0, stretch=3.0)
    model(s, 'Rehearsal lamp', dress, 'RehearsalLamp.obj', (-1.9, top, 8.1), (0, 30, 0))
    glow(s, 'Rehearsal lamp shade', dress, 'LampShade.obj', (1.0, 0.7, 0.36), 5.0, (-1.9, top, 8.1), (0, 30, 0))
    s.light('Rehearsal lamp glow', dress, (-1.75, top + 1.7, 7.75), 'Point', (1.0, 0.66, 0.36), 38.0, 5.5)
    podium_at = (7.2, pr.STAGE_H, 7.0)
    stand_y = pr.STAGE_H + 0.32
    # (The conductor and the podium go with the house when the Hall is torn.)
    dress = wreck.tear(stays, 'The conductor, taken', (7.2, stand_y + 0.9, 7.0), ('hall_torn', 0.7), seconds=(2.0, 2.6), rattle=0.5, spin=500.0, stretch=3.0)
    model(s, 'Conductor podium', dress, 'ConductorPodium.obj', podium_at, (0, 73, 0))
    before = s.story('Conductor at the desk', dress, 'third_ring_locked', False, 0.6, (7.2, stand_y, 7.0))
    model(s, 'Conductor, baton up', before, 'Conductor_up.obj', (7.2, stand_y, 7.0), (0, 73, 0))
    back = s.story('Conductor steps back', dress, 'third_ring_locked', True, 0.6, (7.45, stand_y, 7.25))
    back2 = s.story('...until the fourth', back, 'fourth_ring_charged', False, 0.6, (7.45, stand_y, 7.25))
    model(s, 'Conductor, listening', back2, 'Conductor_down.obj', (7.45, stand_y, 7.25), (0, 73, 0))
    turn = s.story('Conductor turns to the drummer', dress, 'fourth_ring_charged', True, 0.6, (7.2, stand_y, 7.0))
    model(s, 'Conductor, cueing the drummer', turn, 'Conductor_point.obj', (7.2, stand_y, 7.0), (0, 94, 0))
    dress = stays
    for i, (x, z, yaw) in enumerate(((-6.4, 2.0, 20), (6.0, 2.2, -20))):
        s.prop(f'Wedge {i+1}', off_the_dais(f'Wedge {i+1}', (x, pr.STAGE_H + 0.2, z), 4.0 + 0.9 * i), 'Assets/Models/Venue/Wedge.obj', (x, pr.STAGE_H, z), yaw + 180)
    rig = off_the_dais('Bass rig', (5.6, pr.STAGE_H + 0.6, 6.6), 6.2)
    s.prop('Bass rig', rig, 'Assets/Models/Venue/GuitarCab.obj', (5.6, pr.STAGE_H, 6.6), 190)
    s.prop('Bass head', rig, 'Assets/Models/Venue/AmpHead.obj', (5.6, pr.STAGE_H + 0.75, 6.6), 190)
    rig = off_the_dais('Guitar rig', (-5.4, pr.STAGE_H + 0.6, 6.4), 5.3)
    s.prop('Guitar rig', rig, 'Assets/Models/Venue/GuitarCab.obj', (-5.4, pr.STAGE_H, 6.4), 170)
    s.prop('Guitar head', rig, 'Assets/Models/Venue/AmpHead.obj', (-5.4, pr.STAGE_H + 0.75, 6.4), 170)
    # Contact's own: the ring drive desk at the front of the stage, where the singer stands for
    # the song with nothing to sing after its opening lines (story_event_horizon_desk).
    desk_cams = s.group('Camera positions, the desk and the opening', place)
    dk.build(s, wreck, stays, desk_cams, glow, model)
    rug = wreck.tear(stays, 'Drum rug, torn off the riser', (0, top + 0.05, 6.9), ('horizon', 9.5), seconds=(1.6, 2.2), rattle=0.6, shake=0.04, spin=500.0, stretch=3.0, size=1.6)
    s.prop('Drum rug', rug, 'Assets/Models/Venue/DrumRug.obj', (0, top + 0.005, 6.9), 0, 0.9)

    # ---- house lights (go down when the hole fills the window) -----------------------------
    houselit = s.story('House lights', house, 'fourth_ring_charged', False, 3.0, (0, 8, -2))
    for i in range(12):
        th = -180 + i * 30 + 15
        if abs(th) < pr.WINDOW_HALF:
            continue
        p = pr.at(th, pr.HALL_R - 0.9, 6.6)
        s.box(f'Sconce {i+1}', houselit, p, (0.5, 0.7, 0.5), WARM, emissive=WARM, emissive_intensity=4.0,
              shadows=False, shape='Sphere')
        s.light(f'Sconce light {i+1}', houselit, pr.at(th, pr.HALL_R - 2.0, 6.0), 'Point', WARM, 140.0, 11.0)
    s.light('Hall glow', houselit, (0, 22, -6), 'Point', (0.55, 0.6, 0.9), 900.0, 40.0)
    oculus = wreck.tear(house, 'Oculus lamps, torn off', (0.0, pr.OCULUS_Y - 0.7, -2.0), ('tearing', 1.2), spin=200.0)
    for i, th in enumerate((-135, -90, -45, 0, 45, 90, 135, 180)):
        s.box(f'Oculus lamp {i+1}', oculus, pr.at(th, pr.OCULUS_R, pr.OCULUS_Y - 0.7), (0.6, 0.3, 0.6),
              (0.7, 0.85, 1.0), emissive=(0.7, 0.85, 1.0), emissive_intensity=3.0, shadows=False)

    # ---- show lights ------------------------------------------------------------------------
    # The rig hangs from the dome and the walls: when Contact tears those away (tearing) it goes
    # dark with them, for good. Nothing of it is left to light the band in the hole, or to glow
    # in the haze where a lamp was, hanging in the sky. From there the band is lit by the fall's
    # own light, which shows no lamp (by.dark_light).
    rig = s.story('The Hall\'s rig', lamps, 'tearing', False, 2.5)

    def spot(n, pos, to, color, power, reach, inner, outer, role='Static', group=0):
        s.light(n, rig, pos, 'Spot', color, power, reach, rot=look_rotation(pos, to), inner=inner,
                outer=outer, show=role, group=group)
    # The hole's own light and the stars' go out as the band goes through the horizon. (Hidden, not
    # culled: this is the venue's only directional light, and switched off the renderer would
    # light the scene with a daylight sun of its own.)
    outside = s.story('Light from outside', lamps, 'wormhole', False, 1.5)
    s.light('Accretion light', outside, HOLE, 'Directional', (1.0, 0.72, 0.5), 0.9,
            rot=look_rotation(HOLE, (0, 0, 4)), shadows=True, show='Static')
    s.light('Starlight fill', outside, (0, 30, -10), 'Point', (0.5, 0.6, 1.0), 500.0, 45.0, show='Static', fog=0.0)
    for i, x in enumerate((-9, -5, -1.5, 1.5, 5, 9)):
        spot(f'Front wash {i+1}', (x, 13, -7), (x * 0.5, 1.0, 5), (0.75, 0.8, 1.0), 2600, 30, 20, 40, 'Wash', i % 3)
    for i, x in enumerate((-6, -2, 2, 6)):
        spot(f'Back wash {i+1}', (x, 11, 15), (x * 0.6, 0.8, 4), (1.0, 0.7, 0.4), 1600, 22, 22, 42, 'Wash', (i + 1) % 3)
    for i, (n, to) in enumerate((('Drummer', (0, 1.9, 7.6)), ('Vocals', (0, 1.6, 2.6)), ('Guitar', (-4.2, 1.6, 5.0)),
                                 ('Bass', (4.2, 1.6, 5.0)), ('Keys', (-7.0, 1.6, 6.8)))):
        spot(f'Follow spot / {n}', (to[0] * 0.3, 16, -14), to, (1.0, 0.95, 0.88), 4200, 40, 4, 7, 'Spot', i)
    for i in range(8):
        x = -8.4 + i * 2.4
        z = 6 + math.sqrt(max(0, pr.STAGE_R ** 2 - x ** 2)) - 0.6
        spot(f'Rim beam {i+1}', (x, pr.STAGE_H + 0.2, z), (x * 2.2, 30, z + 6), (0.85, 0.6, 1.0) if i % 2 else (1.0, 0.75, 0.35),
             3000, 40, 3, 6, 'Beam', i % 2)
    for i, x in enumerate((-8.2, 8.2)):
        spot(f'Blinder {i+1}', (x, 3.0, 12.0), (x * 0.3, 2.0, -12), WARM, 1800, 30, 25, 50, 'Blinder', i)
    for i, x in enumerate((-12.0, 12.0)):
        s.light(f'Strobe {i+1}', rig, (x, 9.0, 11.0), 'Point', (0.9, 0.95, 1.0), 1500.0, 30.0, show='Strobe', group=i)
    s.light('Band key', rig, (0, 7, -2), 'Point', (0.95, 0.88, 0.8), 160.0, 18.0, show='Static')
    falling = s.story('Light on the band, falling', place, 'tearing', True, 2.5, unless='last_light')
    by.dark_light(s, 'Fall key', falling, (-4.5, 7.0, -5.0), 'Point', (1.0, 0.86, 0.72), 520.0, 22.0)
    by.dark_light(s, 'Fall fill', falling, (5.5, 4.0, -3.0), 'Point', (0.7, 0.76, 1.0), 240.0, 20.0)

    # ---- markers ---------------------------------------------------------------------------
    # (Contact's ride_ story flags shake the room, harder and harder, until the band is through the horizon.)
    s.info(marks, 'The Drummer Hall of Fame at the Event Horizon', 'Drumsmith', room_back=-28, room_ceiling=46,
           half_width=26, desk_z=-21, ambient=(0.004, 0.005, 0.012), fog_color=(0.012, 0.011, 0.024), haze=0.1)
    s.spot(marks, 'Drummer', (0, top, 7.9))
    s.spot(marks, 'Bass', (4.2, pr.STAGE_H, 5.0), -12)
    s.spot(marks, 'Guitar', (-4.2, pr.STAGE_H, 5.0), 12)
    s.spot(marks, 'Vocals', (0, pr.STAGE_H, 2.6))
    # ...and for Contact, at the desk: no mic stand or wedges, hands on its controls.
    s.spot(marks, 'Vocals', dk.SINGER, gear=False, flag=dk.FLAG, station=True)
    s.spot(marks, 'Keys', (-7.0, pr.STAGE_H, 6.8), 28)
    for name, c, w, dpt, n, kind, y in (
            ('Inductees, front rows', (0, 0, -6.5), 15, 4.0, 60, 'Posed', 0.0),
            ('Gala floor', (0, 0, -14.0), 24, 10.0, 170, 'Mob', 0.0),
            ('Gala floor, sides', (0, 0, -21.5), 18, 4.5, 50, 'Mob', 0.0),
            ('Left gallery, low', (-18.6, 0, -7.5), 1.8, 16, 26, 'Mob', 3.2),
            ('Left gallery, high', (-20.6, 0, -7.5), 1.8, 15, 24, 'Mob', 4.0),
            ('Right gallery, low', (18.6, 0, -7.5), 1.8, 16, 26, 'Mob', 3.2),
            ('Right gallery, high', (20.6, 0, -7.5), 1.8, 15, 24, 'Mob', 4.0)):
        yaw = 0.0
        s.crowd(name, marks, (c[0], y, c[2]), w, dpt, n, 0.5, yaw, kind)
    # The Hall's cameras stand in the Hall's place: the director has them only while it is there.
    cams = s.group('Camera positions', place)
    for tag, kind, eye, aim, fov in by.HALL_CAMERAS:
        s.camera_spot(tag, cams, eye, aim, kind, fov, tag)
    for i, (eye, aim, fov) in enumerate((
            ((-3.0, 1.7, -24.0), (0, 3.0, 0), 66), ((-2.2, 1.75, -19.0), (0, 4.0, 4), 64),
            ((-1.4, 1.8, -14.0), (0, 8.0, 8), 62), ((-0.8, 1.9, -10.0), (0, 13.0, 11), 60),
            ((0.0, 2.1, -7.6), (0, 2.0, 6), 58))):
        s.camera_spot(f'Arrival {i+1:02}', cams, eye, aim, 'Custom', fov, f'arrival/{i+1:02}')
    # Beyond the drive rings, the window gets a clear view of the disk as it grows.
    s.camera_spot('Observation window', cams, (3.8, 15.6, 24.4), HOLE, 'Custom', 72, 'story/fourth_ring_charged')

    # ---- Contact: into the hole, the wormhole, the multiverse (story_event_horizon_beyond) --
    by.debris(s, place, HOLE)
    by.glare(s, place, HOLE)
    by.disk(s, place)
    # The Hall coming apart, a shot to each stage of it (by.STORY_SHOTS): the tremor's from outside.
    by.story_shots(s, cams)
    # Through the horizon: the hole's black takes the sky, and from inside the last of the light closes.
    by.crossing(s, place, cams, HOLE)
    by.wormhole(s, root)
    by.multiverse(s, root, VID)
    return s


def main():
    scene = build()
    scene.write(os.path.join(FOLDER, f'{VID}.lvl'))
    preview = 'Preview.jpg' if os.path.exists(os.path.join(FOLDER, 'Preview.jpg')) else None
    write_venue_json(FOLDER, 'The Drummer Hall of Fame at the Event Horizon', f'{VID}.lvl', preview=preview,
                     ambience='Assets/Sounds/crowd.mp3')
    print(f'{len(scene.entities)} entities in {VID}')


if __name__ == '__main__':
    main()
