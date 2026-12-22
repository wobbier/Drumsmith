"""The quiet end of the street behind Backyard. All meshes use a common venue-space pivot."""
import math
import random

from backyard_meshes import geo, mesh_file


def _houses(street, warm, cool, rng):
    # Half-width, half-depth and eave height. The two original neighbouring
    # bungalows still sit in the gaps at (+/-21, 14).
    lots = [
        (-26,-35,0,4.6,4.4,4.8), (-13,-37,0,4.9,4.3,5.4), (-1,-35,0,4.2,4.7,3.5),
        (11,-37,0,4.8,4.8,5.8), (25,-34,0,4.1,4.4,3.6),
        (-26,-18,1,4.9,4.2,5.2), (-25,-4,1,4.6,4.7,3.6), (-35,10,1,5,4.6,5.7),
        (25,-18,-1,4.3,4.3,3.4), (26,-4,-1,5,4.4,5.4), (35,11,-1,4.9,4.7,4.8),
        (-23,32,2,4.6,4.7,5.2), (-9,33,2,5,5.2,3.6), (5,32,2,5,4.6,5.5), (19,33,2,5,5,4.9),
    ]
    for x,z,turn,w,d,h in lots:
        a,b = round(math.cos(turn*math.pi/2)),round(math.sin(turn*math.pi/2))
        def point(u,y,v):
            return (x+a*u+b*v,y,z-b*u+a*v)

        def box(u,y,v,dx,dy,dz,ink):
            street.box(point(u,y,v),(dx,dy,dz) if not b else (dz,dy,dx),ink)

        siding = rng.choice(('slate','peat','jade','wine'))
        roof = rng.choice(('navy','rubber','peat'))
        peak = h+rng.uniform(1.62,2.49)
        box(0,h/2-.13,0,2*w,h+.26,2*d,siding)
        for side in (-1,1):
            street.face([point(-w,h,side*d),point(w,h,side*d),point(0,peak,side*d)][::side],siding)
            edge = side*(w+.39)
            street.face([point(0,peak,-d-.44),point(0,peak,d+.44),point(edge,h-.13,d+.44),
                         point(edge,h-.13,-d-.44)][::side],roof)
            box(edge,h-.2,0,.12,.17,2*d+.90,'slate')
            street.beam(point(0,peak,d+.45),point(edge,h-.13,d+.45),.14,'slate')
        if rng.random()<.8:
            box(-w*.5,peak-.19,-d*.53,.7,2.12,.86,'wine')
            box(-w*.5,peak+.89,-d*.53,.85,.18,.99,'peat')
        # Frame and sash from stacked cards. A few blinds are half drawn.
        def pane(m,u,y,halfwidth,halfheight,v,ink):
            m.face([point(u-halfwidth,y-halfheight,v),point(u+halfwidth,y-halfheight,v),
                    point(u+halfwidth,y+halfheight,v),point(u-halfwidth,y+halfheight,v)],ink)
        for floor in range(2 if h>4 else 1):
            for lane in (-1,0,1):
                u,y = lane*w*.613,h-1.31-floor*2.42
                pane(street,u,y,.845,.654,d+.014,'navy')
                if rng.random()<.39:
                    continue
                windows = warm if rng.random()>.23 else cool
                top = rng.choice((.29,.42,.53))
                for side in (-1,1):
                    pane(windows,u+side*.378,y+top-.53,.338,top,d+.046,'cream')
        if h<4:
            box(0,2.58,d+.68,2*w*.81,.22,1.41,'rubber')
            for side in (-1,1):
                box(side*w*.35,1.2,d+1.21,.13,2.68,.13,'slate')


def _greenery(m,rng):
    # Dense hedging just beyond the fence, with a break at the garden gate.
    def hedge(x,z,h,dx,dz):
        m.box((x,h/2-.18,z),(dx,h+.12,dz),'jade')
        for i in (-1,0,1):
            m.sphere((x+i*dx*.30,h-.41+.095*i,z+i*dz*.30),.68,'jade',sides=6,bands=3)

    for sign in (-1,1):
        for i in range(8):
            h = rng.uniform(1.6,2.72)
            hedge(sign*15.56,-20.25+3.2*i,h,1.27,3.19)
        for i in range(4):
            h = rng.uniform(1.48,2.08)
            hedge(sign*(3.84+2.91*i),-23.58,h,2.89,1.42)
    # Cypresses and spreading trees staggered between gables.
    sites = [(-26,10),(-26,24),(-13,26),(12,26),(24,23),(29,18)]
    for sign in (-1,1):
        sites.extend((sign*x,z) for x,z in [(8,-27),(14,-25),(18,-19),(18,-9),
                                             (17,-4),(21,3),(30,-12),(27,-26),(30,3)])
    for i,(x,z) in enumerate(sites):
        h = rng.uniform(4.36,8.74)
        m.tube((x,-.27,z),(x,h*.67,z),.245,.108,'rubber',5,caps=False)
        if i%3:
            radius = rng.uniform(.71,1.23)
            m.tube((x,.41,z),(x,h*.49,z),radius*.61,radius,'jade',7,caps=False)
            m.tube((x,h*.49,z),(x,h,z),radius,.09,'jade',7,caps=False)
        else:
            for dx,dy,dz,r in [(0,-.78,0,1.89),(-1.28,-1.76,.55,1.39),(1.34,-1.31,-.21,1.33)]:
                m.sphere((x+dx,h+dy,z+dz),r,'jade',sides=7,bands=4)


