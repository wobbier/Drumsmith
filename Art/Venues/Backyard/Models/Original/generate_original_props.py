#!/usr/bin/env python3
"""Original backyard meshes; Python standard library only, writes beside this file.

Design coordinates are venue metres, +Y up and -Z toward the crowd. The exporter
reflects Z and reverses winding to compensate for Drumsmith's Assimp import.
Nothing here imports assets, builds the game, or launches an editor.
"""
from pathlib import Path
import hashlib
import json
import math
import shutil
import struct
import zlib

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[4]
ATLAS = "PolygonTown_01_A.png"
PALETTE = {
    "aqua": (1000, 1900), "pink": (196, 1648), "yellow": (1100, 1765),
    "violet": (169, 1040), "blue": (45, 1090), "navy": (80, 1200),
    "black": (80, 2025), "white": (992, 2025), "silver": (800, 2025),
    "wood": (901, 1100), "wood_light": (350, 1080), "cream": (429, 1260),
    "orange": (944, 1965), "rubber": (260, 2025),
}


def add(a, b): return tuple(x + y for x, y in zip(a, b))
def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def mul(a, s): return tuple(x * s for x in a)
def dot(a, b): return sum(x * y for x, y in zip(a, b))
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def unit(a):
    length = math.sqrt(dot(a, a))
    if length < 1e-12: raise ValueError("Zero-length vector")
    return mul(a, 1 / length)


class Mesh:
    def __init__(self, name, note):
        self.name, self.note, self.faces = name, note, []

    def face(self, points, colour, group="body"):
        # Triangulate deliberately: stable normals, no importer-dependent quads.
        for i in range(1, len(points) - 1):
            triangle = [points[0], points[i], points[i + 1]]
            normal = cross(sub(triangle[1], triangle[0]), sub(triangle[2], triangle[0]))
            if dot(normal, normal) > 1e-16:
                self.faces.append((triangle, colour, group))

    def box(self, centre, size, colour, group="body"):
        x, y, z = centre; a, b, c = (v / 2 for v in size)
        v = [(x-a,y-b,z-c),(x+a,y-b,z-c),(x+a,y+b,z-c),(x-a,y+b,z-c),
             (x-a,y-b,z+c),(x+a,y-b,z+c),(x+a,y+b,z+c),(x-a,y+b,z+c)]
        for ids in [(0,3,2,1),(4,5,6,7),(0,4,7,3),(1,2,6,5),(0,1,5,4),(3,7,6,2)]:
            self.face([v[i] for i in ids], colour, group)

    def tube(self, a, b, r1, r2, colour, sides=8, group="body", caps=True):
        axis = unit(sub(b, a))
        side = unit(cross(axis, (1, 0, 0) if abs(axis[0]) < .8 else (0, 1, 0)))
        up = cross(axis, side)
        rings = []
        for centre, radius in [(a, r1), (b, r2)]:
            rings.append([add(centre, add(mul(side, radius * math.cos(i * math.tau / sides)),
                                              mul(up, radius * math.sin(i * math.tau / sides)))) for i in range(sides)])
        for i in range(sides):
            j = (i+1) % sides
            self.face([rings[0][i],rings[0][j],rings[1][j],rings[1][i]], colour, group)
        if caps:
            self.face(list(reversed(rings[0])), colour, group)
            self.face(rings[1], colour, group)

    def beam(self, a, b, width, colour, group="body"):
        # Four sides at a 45-degree phase makes diagonal braces visibly squared.
        self.tube(a, b, width / math.sqrt(2), width / math.sqrt(2), colour, 4, group)

    def sphere(self, centre, radius, colour, group="body", sides=8, bands=4):
        rings = []
        for j in range(1, bands):
            phi = math.pi * j / bands
            rings.append([add(centre, (radius*math.sin(phi)*math.cos(i*math.tau/sides),
                                      radius*math.cos(phi), radius*math.sin(phi)*math.sin(i*math.tau/sides))) for i in range(sides)])
        for i in range(sides):
            k = (i+1)%sides
            self.face([add(centre,(0,radius,0)),rings[0][k],rings[0][i]], colour, group)
            self.face([add(centre,(0,-radius,0)),rings[-1][i],rings[-1][k]], colour, group)
            for j in range(len(rings)-1):
                self.face([rings[j][i],rings[j][k],rings[j+1][k],rings[j+1][i]], colour, group)

    def finish(self):
        # Horizontal bounding-box centre, lowest vertex at zero: a true floor pivot.
        points = [p for face, _, _ in self.faces for p in face]
        lo = [min(p[i] for p in points) for i in range(3)]
        hi = [max(p[i] for p in points) for i in range(3)]
        self.offset = ((lo[0]+hi[0])/2,lo[1],(lo[2]+hi[2])/2)
        self.faces = [([sub(p,self.offset) for p in f],c,g) for f,c,g in self.faces]
        self.size = [round(hi[i]-lo[i], 6) for i in range(3)]
        return self

    def export(self):
        lines = ["# Original Drumsmith backyard mesh. Source: generate_original_props.py",
                 "# Metres, floor-centred. Z reflected + winding reversed for Assimp ConvertToLeftHanded.",
                 f"# {self.note}", f"mtllib {self.name}.mtl", "s off"]
        normals = []
        for f, _, _ in self.faces:
            # Reflection requires a winding reversal to remain a valid outward-facing OBJ.
            f = [(p[0], p[1], -p[2]) for p in reversed(f)]
            n = unit(cross(sub(f[1],f[0]),sub(f[2],f[0])))
            normals.append(n)
            lines.extend("v %.7f %.7f %.7f" % p for p in f)
        colours = list(PALETTE)
        for c in colours:
            x,y = PALETTE[c]
            lines.append("vt %.9f %.9f" % ((x+.5)/2048, 1-(y+.5)/2048))
        lines.extend("vn %.8f %.8f %.8f" % n for n in normals)
        lines.append("usemtl BackyardPalette")
        last = None
        for index, (_, colour, group) in enumerate(self.faces):
            if group != last:
                lines.append("g " + group); last = group
            uv, n = colours.index(colour)+1, index+1
            lines.append("f " + " ".join(f"{index*3+i+1}/{uv}/{n}" for i in range(3)))
        (HERE/(self.name+".obj")).write_text("\n".join(lines)+"\n")
        (HERE/(self.name+".mtl")).write_text("newmtl BackyardPalette\nKd 1 1 1\nKa 0 0 0\nKs 0 0 0\nNs 0\nillum 1\nmap_Kd "+ATLAS+"\n")
        return {"file": self.name+".obj", "triangles": len(self.faces), "size_xyz_m": self.size,
                "pivot": "floor-centre", "runtime_front": "-Z", "atlas": ATLAS,
                "groups": sorted(set(g for _,_,g in self.faces)), "description": self.note,
                "source": "Original geometry authored by generate_original_props.py",
                "sha256": hashlib.sha256((HERE/(self.name+".obj")).read_bytes()).hexdigest()}


