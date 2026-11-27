"""Renders contact sheets of a People character, to judge one without opening Blender or the game:
a turnaround, close-ups of the head and trunk, the rig posed two ways (standing loose and seated,
which shows whether what was added follows the bones), and any detail views asked for.

    blender -b --python Game/Tools/PreviewCharacter.py -- <character> <texture> <out folder> [options]

character: a .blend or an .fbx (Assets/Models/People/...); texture: the atlas or palette its UVs
index. Options:

    --mesh NAME                 the mesh to show, when the file holds several (BodyType1_Variants.blend)
    --at x,y,z,distance TAG     another sheet, TAG, looking at that point (Blender's metres: +z up,
                                the figure faces -y, +x its left) from four sides at that distance
    --no-poses                  skip the posed sheet

Writes <out folder>/<mesh>_turnaround.png, _closeups.png, _poses.png and _<TAG>.png (the stills
too, under stills/). The sheets are put together with ImageMagick's `magick`; without it only the
stills are written. EEVEE, flat grey light: the colours are the texture's, not a venue's.
"""
import math
import os
import shutil
import subprocess
import sys

import bpy
from mathutils import Matrix, Vector

VIEWS = {"front": 0, "q": 35, "side": 90, "bq": 145, "back": 180, "q2": -35}


def arguments():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    options = {"mesh": None, "at": [], "poses": True}
    plain = []
    i = 0
    while i < len(args):
        if args[i] == "--mesh":
            options["mesh"] = args[i + 1]
            i += 2
        elif args[i] == "--at":
            options["at"].append(([float(v) for v in args[i + 1].split(",")], args[i + 2]))
            i += 3
        elif args[i] == "--no-poses":
            options["poses"] = False
            i += 1
        else:
            plain.append(args[i])
            i += 1
    if len(plain) != 3:
        raise SystemExit(__doc__)
    return plain, options


def stage(texture):
    """The light, the camera and the material every still shares; returns the camera."""
    scene = bpy.context.scene
    for engine in ("BLENDER_EEVEE", "BLENDER_EEVEE_NEXT", "CYCLES"):
        try:
            scene.render.engine = engine
            break
        except TypeError:
            continue
    scene.render.resolution_x, scene.render.resolution_y = 700, 1000
    scene.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("Preview")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.35, 0.36, 0.4, 1)
    scene.world = world
    for name, turn, energy in (("Key", (55, 0, -35), 2.6), ("Fill", (60, 0, 140), 1.0)):
        light = bpy.data.lights.new(name, "SUN")
        light.energy = energy
        lamp = bpy.data.objects.new(name, light)
        lamp.rotation_euler = [math.radians(v) for v in turn]
        scene.collection.objects.link(lamp)
    camera = bpy.data.objects.new("Preview", bpy.data.cameras.new("Preview"))
    camera.data.lens = 85
    scene.collection.objects.link(camera)
    scene.camera = camera
    material = bpy.data.materials.new("Preview")
    material.use_nodes = True
    shader = material.node_tree.nodes["Principled BSDF"]
    image = material.node_tree.nodes.new("ShaderNodeTexImage")
    image.image = bpy.data.images.load(os.path.abspath(texture))
    image.interpolation = "Closest"
    material.node_tree.links.new(image.outputs["Color"], shader.inputs["Base Color"])
    shader.inputs["Roughness"].default_value = 0.9
    return camera, material


def shoot(camera, folder, name, views, target, distance, height=None):
    """Stills of target from each view (degrees round the figure from its front); their paths."""
    paths = []
    for view in views:
        angle = math.radians(VIEWS[view])
        eye = Vector((math.sin(angle) * distance, -math.cos(angle) * distance, target.z if height is None else height))
        camera.location = eye
        camera.rotation_euler = (target - eye).to_track_quat("-Z", "Y").to_euler()
        bpy.context.scene.render.filepath = os.path.join(folder, "stills", "%s_%s.png" % (name, view))
        bpy.ops.render.render(write_still=True)
        paths.append(bpy.context.scene.render.filepath)
    return paths


