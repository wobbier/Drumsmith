"""Bake the shipped Free Bird descent into a Blender blocking scene.

blender -b --factory-startup -P Art/Venues/StoryHell/build_layout.py -- /path/to/Descent.blend

Uses the section times in story_afterlife_circles, the game manifest, level and motion
clips. One frame per 1/30 s starting with the road impact. See REPORT.md for omissions.
"""
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Euler, Quaternion, Vector

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / 'Tools/Venues'))
import story_afterlife_circles as circles
from story_afterlife_mesh import PALETTE, ink_uv

ASSETS = ROOT / 'Mods/Campaign/Assets'
VENUE = ASSETS / 'Venues/StoryHell'
FPS = 30


def read(path):
    return json.loads(path.read_text(encoding='utf-8'))


def timeline():
    show = next(s for s in read(ASSETS / 'Progression/Story.json')['ProposedSets'] if s['Id'] == 'highway-afterlife')
    song = next(s for s in show['Songs'] if s['Venue'] == 'StoryHell' and s['Title'] == 'Free Bird')
    times = {}
    for moment in song['Moments']:
        cue = moment['Cue'].split('|')[0]
        if not cue.startswith('section:gtr_solo'):
            continue
        section = cue[8:].split('+')[0].split('-')[0]
        if section in circles.SECTIONS:
            at = circles.SECTIONS[section] + float(cue[8 + len(section):] or 0)
            times.update((flag, at) for flag in moment['Flags'])
    return times


def xyz(p):
    # Venue +Z goes into the screen. Blender's +Z is up.
    return Vector((p[0], p[2], p[1]))


def turn(q):
    # Swapping up and forward reverses the rotation axis.
    x, y, z, w = q
    return Quaternion((w, -x, -z, -y))


def key(obj, prop, value, frame):
    setattr(obj, prop, value)
    obj.keyframe_insert(data_path=prop, frame=frame)


def curves(ob, prop, samples):
    """Populate whole channels at once. Inserting keys individually would
    update the dependency graph for every joint on every frame."""
    ad = ob.animation_data_create()
    if not ad.action:
        ad.action = action = bpy.data.actions.new(ob.name)
        ad.action_slot = action.slots.new('OBJECT', ob.name)
        strip = action.layers.new('Motion').strips.new(type='KEYFRAME')
        strip.channelbag(ad.action_slot, ensure=True)
    bag = ad.action.layers[0].strips[0].channelbag(ad.action_slot)
    linear = bpy.types.Keyframe.bl_rna.properties['interpolation'].enum_items['LINEAR'].value
    for i in range(len(samples[0][1])):
        curve = bag.fcurves.new(prop, index=i)
        curve.keyframe_points.add(len(samples))
        curve.keyframe_points.foreach_set('co', [n for f, v in samples for n in (f, v[i])])
        curve.keyframe_points.foreach_set('interpolation', [linear] * len(samples))
        curve.update()


def collection(name):
    group = bpy.data.collections.new(name)
    scene.collection.children.link(group)
    return group


def add(group, name, data=None, parent=None):
    ob = bpy.data.objects.new(name, data)
    group.objects.link(ob)
    ob.parent = parent
    if not data:
        ob.empty_display_size = 0.25
    return ob


def material(name, rgb):
    if name not in bpy.data.materials:
        mat = bpy.data.materials.new(name)
        mat.diffuse_color = (*rgb, 1)
    return bpy.data.materials[name]


