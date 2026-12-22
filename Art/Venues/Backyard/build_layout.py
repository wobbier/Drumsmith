"""Rebuild the editable Backyard set from the generated level, OBJs and motion clips.

blender -b -t 3 --factory-startup -P Art/Venues/Backyard/build_layout.py -- /tmp/Backyard.blend

The 16-beat rehearsal runs at 120 bpm. Frame 0 is the back gate composition.
The game's reactive lighting, screens, particles and live players are references here.
"""
from functools import lru_cache
import json
import math
from pathlib import Path
import random
import sys

import bpy
import bmesh
from mathutils import Euler, Quaternion, Vector


ROOT = Path(__file__).resolve().parents[3]
YARD = ROOT / 'Assets/Venues/Backyard'
PEOPLE = ROOT / 'Assets/Models/People/Crowd'
GEAR = ROOT / 'Assets/Models/Instruments'
FPS = 30
BEAT = FPS / 2
ENTITIES = json.loads((YARD / 'Backyard.lvl').read_text())['Entities']
STEPS = sum(c['Type']=='VenueCameraSpot' and c['Tag'].startswith('arrival/')
            for e in ENTITIES for c in e['Components'])
PEAK_START = 1 + round(FPS * (1.05 * (STEPS - 1) + 2.2925))
END = PEAK_START - 1 + int(16 * BEAT)


def xyz(v):
    return Vector((v[0], v[2], v[1]))


def turn(v):
    # Swapping venue up and forward reverses the rotation axis.
    x, y, z, w = v
    return Quaternion((w, -x, -z, -y))


def angles(degrees):
    q = Euler(tuple(map(math.radians, degrees))).to_quaternion()
    return turn((q.x, q.y, q.z, q.w))


def group(name, parent=None):
    c = bpy.data.collections.new(name)
    (parent or scene.collection).children.link(c)
    return c


def add(collection, name, data=None, parent=None, pos=(0, 0, 0), rot=(0, 0, 0)):
    obj = bpy.data.objects.new(name, data)
    collection.objects.link(obj)
    obj.parent = parent
    obj.location = xyz(pos)
    obj.rotation_mode = 'QUATERNION'
    obj.rotation_quaternion = angles(rot)
    obj.empty_display_size = .15
    return obj


@lru_cache(None)
def material(name, rgb, texture=None, emission=(0, 0, 0), power=0, rough=.83, metal=0):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    nodes = mat.node_tree.nodes
    shader = nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value = (*rgb, 1)
    shader.inputs['Metallic'].default_value = metal
    shader.inputs['Roughness'].default_value = rough
    shader.inputs['Emission Color'].default_value = (*emission, 1)
    shader.inputs['Emission Strength'].default_value = power
    if texture:
        tex = nodes.new('ShaderNodeTexImage')
        tex.image = bpy.data.images.load(str(texture), check_existing=True)
        tex.interpolation = 'Closest'
        tex.location = (-520, 340)
        nodes.active = tex
        mat.node_tree.links.new(tex.outputs['Color'], shader.inputs['Base Color'])
    return mat


@lru_cache(None)
def library(path):
    definitions = {}
    for line in path.read_text().splitlines():
        if line.startswith('newmtl '):
            current = definitions[line[7:].strip()] = {}
        elif line.startswith('Kd '):
            current['rgb'] = tuple(map(float, line.split()[1:4]))
        elif line.startswith('map_Kd '):
            current['texture'] = (path.parent / line[7:].strip()).resolve()
    return {name: material(params['texture'].stem if 'texture' in params else name, **params)
            for name, params in definitions.items()}


