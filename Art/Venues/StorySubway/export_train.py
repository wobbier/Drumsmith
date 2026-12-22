"""Export Train.blend to the campaign. Run from the repository root.

blender -b Art/Venues/StorySubway/Train.blend --python-exit-code 1 -P Art/Venues/StorySubway/export_train.py

Each material carries a Town atlas pixel and a train_part. The latter pairs
with the Model overrides in story_subway_trains.py. Both destination boards
export even when one is hidden in the working view. Train origin is at the
centre of the car on the platform plane. The cab points along positive X.
"""
from collections import defaultdict
from pathlib import Path
import sys

import bpy
from mathutils import Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'Tools'))
import content_paths

OUTPUT = Path(content_paths.assets('Venues', 'StorySubway', 'Models'))


def save(name, lines):
    path = OUTPUT / name
    data = ('\n'.join(lines) + '\n').encode()
    if not path.exists() or path.read_bytes() != data:
        path.write_bytes(data)
        path.with_suffix('.obj.assbin').unlink(missing_ok=True)


def export(part, triangles):
    vertices, uvs, normals, faces = {}, {}, {}, []
    for points, pixel in triangles:
        a, b, c = [Vector(p) for p in points]
        normal = (b - a).cross(c - a)
        if normal.length_squared < 1e-16:
            raise ValueError(f'{part} contains a degenerate face at {points}')
        ni = normals.setdefault(tuple(round(v, 6) for v in normal.normalized()), len(normals) + 1)
        ti = uvs.setdefault(pixel, len(uvs) + 1)
        faces.append('f ' + ' '.join(f'{vertices.setdefault(p, len(vertices)+1)}/{ti}/{ni}' for p in points))
    lines = ['# Train.blend / Bellwoods rapid transit', 'mtllib Train.mtl', 'o ' + part, 's off']
    lines += ['v %g %g %g' % p for p in vertices]
    lines += ['vt %.8f %.8f' % ((x + .5) / 2048, 1 - (y + .5) / 2048) for x, y in uvs]
    lines += ['vn %g %g %g' % n for n in normals]
    save(part + '.obj', lines + ['usemtl Train'] + faces)
    print(part, len(faces), 'triangles')


def main():
    graph = bpy.context.evaluated_depsgraph_get()
    parts = defaultdict(list)
    for obj in bpy.context.scene.collection.all_objects:
        if obj.type not in ('MESH', 'CURVE'):
            continue
        evaluated = obj.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        try:
            mesh.calc_loop_triangles()
            world = evaluated.matrix_world
            # Blender +Z up to OBJ +Y up. Assimp applies the remaining Z flip.
            points = [(round(p.x, 6), round(p.z, 6), round(-p.y, 6))
                      for p in (world @ v.co for v in mesh.vertices)]
            reverse = world.determinant() < 0
            for tri in mesh.loop_triangles:
                mat = mesh.materials[tri.material_index]
                face = [points[i] for i in tri.vertices]
                parts[mat['train_part']].append((face[::-1] if reverse else face, tuple(mat['town_pixel'])))
        finally:
            evaluated.to_mesh_clear()
    save('Train.mtl', ['newmtl Train', 'Kd 1 1 1', 'Ks 0 0 0', 'Ns 0', 'illum 1',
                       'map_Kd Assets/Models/Venue/PolygonTown_01_A.png'])
    for part, triangles in parts.items():
        export(part, triangles)


if __name__ == '__main__':
    main()
