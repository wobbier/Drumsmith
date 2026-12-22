"""Export the models in PartyProps.blend. Run in Blender's background mode.

The collection name becomes the object name in Havana. The shared origin
empty is the assembly pivot. Assign a Town swatch to each face in Blender.
"""
import sys
from pathlib import Path

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parents[3] / 'Tools/Venues'))
from backyard_meshes import geo, mesh_file


def export(collection, depsgraph):
    pivot = collection['origin']
    model = geo.Mesh(collection.name, f'PartyProps.blend / {collection.name}')
    for obj in collection.all_objects:
        if obj.type not in ('MESH', 'CURVE'):
            continue
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        try:
            mesh.calc_loop_triangles()
            world = evaluated.matrix_world
            points = [world @ v.co - pivot.location for v in mesh.vertices]
            # Blender Z-up -> venue Y-up, with a winding reversal on reflection.
            for tri in mesh.loop_triangles:
                ink = mesh.materials[tri.material_index].name
                if ink not in geo.PALETTE:
                    raise ValueError(f'{obj.name}: unknown Town swatch {ink}')
                corners = [(points[i].x, points[i].z, points[i].y) for i in tri.vertices]
                model.face(corners[::-1] if world.determinant() > 0 else corners, ink)
        finally:
            evaluated.to_mesh_clear()
    if not model.faces:
        raise ValueError(f'{collection.name} has no geometry')
    mesh_file(model, False)
    print(model.name, len(model.faces), 'triangles')


if __name__ == '__main__':
    graph = bpy.context.evaluated_depsgraph_get()
    for group in bpy.context.scene.collection.children:
        if 'origin' in group:
            export(group, graph)