@lru_cache(None)
def model(path):
    """Keep object pivots, material boundaries and face-corner UVs. Link repeat meshes."""
    mesh = bpy.data.meshes.new(path.stem)
    verts, faces, uvs, corners, materials = [], [], [], [], []
    # Runtime OBJs have a reflected Z and reversed winding for Assimp. The
    # complete drumkit is an authoring export in the band's local coordinates.
    source = path == GEAR / 'Drumkit/Drumkit.obj'
    for line in path.read_text().splitlines():
        if line.startswith('v '):
            x, y, z = map(float, line.split()[1:4])
            verts.append((x, z if source else -z, y))
        elif line.startswith('vt '):
            uvs.append(tuple(map(float, line.split()[1:3])))
        elif line.startswith('mtllib '):
            lookup = library(path.parent / line[7:].strip())
        elif line.startswith('usemtl '):
            mat = lookup[line[7:].strip()]
        elif line.startswith('f '):
            indices = [k.split('/') for k in line.split()[1:]]
            if source:
                indices.reverse()
            faces.append([int(k[0]) - 1 for k in indices])
            if not source:
                for k in indices:
                    corners.extend(uvs[int(k[1]) - 1] if len(k) > 1 and k[1] else (0, 0))
            materials.append(mat)
    mesh.from_pydata(verts, [], faces)
    slots = dict.fromkeys(materials)
    for i, mat in enumerate(slots):
        slots[mat] = i
        mesh.materials.append(mat)
    mesh.polygons.foreach_set('material_index', [slots[m] for m in materials])
    if corners:
        mesh.uv_layers.new().uv.foreach_set('vector', corners)
    mesh.update()
    return mesh


@lru_cache(None)
def primitive(shape):
    mesh = bpy.data.meshes.new(shape)
    bm = bmesh.new()
    if shape == 'Cube':
        bmesh.ops.create_cube(bm, size=2)
    elif shape == 'Sphere':
        bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1)
    elif shape == 'Cylinder':
        bmesh.ops.create_cone(bm, cap_ends=True, segments=12, radius1=1, radius2=1, depth=2)
    else:
        raise ValueError(shape)
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(None)
    return mesh


def finish(obj, part, index=0):
    obj.visible_shadow = part.get('CastShadows', True)
    if 'Material' in part:
        m = part['Material']
        slot = obj.material_slots[index]
        slot.link = 'OBJECT'
        slot.material = material(obj.data.name, tuple(m.get('DiffuseColor', (1, 1, 1))), None,
                                 tuple(m.get('EmissiveColor', (0, 0, 0))), m.get('EmissiveIntensity', 1),
                                 m.get('Roughness', .85), m.get('Metallic', 0))


def lamp(name, spec, role):
    typ = {'Directional': 'SUN', 'Point': 'POINT', 'Spot': 'SPOT'}[spec['LightType']]
    light = bpy.data.lights.new(name, typ)
    light.color = spec['Color']
    # Match the warm base of the show, holding the cued rig at rehearsal levels.
    gain = {'Strobe': 0, 'Blinder': .055, 'Wash': .65, 'Beam': .17, 'Spot': .68}.get(role, 1)
    light.energy = spec['Intensity'] * gain * (.32 if typ == 'SUN' else 4.4)
    if typ == 'SUN':
        light.angle = math.radians(4)
    else:
        light.shadow_soft_size = .16
    if typ == 'SPOT':
        light.spot_size = math.radians(2 * spec['OuterConeAngle'])
        light.spot_blend = 1 - spec['InnerConeAngle'] / spec['OuterConeAngle']
    return light


