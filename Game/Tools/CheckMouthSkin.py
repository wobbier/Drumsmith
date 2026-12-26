"""Check the Town performers' faces through head turns without writing any assets.

Run from the project root with
    blender -b --python-exit-code 1 --python Game/Tools/CheckMouthSkin.py
"""
import math
from pathlib import Path

import bpy
from mathutils import Euler, Matrix, Quaternion, Vector
from mathutils.bvhtree import BVHTree


def check(source):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(source.resolve()), use_anim=False)
    body = next(o for o in bpy.data.objects if o.type == "MESH")
    rig = body.find_armature()
    head = rig.pose.bones["spine.006"]
    rest = rig.matrix_world @ head.bone.matrix_local

    def surface():
        # Undo the head motion just as a camera rigidly attached to the mouth
        # would. Measure the actual skinned surface, including the beard.
        graph = bpy.context.evaluated_depsgraph_get()
        pose = rig.evaluated_get(graph).pose.bones[head.name].matrix
        face = Matrix.Translation(-rest.translation) @ rest @ (rig.matrix_world @ pose).inverted()
        skin = body.evaluated_get(graph)
        transform = face @ skin.matrix_world
        tree = BVHTree.FromPolygons([transform @ v.co for v in skin.data.vertices],
                                    [p.vertices[:] for p in skin.data.polygons])
        # Blender faces -Y. The largest opening is 50 x 34 mm, centred 8 mm
        # below the head joint. Sample both corners as well as the ridge.
        for x in (-25, -12, 0, 12, 25):
            for z in (-25, -16, -8, 0, 9):
                start = Vector((x / 1000, -0.3, z / 1000))
                point = tree.ray_cast(start, Vector((0, 1, 0)))[0]
                if point is None or point.y >= 0:
                    raise ValueError(f"{source.name} has no face at ({x}, {z}) mm")
                yield point.y

    baseline = list(surface())
    drift = 0.0
    for yaw, pitch, roll in ((54, 0, 12), (-43, -13, 6), (0, 30, -11), (-55, 20, 0)):
        turn = Euler(tuple(math.radians(a) for a in (pitch, roll, yaw))).to_quaternion()
        # Performer::PoseBody shares the turn between the neck and head.
        for name, fraction in (("spine.004", 0.2), ("spine.005", 0.3), ("spine.006", 0.5)):
            bone = rig.pose.bones[name]
            axes = (rig.matrix_world @ bone.bone.matrix_local).to_quaternion()
            bone.rotation_mode = "QUATERNION"
            bone.rotation_quaternion = axes.inverted() @ Quaternion().slerp(turn, fraction) @ axes
        drift = max(drift, max(abs(a - b) for a, b in zip(baseline, surface())))
    print(f"{source.name} maximum mouth drift {1000 * drift:.4f} mm")
    # Leave clearance under the 1 mm offset used by MakeCrowdPieces.
    if drift > 0.00025:
        raise ValueError(f"{source.name} face moves relative to the mouth during a head turn")


sources = sorted(Path("Assets/Models/People").glob("BodyType1_*.fbx"))
if not sources:
    raise SystemExit("Run this check from the project root")
for path in sources:
    check(path)
