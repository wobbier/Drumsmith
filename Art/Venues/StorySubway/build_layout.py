"""Pack the playable Bellwoods set and rehearse its five cues in Blender 5.3.

blender -b --factory-startup --python-exit-code 1 -P Art/Venues/StorySubway/build_layout.py -- /tmp/Bellwoods.blend

All placements, camera moves, looks and motion clips come from the campaign.
The 30 fps rehearsal runs the five shots back to back, at a reference 120 bpm.
Use the game to check the live kit, skinned performance and show lighting.
"""
from functools import lru_cache
import importlib.util
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Quaternion, Vector


ROOT = Path(__file__).resolve().parents[3]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / 'Tools'))
import content_paths

# Load the existing venue importer privately, so its animation range and lookup
# rules for the campaign do not affect another layout in this Blender session.
spec = importlib.util.spec_from_file_location('venue_layout', ROOT / 'Art/Venues/Backyard/build_layout.py')
stage = importlib.util.module_from_spec(spec)
spec.loader.exec_module(stage)
FPS = stage.FPS
FLAGS = ['commuter_at_pillar', 'first_train_gone', 'family_at_pitch', 'second_train_gone', 'tip_in_case']


def asset(path):
    return Path(content_paths.physical(path))


@lru_cache(None)
def library(path, fallback=stage.library):
    # A mod can bind a Town atlas from the base game through the logical Assets root.
    for line in path.read_text().splitlines():
        if line.startswith('newmtl '):
            name = line[7:].strip()
        if line.startswith('map_Kd Assets/'):
            tex = asset(line[7:].strip())
            return {name: stage.material(tex.stem, (1, 1, 1), tex)}
    return fallback(path)


@lru_cache(None)
def tiled_cube(tx, ty, ox, oy):
    """Moonlight CubeMesh tangents, with Blender's vertical texture axis."""
    mesh = stage.primitive('Cube').copy()
    uv = mesh.uv_layers.new().data
    for face in mesh.polygons:
        x, y, z = face.normal
        for i in face.loop_indices:
            a, b, c = mesh.vertices[mesh.loops[i].vertex_index].co
            u = b*x if x else -a*y if y else a
            v = c if not z else b*z
            uv[i].uv = (ox + tx*(1+u)/2, 1 - oy - ty*(1+v)/2)
    return mesh


def panel(obj, mat):
    tex = mat['Textures']
    obj.data = tiled_cube(*mat['Tiling'], *mat['Offset'])
    surface = stage.material(obj.name, tuple(mat['DiffuseColor']), asset(tex['Diffuse']['Path']),
                             power=mat.get('EmissiveIntensity', 0), rough=mat.get('Roughness', .85))
    obj.material_slots[0].link = 'OBJECT'
    obj.material_slots[0].material = surface
    tree = surface.node_tree
    image = tree.nodes.active
    shader = tree.nodes['Principled BSDF']
    if 'Emissive' in tex:
        tree.links.new(image.outputs['Color'], shader.inputs['Emission Color'])
    if any(v != 1 for v in mat['DiffuseColor']):
        tint = tree.nodes.new('ShaderNodeMixRGB')
        tint.blend_type = 'MULTIPLY'
        tint.inputs[0].default_value = 1
        tint.inputs[2].default_value = (*mat['DiffuseColor'], 1)
        tint.location = (-200, 340)
        tree.links.new(image.outputs['Color'], tint.inputs[1])
        tree.links.new(tint.outputs['Color'], shader.inputs['Base Color'])
        tree.nodes.active = image