def load_scene(entities):
    objects, cameras, cast, markers, motion = {}, {}, [], [], []
    root = group('01  Yard')
    light_group = group('02  Practical and show lights')
    camera_group = group('03  Cameras')
    marker_group = group('04  Game markers')
    for entity in entities:
        parts = {p['Type']: p for p in entity['Components']}
        tr, name = parts['Transform'], entity['Name']
        parent = objects.get(entity.get('Parent'))
        collection = parent.users_collection[0] if parent else root
        data = None
        if 'Model' in parts:
            data = model(ROOT / parts['Model']['ModelPath'])
        elif 'Mesh' in parts:
            data = primitive(parts['Mesh']['MeshType'])
        elif 'Light' in parts:
            collection = light_group
            data = lamp(name, parts['Light'], parts.get('VenueShowLight', {}).get('Kind'))
        elif 'VenueCameraSpot' in parts:
            collection = camera_group
            spot = parts['VenueCameraSpot']
            name = spot['Tag']
            data = bpy.data.cameras.new(name)
            data.sensor_fit = 'VERTICAL'
            data.lens = data.sensor_height / (2 * math.tan(math.radians(spot['FieldOfView'] / 2)))
            data.clip_start, data.clip_end, data.display_size = .03, 400, .35
        elif any(key.startswith('Venue') for key in parts):
            collection = marker_group
        elif parent and (not parent.parent or len(parts) == 1 and collection == root):
            collection = group(name, collection)
        obj = add(collection, name, data, parent, tr['Position'], tr['Rotation'])
        objects[entity['GUID']] = obj
        obj['venue_guid'] = entity['GUID']
        obj.scale = xyz(tr['Scale'])
        if 'Model' in parts:
            obj['venue_model'] = parts['Model']['ModelPath']
            for slot, part in parts['Model'].get('Parts', {}).items():
                finish(obj, part, int(slot.rsplit('#', 1)[1]))
        if 'Mesh' in parts:
            finish(obj, parts['Mesh'])
        for key, component in parts.items():
            if key.startswith('Venue') or key in ('ParticleSystem', 'Light', 'Sequence'):
                obj[key] = json.dumps(component)
        if 'Light' in parts or 'VenueCameraSpot' in parts:
            # Both look along local +Z in the level, and local -Z in Blender.
            obj.rotation_quaternion @= Quaternion((1, 0, 0), math.pi / 2)
        if 'VenueCameraSpot' in parts:
            obj.rotation_quaternion @= Quaternion((0, 0, 1), -math.radians(spot.get('Roll', 0)))
            cameras[name] = obj
        if 'VenueSpot' in parts:
            cast.append((obj, parts['VenueSpot']['Member']))
        if 'VenueCrowdArea' in parts:
            markers.append((obj, parts['VenueCrowdArea']))
        if 'Sequence' in parts or 'VenueBeat' in parts:
            motion.append((obj, parts))
    return objects, cameras, cast, markers, motion


def curves(obj, prop, samples):
    # One editable action per animated pivot. Building channels in bulk keeps
    # the import cheap for scenes with many guests and sampled accent tracks.
    anim = obj.animation_data_create()
    if not anim.action:
        anim.action = action = bpy.data.actions.new(obj.name)
        anim.action_slot = action.slots.new('OBJECT', obj.name)
        action.layers.new('Motion').strips.new(type='KEYFRAME')
    bag = anim.action.layers[0].strips[0].channelbag(anim.action_slot, ensure=True)
    linear = bpy.types.Keyframe.bl_rna.properties['interpolation'].enum_items['LINEAR'].value
    for i in range(len(samples[0][1])):
        curve = bag.fcurves.new(prop, index=i)
        curve.keyframe_points.add(len(samples))
        curve.keyframe_points.foreach_set('co', [n for f, v in samples for n in (f, v[i])])
        curve.keyframe_points.foreach_set('interpolation', [linear] * len(samples))
        curve.update()


def sample(track, frame):
    keys = track['Keys']
    rotation = track['Property'] == 'Rotation'
    convert = turn if rotation else xyz
    a = keys[0]
    for b in keys[1:]:
        if frame <= b['Frame']:
            t = max(0, (frame - a['Frame']) / (b['Frame'] - a['Frame']))
            if a['Interpolation'] == 'SmoothStep':
                t = t * t * (3 - 2 * t)
            left, right = convert(a['Value']), convert(b['Value'])
            return left.slerp(right, t) if rotation else left.lerp(right, t)
        a = b
    return convert(a['Value'])


