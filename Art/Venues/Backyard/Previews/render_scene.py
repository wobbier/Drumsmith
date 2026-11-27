#!/usr/bin/env python3
"""Offline art study of layout.json, using actual OBJ geometry and palette colours.
Standard-library software rasterization. This is not an engine render or shader test.
Writes only to this directory; Python -B avoids bytecode caches.
"""
from pathlib import Path
import sys
import math
import json
import random
import importlib.util

sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
ROOT=HERE.parent
REPO=ROOT.parents[2]
sys.path.insert(0,str(ROOT/'Models/Imported'))
from preview_imports import read_png,png_write
spec=importlib.util.spec_from_file_location('mesh_helpers',ROOT/'Models/Original/generate_original_props.py')
g=importlib.util.module_from_spec(spec);spec.loader.exec_module(g)
W,H=1600,1100
EYE=(23,23,-36);TARGET=(0,1,-2)
forward=g.unit(g.sub(TARGET,EYE));right=g.unit(g.cross((0,1,0),forward));up=g.cross(forward,right)
focal=(H/2)/math.tan(math.radians(49)/2)
pixels=bytearray(W*H*3);depth=[0.]*(W*H)
for y in range(H):
    a=y/H; rgb=(round(8+10*a),round(13+14*a),round(31+16*a))
    pixels[y*W*3:(y+1)*W*3]=bytes(rgb)*W
atlases={};models={}


def triangle(points,colour):
    screen=[]
    for p in points:
        v=g.sub(p,EYE);z=g.dot(v,forward)
        if z<.5:return
        screen.append((W/2+focal*g.dot(v,right)/z,H*.51-focal*g.dot(v,up)/z,1/z))
    a,b,c=screen
    den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1])
    if abs(den)<1e-8:return
    xmin=max(0,math.floor(min(a[0],b[0],c[0])));xmax=min(W-1,math.ceil(max(a[0],b[0],c[0])))
    ymin=max(0,math.floor(min(a[1],b[1],c[1])));ymax=min(H-1,math.ceil(max(a[1],b[1],c[1])))
    if xmin>xmax or ymin>ymax:return
    du=(b[1]-c[1])/den;dv=(c[1]-a[1])/den
    encoded=bytes(colour)
    for y in range(ymin,ymax+1):
        u=((b[1]-c[1])*(xmin+.5-c[0])+(c[0]-b[0])*(y+.5-c[1]))/den
        v=((c[1]-a[1])*(xmin+.5-c[0])+(a[0]-c[0])*(y+.5-c[1]))/den
        for x in range(xmin,xmax+1):
            t=1-u-v
            if u>=-1e-8 and v>=-1e-8 and t>=-1e-8:
                d=a[2]*u+b[2]*v+c[2]*t;i=y*W+x
                if d>depth[i]:depth[i]=d;pixels[i*3:i*3+3]=encoded
            u+=du;v+=dv


def load(path):
    path=path.resolve()
    if path in models:return models[path]
    vertices=[];uv=[];normals=[];faces=[];group=''
    mtl=None
    for line in path.read_text().splitlines():
        t=line.split()
        if not t:continue
        if t[0]=='v':vertices.append((float(t[1]),float(t[2]),-float(t[3])))
        elif t[0]=='vt':uv.append(tuple(map(float,t[1:3])))
        elif t[0]=='vn':normals.append((float(t[1]),float(t[2]),-float(t[3])))
        elif t[0]=='mtllib':mtl=path.parent/t[1]
        elif t[0]=='g':group=t[1]
        elif t[0]=='f':
            corners=[tuple(int(v)-1 if v else -1 for v in c.split('/')) for c in t[1:]]
            for i in range(1,len(corners)-1):faces.append(([corners[0],corners[i],corners[i+1]],group))
    texture=(mtl.parent/next(l.split()[-1] for l in mtl.read_text().splitlines() if l.startswith('map_Kd'))).resolve()
    if texture not in atlases:atlases[texture]=read_png(texture)
    aw,ah,rows=atlases[texture]
    triangles=[]
    for face,group in faces:
        pts=[vertices[c[0]] for c in face]
        u=sum(uv[c[1]][0] for c in face)/3;v=sum(uv[c[1]][1] for c in face)/3
        tx=max(0,min(aw-1,int(u*aw)));ty=max(0,min(ah-1,int((1-v)*ah)))
        rgb=tuple(rows[ty][tx*3:tx*3+3])
        n=tuple(sum(normals[c[2]][i] for c in face)/3 for i in range(3)) if normals else (0,1,0)
        triangles.append((pts,rgb,n,group))
    models[path]=triangles
    return triangles


def shade(rgb,n,p,emissive=False):
    if emissive:return tuple(min(255,int(v)) for v in rgb)
    key=max(0,g.dot(n,g.unit((-.3,.8,-.5))))
    factor=[.27+.54*key,.33+.48*key,.48+.37*key]
    for centre,tint,rad in [((8,.2,-6),(.03,.5,.62),8),((-10.5,2,-15),(.50,.03,.25),7),((0,3,5),(.5,.25,.06),13)]:
        dist=math.sqrt(sum((p[i]-centre[i])**2 for i in range(3)))
        strength=max(0,1-dist/rad)
        for i in range(3):factor[i]+=tint[i]*strength
    return tuple(min(255,max(0,round(rgb[i]*factor[i]))) for i in range(3))