def load(entities):
    stage.library = library
    # Present physical paths to the OBJ reader and keep logical paths on the
    # Blender objects. Replace point proxies for long tubes with area lights.
    for e in entities:
        for c in e['Components']:
            if c['Type'] == 'Model':
                c['ModelPath'] = str(asset(c['ModelPath']).relative_to(ROOT))
            if c['Type'] == 'Light' and c['LightType'] == 'Bar':
                c['LightType'] = 'Point'
    objects, cameras, cast, _, motion = stage.load_scene(entities)
    bpy.data.collections['01  Yard'].name = '01  Bellwoods'
    for e in entities:
        obj = objects[e['GUID']]
        parts = {c['Type']: c for c in e['Components']}
        if 'venue_model' in obj:
            obj['venue_model'] = obj['venue_model'].removeprefix('Mods/Campaign/')
        mat = parts.get('Mesh', {}).get('Material', {})
        if mat.get('Textures'):
            panel(obj, mat)
        if 'Opacity' in mat:
            shader = obj.material_slots[0].material.node_tree.nodes['Principled BSDF']
            shader.inputs['Alpha'].default_value = mat['Opacity']
        light = parts.get('Light', {})
        if 'Length' in light:
            obj.data.type = 'AREA'
            obj.data.shape = 'RECTANGLE'
            obj.data.size, obj.data.size_y = light['Length'], 2 * light.get('Radius', .05)
            obj.rotation_quaternion = stage.angles(parts['Transform']['Rotation'])
            obj['Light'] = json.dumps(dict(light, LightType='Bar'))
        if 'VenueFigure' in parts:
            # Rigid double during the walk. Its carrier follows the actual
            # footfall path while the runtime solves hands and feet by IK.
            figure = parts['VenueFigure']
            body = Path(figure['Character']).stem.removeprefix('BodyType1_')
            tex = asset(figure['Atlas'])
            for i, part in enumerate(['Body_Lo', 'ArmL_Lo', 'ArmR_Lo']):
                mesh = stage.model(stage.PEOPLE / body / (part + '.obj'))
                piece = stage.add(obj.users_collection[0], part, mesh, obj)
                if i:
                    side = 2 * i - 3
                    piece.location = stage.xyz((.191 * side, 1.3904, -.0484))
                    piece.rotation_quaternion = stage.angles((-10, 0, side * 13))
                piece.material_slots[0].link = 'OBJECT'
                piece.material_slots[0].material = stage.material(tex.stem, (1, 1, 1), tex)
    return objects, cameras, cast, motion


def smooth(u):
    t = max(0, min(1, u))
    return t*t*(3-2*t)


def backbeat(cast):
    """Play an open-handed reference groove on the hi-hat and snare."""
    stage.reference_band(cast)
    collection = bpy.data.collections['06  Band reference']
    stick = stage.model(stage.GEAR / 'Runtime/Drumstick.obj')
    spine = next(obj for obj in collection.objects if obj.name.startswith('Torso'))
    frames = range(1, stage.END+2)
    down = Vector((0, 0, -1))
    for limb in spine.children:
        if limb.name.startswith('Head'):
            stage.curves(limb, 'rotation_quaternion', [
                (f, stage.angles((8 + 3*math.cos(math.tau*(f-2)/stage.BEAT), 0, -4))) for f in frames])
            continue
        left = limb.name.startswith('ArmL')
        # The two strike targets are in the seated drummer's local space (Band.cpp).
        strike = stage.xyz((-.44, .97, .56) if left else (-.16, .74, .60))
        hand = stage.xyz((-.29, 1.01, .30) if left else (.048, .84, .40))
        wrist = hand - spine.location - limb.location
        # Bend through the elbow with a smooth transition across the joint.
        ray = wrist.normalized()
        pole = Vector((-.5 if left else .5, 0, -1))
        reach = (.323**2 - .405**2 + wrist.length_squared) / (2*wrist.length)
        elbow = ray*reach + (pole - pole.dot(ray)*ray).normalized() * math.sqrt(.323**2 - reach**2)
        upper, lower = down.rotation_difference(elbow), down.rotation_difference(wrist-elbow)
        limb.data = limb.data.copy()
        for v in limb.data.vertices:
            a = upper @ v.co
            b = elbow + lower @ (v.co - .323*down)
            v.co = a.lerp(b, smooth((-v.co.z-.23)/.18))
        grip = stage.add(collection, 'Wrist', parent=limb)
        grip.location = wrist
        shaft = stage.add(collection, 'Hickory', stick, grip)
        shaft.rotation_quaternion = (-down).rotation_difference(strike-hand)
        shaft.location = strike - hand - .205*(strike-hand).normalized()
        # The rebound starts at the wrist. The non-dominant hand skips alternate beats.
        for obj, lift in [(limb, .21), (grip, .74)]:
            keys = []
            for f in frames:
                u = ((f-1)/stage.BEAT if left else ((f-1)/stage.BEAT-1)/2) % 1
                amount = smooth(u/.35) * smooth((1-u)/.24)
                keys.append((f, Quaternion((1, 0, 0), lift*amount)))
            stage.curves(obj, 'rotation_quaternion', keys)


