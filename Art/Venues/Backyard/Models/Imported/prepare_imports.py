#!/usr/bin/env python3
"""Recreate local Synty art-prep copies. Writes only beside this script; no engine invocation.

Python standard library only. Source pack remains required for regeneration. Connected
component IDs are stable first-face order after welding positions to 0.001 source units.
This is an art preparation script, not a runtime scene or game build.
"""
from pathlib import Path
from collections import defaultdict
import hashlib
import json
import math
import shutil

HERE = Path(__file__).resolve().parent
SOURCE_ROOT = Path('/home/mitch/Projects/C++/MitchGame/Assets/Models/Synty')
SOURCE = SOURCE_ROOT / 'Town/Unsupported/OBJ'
ATLAS = SOURCE_ROOT / 'Town/Textures/PolygonTown_01_A.png'

# name, source file stem, sizing axis, dimension in metres, component omission policy
SPECS = [
    ('NeighbourHouse', 'SM_Bld_House_Preset_02', 0, 5.7, ''),
    ('PoolBasin', 'SM_Prop_Pool_Inground_01', 0, 6.0, 'pool_basin'),
    ('PoolWater', 'SM_Prop_Pool_Inground_01', 0, 6.0, 'pool_water'),
    ('Trampoline', 'SM_Prop_Trampoline_01', 0, 4.0, ''),
    ('PartyConvertible', 'SM_Veh_Convertable_01', 2, 4.6, 'car'),
    ('Sofa', 'SM_Prop_Couch_04', 0, 2.1, ''),
    ('PatioChair', 'SM_Prop_Chair_02', 1, 0.92, ''),
    ('Barbecue', 'SM_Prop_Barbeque_01', 0, 1.55, 'bbq'),
    ('PrivacyFence', 'SM_Env_Fence_Wood_Straight_01', 1, 1.8, 'fence'),
    ('FencePost', 'SM_Env_Fence_Wood_Post_01', 1, 1.9, ''),
    ('FloatRing', 'SM_Prop_Pool_Float_Ring_01', 0, 1.1, ''),
    ('NoveltyFloat', 'SM_Prop_Pool_Float_Ring_04', 2, 1.5, ''),
    ('FloatBed', 'SM_Prop_Pool_Float_Bed_01', 2, 1.9, ''),
    ('DivingBoard', 'SM_Prop_Pool_DivingBoard_01', 2, 2.8, ''),
    ('StreetLamp', 'SM_Prop_Streetlamp_01', 1, 4.5, ''),
    ('GardenLantern', 'SM_Prop_Outdoor_Light_01', 1, 0.3, ''),
    ('PatioTable', 'SM_Prop_Outdoor_Table_02', 1, 0.75, ''),
    ('PottedPlant', 'SM_Prop_PotPlant_02', 1, 0.6, ''),
    ('GardenTree', 'SM_Env_Tree_01', 1, 5.2, ''),
]


def read_obj(path):
    vertices, uvs, normals, faces = [], [], [], []
    for line in path.read_text().splitlines():
        tokens = line.split()
        if not tokens:
            continue
        if tokens[0] == 'v':
            vertices.append(tuple(map(float, tokens[1:4])))
        elif tokens[0] == 'vt':
            uvs.append(tuple(map(float, tokens[1:3])))
        elif tokens[0] == 'vn':
            normals.append(tuple(map(float, tokens[1:4])))
        elif tokens[0] == 'f':
            faces.append([tuple(int(i) - 1 for i in corner.split('/')) for corner in tokens[1:]])
    return vertices, uvs, normals, faces


def bounds(vertices):
    return ([min(v[i] for v in vertices) for i in range(3)],
            [max(v[i] for v in vertices) for i in range(3)])