def render_prop(prop):
    name=prop['asset_id'];s=prop.get('scale',1);angle=math.radians(prop.get('yaw_degrees',0));c=math.cos(angle);si=math.sin(angle)
    roll=math.radians(prop.get('roll_degrees',0));rc=math.cos(roll);rs=math.sin(roll);origin=prop['position']
    def rotate(p):
        x,y,z=p;x,y=x*rc-y*rs,x*rs+y*rc
        return (x*c+z*si,y,-x*si+z*c)
    for points,rgb,n,group in load(REPO/prop['path']):
        pts=[g.add(g.mul(rotate(p),s),origin) for p in points]
        centre=tuple(sum(p[i] for p in pts)/3 for i in range(3));n=rotate(n)
        emissive=False
        if name=='PoolWater':rgb=(40,221,213);emissive=True
        elif group=='bulbs':rgb=(255,218,141);emissive=True
        elif group.startswith('window_') and group not in ['window_trim','window_mullions'] and sum(rgb)>170:rgb=(255,193,110);emissive=True
        triangle(pts,shade(rgb,n,centre,emissive))


def mesh(m,colour=None):
    colours=json.loads((ROOT/'Models/Original/inventory.json').read_text())['palette_srgb']
    for pts,col,group in m.faces:
        n=g.unit(g.cross(g.sub(pts[1],pts[0]),g.sub(pts[2],pts[0])))
        p=tuple(sum(v[i] for v in pts)/3 for i in range(3))
        triangle(pts,shade(colour if colour else colours[col],n,p))


def person(p,rng,raised=False,shirt='pink'):
    # Deliberately simple scale stand-ins, not exported or presented as production characters.
    x,y,z=p;m=g.Mesh('PreviewFigure','Offline scale stand-in')
    m.box((x-.12,y+.42,z),(.17,.84,.22),'navy');m.box((x+.12,y+.42,z),(.17,.84,.22),'navy')
    m.box((x,y+1.12,z),(.45,.57,.28),shirt)
    m.box((x,y+1.62,z),(.27,.32,.26),'cream')
    for side in [-1,1]:
        shoulder=(x+side*.28,y+1.32,z)
        hand=(x+side*(.43 if raised else .31),y+(1.98 if raised else .88),z-.05)
        m.tube(shoulder,hand,.07,.06,shirt,4)
    mesh(m)


def main():
    layout=json.loads((ROOT/'layout.json').read_text())
    for prim in layout['primitives']:
        m=g.Mesh(prim['id'],'preview ground');m.box(prim['centre'],prim['size'],'wood')
        mesh(m,tuple(int(prim['colour'][i:i+2],16) for i in [1,3,5]))
    for i,p in enumerate(layout['props']):
        render_prop(p)
        if i%75==0:print('Props',i,'/',len(layout['props']),flush=True)
    # Explicit art preview crowd; reject overlaps and terrace camera pocket.
    rng=random.Random(layout['seed']);count=0
    for zone in layout['crowd']:
        placed=[]
        for _ in range(50000):
            x=rng.uniform(*zone['x']);z=rng.uniform(*zone['z'])
            if any((x-a)**2+(z-b)**2<.65**2 for a,b in placed):continue
            if any((x-e['centre'][0])**2+(z-e['centre'][1])**2<e['radius']**2 for e in zone.get('exclude_circles_xz',[])):continue
            placed.append((x,z));person((x,zone['floor_y'],z),rng,rng.random()<.27,rng.choice(['pink','blue','aqua','yellow','white','navy','violet']))
            if len(placed)==zone['heads']:break
        assert len(placed)==zone['heads'],(zone['id'],len(placed))
        count+=len(placed)
    for member in layout['band']:
        person(member['position'],rng,False,'white' if member['id']=='drums' else 'pink')
    # Compact drum-kit proxy marks the hero spot; production kit is supplied by Band tomorrow.
    m=g.Mesh('PreviewKit','offline kit proxy')
    m.tube((0,1.25,4.5),(0,1.25,5.1),.45,.45,'pink',12)
    for x,z in [(-.65,4.7),(.65,4.7)]:m.tube((x,1.6,z),(x,1.9,z),.23,.23,'pink',8)
    for x,z in [(-1,5),(.95,5.2),(-.85,4.15)]:
        m.tube((x,.8,z),(x,2,z),.018,.018,'silver',4);m.tube((x,2,z),(x,2.04,z),.4,.36,'yellow',12)
    mesh(m)
    # Modelled support poles make the four drapes physically legible in the art study.
    for run in layout['festoon_runs'][:3]:
        for x,y,z in [run['start'],run['end']]:
            m=g.Mesh('Pole','preview finishing allowance');m.box((x,y/2,z),(.10,y,.10),'wood');mesh(m)
    png_write(HERE/'SceneStudy.png',W,H,pixels)
    svg=f'''<svg xmlns="http://www.w3.org/2000/svg" width="1600" height="1220" viewBox="0 0 1600 1220">
<rect width="100%" height="100%" fill="#101725"/>
<text x="44" y="48" fill="#fff0ca" font-family="sans-serif" font-size="30" font-weight="bold">LAST HOUSE AWAKE / THE INVITATION GOT OUT</text>
<text x="44" y="78" fill="#a8c2cf" font-family="sans-serif" font-size="17">Actual prepared meshes · {count} crowd scale figures · offline composition study</text>
<image href="SceneStudy.png" x="0" y="100" width="1600" height="1100"/>
<text x="44" y="1207" fill="#a8c2cf" font-family="sans-serif" font-size="14">Illustrative lighting + simple band/crowd proxies. Not a game screenshot, shader test or runtime performance result.</text></svg>'''
    (HERE/'SceneStudy.svg').write_text(svg)
    print('Wrote SceneStudy.png/svg;',count,'crowd scale figures;',len(layout['props']),'actual prop placements.')


if __name__=='__main__':main()