def model(path, wall):
    # These OBJs have one object, triangular faces and one palette swatch per face.
    if path.stem in bpy.data.meshes:
        return bpy.data.meshes[path.stem]
    mesh = bpy.data.meshes.new(path.stem)
    vertices, faces, swatches, indices = [], [], [], []
    for line in path.read_text().splitlines():
        if line.startswith('v '):
            x, y, z = map(float, line.split()[1:])
            vertices.append((x, -z, y))
        elif line.startswith('vt '):
            uv = tuple(map(float, line.split()[1:]))
            swatches.append(inks.get(uv, wall))
        elif line.startswith('f '):
            parts = [v.split('/') for v in line.split()[1:]]
            faces.append(tuple(int(v[0]) - 1 for v in parts))
            indices.append(swatches[int(parts[0][1]) - 1] if wall is None else wall)
    mesh.from_pydata(vertices, [], faces)
    slots = {mat: i for i, mat in enumerate(dict.fromkeys(indices))}
    for mat in slots:
        mesh.materials.append(mat)
    mesh.polygons.foreach_set('material_index', [slots[m] for m in indices])
    return mesh


def sample(track, frame):
    keys = track['Keys']
    a = keys[0]
    for b in keys[1:]:
        if frame <= b['Frame']:
            t = max(0, (frame - a['Frame']) / (b['Frame'] - a['Frame']))
            if a['Interpolation'] == 'SmoothStep':
                t = t * t * (3 - 2 * t)
            if track['Property'] == 'Rotation':
                return turn(a['Value']).slerp(turn(b['Value']), t)
            return xyz(a['Value']).lerp(xyz(b['Value']), t)
        a = b
    return (turn if track['Property'] == 'Rotation' else xyz)(a['Value'])


# Repeated periods share the same action so scrubbing a row of linked
# meshes does not require a separate bake of every copy.
actions = {}


def shared(ob, identity):
    if identity in actions:
        ob.animation_data_create()
        ob.animation_data.action, ob.animation_data.action_slot = actions[identity]
        return True
    return False


def remember(ob, identity):
    actions[identity] = ob.animation_data.action, ob.animation_data.action_slot


def beat(f):
    # The reference performance is a steady 120 bpm. The game uses the chart.
    return seconds(f) * 2


def pulse(ob, marker, k):
    if marker.get('Trigger', 'Beat') != 'Beat':
        return
    offset, angles = marker['Offset'], marker.get('Turn', (0, 0, 0))
    if not any(offset) and not any(angles):
        return
    p, q = ob.location.copy(), ob.rotation_quaternion.copy()
    identity = (k, json.dumps(marker), tuple(p) if any(offset) else (), tuple(q) if any(angles) else ())
    if shared(ob, identity):
        return
    stop = min(times['landed'], boundaries[k + 1] + circles.TRAVEL)
    locations, rotations = [], []
    for f in range(frame(boundaries[k]), frame(stop)+1):
        u = ((beat(f) - marker.get('Phase', 0)) / marker.get('Every', 1)) % 1
        g = max(0., (u - .8) * 5)
        amount = max(math.exp(-4*u), g*g*(3-2*g))
        if marker.get('Sway'):
            amount = math.sin(math.tau * u)
        elif marker.get('Sharp'):
            amount = math.exp(-5*u)
        if any(offset):
            locations.append((f, p + amount * xyz(offset)))
        if any(angles):
            r = Euler([math.radians(x)*amount for x in angles]).to_quaternion()
            rotations.append((f, q @ turn((r.x, r.y, r.z, r.w))))
    if locations:
        curves(ob, 'location', locations)
    if rotations:
        curves(ob, 'rotation_quaternion', rotations)
    remember(ob, identity)