def bounce_house():
    m = Mesh("BounceHouse", "Faceted cyan/yellow/pink castle; open crowd-facing entry, three mesh-grid walls; no logos.")
    m.box((0,.22,0),(5,.44,5),"violet","base")
    # Eight inflated channels across the springy floor.
    for i in range(8):
        x = -2.12 + i*.605
        m.tube((x,.48,-2.13),(x,.48,2.13),.30,.30,"aqua" if i%2==0 else "blue",8,"floor_ribs")
    # Chunky towers make the silhouette read from a crane shot.
    for i,(x,z) in enumerate([(-2.08,-2.08),(2.08,-2.08),(-2.08,2.08),(2.08,2.08)]):
        crown = [3.65,3.85,3.6,3.72][i]
        m.tube((x,.44,z),(x,crown-.32,z),.36,.36,"pink" if i%2==0 else "aqua",8,"towers")
        m.tube((x,crown-.32,z),(x,crown-.15,z),.42,.42,"yellow",8,"tower_collars")
        m.tube((x,crown-.15,z),(x,crown+.55,z),.42,0,"yellow" if i%2==0 else "pink",8,"tower_caps")
    for z in [-2.1,2.1]:
        m.tube((-2.1,3.12,z),(2.1,3.12,z),.24,.24,"yellow",8,"headers")
    for x in [-2.1,2.1]:
        m.tube((x,3.12,-2.1),(x,3.12,2.1),.24,.24,"aqua",8,"headers")
        m.tube((x,1.0,-2.1),(x,1.0,2.1),.23,.23,"pink",8,"wall_rails")
        # Sparse open grid represents coarse netting without transparent materials.
        for z in [-1.5,-.75,0,.75,1.5]:
            m.box((x,2.05,z),(.026,1.95,.026),"navy","net_grid")
        for y in [1.45,1.95,2.45,2.95]:
            m.box((x,y,0),(.026,.026,4.2),"navy","net_grid")
    m.tube((-2.1,1,2.1),(2.1,1,2.1),.23,.23,"pink",8,"wall_rails")
    for x in [-1.5,-.75,0,.75,1.5]:
        m.box((x,2.05,2.1),(.026,1.95,.026),"navy","net_grid")
    for y in [1.45,1.95,2.45,2.95]:
        m.box((0,y,2.1),(4.2,.026,.026),"navy","net_grid")
    # Low inflatable front entry sill keeps the centre completely open above 0.9 m.
    m.tube((-1.72,.69,-2.1),(1.72,.69,-2.1),.20,.20,"yellow",8,"entry_sill")
    # Oversized lightning patch: original graphic built from six flat-shaded triangles.
    lightning = [(-.18,2.7,-2.35),(.30,2.7,-2.35),(.01,2.32,-2.35),(.32,2.32,-2.35),(-.26,1.78,-2.35),(-.08,2.22,-2.35),(-.38,2.22,-2.35)]
    # Put graphic on left tower only, clear of the doorway.
    lightning = [add(p,(-2.1,.13,0)) for p in lightning]
    m.face(lightning,"yellow","lightning_patch")
    m.face(list(reversed(lightning)),"yellow","lightning_patch_back")
    return m.finish()


