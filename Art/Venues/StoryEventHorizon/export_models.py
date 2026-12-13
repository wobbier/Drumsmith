"""Run with blender -b StoryEventHorizon.blend -P export_models.py."""
import sys
from pathlib import Path

import bpy

root = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(root / 'Tools'))
import content_paths  # noqa: E402

models = Path(content_paths.physical('Assets/Venues/StoryEventHorizon/Models'))


def export(piece, depsgraph):
    """Export local geometry. The scene instance carries the gameplay placement separately."""
    obj = piece.evaluated_get(depsgraph)
    mesh = obj.to_mesh()
    try:
        material, = mesh.materials
        uv = mesh.uv_layers.active.data
        corner_normals = mesh.corner_normals
        normals, texcoords, faces = {}, {}, []
        for polygon in mesh.polygons:
            corners = []
            for i in polygon.loop_indices:
                loop = mesh.loops[i]
                u, v = uv[i].uv
                t = texcoords.setdefault((round(u, 6), round(v, 6)), len(texcoords) + 1)
                x, y, z = corner_normals[i].vector
                n = normals.setdefault((round(x, 6), round(z, 6), round(-y, 6)), len(normals) + 1)
                corners.append(f'{loop.vertex_index + 1}/{t}/{n}')
            faces.append('f ' + ' '.join(corners))
        name = piece['export_name']
        mat = material['venue_material']
        lines = ['# ' + mesh.get('description', name), f'mtllib {mat}.mtl', f'o {name}', 's off']
        for vert in mesh.vertices:
            x, y, z = vert.co
            lines.append(f'v {x:.8g} {z:.8g} {-y:.8g}')
        lines.extend('vt %.6f %.6f' % t for t in texcoords)
        lines.extend('vn %.6f %.6f %.6f' % n for n in normals)
        lines.extend([f'usemtl {mat}', *faces])
        data = ('\n'.join(lines) + '\n').encode()
        dest = models / (name + '.obj')
        if not dest.exists() or dest.read_bytes() != data:
            tmp = dest.with_suffix('.obj.tmp')
            tmp.write_bytes(data)
            tmp.replace(dest)
            # A cooked twin takes precedence over the edited OBJ in the game.
            dest.with_suffix('.obj.assbin').unlink(missing_ok=True)
    finally:
        obj.to_mesh_clear()


pieces = [obj for obj in bpy.context.scene.objects if 'export_name' in obj]
names = {obj['export_name'] for obj in pieces}
if not pieces or len(names) != len(pieces):
    raise ValueError('The master needs exactly one export object per venue piece')
# Evaluate modifiers on pieces from later story states as well as the visible assembly.
hidden = [c for c in bpy.data.collections if c.hide_viewport]
try:
    for collection in hidden:
        collection.hide_viewport = False
    depsgraph = bpy.context.evaluated_depsgraph_get()
    for piece in sorted(pieces, key=lambda o: o['export_name']):
        export(piece, depsgraph)
finally:
    for collection in hidden:
        collection.hide_viewport = True
print(f'Exported {len(pieces)} venue pieces from {bpy.data.filepath}')