def move(poses, t, linear):
    """Director::Frame story path, including w1, w2, ... intermediate marks."""
    if len(poses) == 2:
        return poses[0].lerp(poses[1], t)
    last = len(poses)-1
    k = min(last-1, int(t*last))
    u = t*last-k
    b, c = poses[k:k+2]
    a = poses[k-1] if k else 2*b-c if linear else b
    d = poses[k+2] if k+2 <= last else 2*c-b if linear else c
    return b.lerp(c, smooth(u)) + .5*u*(1-u)*((c-a)*(1-u) - (d-b)*u)


def take(name, path, frame, seconds, *, glide=False, linear=False):
    """Bake the director's authored marks without handheld or beat effects."""
    eyes = [cam.location.copy() for cam in path]
    aims = [cam.rotation_quaternion @ Vector((0, 0, -1)) for cam in path]
    lens = [Vector((cam.data.angle_y, json.loads(cam['VenueCameraSpot']).get('Roll', 0))) for cam in path]
    cam = stage.add(path[0].users_collection[0], name, path[0].data.copy())
    cam['source_tag'] = path[0].name
    stage.scene.timeline_markers.new(name, frame=frame).camera = cam
    count = round(seconds*FPS)
    for offset in range(count + 1):
        share = min(1, offset / (FPS*seconds))
        u = share if linear else smooth(share)
        cam.location = move(eyes, u, linear)
        look = move(aims, u, linear).normalized()
        if glide:
            phase = u*(len(path)-1)
            i = min(int(phase), len(path)-2)
            fov = lens[i].lerp(lens[i+1], smooth(phase-i)).x
            roll = 0
        else:
            fov, roll = move(lens, u, linear)
        cam.rotation_quaternion = look.to_track_quat('-Z', 'Y') @ Quaternion((0, 0, 1), -math.radians(roll))
        cam.data.angle_y = fov
        cam.data.keyframe_insert('lens', frame=frame+offset)
        cam.keyframe_insert('location', frame=frame+offset)
        cam.keyframe_insert('rotation_quaternion', frame=frame+offset)
    return frame + count


def direct(cameras):
    scene = stage.scene
    scene.camera = cameras['platform-wide']
    scene.timeline_markers.new('Platform', frame=0).camera = scene.camera
    arrival = [cameras[tag] for tag in sorted(cameras) if tag.startswith('arrival/glide/')]
    seconds = 1.05*(len(arrival)-1) + 2.2925
    frame = stage.PEAK_START = take('Down the stairs', arrival, 1, seconds, glide=True)
    cues = {}
    for flag in FLAGS:
        # calm and lead tags may appear on either side of the duration.
        moves = {part: cam for tag, cam in cameras.items() if tag.startswith(f'story/{flag}/')
                 for part in tag.split('/')[2:]}
        duration = next(key for key in moves if key[0].isdigit())
        via = sorted((int(k[1:]), cam) for k, cam in moves.items() if k.startswith('w') and k[1:].isdigit())
        path = [moves[duration], *(cam for _, cam in via), moves['end']]
        cues[flag] = frame
        frame = take(flag, path, frame, float(duration), linear='lin' in moves)
    scene.frame_end = stage.END = frame-1
    print('Bellwoods rehearsal', cues, 'through', scene.frame_end)
    return cues