def pergola():
    m = Mesh("Pergola", "Four-post open timber canopy; no central column; sparse roof slats and corner-only braces.")
    for x in [-3.15,3.15]:
        for z in [-1.58,1.58]:
            m.box((x,1.6,z),(.22,3.2,.22),"wood","posts")
            m.box((x,.10,z),(.3,.2,.3),"rubber","post_shoes")
            m.beam((x,2.45,z),(x- .62*(1 if x>0 else -1),3.15,z),.12,"wood_light","corner_braces")
            m.beam((x,2.45,z),(x,3.15,z-.62*(1 if z>0 else -1)),.12,"wood_light","corner_braces")
    for z in [-1.58,1.58]:
        m.box((0,3.18,z),(7,.28,.20),"wood_light","headers")
    for x in [-3.2,-2.13,-1.06,0,1.06,2.13,3.2]:
        m.box((x,3.41,0),(.13,.18,3.8),"wood","roof_slats")
    return m.finish()


def torch():
    m = Mesh("TikiTorch", "Low-poly bamboo torch with fuel basket and separate wick group; flame is a runtime effect.")
    m.tube((0,0,0),(0,1.48,0),.035,.028,"wood_light",8,"pole")
    for y in [.35,.76,1.17]:
        m.tube((0,y,0),(0,y+.04,0),.043,.043,"wood",8,"bamboo_nodes")
    m.tube((0,1.40,0),(0,1.67,0),.08,.145,"wood",8,"basket")
    m.tube((0,1.65,0),(0,1.72,0),.15,.15,"black",8,"fuel_rim")
    for i in range(8):
        a=i*math.tau/8
        m.tube((.08*math.cos(a),1.42,.08*math.sin(a)),(.15*math.cos(a),1.71,.15*math.sin(a)),.012,.012,"cream",4,"basket_slats")
    m.tube((0,1.72,0),(0,1.8,0),.035,.025,"rubber",6,"wick")
    return m.finish()


def festoon():
    m = Mesh("Festoon2m", "2 m cable span with four faceted bulbs; bounding-box floor pivot; endpoint centres at y=.368625.")
    def sag(x): return .36-.15*(1-x*x)
    for i in range(10):
        a=-1+i*.2; b=a+.2
        m.tube((a,sag(a),0),(b,sag(b),0),.009,.009,"black",4,"cable")
    for x in [-.75,-.25,.25,.75]:
        y=sag(x)
        m.tube((x,y,0),(x,y-.09,0),.008,.008,"black",4,"drops")
        m.tube((x,y-.08,0),(x,y-.12,0),.024,.024,"rubber",6,"sockets")
        m.sphere((x,y-.17,0),.058,"cream","bulbs",6,3)
    return m.finish()


FONT = {
    "O":["111","101","101","101","111"],
    "N":["1001","1101","1011","1001","1001"],
    "E":["111","100","110","100","111"],
    "M":["10001","11011","10101","10001","10001"],
    "R":["110","101","110","101","101"],
    "S":["111","100","111","001","111"],
    "G":["111","100","101","101","111"],
    " ":["00"]*5,
}


