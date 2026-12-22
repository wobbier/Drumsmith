"""Export the editable, flat-shaded Inferno kit and local animation to the venue generator.

blender -b Art/Venues/StoryHell/Inferno.blend --python-exit-code 1 -P Art/Venues/StoryHell/export_inferno.py

Top-level locations lay the collection out for inspection only. An empty with a
duration in frames owns one action. Export evaluated transforms, so Blender curves
and constraints work without an animation dependency in the venue generator.
"""
import json
import math
from pathlib import Path
import sys

import bpy
from mathutils import Quaternion, Vector

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2] / 'Tools/Venues'))
from story_afterlife_mesh import PALETTE  # noqa: E402


def xyz(p):
    return Vector((p.x, p.z, p.y))


def game_transform(ob):
    m = ob.matrix_world
    if ob.parent:
        m = ob.parent.matrix_world.inverted() @ m
    p, q, s = m.decompose()
    return xyz(p), Quaternion((q.w, -q.x, -q.z, -q.y)), xyz(s)


def numbers(v):
    return [round(c, 6) + 0. for c in v]


def mesh_data(ob, graph):
    evaluated = ob.evaluated_get(graph)
    mesh = evaluated.to_mesh()
    try:
        mesh.calc_loop_triangles()
        inks = [mat.name for mat in mesh.materials]
        for ink in inks:
            if ink not in PALETTE:
                raise ValueError(f'{ob.name} uses an unknown palette colour {ink}')
        # The coordinate swap reverses the winding.
        return dict(vertices=[numbers(xyz(v.co)) for v in mesh.vertices], inks=inks,
                    triangles=[[t.material_index, *reversed(t.vertices)] for t in mesh.loop_triangles])
    finally:
        evaluated.to_mesh_clear()


def reduce_keys(values, start, end):
    """Split at the largest error until linear/spherical interpolation is within
    1.5 mm in translation or a quarter degree in rotation at every frame."""
    a, b = values[start], values[end]
    worst, split = 1., None
    for i in range(start + 1, end):
        u = (i - start) / (end - start)
        if isinstance(a, Quaternion):
            err = (1 - abs(values[i].dot(a.slerp(b, u)))) / (1 - math.cos(math.radians(.125)))
        else:
            err = (values[i] - a.lerp(b, u)).length / .0015
        if err > worst:
            worst, split = err, i
    if split is not None:
        yield from reduce_keys(values, start, split)
        yield split
        yield from reduce_keys(values, split, end)


def rig_data(scene, root):
    parts, samples = {}, {}
    duration = root['duration']
    stops = [0, duration]
    if 'launch' in root:
        stops = [0, root['launch'], duration - root['stride'], duration]
    scene.frame_set(0)

    def visit(parent, parent_slot=None):
        for ob in sorted(parent.children, key=lambda o: o.name):
            slot = ob.name.split(' • ')[-1]
            if slot in parts:
                raise ValueError(f'Duplicate slot {slot} in {root.name}')
            p, q, s = game_transform(ob)
            parts[slot] = dict(parent=parent_slot, mesh=ob.data.name if ob.data else None,
                               position=numbers(p), rotation=numbers(map(math.degrees, q.to_euler())),
                               scale=numbers(s), glow=bool(ob.get('glow')))
            samples[slot] = ob, []
            visit(ob, slot)
    visit(root)
    for frame in range(duration + 1):
        scene.frame_set(frame)
        for ob, poses in samples.values():
            poses.append(game_transform(ob))
    tracks = []
    for slot, (_, poses) in samples.items():
        for prop, values in zip(('Position', 'Rotation', 'Scale'), zip(*poses)):
            frames = list(stops)
            for a, b in zip(stops, stops[1:]):
                frames.extend(reduce_keys(values, a, b))
            keys = []
            for f in sorted(frames):
                v = values[f]
                keys.append([f, numbers((v.x, v.y, v.z, v.w)) if prop == 'Rotation' else numbers(v)])
            if any(math.dist(key[1], keys[0][1]) > 0.00001 for key in keys):
                tracks.append([slot, prop, keys])
    return dict(parts=parts, tracks=tracks, stops=stops)


def main():
    scene = bpy.context.scene
    if scene.render.fps != 30 or scene.render.fps_base != 1:
        raise ValueError('Inferno actions use the venue frame rate of 30 fps')
    scene.frame_set(0)
    meshes, rigs = {}, {}
    graph = bpy.context.evaluated_depsgraph_get()
    for ob in sorted(scene.objects, key=lambda o: o.name):
        if ob.type == 'MESH' and ob.data.name not in meshes:
            meshes[ob.data.name] = mesh_data(ob, graph)
    for ob in sorted(scene.objects, key=lambda o: o.name):
        if 'duration' in ob:
            rigs[ob.name] = rig_data(scene, ob)
    data = json.dumps(dict(meshes=meshes, rigs=rigs), separators=(',', ':'))
    HERE.joinpath('Inferno.json').write_text(data + '\n')
    print(f'Exported {len(meshes)} meshes and {len(rigs)} actions')


if __name__ == '__main__':
    main()