def animate(objects, motion):
    for obj, parts in motion:
        beat = parts.get('VenueBeat', {})
        if beat and beat.get('Trigger', 'Beat') == 'Beat':
            offset = xyz(beat.get('Offset', (0, -.08, 0)))
            turn_by = Vector(beat.get('Turn', (0, 0, 0)))
            pos, rot = [], []
            for f in range(1, END + 1):
                u = (((f - 1) / BEAT - beat.get('Phase', 0)) / beat.get('Every', 1)) % 1
                gather = max(0, (u - .8) * 5)
                v = max(math.exp(-4*u), gather*gather*(3 - 2*gather))
                if beat.get('Sway'):
                    v = math.sin(math.tau * u)
                elif beat.get('Sharp'):
                    v = math.exp(-5*u)
                pos.append((f, obj.location + v * offset))
                rot.append((f, obj.rotation_quaternion @ angles(v * turn_by)))
            if any(offset):
                curves(obj, 'location', pos)
            if any(turn_by):
                curves(obj, 'rotation_quaternion', rot)
        if 'Sequence' not in parts:
            continue
        seq = parts['Sequence']
        clip = json.loads((ROOT / seq['Clip']).read_text())
        targets = {b['Slot']: objects[b['Target']] for b in seq['Bindings']}
        duration = clip['DurationFrames']
        for track in clip['Tracks']:
            prop = {'Position': 'location', 'Rotation': 'rotation_quaternion', 'Scale': 'scale'}[track['Property']]
            values = []
            for f in range(1, END + 2):
                elapsed = (f - 1) * clip['FrameRate'] / FPS * seq.get('Speed', 1)
                if 'VenueAccent' in parts:
                    elapsed = max(0, f - PEAK_START) / BEAT / parts['VenueAccent']['Beats'] * duration
                if beat.get('SyncSequence'):
                    elapsed = ((f - 1) / BEAT - beat.get('Phase', 0)) / beat['Every'] * duration
                if seq.get('Loop') or beat.get('SyncSequence'):
                    elapsed %= duration
                value = sample(track, min(duration, elapsed))
                if prop == 'rotation_quaternion' and values and values[-1][1].dot(value) < 0:
                    value.negate()
                values.append((f, value))
            curves(targets[track['Binding']], prop, values)


def reference_crowd(markers, objects):
    # Backyard uses ground-level axis-aligned keep-outs. Reserve the same
    # space around the serving guest and light stands in the proxy audience.
    boxes = []
    for obj in objects.values():
        if 'VenueCrowdKeepOut' in obj:
            margin = json.loads(obj['VenueCrowdKeepOut']).get('Margin', .3)
            boxes.append((obj.location, obj.scale.x/2+margin, obj.scale.y/2+margin))

    crowd = group('05  Crowd reference')
    rng = random.Random(1948)
    palettes = sorted((ROOT / 'Assets/Models/Venue').glob('PolygonTown_0?_?.png'))
    for marker, spec in markers:
        area = group(marker.name, crowd)
        w, d, _ = marker.scale
        count = spec['HeadCount']
        cols = max(1, round(math.sqrt(count * w / d)))
        rows = math.ceil(count / cols)
        for i in range(count):
            col, row = i % cols, i // cols
            jitter = .31 * spec.get('Jitter', .5)
            x = w * ((.5 + col + rng.uniform(-jitter, jitter)) / min(cols, count - row * cols) - .5)
            z = d * ((.5 + row + rng.uniform(-jitter, jitter)) / rows - .5)
            pos = marker.location + Vector((x, z, 0))
            if pos.z < 1 and any(abs(pos.x-p.x)<a and abs(pos.y-p.y)<b for p,a,b in boxes):
                continue
            person = rng.choice(('Rigged', 'Mother_01', 'Mother_02', 'Son_01', 'Daughter_01', 'ShopKeeper_01'))
            body = add(area, person, model(PEOPLE / person / 'Body_Lo.obj'), marker.parent)
            body.location = pos
            body.rotation_quaternion = marker.rotation_quaternion @ angles((0, rng.uniform(-15, 15), 0))
            body.scale *= rng.uniform(.91, 1.07)
            texture = rng.choice(palettes)
            pieces = [body]
            for side, arm in ((-1, 'ArmL'), (1, 'ArmR')):
                pitch = rng.uniform(-167, -119) if rng.random() < .38 else rng.uniform(-44, 4)
                limb = add(area, arm, model(PEOPLE / person / (arm + '_Lo.obj')), body,
                           (side * .191, 1.3904, -.0484), (pitch, 0, side * rng.uniform(6, 23)))
                pieces.append(limb)
                if pitch < -90:
                    phase = rng.uniform(-.35, .35)
                    period = rng.choice((2, 4))
                    keys = []
                    for j in range(math.ceil(END * 4 / BEAT)+1):
                        wave = math.sin(math.tau * (j / 4 - phase) / period)
                        q = angles((14 * wave, 0, -side * 7 * wave))
                        keys.append((1 + j * BEAT / 4, q @ limb.rotation_quaternion))
                    curves(limb, 'rotation_quaternion', keys)
            for part in pieces:
                part.material_slots[0].link = 'OBJECT'
                part.material_slots[0].material = material(texture.stem, (1, 1, 1), texture)


