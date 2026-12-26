"""blender -b --python Tools/InstrumentAssets/prepare_runtime.py
Export game-coordinate meshes with Z pre-flipped for Assimp ConvertToLeftHanded.
Drums use local animation origins; static hardware is exported separately.
"""
import bpy, json, secrets, sys
from pathlib import Path
from mathutils import Vector, Matrix
ROOT=Path(__file__).resolve().parents[2]/'Assets/Models/Instruments'
def export(name, objects, pivot=(0,0,0), rotation=None):
    dest=ROOT/'Runtime';dest.mkdir(exist_ok=True)
    bpy.ops.object.select_all(action='DESELECT')
    copies=[]
    for src in objects:
        ob=bpy.data.objects.new(src.name,src.data.copy());bpy.context.collection.objects.link(ob)
        mat=Matrix.Translation(-Vector(pivot)) @ src.matrix_world
        if rotation is not None:
            mat = rotation @ mat
        # From the audience the kit's +X runs to picture left. Reflect only
        # the raised wordmark, keeping the port, wings and hardware in place.
        front = name == 'Kick' and src.name == 'Kick lettering'
        ob.data.transform(Matrix.Diagonal((-1 if front else 1,1,-1,1)) @ mat)
        # Two reflections already preserve the lettering's outward winding.
        if not front:
            for poly in ob.data.polygons:poly.flip()
        ob.data.update();ob.select_set(True);copies.append(ob)
    # Join the rigid assembly to keep imports grouped by material rather than tiny objects.
    bpy.context.view_layer.objects.active=copies[0];bpy.ops.object.join()
    bpy.ops.wm.obj_export(filepath=str(dest/(name+'.obj')),export_selected_objects=True,forward_axis='Y',up_axis='Z',export_triangulated_mesh=True)
    meta=dest/(name+'.obj.meta')
    if not meta.exists():meta.write_text(json.dumps({'ConvertUnits':False,'FileType':'obj','GUID':secrets.token_hex(8)},indent=4)+'\n')
    bpy.data.objects.remove(bpy.context.object,do_unlink=True)
drums_only = '--' in sys.argv and sys.argv[sys.argv.index('--')+1:] == ['Drumkit']
for name in ([] if drums_only else ['MicStand','Guitar','Bass','Keyboard']):
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/name/(name+'.blend')))
    export(name,[o for o in bpy.context.scene.objects if o.type=='MESH'])
    if name == 'MicStand':
        # The hand mic uses the same capsule, centred 11 cm along local +Y from the palm.
        axis = Vector((0,.02,-.06)).normalized()
        grip = Vector((0,1.54,-.15)) - axis * .11
        rotation = axis.rotation_difference(Vector((0,1,0))).to_matrix().to_4x4()
        export('HandMic', [o for o in bpy.context.scene.objects if o.type == 'MESH'
                           and o.name.startswith(('Microphone body','Grille'))], grip, rotation)
bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Drumstick/Drumstick.blend'))
export('Drumstick',[bpy.data.objects['Drumstick']])
bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Drumkit/Drumkit.blend'))
meshes=[o for o in bpy.context.scene.objects if o.type=='MESH'];used=set()
# Authoring coordinates match Band's strike targets. Export moving pieces about their own
# origins and leave all support hardware at its assembled position.
for name in ('Kick','Snare','Tom1','Tom2','FloorTom'):
    parent=bpy.data.objects[name]
    objects=[o for o in meshes if o.parent==parent]
    used.update(objects)
    export(name,objects,parent.location)
for name in ('HiHat','Crash1','Crash2','Ride'):
    plate=bpy.data.objects[name]
    objects=[plate, *plate.children]
    used.update(objects)
    export(name,objects,bpy.data.objects[name].location)
export('DrumHardware',[o for o in meshes if o not in used])
print('Runtime exports complete')