def banner():
    m = Mesh("OneMoreSongBanner", "Original geometric ONE MORE SONG lettering on a sagging fabric banner; reads toward runtime -Z.")
    # Slightly irregular plywood/fabric substrate, not a typography texture.
    outline=[(-2.8,.15,.025),(-2.8,1.18,.025),(-1.4,1.09,.04),(0,1.02,.07),(1.4,1.09,.04),(2.8,1.18,.025),(2.8,.15,.025),(0,0,.07)]
    m.face(outline,"navy","cloth_front")
    m.face(list(reversed([add(p,(0,0,.012)) for p in outline])),"navy","cloth_back")
    text="ONE MORE SONG"; cell=.103
    width=sum(len(FONT[c][0])+1 for c in text)-1
    start=-width*cell/2
    for char in text:
        glyph=FONT[char]
        for row,bits in enumerate(glyph):
            # Merge adjacent pixels into one rectangle to keep the small prop <500 triangles.
            col=0
            while col<len(bits):
                if bits[col]=="0": col+=1; continue
                end=col+1
                while end<len(bits) and bits[end]=="1": end+=1
                a=start+col*cell; b=start+end*cell-.008
                y=.88-row*cell
                m.face([(a,y,0),(b,y,0),(b,y-cell+.009,0),(a,y-cell+.009,0)],"yellow","letters")
                col=end
        start+=(len(glyph[0])+1)*cell
    for x in [-2.76,2.76]:
        for y in [.2,1.12]:
            m.tube((x-.025,y,-.01),(x+.025,y,-.01),.012,.012,"silver",6,"eyelets")
    return m.finish()


def searchlight():
    m = Mesh("SearchlightHousing", "Generic compact searchlight housing with yoke; separate lens group, no helicopter body or markings.")
    m.tube((0,0,0),(0,.12,0),.32,.32,"rubber",8,"base")
    for x in [-.26,.26]:
        m.box((x,.37,0),(.075,.5,.12),"black","yoke")
    rear=(0,.64,.2); front=(0,.39,-.40)
    m.tube(rear,front,.20,.24,"rubber",10,"body")
    m.tube(front,add(front,(0,-.015,-.035)),.245,.245,"black",10,"rim")
    m.tube(add(front,(0,-.017,-.039)),add(front,(0,-.019,-.043)),.211,.211,"white",10,"lens")
    for x in [-.29,.29]:
        m.tube((x-.025,.53,0),(x+.025,.53,0),.07,.07,"silver",8,"pivots")
    return m.finish()


def read_png(path):
    """Read the supplied RGB/RGBA palette; never alter it."""
    raw=path.read_bytes(); pos=8; blocks=[]
    while pos<len(raw):
        size=struct.unpack(">I",raw[pos:pos+4])[0]; tag=raw[pos+4:pos+8]; data=raw[pos+8:pos+8+size]; pos+=size+12
        if tag==b"IHDR": w,h,depth,ct,_,_,interlace=struct.unpack(">IIBBBBB",data)
        if tag==b"IDAT": blocks.append(data)
    assert depth==8 and ct in (2,6) and interlace==0
    count=3 if ct==2 else 4; stride=w*count; data=zlib.decompress(b"".join(blocks)); pos=0; prev=bytearray(stride); rows=[]
    for _ in range(h):
        mode=data[pos]; pos+=1; row=bytearray(data[pos:pos+stride]); pos+=stride
        for i in range(stride):
            l=row[i-count] if i>=count else 0; u=prev[i]; ul=prev[i-count] if i>=count else 0
            if mode==1: predictor=l
            elif mode==2: predictor=u
            elif mode==3: predictor=(l+u)//2
            elif mode==4:
                q=l+u-ul; choices=(l,u,ul); predictor=min(choices,key=lambda v:abs(q-v))
            else: predictor=0
            row[i]=(row[i]+predictor)&255
        rows.append(row); prev=row
    return {name: tuple(rows[y][x*count:x*count+3]) for name,(x,y) in PALETTE.items()}