def animate(sequence, story, k, marker):
    clip = read(ASSETS.parent / sequence['Clip'])
    tracks = {b['Slot']: objects[b['Target']] for b in sequence['Bindings']}
    start = times.get(story.get('Flag'), boundaries[k])
    stop = min(times['landed'], boundaries[k + 1] + circles.TRAVEL) if k else times['landed']
    # The two exposed ends move on their common lift. The loop holds at both ends.
    if story.get('Rush'):
        # The throat under the road never resumes before it is out of view.
        start = boundaries[max(k, 1)] + circles.TRAVEL
        stop = max(start, boundaries[k + 1])
    sync = marker.get('SyncSequence', False)
    seen = {}
    for track in clip['Tracks']:
        slot = track['Binding']
        ob = tracks[slot]
        identity = (k, sequence['Clip'], slot, sequence['Speed'], start, marker.get('Phase') if sync else None)
        if slot not in seen:
            seen[slot] = shared(ob, identity)
        if seen[slot]:
            continue
        prop = {'Position': 'location', 'Rotation': 'rotation_quaternion', 'Scale': 'scale'}[track['Property']]
        duration = clip['DurationFrames']
        samples = []
        for f in range(max(1, frame(start) - 1), min(scene.frame_end, frame(stop) + 1) + 1):
            elapsed = max(0, min(stop, seconds(f)) - start) * clip['FrameRate']
            if sync:
                elapsed = (beat(f) - marker.get('Phase', 0)) / marker.get('Every', 1) * duration
            elif sequence['PlayOnStart']:
                elapsed = seconds(f) * clip['FrameRate'] * sequence['Speed']
            at = elapsed % duration if sequence['Loop'] else min(duration, elapsed)
            samples.append((f, sample(track, at)))
            if not sequence['Loop'] and at == duration:
                break
        curves(ob, prop, samples)
        remember(ob, identity)


def scenery():
    groups, clips = {}, []
    for e in entities:
        name, parent = e['Name'], e.get('Parent')
        if name == 'The fall':
            k = 0
        elif parent in objects:
            k = groups[parent]
        else:
            continue
        if name.startswith('Circle ') and ': ' in name:
            k = int(name.split(':')[0].split()[1])
        parts = {c['Type']: c for c in e['Components']}
        if parts.get('VenueMood', {}).get('Show') == 'Bad' or name.endswith(', its air'):
            continue
        tr, story = parts['Transform'], parts.get('VenueStory', {})
        mesh = None
        if 'Model' in parts:
            path = ASSETS.parent / parts['Model']['ModelPath']
            if path.stem == 'GlowCard':
                continue
            mesh = model(path, wall_materials[k] if name in ('Walls', 'Shaft') else None)
        ob = add(groups_by_circle[k], name, mesh, objects.get(parent))
        objects[e['GUID']], groups[e['GUID']] = ob, k
        ob['venue_guid'] = e['GUID']
        if mesh:
            ob['venue_model'] = parts['Model']['ModelPath']
        if story:
            ob['venue_cue'] = story['Flag']
        if 'Sequence' in parts:
            ob['venue_clip'] = parts['Sequence']['Clip']
        for marker in ('VenueBeat', 'VenueMood'):
            if marker in parts:
                ob[marker] = json.dumps({key: v for key, v in parts[marker].items() if key != 'Type'})
        ob.location = xyz(tr['Position'])
        ob.rotation_mode = 'QUATERNION'
        q = Euler([math.radians(x) for x in tr['Rotation']]).to_quaternion()
        ob.rotation_quaternion = turn((q.x, q.y, q.z, q.w))
        ob.scale = xyz(tr['Scale'])
        if 'Sequence' in parts:
            clips.append((parts['Sequence'], story, k, parts.get('VenueBeat', {})))
        if 'VenueBeat' in parts:
            pulse(ob, parts['VenueBeat'], k)
        if story.get('Mode', 'Show') == 'Show' and story:
            when = frame(times[story['Flag']])
            show = tuple(ob.scale)
            hide = (0, 0, 0)
            for f, scale in ((when - 1, hide), (when, show)):
                key(ob, 'scale', scale if story['WhenSet'] else (show if f < when else hide), f)
    for clip in clips:
        animate(*clip)
    floor = add(groups_by_circle[0], 'Island • contact', model(VENUE / 'Models/Set/IslandFrost.obj', None))
    key(floor, 'scale', (0, 0, 0), scene.frame_end - 1)
    key(floor, 'scale', (1, 1, 1), scene.frame_end)