def play(objects, sequence, frame):
    clip = json.loads(asset(sequence['Clip']).read_text())
    targets = {b['Slot']: objects[b['Target']] for b in sequence['Bindings']}
    speed = sequence.get('Speed', 1) * clip['FrameRate'] / FPS
    for track in clip['Tracks']:
        if track['Component'] != 'Transform':
            continue
        prop = {'Position': 'location', 'Rotation': 'rotation_quaternion', 'Scale': 'scale'}[track['Property']]
        values = []
        for i in range(math.ceil(clip['DurationFrames']/speed)+1):
            t = min(clip['DurationFrames'], i*speed)
            key = next((k for k in reversed(track['Keys']) if k['Frame'] <= t), track['Keys'][0])
            value = stage.sample(track, key['Frame'] if key['Interpolation'] == 'Hold' else t)
            if prop == 'rotation_quaternion' and values and values[-1][1].dot(value) < 0:
                value.negate()
            values.append((frame+i, value))
        stage.curves(targets[track['Binding']], prop, values)


def gate(objects, cues):
    """Nested show groups scale around their own pivots. Lights follow all ancestors."""
    strengths = {}
    for obj in objects.values():
        if 'VenueStory' not in obj:
            continue
        spec = json.loads(obj['VenueStory'])
        if spec.get('Mode', 'Show') != 'Show':
            continue
        first = cues[spec['Flag']]
        last = cues.get(spec.get('Unless'), stage.END + 1)
        fade = max(1, round(FPS * spec['FadeSeconds']))
        def amount(f):
            v = smooth((f-first+1)/fade) - smooth((f-last+1)/fade)
            return v if spec['WhenSet'] else 1-v
        samples = {f: amount(f) for f in range(0, stage.END+1)}
        strengths[obj] = samples
        frames = [f for f in samples if first-1 <= f <= first+fade or last-1 <= f <= last+fade]
        stage.curves(obj, 'scale', [(f, max(samples[f], .0001)*obj.scale) for f in frames])
    for obj in objects.values():
        if obj.type != 'LIGHT':
            continue
        gates = []
        node = obj
        while node:
            if node in strengths:
                gates.append(strengths[node])
            node = node.parent
        if gates:
            energy = obj.data.energy
            for f in range(0, stage.END+1):
                v = math.prod(g[f] for g in gates)
                if f and f < stage.END and all(g[f-1] == g[f] == g[f+1] for g in gates):
                    continue
                obj.data.energy = energy*v
                obj.data.keyframe_insert('energy', frame=f)


def build(target):
    if target.exists():
        raise FileExistsError(target)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = stage.scene = bpy.context.scene
    scene.name = 'Bellwoods • last train'
    scene.world = bpy.data.worlds.new('After midnight')
    scene.world.color = (.012, .024, .037)
    scene.render.fps = FPS
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.render.engine = 'CYCLES'
    scene.cycles.samples, scene.cycles.max_bounces = 24, 4
    scene.view_settings.look = 'AgX - Medium High Contrast'
    scene.unit_settings.system = 'METRIC'
    entities = json.loads(asset('Assets/Venues/StorySubway/StorySubway.lvl').read_text())['Entities']
    objects, cameras, cast, motion = load(entities)
    cues = direct(cameras)
    gate(objects, cues)
    loops = []
    for obj, parts in motion:
        story = parts.get('VenueStory', {})
        if story.get('Mode') == 'Play':
            play(objects, parts['Sequence'], cues[story['Flag']])
        else:
            if 'Sequence' in parts:
                seq = parts['Sequence']
                seq['Clip'] = str(asset(seq['Clip']))
            loops.append((obj, parts))
    stage.animate(objects, loops)
    backbeat(cast)
    scene.frame_set(0)
    for area in bpy.context.screen.areas:
        if area.type == 'VIEW_3D':
            space = area.spaces.active
            space.overlay.show_overlays = False
            space.shading.color_type = 'TEXTURE'
            space.shading.show_cavity = True
            space.shading.cavity_type = 'WORLD'
            space.region_3d.view_perspective = 'CAMERA'
            space.clip_end = 500
    for image in bpy.data.images:
        if image.source == 'FILE':
            image.pack()
            image.filepath = bpy.path.relpath(image.filepath, start=str(target.parent))
    print(len(objects), 'entities,', len(cameras), 'camera marks,', len(motion), 'motion sources')
    bpy.ops.wm.save_as_mainfile(filepath=str(target), compress=True)


if __name__ == '__main__':
    build(Path(sys.argv[sys.argv.index('--') + 1]).resolve())