def _lines(m):
    # Wires terminate at the insulators. Their lowest point clears the roofline.
    for x,z,stepx,stepz,n in [(-33,-26,18,0,5),(-18,-23,0,16,4),(19,-23,0,16,4)]:
        previous = {}
        for i in range(n):
            px,pz = x+i*stepx,z+i*stepz
            h = 7.72+(i%3)*.23
            m.tube((px,-.24,pz),(px,h+.39,pz),.146,.096,'wood',6)
            m.box((px,h,pz),(.15,.17,2.48) if stepx else (2.48,.17,.15),'wood')
            if i%3==1:
                m.tube((px+.25,h-1.24,pz),(px+.25,h-.49,pz),.244,.244,'slate',7)
            for side in (-1,1):
                u,v = (px,pz+side) if stepx else (px+side,pz)
                m.tube((u,h,v),(u,h+.27,v),.091,.066,'slate',5)
                end = (u,h+.25,v)
                if side in previous:
                    start = last = previous[side]
                    for j in range(1,7):
                        t = j/6
                        sag = 4*t*(1-t)*(.71+.085*side)
                        p = (start[0]+stepx*t,start[1]+(end[1]-start[1])*t-sag,start[2]+stepz*t)
                        m.tube(last,p,.022,.022,'rubber',3,caps=False)
                        last = p
                previous[side] = end


def _ridge(m, lights, rng, radius, base, height, phase):
    # Each ribbon faces into the yard. The outer crest stays inside the 120 m
    # feed camera's far plane even from the opposite corner of the lot.
    def point(a,r,y):
        return (r*math.cos(a),y,r*math.sin(a))
    heights = []
    count = 80
    for i in range(count):
        a = math.tau*i/count
        heights.append(height+2.13*math.sin(4*a+phase)+1.44*math.cos(7*a-phase)+rng.uniform(-.81,.81))
    for i,h in enumerate(heights):
        a,b = math.tau*i/count,math.tau*(i+1)/count
        h2 = heights[(i+1)%count]
        m.face([point(a,base,-.23),point(b,base,-.23),point(b,radius,h2),point(a,radius,h)],'navy')
        if rng.random()<.42:
            continue
        t = rng.uniform(.61,.84)
        r,y = base+(radius-base)*t-.39,min(h,h2)*t+.19
        for j in range(rng.randint(2,5)):
            u = a+(.16+j*.151)*(b-a)
            v = u+rng.uniform(.115,.31)/r
            lights.face([point(u,r,y),point(v,r,y),point(v,r,y+.117),point(u,r,y+.117)],'cream')


def build_block(s,parent):
    rng = random.Random(81268)
    group = s.group('Across the fences',parent)
    street = geo.Mesh('SleepyStreet','The neighbouring lots, trees and drooping phone lines.')
    warm = geo.Mesh('StreetKitchens','Yellow windows in the neighbouring houses.')
    cool = geo.Mesh('StreetTVs','Cool window panes across the street.')
    lamps = geo.Mesh('HillWindows','Pinpricks on the hills beyond the block.')
    _houses(street,warm,cool,rng)
    _greenery(street,rng)
    _lines(street)

    def place(m,diffuse=None,glow=None):
        mesh_file(m,False)
        node = s.prop(m.name,group,'Assets/Venues/Backyard/Models/'+m.name+'.obj',(0,0,0))
        part = {'CastShadows':False}
        if diffuse:
            part['Material'] = {'Type':'StandardMaterial','DiffuseColor':diffuse,'Roughness':1,
                                'EmissiveColor':glow,'EmissiveIntensity':1}
        node.components[-1].update({'Compact':True,'Parts':{f'{m.name}.obj#0/{m.name}#0/@#0':part}})

    place(street)
    place(warm,(.29,.17,.087),(.51,.211,.061))
    place(cool,(.09,.11,.16),(.062,.127,.255))
    near = geo.Mesh('NearHills','First band of hills at dusk.')
    far = geo.Mesh('FarHills','The last ridge above the neighbourhood.')
    _ridge(near,lamps,rng,62,45,8.4,.55)
    _ridge(far,lamps,rng,89,63,16.4,3.65)
    place(near,(.026,.027,.066),(.009,.01,.027))
    place(far,(.041,.046,.089),(.018,.021,.048))
    place(lamps,(.17,.08,.024),(.91,.475,.16))