def sheet(path, stills, columns):
    if shutil.which("magick"):
        subprocess.run(["magick", "montage", *stills, "-tile", "%dx" % columns, "-geometry", "420x600+2+2", path], check=True)
        print("PREVIEW", path)


def pose(armature, turns):
    """The rest pose with each (bone, axis, degrees) turned about the bone's head, in the
    armature's space, parents before children."""
    for bone in armature.pose.bones:
        bone.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    for name, axis, degrees in turns:
        bone = armature.pose.bones[name]
        head = bone.matrix.translation.copy()
        bone.matrix = Matrix.Translation(head) @ Matrix.Rotation(math.radians(degrees), 4, Vector(axis)) @ Matrix.Translation(-head) @ bone.matrix
        bpy.context.view_layer.update()


POSES = {
    # Loose: the trunk twisted, the head turned, an arm down and bent, the other across, a step.
    "loose": [("spine.001", (0, 0, 1), 12), ("spine.003", (1, 0, 0), 8), ("spine.006", (0, 0, 1), -25),
              ("upper_arm.L", (0, 1, 0), 65), ("forearm.L", (1, 0, 0), 70), ("upper_arm.R", (0, 1, 0), 40), ("upper_arm.R", (1, 0, 0), -100),
              ("forearm.R", (0, 1, 0), -60), ("thigh.L", (1, 0, 0), -35), ("shin.L", (1, 0, 0), 45), ("thigh.R", (1, 0, 0), 15)],
    # Seated, as at the kit: thighs level, arms down with the elbows bent.
    "seated": [("thigh.L", (1, 0, 0), -80), ("shin.L", (1, 0, 0), 80), ("thigh.R", (1, 0, 0), -80), ("shin.R", (1, 0, 0), 80),
               ("upper_arm.L", (0, 1, 0), 70), ("forearm.L", (1, 0, 0), 80), ("upper_arm.R", (0, 1, 0), -70), ("forearm.R", (1, 0, 0), 80),
               ("spine.004", (1, 0, 0), 15)],
}

(source, texture, folder), options = arguments()
if source.endswith(".blend"):
    bpy.ops.wm.open_mainfile(filepath=source)
else:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=source)
for extra in [o for o in bpy.data.objects if o.type in ("LIGHT", "CAMERA")]:
    bpy.data.objects.remove(extra)
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
body = next((o for o in meshes if o.name == options["mesh"]), None) if options["mesh"] else (meshes[0] if meshes else None)
if not body:
    raise SystemExit("PreviewCharacter: no mesh %s in %s (it has %s)" % (options["mesh"] or "", source, [o.name for o in meshes]))
armature = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
for other in meshes:
    other.hide_render = other is not body
body.hide_render = False
camera, material = stage(texture)
body.data.materials.clear()
body.data.materials.append(material)
os.makedirs(os.path.join(folder, "stills"), exist_ok=True)
name = body.name
if armature:
    armature.animation_data_clear()
    armature.data.pose_position = "REST"

sheet(os.path.join(folder, name + "_turnaround.png"), shoot(camera, folder, name, ("front", "q", "side", "bq", "back"), Vector((0, 0, 0.95)), 5.6), 5)
sheet(os.path.join(folder, name + "_closeups.png"),
      shoot(camera, folder, name + "_head", ("front", "q", "side", "bq"), Vector((0, 0, 1.6)), 1.9)
      + shoot(camera, folder, name + "_trunk", ("front", "q", "side", "bq"), Vector((0, 0, 1.25)), 2.6), 4)
for at, tag in options["at"]:
    sheet(os.path.join(folder, "%s_%s.png" % (name, tag)),
          shoot(camera, folder, "%s_%s" % (name, tag), ("front", "q", "side", "bq"), Vector(at[:3]), at[3], at[4] if len(at) > 4 else None), 4)
if options["poses"] and armature:
    armature.data.pose_position = "POSE"
    stills = []
    for label, turns in POSES.items():
        pose(armature, turns)
        stills += shoot(camera, folder, "%s_%s" % (name, label), ("front", "q", "side", "bq", "q2"), Vector((0, 0, 0.95)), 5.6)
    sheet(os.path.join(folder, name + "_poses.png"), stills, 5)
