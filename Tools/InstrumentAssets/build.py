"""Run with blender -b --python Tools/InstrumentAssets/build.py -- Drumkit (or Guitar/Bass/MicStand).
Authored in game coordinates: metres, Y up, audience/front +Z.
"""
import bpy, math, sys, json
from pathlib import Path
from mathutils import Vector, Matrix
ROOT = Path(__file__).resolve().parents[2]
NAME = sys.argv[sys.argv.index('--')+1]
OUT = ROOT / 'Assets/Models/Instruments' / NAME
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.object.select_all(action='SELECT'); bpy.ops.object.delete(use_global=False)
def material(name, color, metal=0, rough=.4):
    m=bpy.data.materials.new(name); m.diffuse_color=(*color,1); m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF'); p.inputs['Base Color'].default_value=(*color,1)
    p.inputs['Metallic'].default_value=metal; p.inputs['Roughness'].default_value=rough
    return m
if NAME=='Drumkit':
    red=material('Candy ruby',(.39,.009,.021),.36,.21)
    edge=material('Black cherry',(.049,.003,.009),.35,.23)
    bronze=material('Raw bronze',(.34,.153,.026),.78,.31)
chrome=material('Satin chrome',(.52,.59,.64),.85,.24)
black=material('Rubber and black hardware',(.012,.016,.02),.1,.55)
head=material('Ivory coated head',(.78,.75,.66),0,.65)
gold=material('Brushed bronze',(.62,.39,.11),.8,.32)
wood=material('Maple',(.55,.31,.12),0,.4)
white=material('Ivory pickguard',(.87,.84,.71),0,.3)
def finish(o,name,mat):
    o.name=name; o.data.materials.append(mat); return o
def box(name,loc,size,mat,bevel=.005):
    bpy.ops.mesh.primitive_cube_add(size=1,location=loc); o=bpy.context.object; o.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if bevel:
        mod=o.modifiers.new('Machined edges','BEVEL'); mod.width=bevel; mod.segments=3
        bpy.ops.object.modifier_apply(modifier=mod.name)
    return finish(o,name,mat)
def rod(name,a,b,r,mat,vertices=16,r2=None):
    d=Vector(b)-Vector(a)
    bpy.ops.mesh.primitive_cone_add(vertices=vertices,radius1=r,radius2=r if r2 is None else r2,depth=d.length,location=(Vector(a)+Vector(b))/2)
    o=bpy.context.object; o.rotation_euler=d.to_track_quat('Z','Y').to_euler()
    for p in o.data.polygons: p.use_smooth=len(p.vertices)==4
    return finish(o,name,mat)
def ring(name,c,r,t,mat,axis='Y'):
    bpy.ops.mesh.primitive_torus_add(major_segments=48,minor_segments=6,location=c,major_radius=r,minor_radius=t)
    o=bpy.context.object
    if axis=='Y': o.rotation_euler[0]=math.pi/2
    for p in o.data.polygons:p.use_smooth=True
    return finish(o,name,mat)