def reference_band(cast):
    band = group('06  Band reference')
    for marker, role in cast:
        person = {'Guitar': 'Daughter_01', 'Bass': 'Mother_02', 'Drummer': 'Son_01',
                  'Vocals': 'Rigged', 'Keys': 'Mother_01'}[role]
        root = add(band, role, parent=marker, rot=(0, 180, 0))
        seated = role == 'Drummer'
        legs = YARD / 'Models/Son_01_Legs_79.obj' if seated else PEOPLE / person / 'Legs.obj'
        add(band, 'Legs', model(legs), root)
        spine = add(band, 'Torso', model(PEOPLE / person / 'Torso.obj'), root, (0, .57 if seated else .8763, 0))
        add(band, 'Head', model(PEOPLE / person / 'Head.obj'), spine, (0, .5727, -.0242))
        for side, arm in ((-1, 'ArmL'), (1, 'ArmR')):
            pitch, spread = {'Guitar': (-25, 12), 'Bass': (-28, 16), 'Vocals': (-42, 16),
                             'Keys': (-39, 7), 'Drummer': (-58, 9)}[role]
            if side == -1 and role in ('Guitar', 'Bass'):
                pitch, spread = -52, 24
            add(band, arm, model(PEOPLE / person / (arm + '.obj')), spine,
                (side * .191, .5141, -.0484), (pitch, 0, side * spread))
        if seated:
            add(band, 'Drumkit', model(GEAR / 'Drumkit/Drumkit.obj'), root)
        else:
            path = {'Keys': 'Keyboard', 'Vocals': 'MicStand'}.get(role, role)
            instrument = add(band, path, model(GEAR / 'Runtime' / (path + '.obj')), root)
            if role in ('Guitar', 'Bass'):
                instrument.location = xyz((.12 if role == 'Bass' else .04, .966, .325))
                instrument.rotation_quaternion = angles((-8, 14, -24))
            elif role == 'Vocals':
                instrument.location = xyz((0, 0, .42))


def arrival(cameras, cast):
    """Bake the director's entrance at 30 fps. Leave the individual marks editable."""
    path = [cameras[key] for key in sorted(cameras) if key.startswith('arrival/')]
    last = len(path)-1
    positions = [c.location.copy() for c in path]
    directions = [c.rotation_quaternion @ Vector((0, 0, -1)) for c in path]
    angles = [math.atan(c.data.sensor_height / (2*c.data.lens)) for c in path]
    centre = sum((actor.location for actor, _ in cast), Vector()) / len(cast)
    width = max((actor.location-centre).xy.length for actor, _ in cast) * .85 + 1
    cam = add(path[0].users_collection[0], 'Walk in', path[0].data.copy())

    def smooth(x):
        t = min(1, max(0, x))
        return t*t*(3-2*t)

    def walk(points, i, u):
        a,b = points[max(i-1,0)], points[i]
        c,d = points[i+1], points[min(last,i+2)]
        return b.lerp(c, smooth(u)) + .5*u*(1-u)*((c-a)*(1-u) - (d-b)*u)

    for frame in range(1, PEAK_START):
        sec = (frame-1)/FPS
        phase = min(last, sec/1.05)
        i = min(last-1, int(phase))
        u = phase-i
        eye = walk(positions, i, u)
        eye.z += .025 * min(1, phase, last-phase) * math.sin(math.tau * 1.72 * sec)
        forward = walk(directions, i, u).normalized()
        half_angle = angles[i] + (angles[i+1] - angles[i]) * smooth(u)
        tangent = math.tan(half_angle)
        tail = sec - last*1.05
        if tail > .2:
            band = centre + Vector((0,0,1.3)) - eye
            forward = forward.lerp(band.normalized(), smooth((tail-.2)/.35))
            t = max(0, tail-.3925)
            ring = math.pi/.4
            decay = math.log(1/.12)/.4
            push = 1 - math.exp(-decay*t)*(math.cos(ring*t)+decay/ring*math.sin(ring*t))
            tangent *= min(1, width*9/(band.length*16*tangent))**push
        cam.location = eye
        cam.rotation_quaternion = forward.to_track_quat('-Z','Y')
        cam.data.lens = cam.data.sensor_height / (2*tangent)
        cam.data.keyframe_insert('lens', frame=frame)
        cam.keyframe_insert('location', frame=frame)
        cam.keyframe_insert('rotation_quaternion', frame=frame)
    scene.timeline_markers.new('Walk in', frame=1).camera = cam


