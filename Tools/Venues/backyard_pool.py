"""Backyard's deep end. The coping is in venue metres, inflatables pivot at the waterline."""
import json
import math
import random

from backyard_guests import guest
from backyard_meshes import MODELS, geo, mesh_file, save


LOCAL = 'Assets/Venues/Backyard/'
WATER = -.075


def _ring(m, radius, thickness, height, y, colours, count=24, stretch=1.0):
    """Inflated torus, split into coloured vinyl panels along its circumference."""
    def point(i, j):
        a, b = math.tau*i/count, math.tau*j/10
        r = radius + thickness*math.cos(b)
        return stretch*r*math.cos(a), y+height*math.sin(b), r*math.sin(a)
    for i in range(count):
        ink = colours[i*len(colours)//count]
        for j in range(10):
            m.face([point(i,j), point(i,j+1), point(i+1,j+1), point(i+1,j)], ink)


def _sweep(m, path, ink, z=0, n=10):
    """Sweep an elliptical section along a profile of (x, y, side radius, depth radius)."""
    last = None
    for j, (x,y,r,d) in enumerate(path):
        a, b = path[max(0,j-1)], path[min(len(path)-1,j+1)]
        tangent = math.atan2(b[1]-a[1], b[0]-a[0])
        ring = []
        for i in range(n):
            t = math.tau*i/n
            side = r*math.cos(t)
            ring.append((x-side*math.sin(tangent), y+side*math.cos(tangent), z+d*math.sin(t)))
        if last:
            colour = ink[j-1] if isinstance(ink,tuple) else ink
            for i in range(n):
                m.face([last[i-1],last[i],ring[i],ring[i-1]], colour)
        last = ring


def flamingo():
    m = geo.Mesh('PinkFlamingo', 'Oversized flamingo pool float. Profile toward +X, pivot at water.')
    _ring(m,.75,.31,.275,.115,['pink'],stretch=1.14)
    # S-shaped neck, round crown and a plump tail swept up off the water.
    _sweep(m,[(.81,.15,.27,.29),(.97,.4,.24,.25),(.99,.60,.185,.21),
              (.87,.79,.159,.18),(.67,.98,.15,.17),(.6,1.15,.154,.174),
              (.63,1.34,.18,.194),(.76,1.48,.205,.221),(.93,1.52,.248,.239),
              (1.11,1.48,.211,.205),(1.2,1.41,.14,.137),(1.22,1.36,0,0)],'pink',n=12)
    _sweep(m,[(-.78,.18,.19,.3),(-1.03,.31,.22,.31),(-1.22,.52,.16,.24),
              (-1.32,.76,.075,.13),(-1.36,.84,0,0)],'pink')
    for side in (-1,1):
        _sweep(m,[(-.78,.57,0,0),(-.59,.42,.138,.102),(-.36,.35,.18,.166),
                  (-.02,.30,.205,.21),(.24,.29,.159,.18),(.46,.27,0,0)],'pink',.8*side)
    mesh_file(m, False)

    trim = geo.Mesh('FlamingoPrint', 'Two-tone hooked bill, glossy eyes, wing flashes and grab handles.')
    _sweep(trim,[(1.071,1.453,.175,.188),(1.235,1.41,.168,.171),
                 (1.36,1.345,.133,.141),(1.433,1.247,.104,.115),
                 (1.44,1.117,.059,.067),(1.419,1.066,0,0)],
           ('cream','cream','black','black','black'))
    for side in (-1,1):
        for x,y,r,z,ink in [(.974,1.538,.092,.243,'white'),(1,1.542,.058,.255,'black'),
                            (.981,1.565,.018,.264,'white')]:
            trim.tube((x,y,side*(z-.05)),(x,y,side*z),r,r,ink,12)
        # Raised feather patches along the bulge of the wing.
        for i in range(3):
            x = -.381 + .178*i
            z = (.94,.969,.987)[i]*side
            y = .361 - .028*i
            _sweep(trim,[(x-.079,y+.102,0,0),(x+.016,y-.007,.035,.043),
                         (x+.096,y-.033,0,0)],'violet' if i==1 else 'cream',z,n=6)
        v = side*.402
        for x in (.613,.832):
            trim.tube((x,.31,v),(x,.464,v),.025,.022,'rubber')
            trim.tube((x,.333,v),(x,.386,v),.054,.046,'wine')
        trim.tube((.602,.464,v),(.845,.464,v),.026,.026,'rubber')
    mesh_file(trim, False)


def floats():
    m = geo.Mesh('CabanaChair', 'Striped pool armchair with inflated ribs, pillow, cup holder and valve.')
    for i in range(5):
        x = (i-2)*.16
        m.tube((x,.079,-.57),(x,.079,.325),.107,.111,'cream' if i%2 else 'orange',9)
    for x in (-.447,.447):
        m.tube((x,.134,-.58),(x,.134,.287),.151,.157,'yellow',9)
        m.tube((x,.135,.285),(x,.135,.38),.156,.095,'white',9)
        m.tube((x,.19,-.48),(x,.381,-.525),.149,.145,'white',9)
    for i in range(3):
        y, z = .215+i*.181, -.46-i*.04
        m.tube((-.45,y,z),(.45,y,z),.121,.121,'orange' if i!=1 else 'white',10)
    m.tube((.46,.263,.117),(.46,.315,.117),.108,.104,'white',10)
    m.tube((.46,.314,.117),(.46,.32,.117),.078,.076,'rubber',10)
    m.tube((-.46,.28,.118),(-.46,.309,.118),.037,.03,'navy')
    mesh_file(m, False)
    m = geo.Mesh('SherbetRing', 'Candy-striped vinyl inner tube with matching valve.')
    _ring(m,.45,.192,.18,.077,['orange','white','pink','white']*3)
    m.tube((0,.235,.456),(0,.275,.456),.036,.027,'navy')
    mesh_file(m, False)


def surround():
    m = geo.Mesh('PoolCoping', 'Limestone coping, mosaic liner, springboard, steel ladder and handrails.')
    # The lawn leaves an opening [5..11] by [-10..-2]. Bridge it with the liner
    # and grout, then inset the tile faces slightly to let the seams show.
    for side in (-1,1):
        x = 8+side*3.1
        m.box((x,-.176,-6),(.78,.42,6.8),'slate')
        for i in range(10):
            m.box((x,.053,-9.06+i*.68),(.79,.054,.666),'silver' if i%4 else 'canvas')
        z = -6+side*4
        m.box((8,-.176,z),(6.99,.42,1.2),'slate')
        for row in (-1,1):
            for i in range(10):
                m.box((4.85+i*.7,.053,z+row*.3),(.685,.054,.59),'silver' if (i+row)%4 else 'canvas')
        for i in range(40):
            ink = ('aqua','teal','teal','white','teal')[i%5]
            m.box((8+side*2.70,-.015,-9.315+i*.17),(.047,.116,.162),ink)
        for i in range(32):
            ink = ('white','teal','aqua','teal')[i%4]
            m.box((5.384375+i*.16875,-.015,-6+side*3.389),(.161,.116,.048),ink)
    # Springboard and non-slip tip stripes.
    for z,h in [(-1.31,0),(-1.91,.08)]:
        m.box((7.48,h+.047,z),(.595,.094,.222),'navy')
        m.box((7.48,.208,z),(.402,.253,.103),'silver')
    m.box((7.48,.37,-2.26),(.519,.076,2.28),'white')
    m.box((7.48,.411,-2.24),(.457,.01,2.18),'teal')
    for z in (-3.275,-3.16,-3.045):
        m.box((7.48,.42,z),(.458,.009,.056),'aqua')
    for x in (7.307,7.653):
        for z in (-1.32,-1.91):
            m.tube((x,.415,z),(x,.43,z),.024,.024,'navy',6)
    for side, z0 in [(-1,-7.93),(1,-3.69)]:
        for z in (z0-.277,z0+.277):
            x = 8+side*3.088
            m.tube((x,.075,z),(x,.121,z),.088,.075,'slate')
            path = [(x-side*d,y,z) for d,y in [(0,.12),(0,.454),(.042,.561),
                    (.158,.624),(.32,.637),(.473,.568),(.526,.451),(.526,-.227)]]
            for a,b in zip(path,path[1:]):
                m.tube(a,b,.034,.034,'silver',8,caps=False)
            for p in path[1:-1]:
                m.sphere(p,.037,'silver',sides=6,bands=3)
        m.box((8+side*2.56,-.018,z0),(.137,.047,.543),'teal')
    mesh_file(m, False)


def poolside():
    m = geo.Mesh('Poolside', 'Striped towel, flip-flops, scattered sunglasses, abandoned drinks on the lip.')
    for i in range(14):
        ink = ('aqua','white','blue','teal','teal','white','teal')[i%7]
        m.box((7.02+i*.141,.092,-9.85),(.141,.022,.80),ink)
    for x in (6.95,8.923):
        for j in range(10):
            m.box((x,.088,-10.212+j*.081),(.102,.015,.032),'white')
    for x,z,dx in [(9.44,-9.824,.055),(9.616,-9.998,-.064)]:
        for a,b in [(.085,.02),(-.091,-.05)]:
            m.tube((x-dx*a*5,.082,z+a),(x-dx*a*5,.109,z+a),.069+b*.23,.069+b*.23,'navy',8)
        m.box((x,.096,z),(.115,.026,.18),'navy')
        for side in (-1,1):
            m.tube((x+side*.05,.106,z-.025),(x-dx*.381,.145,z+.077),.011,.012,'pink',6)
    for x in (7.99,8.064):
        m.tube((x,.104,-10.046),(x,.119,-10.046),.036,.034,'yellow')
        m.tube((x,.119,-10.046),(x,.122,-10.046),.029,.029,'black')
    m.box((8.031,.117,-10.046),(.021,.01,.01),'yellow')
    for x,z,ink in [(11.11,-5.773,'pink'),(11.25,-5.75,'teal'),(5.05,-9.831,'pink'),
                    (5.22,-9.62,'teal'),(9.08,-9.934,'orange'),(9.21,-10.035,'pink')]:
        m.tube((x,.081,z),(x,.245,z),.039,.04,'silver')
        m.tube((x,.10,z),(x,.23,z),.041,.041,ink)
        m.tube((x,.245,z+.013),(x,.247,z+.013),.012,.011,'navy',6)
    mesh_file(m, False)


def water():
    m = geo.Mesh('PoolFacets', 'Broken lamplight on shallow irregular facets over opaque blue water.')
    rng = random.Random(3309)
    def point(i,j):
        dx = rng.uniform(-.066,.066) if 0<i<18 else 0
        dz = rng.uniform(-.054,.054) if 0<j<25 else 0
        return 5.29+.301*i+dx, WATER+rng.uniform(-.011,.011), -9.41+.273*j+dz
    rows = [[point(i,j) for i in range(19)] for j in range(26)]
    for row,following in zip(rows,rows[1:]):
        for i in range(18):
            m.face([row[i],following[i],following[i+1],row[i+1]],'teal')
    mesh_file(m,False)

    m = geo.Mesh('PoolShimmer', 'Short, broken paths reflected from the festoons and party lights.')
    # Two linked triangles per brush mark. Keep the moving patches on the water,
    # within the 14 cm border reserved for drift.
    y = WATER+.016
    for x0,z0,n,ink in [(5.75,-5.08,11,'aqua'),(9.6,-3.94,13,'pink'),(8.29,-7.32,9,'cream'),
                        (6.25,-3.40,8,'white'),(9.65,-8.30,9,'aqua'),(10.23,-5.61,9,'aqua')]:
        for i in range(n):
            t = (i+.5)/n
            x = x0+rng.uniform(-.138,.138)
            z = z0+t*1.14-.57
            w = (.081+.21*math.sin(math.pi*t))*rng.uniform(.32,1.0)
            d = rng.uniform(.01,.037)
            m.face([(x-w,y,z-d),(x+w*.18,y,z+d),(x+w,y,z),(x+w*.31,y,z-d)],
                   ink if i%3 else 'ripple')
    mesh_file(m,False)

    m = geo.Mesh('SwimRipples', 'Tapered wake ribbons around the floating seats and the swimmers’ feet.')
    for x,z,r in [(7.45,-5.20,1.31),(9.56,-6.89,.80),(6.64,-7.71,.74),
                  (7.76,-8.997,.29),(8.51,-9.00,.27)]:
        for j in range(6):
            start = j*1.15
            span = rng.uniform(.43,1.37)
            radius = r*(1.01+j*.055)
            def end(t,offset):
                angle = start+span*t
                width = offset*.013*math.sin(math.pi*t)
                return x+(radius+width)*math.cos(angle), WATER+.023, z+.805*(radius+width)*math.sin(angle)
            for i in range(6):
                a,b = i/6,(i+1)/6
                m.face([end(a,-1),end(b,-1),end(b,1),end(a,1)], 'aqua' if j%2 else 'ripple')
    mesh_file(m,False)


def _finish(node, name, colour, glow, shadows):
    material = {'Type':'StandardMaterial','DiffuseColor':colour,'EmissiveColor':glow,
                'EmissiveIntensity':1.0,'Roughness':.29 if shadows else .22,'Metallic':.045}
    node.components[-1].update({'Compact':True,'Parts':{f'{name}.obj#0/{name}#0/@#0':
                                   {'Material':material,'CastShadows':shadows}}})


def build_pool(s, parent, lit):
    """Place on the lawn cutout. All three inflatable pivots travel with their passengers."""
    surround()
    poolside()
    water()
    flamingo()
    floats()
    pool = s.group('The deep end',parent)

    def model(name, anchor=pool, pos=(0,0,0)):
        return s.prop(name,anchor,LOCAL+'Models/'+name+'.obj',pos)

    model('PoolCoping')
    model('Poolside')
    surface = model('PoolFacets')
    _finish(surface,'PoolFacets',(.016,.216,.322),(.004,.103,.17),False)
    for x in (5.316,10.684):
        for z in (-5.1,-8.58):
            lit(f'Tile light at {x} / {z}',(x,-.013,z),(.053,.051,.28),(.17,.90,1),2.15,'Cube')
    for x,z in [(4.89,-9.62),(5.35,-9.82),(9.1,-9.66),(10.97,-5.57),(11.23,-5.48)]:
        model('PaperCup',pos=(x,.08,z))

    bindings, tracks = [], []
    def drift(node, speed, x, z):
        # A slow current carries the hulls. The shorter PoolDrift clip handles
        # bobbing independently so the three floats don't rise in lockstep.
        slot = node.name
        bindings.append({'Slot':slot,'Target':node.guid})
        keys = []
        for i in range(17):
            t = math.tau*i/16
            value = [round(a,5) for a in (x*math.sin(t*speed),0,z*math.sin(2*speed*t),0)]
            keys.append({'Frame':i*24,'Value':value,'Interpolation':'SmoothStep'})
        tracks.append({'Binding':slot,'Component':'Transform','Property':'Position','Keys':keys})
    drift(model('PoolShimmer'),3,.084,.121)
    drift(model('SwimRipples'),2,-.051,.038)

    def inflatable(name, x, z, yaw, speed, dx, dz):
        hull = s.entity(name,pool,(x,WATER,z),(0,yaw,0))
        centre = s.group(name+' drift',hull)
        drift(centre,1,dx,dz)
        seat = s.group('Rock with the waves',centre)
        hull.add({'Type':'Sequence','Clip':LOCAL+'Motion/PoolDrift.sequence','PlayOnStart':True,
                  'Loop':True,'Speed':speed,'Bindings':[{'Slot':'Float','Target':seat.guid}]})
        return seat

    bird = inflatable('The pink flamingo',7.45,-5.2,-31,.84,.153,.071)
    _finish(model('PinkFlamingo',bird),'PinkFlamingo',(1,.032,.195),(.29,.006,.041),True)
    model('FlamingoPrint',bird)
    ring = inflatable('Candy stripes',9.56,-6.89,18,1.21,-.171,.123)
    model('SherbetRing',ring)
    chair = inflatable('A seat in the pool',6.64,-7.71,139,1.04,-.085,-.132)
    model('CabanaChair',chair)
    model('PaperCup',chair,(.46,.318,.117))
    guest(s,chair,'The floating audience','Mother_01','FeetInPool',(0,-.322,0),0,1.01,1.06)

    name = 'PoolCurrent'
    clip = {'Version':1,'Name':name,'FrameRate':30,'DurationFrames':384,'Tracks':tracks}
    save(MODELS.parent/'Motion'/(name+'.sequence'),json.dumps(clip,indent=1)+'\n')
    pool.add({'Type':'Sequence','Clip':LOCAL+'Motion/'+name+'.sequence','PlayOnStart':True,
              'Loop':True,'Bindings':bindings})