def components(vertices, faces):
    welded = [tuple(round(c, 3) for c in v) for v in vertices]
    parent = {v: v for v in welded}

    def find(v):
        while parent[v] != v:
            parent[v] = parent[parent[v]]
            v = parent[v]
        return v

    for face in faces:
        root = find(welded[face[0][0]])
        for corner in face[1:]:
            parent[find(welded[corner[0]])] = root
    groups = {}
    ids = []
    for face in faces:
        key = find(welded[face[0][0]])
        if key not in groups:
            groups[key] = len(groups)
        ids.append(groups[key])
    return ids


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    inventory = {
        'source_root': str(SOURCE_ROOT),
        'license': 'Original Synty license; these copies do not acquire the game code GPL license.',
        'coordinates': 'OBJ metres, +Y up, floor-centred bounding box. Source RH axes retained. Engine aiProcess_ConvertToLeftHanded reflects Z; runtime z = -OBJ z. Source UVs and authored normals retained.',
        'atlas': {'file': ATLAS.name, 'source': str(ATLAS), 'sha256': digest(ATLAS)},
        'models': [],
    }
    for name, stem, sizing_axis, target, policy in SPECS:
        source = SOURCE / (stem + '.obj')
        vertices, uvs, normals, all_faces = read_obj(source)
        low, high = bounds(vertices)
        scale = target / (high[sizing_axis] - low[sizing_axis])
        component_ids = components(vertices, all_faces)
        omitted = set()
        reason = 'No geometry omitted.'
        if policy == 'car':
            omitted = {6, 7, 8, 9, 10, 11, 12, 13, 37, 45, 53, 61}
            omitted.update(range(32, 37))
            omitted.update(range(40, 45))
            omitted.update(range(48, 53))
            omitted.update(range(56, 61))
            reason = 'Removed 20 separate wheel lug nuts, four internal brake parts, and eight underbody drivetrain/axle/exhaust components. Exterior body, four tyres and wheel spokes, seats, steering, mirrors, lights retained. 5756 -> 4936 triangles.'
        elif policy == 'bbq':
            omitted = set(range(12, 23)) | {27}
            reason = 'Removed the separate dial/ignition details and lid badge. Open lid, handle, firebox/body, grates and all four feet retained. 624 -> 438 triangles.'
        elif policy == 'fence':
            omitted = {0, 1, 2, 4}
            reason = 'Retained all shaped vertical wood boards; removed four separate rear support strips. Thin decorative panel, add posts at joints. 626 -> 476 triangles.'

        water_face_index = None
        if policy.startswith('pool_'):
            for i, face in enumerate(all_faces):
                if len(face) == 8 and all(abs(vertices[c[0]][1] + 9.703002) < 0.0001 for c in face):
                    water_face_index = i
                    break
            assert water_face_index is not None, 'Source pool water face changed'
            reason = ('Separated the original eight-sided water face into PoolWater.obj; basin retains coping, bowl and built-in ladder.' if policy == 'pool_basin'
                      else 'Only the original eight-sided water face; separate floor-centred pivot for emissive material override. Uniform scale follows full basin 6m width, not water width.')
        faces = [face for i, face in enumerate(all_faces)
                 if component_ids[i] not in omitted
                 and (policy != 'pool_basin' or i != water_face_index)
                 and (policy != 'pool_water' or i == water_face_index)]
        used = sorted({c[0] for face in faces for c in face})
        used_low, used_high = bounds([vertices[i] for i in used])
        pivot = [(used_low[0] + used_high[0]) * 0.5, used_low[1], (used_low[2] + used_high[2]) * 0.5]
        transformed = [tuple((v[i] - pivot[i]) * scale for i in range(3)) for v in vertices]
        v_map = {old: i + 1 for i, old in enumerate(used)}
        used_uv = sorted({c[1] for face in faces for c in face})
        used_n = sorted({c[2] for face in faces for c in face})
        uv_map = {old: i + 1 for i, old in enumerate(used_uv)}
        n_map = {old: i + 1 for i, old in enumerate(used_n)}
        outfile = HERE / (name + '.obj')
        text = [f'# Synty Town/Unsupported/OBJ/{stem}.obj',
                '# Metres; floor-centred; source RH axes retained (engine reflects Z).',
                '# ' + reason, f'mtllib {name}.mtl', 's off']
        text.extend('v %.7f %.7f %.7f' % transformed[i] for i in used)
        text.extend('vt %.8f %.8f' % uvs[i] for i in used_uv)
        text.extend('vn %.8f %.8f %.8f' % normals[i] for i in used_n)
        text.extend([f'usemtl {name}', f'o {name}'])
        text.extend('f ' + ' '.join(f'{v_map[c[0]]}/{uv_map[c[1]]}/{n_map[c[2]]}' for c in face) for face in faces)
        outfile.write_text('\n'.join(text) + '\n')
        (HERE / (name + '.mtl')).write_text(f'newmtl {name}\nKd 1 1 1\nKs 0 0 0\nmap_Kd {ATLAS.name}\n')
        lo, hi = bounds([transformed[i] for i in used])
        tris = sum(len(f) - 2 for f in faces)
        if name in ('PartyConvertible', 'NeighbourHouse', 'PoolBasin'):
            assert tris < 5000
        else:
            assert tris < 500, (name, tris)
        model = {
            'name': name, 'file': outfile.name,
            'source': str(source), 'source_relative': str(source.relative_to(SOURCE_ROOT)),
            'source_sha256': digest(source), 'output_sha256': digest(outfile),
            'atlas': ATLAS.name, 'source_triangles': sum(len(f) - 2 for f in all_faces),
            'triangles': tris, 'vertices': len(used),
            'dimensions_m': [round(hi[i] - lo[i], 7) for i in range(3)],
            'minimum_m': [round(x, 7) for x in lo], 'maximum_m': [round(x, 7) for x in hi],
            'source_to_metres_scale': scale, 'source_pivot_removed': pivot,
            'removed_component_ids': sorted(omitted), 'changes': reason,
        }
        if name == 'PoolBasin':
            coping_y = (11.350653 - pivot[1]) * scale
            model['coping_y_local_m'] = coping_y
            model['recommended_position_y_for_coping_at_0_08_m'] = 0.08 - coping_y
            model['water_y_local_before_split_m'] = (-9.703002 - pivot[1]) * scale
            pool_pivot = pivot
            pool_scale = scale
        elif name == 'PoolWater':
            delta = [(pivot[i] - pool_pivot[i]) * pool_scale for i in range(3)]
            model['runtime_position_offset_from_basin_m'] = [delta[0], delta[1], -delta[2]]
            model['runtime_polygon_xz_local_m'] = [[transformed[c[0]][0], -transformed[c[0]][2]] for c in faces[0]]
        inventory['models'].append(model)
    shutil.copyfile(ATLAS, HERE / ATLAS.name)
    (HERE / 'inventory.json').write_text(json.dumps(inventory, indent=2) + '\n')
    print(f'Prepared {len(inventory["models"])} models, {sum(m["triangles"] for m in inventory["models"])} unique mesh triangles, one local atlas.')
    for m in inventory['models']:
        print(m['name'], m['triangles'], m['dimensions_m'])


if __name__ == '__main__':
    main()