def build(target):
    global scene
    if target.exists():
        raise FileExistsError(target)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.name = 'Backyard Party'
    scene.render.fps = FPS
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 24
    scene.cycles.max_bounces = 4
    scene.world = bpy.data.worlds.new('Blue hour')
    # A dusk gradient behind the trees. Cycles uses the node tree for the
    # environment, while the viewport reads the world's solid fallback.
    scene.world.color = (.012, .016, .062)
    nodes = scene.world.node_tree.nodes
    coord = nodes.new('ShaderNodeTexCoord')
    separate = nodes.new('ShaderNodeSeparateXYZ')
    ramp = nodes.new('ShaderNodeValToRGB')
    coord.location, separate.location, ramp.location = (-810, 60), (-590, 60), (-390, 60)
    ramp.color_ramp.elements[0].color = (.042, .024, .086, 1)
    ramp.color_ramp.elements[1].position = .29
    ramp.color_ramp.elements[1].color = (.004, .006, .032, 1)
    link = scene.world.node_tree.links.new
    link(coord.outputs['Normal'], separate.inputs['Vector'])
    link(separate.outputs['Z'], ramp.inputs['Fac'])
    link(ramp.outputs['Color'], nodes.get('Background').inputs['Color'])
    scene.view_settings.look = 'AgX - Medium High Contrast'
    scene.unit_settings.system = 'METRIC'
    scene.frame_start, scene.frame_end = 1, END
    objects, cameras, cast, markers, motion = load_scene(ENTITIES)
    animate(objects, motion)
    reference_crowd(markers, objects)
    reference_band(cast)
    scene.camera = cameras['back-gate']
    scene.timeline_markers.new('Back gate', frame=0).camera = scene.camera
    for i in range(4):
        tag = f'peak/{i + 1:02}'
        if tag in cameras:
            scene.timeline_markers.new(tag, frame=PEAK_START + int(4 * BEAT) * i).camera = cameras[tag]
    arrival(cameras, cast)
    scene.frame_set(0)
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.overlay.show_overlays = False
            space.shading.type = 'SOLID'
            space.shading.color_type = 'TEXTURE'
            space.shading.show_cavity = True
            space.shading.cavity_type = 'WORLD'
            space.region_3d.view_perspective = 'CAMERA'
            space.clip_end = 500
    # Keep packed texture sources relative for artists working from another checkout.
    for image in bpy.data.images:
        if image.source == 'FILE':
            image.pack()
            image.filepath = bpy.path.relpath(image.filepath, start=str(target.parent))
    print(f'Venue has {len(objects)} entities, {len(cameras)} cameras, {len(motion)} motion sources')
    bpy.ops.wm.save_as_mainfile(filepath=str(target), compress=True)


if __name__ == '__main__':
    build(Path(sys.argv[sys.argv.index('--') + 1]).resolve())