def band_marks(group):
    for e in entities:
        spot = next((c for c in e['Components'] if c['Type'] == 'VenueSpot'), None)
        if not spot:
            continue
        role = spot['Member']
        hips = add(group, role)
        hips.location = xyz(e['Components'][0]['Position'])
        tilt = {'Drummer': 158, 'Guitar': 163, 'Bass': 169, 'Vocals': 174}[role]
        blend = times['landed'] - times['band_playing']
        for f in range(frame(times['band_playing']) - 1, scene.frame_end + 1):
            u = max(0, min(1, (times['landed'] - seconds(f)) / blend))
            u = u*u*(3 - 2*u)
            key(hips, 'location', (hips.location.x, hips.location.y, 1 + 1.2*u), f)
            key(hips, 'rotation_euler', (-math.radians(tilt)*u, 0, 0), f)
        for part, pos, scale in [('Head', (0, 0, .63), (.14, .15, .18)),
                                 ('Torso', (0, 0, .23), (.23, .15, .38)),
                                 ('Left arm', (-.26, 0, .12), (.07, .08, .35)),
                                 ('Right arm', (.26, 0, .12), (.07, .08, .35)),
                                 ('Left leg', (-.11, 0, -.5), (.1, .13, .5)),
                                 ('Right leg', (.11, 0, -.5), (.1, .13, .5))]:
            bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2)
            ob = bpy.context.object
            ob.name, ob.parent, ob.location, ob.scale = role + ' ' + part, hips, pos, scale
            scene.collection.objects.unlink(ob)
            group.objects.link(ob)
            ob.data.materials.append(material('Ghost band', (.46, .9, 1.)))
        if role == 'Drummer':
            bpy.ops.mesh.primitive_cylinder_add(radius=.34, depth=.5)
            drum = bpy.context.object
            drum.name, drum.parent = 'Kick reference', hips
            drum.location, drum.rotation_euler.x = (0, -.8, -.66), math.pi/2
            scene.collection.objects.unlink(drum)
            group.objects.link(drum)
            drum.data.materials.append(material('Kick', (.13, .55, .85)))


def view(points, share, linear):
    # Director::Framing::Story interpolates the unit forward vector, not the aim point.
    u = (share if linear else share*share*(3 - 2*share)) * (len(points) - 1)
    i = min(int(u), len(points) - 2)
    t = u - i
    a, b = points[i:i+2]
    if len(points) == 2:
        return a.lerp(b, t)
    p = points[i-1] if i else (2*a-b if linear else a)
    q = points[i+2] if i+2 < len(points) else (2*b-a if linear else b)
    return a + .5*t*((b-p) + t*((2*p-5*a+4*b-q) + t*(3*(a-b)+q-p)))


def cameras(group):
    paths, shots = {}, []
    for e in entities:
        spot = next((c for c in e['Components'] if c['Type'] == 'VenueCameraSpot'), None)
        if not spot:
            continue
        tag = spot['Tag'].split('/')
        if tag[0] != 'story' or tag[1] not in times or not times['fell'] <= times[tag[1]] <= times['landed']:
            continue
        name, kind = tag[1:3]
        tr = e['Components'][0]
        forward = Euler([math.radians(x) for x in tr['Rotation']]).to_matrix() @ Vector((0, 0, 1))
        point = Vector((*xyz(tr['Position']), *xyz(forward), spot['FieldOfView']))
        order = 100 if kind == 'end' else int(kind[1:]) if kind.startswith('w') else 0
        paths.setdefault(name, {})[order] = point
        if not order:
            shots.append((times[name], name, float(kind), tag))
    cam = add(group, 'Free Bird • 16 by 9 • highway up', bpy.data.cameras.new('Descent'))
    scene.camera = cam
    cam.data.sensor_fit = 'VERTICAL'
    cam.data.clip_end = 400
    cam.rotation_mode = 'QUATERNION'
    last = None
    locs, rots = [], []
    for f in range(1, scene.frame_end + 1):
        now = seconds(f)
        live = [s for s in shots if s[0] <= now < s[0] + s[2]]
        if live:
            start, name, hold, tag = max(live)
            points = [v for _, v in sorted(paths[name].items())]
            point = view(points, (now-start)/hold, 'lin' in tag)
            eye, aim, fov = Vector(point[:3]), Vector(point[3:6]), point[6]
            side = int('leadr' in tag) - int('leadl' in tag)
            lead = math.atan(.6 * math.tan(math.radians(fov/2)) * 16/9)
            aim.rotate(Euler((0, 0, side * lead)))
        else:
            name = 'Director • wide reference'
            eye, aim, fov = Vector((0, -6, 4)), Vector((0, 9, -2)), 58
        if name != last:
            if not name.startswith('circle_'):
                scene.timeline_markers.new(name, frame=f)
            last = name
        locs.append((f, eye))
        rots.append((f, aim.to_track_quat('-Z', 'Y')))
        key(cam.data, 'lens', cam.data.sensor_height / (2 * math.tan(math.radians(fov/2))), f)
    curves(cam, 'location', locs)
    curves(cam, 'rotation_quaternion', rots)


