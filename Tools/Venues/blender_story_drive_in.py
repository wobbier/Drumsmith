"""Bake parked cars from the campaign fleet, once per paint.

    blender -b --python-exit-code 1 -P Tools/Venues/blender_story_drive_in.py

The highway FBXs have luminous lenses and a material per part. For a lot full
of unlit cars, keep the original pressings, glass, fittings and running gear
before bevels, tint the glass, and index a single palette. The lit lenses in
the level follow the same sockets as the highway cars.
"""
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import story_drive_in_meshes as M  # noqa: E402

FINISH = {
    'Amber lenses': 'orange', 'Brightwork': 'chrome', 'Graphite': 'black',
    'Headlamps': 'steel', 'Porcelain enamel': 'cream', 'Rubber': 'tyre',
    'Ruby lenses': 'tail_lens', 'Walnut finish': 'wood', 'Window glass': 'glass',
    'Wood figure': 'ply', 'Cabin trim': 'interior', 'Seat upholstery': 'bed',
}


def pieces(open_hatch):
    for src in bpy.data.objects:
        if src.type != 'MESH' or src.hide_render:
            continue
        section = src.users_collection[0].name
        if section == 'Running gear':
            if not src.name.startswith(('Wheel', 'Axle', 'Hub cap', 'Tire', 'Chassis pan')):
                continue
            if src.name.startswith('Wheel lug'):
                continue
        elif section not in ('Body panels', 'Exterior fittings'):
            continue
        if src.name.startswith(('Inner ', 'Lens fluting', 'Grille vane')):
            continue
        if open_hatch and src.name in ('Rear deck panel', 'Rear glass', 'Liftgate release'):
            continue
        points = [src.matrix_world @ v.co for v in src.data.vertices]
        # Venue axes are Blender y, z, -x. The reflection flips the winding.
        faces = [list(reversed(p.vertices)) for p in src.data.polygons]
        yield src.name, src.active_material.name, [(y, z, -x) for x, y, z in points], faces


def liftgate(m):
    # Prop the hatch wide on hydraulic stays. The two people sit at the
    # edge with their feet beyond the chrome bumper.
    m.box((-.69, .53, -2.09), (.69, .63, -.75), 'interior')
    m.box((-.68, .59, -.85), (.68, 1.08, -.7), 'bed')
    for side in (-1, 1):
        x = .68 * side
        m.strut((x, 1.43, -1.14), (x, 2.08, -2.29), .07, 'teal')
        m.strut((x, .93, -1.74), (x, 1.87, -1.92), .035, 'steel')
        m.strut((x, .93, -1.74), (x, 1.4, -1.83), .052, 'black')
    m.extrude_x([(-1.14, 1.43), (-2.29, 2.08), (-2.29, 2.11), (-1.14, 1.46)], -.66, .66, 'glass_lit')
    m.extrude_x([(-2.28, 2.065), (-2.55, 2.13), (-2.55, 2.225), (-2.28, 2.14)], -.71, .71, 'teal')
    m.box((-.09, 2.095, -2.5), (.09, 2.14, -2.43), 'black')
    # Patched rear fender and one primer-grey door.
    for side in (-1, 1):
        x = side * .818
        m.strut((x, .66, -1.59), (x, .74, -1.81), .038, 'rust')


def export(kind, paint, open_hatch=False):
    name = M.car_name(kind, paint, open_hatch)
    m = M.Mesh(name, f'Parked {kind} from Art/Vehicles, {paint}. Front +z, wheels on ground.')
    model = list(pieces(open_hatch))
    coords = [p for _, _, points, _ in model for p in points]
    z = [p[2] for p in coords]
    centre = (min(z) + max(z)) / 2
    scale = M.FLEET[kind]['Scale']
    for part, finish, points, faces in model:
        if finish == 'Exterior enamel':
            colour = 'block' if open_hatch and part == 'Front door pressed skin' else paint
        else:
            colour = FINISH[finish]
        # The liftgate sill goes just below their hips.
        def position(x, y, z):
            h = y * scale
            if open_hatch and part == 'Rear valance':
                h = min(.6, h)
            return (x * scale, h, (z - centre) * scale)
        vertices = [position(*p) for p in points]
        for face in faces:
            m.face([vertices[i] for i in face], colour)
    if open_hatch:
        liftgate(m)
    M.mesh_file(m)
    print(name, len(m.faces), 'faces')


for model, paints in M.CARS.items():
    bpy.ops.wm.open_mainfile(filepath=str(M.ROOT / 'Art' / 'Vehicles' / model / (model + '.blend')))
    for paint in paints:
        export(model, paint)
    if model == 'Civic':
        export(model, 'teal', True)