def preview_svg(meshes, rgb):
    """Geometry contact sheet. Native vector artifact, not an engine screenshot."""
    w,h=1500,1140
    svg=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',
         '<rect width="1500" height="1140" fill="#111923"/>',
         '<text x="40" y="52" fill="#f1e9d6" font-family="sans-serif" font-size="30" font-weight="bold">ONE MORE SONG / ORIGINAL PROP KIT</text>',
         '<text x="40" y="81" fill="#a5b7bf" font-family="sans-serif" font-size="16">Flat-shaded geometry study • Town palette texels • metre scale • art preparation, not an engine capture</text>']
    forward=unit((-.9,.65,-1.2)); right=unit(cross(forward,(0,1,0))); up=cross(right,forward)
    for i,m in enumerate(meshes):
        col=i%3; row=i//3; x=35+col*490; y=115+row*500
        svg.append(f'<rect x="{x}" y="{y}" width="470" height="475" rx="14" fill="#1b2833"/>')
        pts=[(dot(p,right),-dot(p,up)) for f,_,_ in m.faces for p in f]
        lo=[min(p[j] for p in pts) for j in range(2)]; hi=[max(p[j] for p in pts) for j in range(2)]
        scale=min(420/(hi[0]-lo[0]),355/(hi[1]-lo[1]))
        tx=x+235-(lo[0]+hi[0])*.5*scale; ty=y+205-(lo[1]+hi[1])*.5*scale
        for f,c,g in sorted(m.faces,key=lambda f:sum(dot(p,forward) for p in f[0])):
            n=unit(cross(sub(f[1],f[0]),sub(f[2],f[0])))
            if dot(n,forward)<=0: continue
            strength=.55+.45*max(0,dot(n,unit((-.5,1,-.7))))
            colour="#"+"".join(f"{min(255,round(v*strength)):02x}" for v in rgb[c])
            coords=" ".join(f"{tx+dot(p,right)*scale:.2f},{ty-dot(p,up)*scale:.2f}" for p in f)
            svg.append(f'<polygon points="{coords}" fill="{colour}" stroke="{colour}" stroke-width=".35"/>')
        svg.append(f'<text x="{x+22}" y="{y+422}" fill="#f4ebd8" font-family="sans-serif" font-size="22" font-weight="bold">{m.name}</text>')
        dims=" × ".join(f"{v:g}" for v in m.size)
        svg.append(f'<text x="{x+22}" y="{y+450}" fill="#a6bec7" font-family="sans-serif" font-size="15">{dims} m · {len(m.faces)} triangles</text>')
    svg.append('</svg>')
    (HERE/'HeroContactSheet.svg').write_text("\n".join(svg))