def seconds(f):
    return times['fell'] + (f-1)/FPS


def frame(at):
    return 1 + math.ceil((at - times['fell'])*FPS - 1e-7)


def previews(folder):
    folder.mkdir(parents=True, exist_ok=True)
    scene.render.resolution_percentage = 40
    scene.render.image_settings.file_format = 'JPEG'
    scene.render.image_settings.quality = 90
    for i, (name, *_) in enumerate(circles.CIRCLES, 1):
        shot = f'in_circle_{i}' + ('_b' if i in (3, 4, 5, 7) else '')
        scene.frame_set(frame(times[shot]) + FPS)
        scene.render.filepath = str(folder / (name + '.jpg'))
        bpy.ops.render.render(write_still=True)


if __name__ == '__main__':
    target = Path(sys.argv[sys.argv.index('--')+1]).resolve()
    if target.exists():
        raise FileExistsError(target)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.edit.keyframe_new_interpolation_type = 'LINEAR'
    scene = bpy.context.scene
    scene.name = 'Free Bird • the nine circles'
    scene.render.fps = FPS
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.render.engine = 'BLENDER_WORKBENCH'
    scene.display.shading.color_type = 'MATERIAL'
    scene.display.shading.show_cavity = True
    scene.display.shading.cavity_type = 'WORLD'
    scene.unit_settings.system = 'METRIC'
    entities = read(VENUE / 'StoryHell.lvl')['Entities']
    times = timeline()
    boundaries = [times['fell']] + [times[circles.flag(k)] for k in range(1,10)] + [times['landed']]
    scene.frame_end = frame(times['landed'])
    scene.timeline_markers.new('band_playing', frame=frame(times['band_playing']))
    groups_by_circle = [collection('00  Shaft')]
    wall_materials = [material('Shaft', (.10, .05, .04))]
    for i, (name, *_) in enumerate(circles.CIRCLES, 1):
        groups_by_circle.append(collection(f'{i:02d}  {name}'))
        wall_materials.append(material(name, tuple(v*.22 for v in circles.LOOKS[i-1][5])))
        scene.timeline_markers.new(f'{i:02d}  {name}', frame=frame(boundaries[i]))
    inks = {tuple(round(v, 5) for v in ink_uv(ink)): material(ink, rgb) for ink, rgb in PALETTE.items()}
    objects = {}
    scenery()
    band_marks(collection('10  Band • scale proxies'))
    cameras(collection('11  Camera'))
    scene.frame_set(frame(times['in_circle_1'] + 1))
    bpy.ops.object.select_all(action='DESELECT')
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.overlay.show_overlays = False
            space.shading.color_type = 'MATERIAL'
            space.region_3d.view_perspective = 'CAMERA'
            space.clip_end = 1000
    bpy.ops.wm.save_as_mainfile(filepath=str(target), compress=True)
    if '--previews' in sys.argv:
        previews(target.parent / 'Previews')