def turned(name, center, profile, segments=48, front=False):
    """Spin (radius, height, finish to next row) around Y, or Z for the kick."""
    verts, faces, materials = [], [], []
    for row, (radius, height, mat) in enumerate(profile):
        for i in range(segments):
            angle = math.tau*i/segments
            verts.append((radius*math.cos(angle), radius*math.sin(angle), height))
            if mat is not None:
                a = row*segments+i
                b = row*segments+(i+1)%segments
                faces.append((a,b,b+segments,a+segments))
        if mat is not None:
            materials.append(mat)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    for mat in dict.fromkeys(materials):
        mesh.materials.append(mat)
    for face in mesh.polygons:
        face.material_index = mesh.materials.find(materials[face.index//segments].name)
        face.use_smooth = True
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    obj.location = center
    if not front:
        obj.rotation_euler.x = -math.pi/2
    return obj

def stand(name,x,z,h):
    collar = h*.57
    rod(name+' lower',(x,.085,z),(x,collar,z),.013,chrome)
    rod(name+' upper',(x,collar,z),(x,h,z),.008,chrome)
    for level in (.095,.235,collar):
        rod(name+' clamp',(x,level-.014,z),(x,level+.014,z),.021,black,12)
        rod(name+' ferrule',(x,level+.006,z),(x,level+.016,z),.022,chrome,12)
    rod(name+' lock',(x,collar,z),(x+.04,collar,z),.005,chrome,8)
    box(name+' key',(x+.04,collar,z),(.006,.012,.031),chrome,0)
    # Stagger adjacent tripods so their feet interleave under the ride.
    phase = {'Crash2 stand':90,'Ride stand':15,'Crash1 stand':30}.get(name,0)
    for i in range(3):
        a=math.radians(phase)+i*math.tau/3
        def leg(d,y):
            return (x+d*math.cos(a),y,z+d*math.sin(a))
        rod(name+' tripod',leg(0,.235),leg(.225,.024),.01,chrome,10)
        rod(name+' brace',leg(0,.095),leg(.149,.095),.006,chrome,8)
        rod(name+' boot',leg(.21,.038),leg(.235,.013),.018,black,10,.016)

def kick_face(x,y,z,r):
    # Annulus between non-concentric circles, open into the shaded shell.
    verts = []
    for cx, cy, radius in ((0,0,r),(.133,-.11,.056)):
        verts.extend((cx+radius*math.cos(i*math.tau/64),cy+radius*math.sin(i*math.tau/64),0)
                     for i in range(64))
    mesh = bpy.data.meshes.new('Resonant skin')
    mesh.from_pydata(verts, [], [(i,(i+1)%64,64+(i+1)%64,64+i) for i in range(64)])
    obj = bpy.data.objects.new('Ported head',mesh)
    bpy.context.collection.objects.link(obj)
    obj.location = (x,y,z)
    finish(obj,'Ported head',black)
    turned('Port sleeve',(x+.133,y-.11,z),[
        (.060,0,chrome),(.060,.002,gold),(.054,.002,black),(.054,-.04,None)],32,True)
    rod('Port lining',(x,y,z-.06),(x,y,z-.059),r,black,48)
    ring('Head pinstripe',(x,y,z),r-.019,.0015,gold,'Z')
    # Raised lettering stays legible in the untextured runtime mesh.
    bpy.ops.object.text_add(location=(x,y+.064,z+.001))
    text=bpy.context.object
    text.data.body='DRUMSMITH'
    text.data.align_x='CENTER'
    text.data.align_y='CENTER'
    text.data.size=.073
    text.data.shear=.19
    text.data.offset=.0011
    text.data.resolution_u=4
    bpy.ops.object.convert(target='MESH')
    finish(bpy.context.object,'Kick lettering',head)
    for side in (-1,1):
        for i in range(3):
            width=.187-.046*i
            base=.027-.032*i
            points=[(0,base-.048),(width,base),(width-.023,base-.018),(0,base-.061)]
            mesh=bpy.data.meshes.new('Wing')
            mesh.from_pydata([(side*u,v,0) for u,v in points],[],[(3,2,1,0) if side>0 else (0,1,2,3)])
            wing=bpy.data.objects.new('Wing',mesh)
            bpy.context.collection.objects.link(wing)
            wing.location=(x,y,z+.001)
            finish(wing,'Wing',gold if i==0 else head)

def drum(name,c,r,depth,kick=False,tilt=0):
    start=set(bpy.data.objects)
    half=depth/2
    # Rotate about the playing surface so the head centre stays at the chart target.
    angle=math.radians(tilt)
    c=Vector(c)+Vector((0,1-math.cos(angle),math.sin(angle)))*(half+.004)
    x,y,z=c
    def at(a,b,v):
        return (x+a,y+b,z+v) if kick else (x+a,y+v,z+b)
    # Matching racing stripes and dark end caps under the counterhoops.
    lacquer = chrome if name=='Snare' else red
    rows=[(-1,edge),(-.74,gold),(-.70,lacquer),(-.64,edge),(-.60,lacquer),
          (.60,edge),(.64,lacquer),(.70,gold),(.74,edge),(1,None)]
    turned(name+' shell',c,[(r,t*half,m) for t,m in rows],64,kick)
    for side in (-1,1):
        v=side*half
        if kick and side==1:
            kick_face(x,y,z+v+.004,r)
        else:
            rod(name+' head',at(0,0,v),at(0,0,v+side*.004),r,head,64)
        # Flanged steel rims, deep maple hoops with a lacquer centre on the kick.
        if kick:
            profile=[(.001,-.015,wood),(.006,-.012,edge),(.006,-.006,red),
                     (.006,.022,edge),(.006,.028,wood),(.004,.031,wood),
                     (-.01,.031,wood),(-.01,.004,None)]
        else:
            profile=[(0,-.012,chrome),(.009,-.01,chrome),(.009,-.005,chrome),
                     (.002,0,chrome),(.002,.012,chrome),(-.003,.012,chrome),
                     (-.004,.004,None)]
        if side<0:
            mats=[p[2] for p in profile[:-1]][::-1]+[None]
            profile=[(dr,h,m) for (dr,h,_),m in zip(reversed(profile),mats)]
        turned(name+' hoop',at(0,0,v),[(r+dr,h*side,m) for dr,h,m in profile],64,kick)
        for i in range(10 if kick else 8):
            a=(i+.5)*math.tau/(10 if kick else 8)
            def lug(d,t):
                return at((r+d)*math.cos(a),(r+d)*math.sin(a),v+side*t)
            length=min(half*.87,.095)
            rod(name+' lug mount',lug(-.003,-length+.015),lug(.014,-length+.015),.014,edge,8,.011)
            rod(name+' lug casing',lug(.013,-length),lug(.013,-length+.032),.012,chrome,8,.008)
            rod(name+' tension rod',lug(.013,-length+.032),lug(.013,.008),.0035,chrome,8)
            rod(name+' claw',lug(-.002,-.005),lug(.018,-.005),.009,chrome,8)
            rod(name+' bolt',lug(.013,.002),lug(.013,.012),.006,chrome,6)
    if name=='Snare':
        box('Strainer body',at(r+.013,0,0),(.021,.062,.04),chrome)
        rod('Throw lever',at(r+.016,0,.012),at(r+.036,.019,.05),.005,black,10)
        for wire in range(9):
            dx=(wire-4)*.004
            rod('Snare wire',at(dx,-r*.97,-half-.005),at(dx,r*.97,-half-.005),.001,chrome,6)
    elif not kick:
        for radius,offset,mat in [(.025,.005,gold),(.021,.007,edge),(.009,.009,chrome)]:
            rod(name+' vent badge',(x,y,z+r-.003),(x,y,z+r+offset),radius,mat,6)
    bpy.ops.object.empty_add(location=c)
    parent=bpy.context.object
    parent.name=name
    for o in set(bpy.data.objects)-start-{parent}:
        o.parent=parent
        o.matrix_parent_inverse=parent.matrix_world.inverted()
    parent.rotation_euler.x=-angle

def cymbal(name,x,y,z,r,tilt):
    stand(name+' stand',x,z,y-.05 if name=='HiHat' else y)
    if name!='HiHat':
        rod(name+' tilter',(x-.015,y-.032,z),(x+.015,y-.032,z),.019,chrome,12)
        rod(name+' sleeve',(x,y-.023,z),(x,y+.015,z),.009,black,12)
    # Bow and bell share the same continuous surface with narrow lathed bands.
    profile=[(.009,.031,gold),(.031,.029,gold),(.056,.01,gold),(.10,.003,gold),
             (r,-.003,gold),(r,0,gold)]
    for t in (.95,.90,.74,.71,.68,.52):
        profile.extend([(t*r,.024*(1-t)**2,bronze),((t-.009)*r,.024*(1-t+.009)**2,gold)])
    profile.extend([(.067,.012,bronze),(.058,.015,bronze),(.041,.032,gold),
                    (.032,.035,gold),(.009,.037,black),(.009,.031,None)])
    plate=turned(name,(x,y,z),profile,64)
    start=set(bpy.data.objects)
    rod(name+' felt',(x,y+.034,z),(x,y+.05,z),.017,black)
    rod(name+' pin',(x,y-.012,z),(x,y+(.133 if name=='HiHat' else .076),z),.005,chrome,10)
    for sign in (-1,1):
        rod(name+' wingnut',(x,y+.054,z),(x+sign*.019,y+.067,z),.005,chrome,8,.008)
    bpy.context.view_layer.update()
    for obj in set(bpy.data.objects)-start:
        obj.parent=plate
        obj.matrix_parent_inverse=plate.matrix_world.inverted()
    plate.rotation_euler.z=math.radians(tilt)

def drumstick():
    # The grip is 100 mm from the butt. The bead centre is 300 mm beyond it.
    ink=material('Stick ink',(.026,.016,.012),0,.45)
    hickory=material('Hickory',(.8,.52,.24),0,.35)
    turned('Drumstick',(0,0,0),[
        (.0001,-.2,hickory),(.005,-.199,hickory),(.0073,-.196,hickory),
        (.0073,-.035,ink),(.0073,-.031,hickory),(.0073,-.028,ink),
        (.0073,-.026,hickory),(.0073,.088,hickory),(.0067,.12,hickory),
        (.0045,.165,hickory),(.0036,.19,hickory),(.0049,.196,hickory),
        (.005,.2,hickory),(.0043,.2025,hickory),(.0025,.2043,hickory),
        (.0001,.205,None)],16)

def drumkit():
    drum('Kick',(0,.31,.9),.3,.44,True)
    drum('Snare',(-.16,.671,.6),.18,.13)
    drum('Tom1',(-.15,.846,.82),.14,.2,tilt=18)
    drum('Tom2',(.18,.836,.82),.15,.22,tilt=18)
    drum('FloorTom',(.52,.466,.52),.21,.42)
    stand('Snare basket',-.16,.6,.59)
    for i in range(3):
        a = i*math.tau/3
        rod('Basket arm',(-.16,.54,.6),(-.16+.178*math.cos(a),.611,.6+.178*math.sin(a)),.008,chrome)
    rod('Tom tree',(0,.60,.88),(0,.76,.88),.018,chrome)
    for x in (-.15,.18):
        rod('Tom mount',(0,.75,.88),(x,.78,.88),.012,chrome)
    for i in range(3):
        a=i*math.tau/3; x=.52+.214*math.cos(a); z=.52+.214*math.sin(a)
        rod('Leg bracket',(x,.394,z),(x,.444,z),.016,chrome,10)
        rod('Floor tom leg',(x,.48,z),(x,.17,z),.009,chrome)
        foot=(x+.036*math.cos(a),.015,z+.036*math.sin(a))
        rod('Splayed lower leg',(x,.17,z),foot,.009,chrome)
        rod('Leg boot',foot,(foot[0],.005,foot[2]),.014,black)
    for x in [-.28,.28]:
        rod('Spur socket',(x,.26,.96),(x*1.16,.26,.96),.027,chrome)
        rod('Kick spur',(x*1.14,.26,.96),(x*1.4,.025,1.1),.012,chrome)
        rod('Spur boot',(x*1.38,.049,1.086),(x*1.41,.012,1.108),.017,black,12,.022)
    for args in [('HiHat',-.44,.97,.56,.18,0),('Crash1',-.6,1.26,.98,.23,-12),
                 ('Crash2',.55,1.30,1.04,.24,10),('Ride',.72,1.04,.76,.28,15)]:cymbal(*args)
    turned('HiHat lower plate',(-.44,.957,.56),[
        (.009,-.032,gold),(.035,-.029,gold),(.06,-.01,gold),(.18,-.003,gold),
        (.18,0,gold),(.06,-.007,gold),(.035,-.026,gold),(.009,-.029,None)])
    rod('HiHat pull rod',(-.44,.914,.56),(-.44,.96,.56),.005,chrome,10)
    rod('HiHat cup',(-.44,.908,.56),(-.44,.929,.56),.02,black,16,.035)
    for x,z in [(.12,.52),(-.26,.44)]:
        box('Pedal base',(x,.018,z),(.09,.024,.23),black)
        box('Pedal footboard',(x,.04,z),(.065,.012,.18),chrome)
        for j in range(5):box('Pedal grip',(x,.048,z-.06+j*.025),(.06,.004,.004),black,.001)
    rod('HiHat pedal linkage',(-.26,.035,.51),(-.44,.085,.56),.006,chrome)
    rod('Kick pedal tower',(.12,.03,.62),(.12,.13,.62),.015,black)
    rod('Kick beater shaft',(.12,.12,.62),(.12,.29,.66),.005,chrome)
    rod('Kick felt beater',(.12,.29,.65),(.12,.29,.681),.026,head)
    stand('Throne',0,-.04,.49)
    rod('Throne pan',(0,.465,-.04),(0,.50,-.04),.11,chrome,32,.175)
    turned('Throne bolster',(0,.49,-.04),[
        (.16,0,black),(.185,.009,black),(.19,.022,black),(.19,.066,red),
        (.19,.072,black),(.182,.085,black),(.165,.09,None)])
    rod('Throne cushion',(0,.57,-.04),(0,.58,-.04),.165,black,48)

# Smooth carved outline, extruded along the instrument face (+Z).
# Linear RGB. Keep finish slots independent of the fixed strings, frets and inlays.
FINISHES = {
    'Guitar': dict(body=(.94,.92,.86), hardware=(.94,.52,.105), guard=(.018,.014,.012)),
    'Bass': dict(body=(.005,.205,.172), hardware=(.62,.70,.78), guard=(.91,.85,.71)),
}

def stringed(bass=False):
    colors = FINISHES[NAME]
    paint = material(NAME+' Body', colors['body'], .38 if bass else .1, .2)
    metal = material(NAME+' Hardware', colors['hardware'], .82, .22)
    guard = material(NAME+' Pickguard', colors['guard'], .05, .25)
    ebony = material('Ebony', (.024,.015,.012), 0, .35)
    pearl = material('Pearl', (.9,.88,.8), .15, .22)
    steel = material('String steel', (.73,.74,.71), .58, .28)

    # Work in millimetres here. The bridge and scale match Band::BuildStringed.
    bridge = 170
    scale = 810 if bass else 648
    nut = bridge-scale
    count = 4 if bass else 6
    def metres(p):
        return Vector(p)*.001

    def block(name, center, dimensions, mat, edge=0):
        return box(name, metres(center), metres(dimensions), mat, edge*.001)

    def pin(name, a, b, radius, mat, sides=16, end=None):
        return rod(name, metres(a), metres(b), radius*.001, mat, sides,
                   None if end is None else end*.001)

    def disc(name, x, y, bottom, top, radius, mat, end=None):
        return pin(name, (x,y,bottom), (x,y,top), radius, mat, 24, end)

    def plate(name, points, layers, curved=True):
        """CCW outline swept through (height, inward offset, material) edge bands."""
        path = []
        for i, point in enumerate(points):
            if not curved:
                path.append(Vector(point))
                continue
            a,b,c,d = [Vector(points[j%len(points)]) for j in (i-1,i,i+1,i+2)]
            for k in range(6):
                t = k/6
                path.append(.5*(2*b+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t))
        n = len(path)
        normals = []
        for i,p in enumerate(path):
            tangent = ((p-path[i-1]).normalized()+(path[(i+1)%n]-p).normalized()).normalized()
            normals.append(Vector((-tangent.y,tangent.x)))
        # Narrow the binding around tight horn tips so inset contours cannot fold over.
        max_inset = max(layer[1] for layer in layers)
        if max_inset:
            limits = [max_inset]*n
            for i,p in enumerate(path):
                length = (p-path[i-1]).length
                turn = (normals[i]-normals[i-1]).length
                if turn:
                    radius = length/turn
                    limits[i] = min(limits[i],.75*radius)
                    limits[i-1] = min(limits[i-1],.75*radius)
            for step in (1,-1):
                for j in range(2*n):
                    i = (j*step)%n
                    prev = (i-step)%n
                    limits[i] = min(limits[i],limits[prev]+.3*(path[i]-path[prev]).length)
            normals = [v*(limit/max_inset) for v,limit in zip(normals,limits)]
        vertices, faces, materials = [], [], []
        for z, inset, mat in layers:
            start = len(vertices)
            for p,normal in zip(path,normals):
                vertices.append(metres((*(p+normal*inset),z)))
            if not start:
                faces.append(tuple(reversed(range(n))))
                materials.append(mat)
            else:
                for i in range(n):
                    a,b = start+i,start+(i+1)%n
                    faces.append((a-n,b-n,b,a))
                    materials.append(mat)
        faces.append(tuple(range(start,start+n)))
        materials.append(layers[-1][2])
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(vertices,[],faces)
        slots = list(dict.fromkeys(materials))
        for mat in slots:
            mesh.materials.append(mat)
        for face,mat in zip(mesh.polygons,materials):
            face.material_index = slots.index(mat)
            face.use_smooth = curved and len(face.vertices)==4
        mesh.update()
        obj = bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(obj)
        return obj

    def flat(name, points, bottom, top, mat):
        return plate(name, points, [(bottom,0,mat),(top,0,mat)], False)

    if bass:
        body = [(246,10),(230,92),(181,145),(104,160),(37,138),(-36,112),
                (-130,131),(-238,126),(-299,100),(-309,79),(-289,69),
                (-205,81),(-155,67),(-139,34),(-150,0),(-132,-40),
                (-139,-69),(-174,-83),(-216,-74),(-232,-81),(-230,-99),(-190,-126),
                (-126,-135),(-45,-105),(12,-114),(94,-165),(170,-156),(225,-103)]
        rim = [(-26,9,paint),(-24,4,paint),(-20,1,paint),(-16,0,paint),
               (20,0,paint),(25,1,paint),(29,5,paint),(30,10,paint)]
        pickguard = [(-130,28),(-165,75),(-243,97),(-140,108),(-32,86),
                     (36,68),(59,29),(52,-32),(79,-82),(26,-75),
                     (-55,-69),(-104,-52),(-130,-29)]
        screws = [(-179,95),(-85,90),(32,57),(44,-26),(60,-73),(-86,-48)]
        controls = [(99,-89),(132,-104),(167,-110)]
    else:
        body = [(325,0),(314,74),(277,129),(220,160),(153,166),(97,148),
                (47,114),(7,108),(-50,122),(-102,111),(-139,79),(-154,33),
                (-153,-25),(-127,-33),(-105,-56),(-105,-85),(-121,-101),(-121,-113),
                (-106,-119),(-66,-120),(-5,-105),(39,-109),(101,-148),
                (156,-166),(222,-160),(278,-128),(314,-74)]
        rim = [(-27,5,paint),(-26,2,paint),(-23,0,paint),(17,0,paint),
               (23,0,metal),(25,1,metal),(26,3,ebony),(27,5,pearl),
               (27.5,6,ebony),(28,8,metal),(30,12,paint)]
        pickguard = [(-58,-42),(25,-42),(96,-42),(117,-45),(110,-56),(58,-85),
                     (17,-83),(-39,-65),(-62,-57)]
        screws = [(-51,-51),(48,-74)]
        controls = [(164,-78),(213,-65),(188,-119),(237,-106)]
        disc('Switch washer',-79,75,29,32,16,ebony)
        disc('Switch collar',-79,75,32,37,7,metal)
        pin('Toggle',(-79,75,36),(-85,80,52),2,metal)
        pin('Toggle tip',(-84,79,48),(-88,82,58),4,pearl)
    plate('Body',body,rim)
    plate('Bevelled guard',pickguard[::-1],[(29,0,guard),(32,0,pearl if not bass else ebony),(34,2,guard)])
    for x,y in screws:
        disc('Guard screw',x,y,33,35,2.3,metal)
        block('Slot',(x,y,35),(3,.65,.3),ebony)
    for x,y in controls:
        disc('Control skirt',x,y,29,34,13,metal)
        disc('Knurled grip',x,y,34,45,12,black,9)
        disc('Control cap',x,y,45,46,8,metal)
        block('Index',(x-4,y,46),(6,1.4,.5),ebony)
    tail = 246 if bass else 325
    pin('Strap stud',(tail-4,0,0),(tail+9,0,0),4,metal,16,8)

    frets = 20 if bass else 22
    def fret_x(i):
        return bridge-scale*2**(-i/12)
    joint = fret_x(frets)+6
    width = 32 if bass else 28
    def taper(start, end):
        return [(nut,-start),(joint,-end),(joint,end),(nut,start)]
    neck = flat('Neck',taper(21,width),-7,31,wood if bass else paint)
    bpy.context.view_layer.objects.active = neck
    bevel = neck.modifiers.new('Rounded neck','BEVEL')
    bevel.width = .008
    bevel.segments = 6
    bpy.ops.object.modifier_apply(modifier=bevel.name)
    block('Heel',(-125,0,0),(76,49,50),wood if bass else paint,8)
    flat('Bound fingerboard',taper(22,width+1),27,38,pearl)
    flat('Fingerboard',taper(20.5,width-.5),37,39,ebony)
    block('Nut',(nut,0,40),(6,44,10),pearl,1)
    for i in range(1,frets+1):
        x = fret_x(i)
        half = 21+(width-21)*(x-nut)/(joint-nut)
        block('Fret %02d'%i,(x,0,40),(2,2*half,2.4),chrome,.6)
        if i in (1,3,5,7,9,12,15,17,19,21):
            mid = (x+fret_x(i-1))/2
            if bass:
                if i!=1:
                    for y in ([-11,11] if i==12 else [0]):
                        disc('Position dot',mid,y,38,39.3,4,pearl)
            else:
                h = min(9,(x-mid)*.66)
                flat('Pearl block',[(mid-h,-half+7),(mid+h,-half+5),
                                    (mid+h,half-5),(mid-h,half-7)],38,39.3,pearl)

    if bass:
        profile = [(4,21),(-33,35),(-160,8),(-196,7),(-216,-9),(-210,-34),
                   (-186,-44),(-138,-31),(-66,-16),(-26,-27),(4,-21)]
        bands = [(-5,2,wood),(-3,0,wood),(23,0,wood),(25,2,wood)]
    else:
        profile = [(5,21),(-19,32),(-43,36),(-104,36),(-161,44),(-168,30),
                   (-175,16),(-169,0),(-175,-16),(-168,-30),(-161,-44),
                   (-104,-36),(-43,-36),(-19,-32),(5,-21)]
        bands = [(-5,2,paint),(-3,0,paint),(21,0,paint),(24,1,metal),(25,3,ebony)]
    plate('Headstock',[(nut+x,y) for x,y in profile],bands)
    if not bass:
        for offset in (-7,7):
            x = nut-117+offset
            flat('Split diamond',[(x-6,0),(x,-14),(x+6,0),(x,14)],24,25.5,pearl)

    spread = 28.5 if bass else 26
    for x in ([-9,105] if bass else [21,122]):
        if bass:
            block('Single coil',(x,0,38),(21,87,16),black,3)
        else:
            block('Humbucker ring',(x,0,35),(47,91,11),ebony,3)
            block('Pickup cover',(x,0,41),(38,72,13),metal,3)
        for i in range(count):
            y = (2*i/(count-1)-1)*(spread+(18-spread)*(bridge-x)/scale)
            for offset in ([-4,4] if bass else [11]):
                disc('Pole piece',x+offset,y,45,48,2.3,chrome if bass else ebony)
    block('Bridge',(bridge,0,37),(33 if bass else 15,85,15),metal,2)
    if not bass:
        block('Stop bar',(225,0,38),(19,85,17),metal,5)
        for x in (bridge,225):
            for y in (-37,37):
                disc('Mounting stud',x,y,29,47,7,metal)
                block('Stud slot',(x,y,47),(10,1.5,.4),ebony)

    # Each string follows a single path. Number from the treble side.
    for i in range(count):
        lane = 2*i/(count-1)-1
        y = spread*lane
        if bass:
            tx,ty = nut-37-45*(3-i), 16-10*(3-i)
            side = 1
            reach = ty+42
        else:
            rank = min(i,5-i)
            side = -1 if i<3 else 1
            tx,ty = nut-39-45*rank, side*(24-3*rank)
            reach = side*52
        disc('Tuner bushing',tx,ty,24,29,8 if bass else 6,metal)
        disc('Tuner post',tx,ty,28,39,4 if bass else 3.4,metal)
        disc('Machine head',tx,ty,-14,-4,9,metal)
        pin('Worm shaft',(tx,ty,-9),(tx,reach,-9),3,metal)
        block('Tuning paddle',(tx,reach,-9),(26 if bass else 19,16,10),metal,4)
        block('Saddle',(bridge,y,47),(10,13 if bass else 7,10),metal,1)
        if bass:
            block('String ferrule',(190,y,37),(11,14,16),metal,2)
        path = [(190 if bass else 225,y,42),(bridge,y,52),(nut,18*lane,45),(tx,ty,35)]
        radius = .76+.22*i if bass else .44+.09*i
        for part,a,b in zip(('tail','scale','post'),path,path[1:]):
            pin('String %d %s'%(i+1,part),a,b,radius,steel,8)

def micstand():
    # Local root at floor; microphone height follows Band::BuildMicStand default.
    rod('Tripod socket',(0,.105,0),(0,.18,0),.027,black,16,r2=.021)
    for i in range(3):
        angle = (i + 0.25) * math.tau / 3
        x, z = math.cos(angle), math.sin(angle)
        rod('Folding leg',(.014*x,.145,.014*z),(.245*x,.022,.245*z),.012,black,10)
        rod('Leg brace',(.018*x,.07,.018*z),(.142*x,.079,.142*z),.006,chrome,8)
        rod('Foot ferrule',(.219*x,.032,.219*z),(.255*x,.017,.255*z),.016,black,10)
    rod('Boom pivot',(-.034,1.40,0),(.034,1.40,0),.032,black,16)
    rod('Pivot wing screw',(.036,1.40,0),(.048,1.40,0),.021,chrome,8)
    rod('Counterweight',(0,1.355,.125),(0,1.377,.070),.023,black,12)
    rod('Short boom',(0,1.355,.125),(0,1.46,-.055),.009,chrome,16)
    rod('Lower tube',(0,.035,0),(0,.86,0),.012,black,24)
    rod('Telescoping tube',(0,.8,0),(0,1.40,0),.008,chrome,24)
    rod('Height clutch',(0,.79,0),(0,.86,0),.021,black,24)
    for y in [.8,.815,.83,.845]:ring('Clutch grip',(0,y,0),.021,.0015,black)
    rod('Mic clip',(0,1.46,-.055),(0,1.50,-.047),.023,black)
    rod('Microphone body',(0,1.48,.015),(0,1.53,-.12),.021,black,32,r2=.025)
    rod('Grille collar',(0,1.526,-.109),(0,1.53,-.12),.027,gold,24)
    rod('Grille',(0,1.53,-.12),(0,1.55,-.18),.029,black,24,r2=.023)
    axis=Vector((0,.02,-.06)).normalized(); centre=Vector((0,1.54,-.15))
    for j in range(9):
        c=centre+axis*((j-4)*.006)
        ob=ring('Grille woven ring',c,.027,.0007,chrome,'Z')
        ob.rotation_euler=axis.to_track_quat('Z','Y').to_euler()
    u=Vector((1,0,0));v=axis.cross(u)
    for i in range(16):
        off=(u*math.cos(i*math.tau/16)+v*math.sin(i*math.tau/16))*.027
        rod('Grille woven rib',centre+off-axis*.026,centre+off+axis*.026,.0008,chrome,6)
    # Cable drops from the mic and loops naturally onto the floor.
    cu=bpy.data.curves.new('Cable','CURVE');cu.dimensions='3D';cu.bevel_depth=.003;cu.bevel_resolution=2
    sp=cu.splines.new('BEZIER');ps=[(0,1.48,.03),(.045,1.35,.08),(.035,.8,.04),(.025,.1,.03),(.15,.008,.2),(.38,.008,.17),(.45,.008,-.05),(.3,.008,-.18),(.12,.008,-.14)]
    sp.bezier_points.add(len(ps)-1)
    for p,co in zip(sp.bezier_points,ps):p.co=co;p.handle_left_type=p.handle_right_type='AUTO'
    ob=bpy.data.objects.new('Microphone cable',cu);bpy.context.collection.objects.link(ob);ob.data.materials.append(black)

def keyboard():
    panel=material('Anodised graphite',(.035,.043,.052),.5,.38)
    led=material('Display blue',(.025,.24,.36),.15,.25)
    box('Stage piano chassis',(0,.917,.42),(1.2,.085,.34),panel,.018)
    for x in [-.583,.583]:box('Walnut end cheek',(x,.93,.42),(.034,.08,.34),wood,.009)
    # 61 keys: 36 white naturals and 25 black accidentals, front edge toward player (-Z).
    pitch=1.07/36
    for i in range(36):
        x=-.535+(i+.5)*pitch
        box('White key %02d'%i,(x,.963,.347),(pitch-.001,.018,.174),white,.002)
        if i<35 and i%7 in [0,1,3,4,5]:
            box('Black key %02d'%i,(x+pitch/2,.981,.389),(pitch*.57,.025,.092),black,.002)
    box('Control panel',(0,.963,.514),(1.09,.012,.09),panel,.004)
    box('Display bezel',(0,.972,.515),(.17,.008,.065),black,.004)
    box('LCD',(0,.977,.515),(.14,.002,.045),led,.002)
    for i in range(4):box('LCD meter',(-.05+i*.028,.979,.514),(.014,.001,.024),white,.001)
    for i in range(8):
        x=-.48+i*.035
        rod('Encoder',(x,.97,.52),(x,.99,.52),.011,black,20)
        box('Encoder indicator',(x,.991,.523),(.002,.001,.009),white,.0004)
    for i in range(8):
        x=.19+i*.042
        box('Fader track',(x,.971,.516),(.003,.002,.052),black,.001)
        box('Fader cap',(x,.979,.512),(.025,.009,.012),chrome,.002)
    for z in [.32,.52]:
        for side in [-1,1]:
            rod('Double X stand',(side*.38,.04,z),(-side*.38,.87,z),.016,black,20)
        rod('Stand pivot',(0,.455,z-.025),(0,.455,z+.025),.028,chrome,24)
    for x in [-.38,.38]:
        rod('Stand foot',(x,.025,.22),(x,.025,.62),.022,black,20)
        rod('Stand cradle',(x,.866,.27),(x,.866,.58),.018,black,20)
    box('Sustain pedal',(.16,.025,.30),(.075,.035,.18),black,.012)
    box('Sustain tread',(.16,.048,.28),(.048,.008,.11),chrome,.004)

{'Drumkit':drumkit,'Drumstick':drumstick,'Guitar':lambda:stringed(False),'Bass':lambda:stringed(True),'MicStand':micstand,'Keyboard':keyboard}[NAME]()
# Freeze only geometry modifiers, preserving named object origins and assembly parents.
bpy.ops.object.select_all(action='DESELECT')
for o in list(bpy.context.scene.objects):
    if o.type=='CURVE':
        o.select_set(True);bpy.context.view_layer.objects.active=o;bpy.ops.object.convert(target='MESH');o.select_set(False)
models=list(bpy.context.scene.objects)
for o in models:o.select_set(True)
bpy.ops.wm.obj_export(filepath=str(OUT/(NAME+'.obj')),export_selected_objects=True,forward_axis='Y',up_axis='Z',export_triangulated_mesh=True)
bpy.ops.export_scene.fbx(filepath=str(OUT/(NAME+'.fbx')),use_selection=True,axis_forward='-Z',axis_up='Y',add_leaf_bones=False,bake_anim=False)
# Record local transforms for eventual replacement/animation hookup.
manifest={'name':NAME,'units':'metres','coordinates':'Y up, +Z front; stringed neck along -X','objects':[]}
triangles=0
for o in models:
    if o.type=='MESH':o.data.calc_loop_triangles();triangles+=len(o.data.loop_triangles)
    manifest['objects'].append({'name':o.name,'parent':o.parent.name if o.parent else None,'position':list(o.location)})
manifest['triangles']=triangles
(OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
# Studio previews are rendered from geometry, not image-generated concepts.
scene=bpy.context.scene;scene.render.engine='CYCLES';scene.cycles.samples=32
scene.render.resolution_x=1200;scene.render.resolution_y=1000;scene.render.resolution_percentage=100
scene.world.color=(.16,.16,.16);scene.render.image_settings.file_format='PNG'
if NAME=='Drumkit': target=Vector((0,.65,.6));cam=(2,2.1,5);ortho=2.43
elif NAME=='Drumstick':
    target=Vector((0,0,0));cam=(0,0,2);ortho=.14
    scene.render.resolution_x=350
    scene.render.resolution_y=1100
elif NAME=='Keyboard':target=Vector((0,.55,.42));cam=(1.7,1.8,-2.3);ortho=1.65
elif NAME=='MicStand':target=Vector((.1,.8,0));cam=(2,1.9,3.5);ortho=2
else:
    target=Vector((-.165 if NAME=='Guitar' else -.305,0,0))
    cam=target+Vector((.22,-.87,3))
    ortho=1.06 if NAME=='Guitar' else 1.19
    scene.render.resolution_x=2000
    scene.render.resolution_y=760
bpy.ops.object.camera_add(location=cam);camera=bpy.context.object;camera.name='Preview camera';camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler();back=(camera.location-target).normalized(); right=Vector((0,1,0)).cross(back).normalized(); up=back.cross(right); camera.rotation_euler=Matrix((right,up,back)).transposed().to_euler();camera.data.type='ORTHO';camera.data.ortho_scale=ortho;scene.camera=camera
for loc,power,size in [((1,4,4),450,4),((-3,2,1),350,3),((0,3,-3),650,2)]:
    bpy.ops.object.light_add(type='AREA',location=loc);o=bpy.context.object;o.data.energy=power;o.data.shape='DISK';o.data.size=size;o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
scene.render.film_transparent=True
bpy.ops.object.select_all(action='DESELECT')
for o in models:o.select_set(True)
bpy.context.view_layer.objects.active=next(o for o in models if o.type=='MESH')
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/(NAME+'.blend')))
scene.render.filepath=str(OUT/'preview.png');bpy.ops.render.render(write_still=True)
print('ASSET_COMPLETE',NAME,triangles)