def preview_png(meshes, rgb):
    """Optional software mesh contact sheet using system Cairo; no game/editor."""
    import ctypes as ct
    import ctypes.util
    path=ct.util.find_library('cairo')
    if not path: return
    lib=ct.CDLL(path); ptr=ct.c_void_p; num=ct.c_double
    specs={
      'cairo_image_surface_create':(ptr,[ct.c_int,ct.c_int,ct.c_int]),
      'cairo_image_surface_get_data':(ct.POINTER(ct.c_ubyte),[ptr]),
      'cairo_surface_flush':(None,[ptr]), 'cairo_surface_mark_dirty':(None,[ptr]),
      'cairo_create':(ptr,[ptr]), 'cairo_set_source_rgb':(None,[ptr,num,num,num]),
      'cairo_rectangle':(None,[ptr,num,num,num,num]), 'cairo_fill':(None,[ptr]),
      'cairo_move_to':(None,[ptr,num,num]), 'cairo_line_to':(None,[ptr,num,num]),
      'cairo_close_path':(None,[ptr]), 'cairo_select_font_face':(None,[ptr,ct.c_char_p,ct.c_int,ct.c_int]),
      'cairo_set_font_size':(None,[ptr,num]), 'cairo_show_text':(None,[ptr,ct.c_char_p]),
      'cairo_surface_write_to_png':(ct.c_int,[ptr,ct.c_char_p]),
      'cairo_destroy':(None,[ptr]), 'cairo_surface_destroy':(None,[ptr]),
    }
    for name,(res,args) in specs.items(): getattr(lib,name).restype=res; getattr(lib,name).argtypes=args
    surf=lib.cairo_image_surface_create(0,1500,1140); ctx=lib.cairo_create(surf)
    def colour(rgb): lib.cairo_set_source_rgb(ctx,*[v/255 for v in rgb])
    def rect(x,y,w,h,rgb):
        colour(rgb); lib.cairo_rectangle(ctx,x,y,w,h); lib.cairo_fill(ctx)
    def label(x,y,size,text,rgb=(244,235,216)):
        colour(rgb); lib.cairo_select_font_face(ctx,b'sans-serif',0,0); lib.cairo_set_font_size(ctx,size)
        lib.cairo_move_to(ctx,x,y); lib.cairo_show_text(ctx,text.encode())
    rect(0,0,1500,1140,(17,25,35))
    label(40,52,30,'ONE MORE SONG / ORIGINAL PROP KIT')
    label(40,81,16,'Flat-shaded geometry study / Town palette / art preparation, not an engine capture',(165,183,191))
    forward=unit((-.9,.65,-1.2)); right=unit(cross(forward,(0,1,0))); up=cross(right,forward)
    depth=[-math.inf]*(1500*1140)
    pixels=lib.cairo_image_surface_get_data(surf)
    for i,m in enumerate(meshes):
        x=35+i%3*490; y=115+i//3*500; rect(x,y,470,475,(27,40,51))
        points=[(dot(p,right),-dot(p,up)) for f,_,_ in m.faces for p in f]
        lo=[min(p[j] for p in points) for j in range(2)]; hi=[max(p[j] for p in points) for j in range(2)]
        scale=min(420/(hi[0]-lo[0]),355/(hi[1]-lo[1]))
        tx=x+235-(lo[0]+hi[0])*.5*scale; ty=y+205-(lo[1]+hi[1])*.5*scale
        lib.cairo_surface_flush(surf)
        for f,c,g in m.faces:
            n=unit(cross(sub(f[1],f[0]),sub(f[2],f[0])))
            if dot(n,forward)<=0: continue
            strength=.55+.45*max(0,dot(n,unit((-.5,1,-.7))))
            shade=tuple(round(v*strength) for v in rgb[c])
            screen=[(tx+dot(p,right)*scale,ty-dot(p,up)*scale,dot(p,forward)) for p in f]
            (ax,ay,az),(bx,by,bz),(cx,cy,cz)=screen
            denom=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy)
            if abs(denom)<1e-10: continue
            for py in range(max(y,math.floor(min(p[1] for p in screen))),min(y+400,math.ceil(max(p[1] for p in screen)))+1):
                for px in range(max(x,math.floor(min(p[0] for p in screen))),min(x+470,math.ceil(max(p[0] for p in screen)))+1):
                    a=((by-cy)*(px+.5-cx)+(cx-bx)*(py+.5-cy))/denom
                    b=((cy-ay)*(px+.5-cx)+(ax-cx)*(py+.5-cy))/denom
                    d=1-a-b
                    if min(a,b,d)<-1e-7: continue
                    z=a*az+b*bz+d*cz; index=py*1500+px
                    if z<=depth[index]: continue
                    depth[index]=z; off=index*4
                    pixels[off]=shade[2]; pixels[off+1]=shade[1]; pixels[off+2]=shade[0]; pixels[off+3]=255
        lib.cairo_surface_mark_dirty(surf)
        label(x+22,y+422,22,m.name)
        dims=' x '.join(f'{v:g}' for v in m.size)
        label(x+22,y+450,15,f'{dims} m / {len(m.faces)} triangles',(166,190,199))
    status=lib.cairo_surface_write_to_png(surf,str(HERE/'HeroContactSheet.png').encode())
    lib.cairo_destroy(ctx); lib.cairo_surface_destroy(surf)
    if status: raise RuntimeError(f'Cairo PNG status {status}')


def main():
    source=REPO/'Assets/Models/Venue'/ATLAS
    if source.exists(): shutil.copyfile(source,HERE/ATLAS)
    elif not (HERE/ATLAS).exists(): raise FileNotFoundError(source)
    meshes=[bounce_house(),pergola(),torch(),festoon(),banner(),searchlight()]
    entries=[m.export() for m in meshes]
    rgb=read_png(HERE/ATLAS)
    preview_svg(meshes,rgb)
    preview_png(meshes,rgb)
    manifest={"units":"metres","axes":"venue +X crowd right, +Y up, +Z toward house", "models":entries,
              "export_transform":"venue XYZ -> OBJ X,Y,-Z; reverse each triangle winding; normals recomputed",
              "atlas_source":"Assets/Models/Venue/PolygonTown_01_A.png",
              "atlas_sha256":hashlib.sha256((HERE/ATLAS).read_bytes()).hexdigest(),
              "palette_texels_top_left":PALETTE,"palette_srgb":rgb}
    (HERE/'inventory.json').write_text(json.dumps(manifest,indent=2)+"\n")
    print(json.dumps([{k:e[k] for k in ('file','triangles','size_xyz_m')} for e in entries],indent=2))


if __name__=="__main__": main()
