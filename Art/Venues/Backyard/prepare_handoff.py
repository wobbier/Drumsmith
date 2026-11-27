#!/usr/bin/env python3
"""Reproduce the art placement manifest, asset schedule and SVG plan. No runtime schema.
Run from anywhere with python3 -B. All outputs stay in this package.
"""
from pathlib import Path
import json
import math
import random
import html

HERE=Path(__file__).resolve().parent
REPO=HERE.parents[2]
assets={}
props=[]


def register(asset_id,path,source,atlas,tris,size,kind='mesh'):
    assets[asset_id]=dict(id=asset_id,path=path,source=source,atlas=atlas,triangles=tris,size_xyz_m=size,kind=kind)


def put(asset_id,p,yaw=0,scale=1,**extra):
    props.append(dict(asset_id=asset_id,path=assets[asset_id]['path'],position=list(p),yaw_degrees=yaw,scale=scale,**extra))


def read_existing(name):
    path=REPO/'Assets/Models/Venue'/(name+'.obj')
    verts=[];tris=0
    for line in path.read_text().splitlines():
        t=line.split()
        if t and t[0]=='v': verts.append(list(map(float,t[1:4])))
        elif t and t[0]=='f': tris+=len(t)-3
    size=[round(max(v[i] for v in verts)-min(v[i] for v in verts),4) for i in range(3)]
    atlas=next(l.split()[-1] for l in path.with_suffix('.mtl').read_text().splitlines() if l.startswith('map_Kd'))
    register(name,str(path.relative_to(REPO)),str(path.relative_to(REPO))+'; provenance: Assets/Models/Venue/README.md',atlas,tris,size)


def main():
    for folder in ['Imported','Original','Architecture']:
        inv=json.loads((HERE/'Models'/folder/'inventory.json').read_text())
        for m in inv['models']:
            name=Path(m['file']).stem
            register(name,str((HERE/'Models'/folder/m['file']).relative_to(REPO)),m.get('source',m.get('description','Original geometry')),m['atlas'],m['triangles'],m.get('dimensions_m',m.get('size_xyz_m')))
    for name in ['Speaker','SpeakerTall','Wedge','GuitarCab','AmpHead','RoadCase','FlightCaseWide','Cooler','Keg','BeerCup','Bottle','Pallet','UmbrellaTable','WheelieBin','Ladder','CableA','CableB','CableCoil','ToolBox','DrumRug','FloodLight','Stool']:
        read_existing(name)
    for asset,p,yaw in [
        ('PartyHouse',(0,0,12.5),0),('PatioDeck',(0,0,3.9),0),('DrumRiser',(0,.35,5.3),0),('Pergola',(0,.35,5.4),0),
        ('BounceHouse',(-10.5,0,-15),0),('PoolBasin',(8,-.7261094769,-6),0),('PoolWater',(8.1455320803,-.0884292126,-6.0089869385),0),
        ('Trampoline',(9,0,-17.5),0),('PartyConvertible',(-10.5,0,-7.8),90),('PartyConvertible',(16,0,18),0),
        ('PatrolLightbar',(16,1.35,18),0),('Sofa',(-2,0,-20.1),180),('Barbecue',(-12,0,-3.7),35),('PatioTable',(8.4,0,2.5),0),
        ('NeighbourHouse',(-21,0,12),0),('NeighbourHouse',(21,0,13),180),
        ('NoveltyFloat',(7.2,-.06,-4.7),25),('FloatRing',(9,-.06,-7.7),0),('FloatRing',(11.9,0,-10.8),0),('FloatBed',(8,-.06,-8.5),25),
        ('DivingBoard',(8,.08,-1.7),0),('UmbrellaTable',(-10.5,0,-2.8),0),
        ('ProjectionSheet',(-9,1.4,5.5),0),('PatioTV',(10.4,1.6,4.6),0),('OneMoreSongBanner',(-5,.35,-21.85),180),
        ('DrumRug',(0,.805,5.3),90),('ToolBox',(-6.2,.35,6.5),0),('Stool',(-5.6,.35,6.1),0),('Ladder',(12.9,0,7.1),0),
        ('StreetLamp',(-16,0,20),0),('StreetLamp',(17.5,0,20),0)]: put(asset,p,yaw)
    # Complete 80m fence length with modest panel overlap; gaps are genuinely open.
    width=assets['PrivacyFence']['size_xyz_m'][0]
    post_positions=set()
    for axis,fixed,start,end in [('z',-14,-22,8),('z',14,-22,-1),('z',14,1,5),('x',-22,-14,-1.5),('x',-22,1.5,14)]:
        n=math.ceil((end-start)/width)
        centres=[start+width/2+i*(end-start-width)/(n-1) for i in range(n)]
        for c in centres: put('PrivacyFence',(fixed,0,c) if axis=='z' else (c,0,fixed),90 if axis=='z' else 0)
        joints=[start]+[(centres[i]+centres[i+1])/2 for i in range(n-1)]+[end]
        for c in joints: post_positions.add((round(fixed if axis=='z' else c,5),0,round(c if axis=='z' else fixed,5)))
    for p in sorted(post_positions): put('FencePost',p)
    clusters={
      'GardenTree':[(-16,0,-17),(16,0,-14),(-17,0,3),(17,0,5)],
      'PatioChair':[(-4,0,-20.1),(.4,0,-20.3),(-11.6,0,-1.2),(-9.1,0,-4.4),(12.2,0,-11),(6,0,-14.2)],
      'TikiTorch':[(-8.2,0,-1),(12.2,0,-.9),(-7.5,0,-19),(12.3,0,-19)],
      'Cooler':[(-10,0,-3.6),(-8.5,0,-3),(11.8,0,-12),(-.1,0,-20.1),(9.8,5.5,11.4)],
      'Keg':[(-10.9,0,-1.6),(-10.2,0,-1.6),(7.8,0,4.5),(8.6,0,4.5)],
      'WheelieBin':[(-12.5,0,-20),(12.7,0,6.8)],
      'PottedPlant':[(-6.5,.35,7.3),(6.5,.35,7.3),(-11.2,0,7.5),(11.3,0,7.5),(-9.4,0,-1),(8.5,5.5,11.8)],
      'GardenLantern':[(-13,0,-11),(-13,0,-19),(13,0,-20),(13,0,-13),(12,0,1.6),(-12.8,0,3)],
      'Speaker':[(-6.35,.35,.65),(6.35,.35,.65)],
      'SpeakerTall':[(-6.3,.95,6.7),(6.3,.95,6.7)],
      'FlightCaseWide':[(-6.3,.35,6.7),(6.3,.35,6.7)],
      'RoadCase':[(-6,.35,4),(6,.35,4),(10.4,0,4.6)],
      'GuitarCab':[(-3,.35,6.8),(3,.35,6.8)],
      'AmpHead':[(-3,1.10,6.8),(3,1.10,6.8)],
      'Wedge':[(-3.7,.35,1.2),(3.7,.35,1.3),(-.3,.35,.1)],
      'Pallet':[(-9,0,1.9),(-9,.14,1.9),(-9.9,0,1.9),(-9.9,.14,1.9)],
      'CableCoil':[(-6.3,.35,3.3),(6.3,.35,3.3),(-9,0,3)],
      'CableA':[(-4,.36,3.4),(-2,.36,3.4),(0,.36,3.4),(2,.36,3.4),(4,.36,3.4),(-5,.36,6),(-3,.36,6),(3,.36,6)],
      'CableB':[(-6,.36,1.8),(6,.36,1.8),(-6,.36,4.5),(6,.36,4.5)],
      'SearchlightHousing':[(-5.2,5.5,8.1),(5.2,5.5,8.1),(10,24,2)],
      'FloodLight':[(0,4.4,-.6),(-6,3.1,-1),(6,3.1,-1),(1.8,3,-2),(-7.3,3.2,3),(-7.6,2.1,-.4),(7.6,2.1,-.4)]}
    for asset,places in clusters.items():
        for i,p in enumerate(places): put(asset,p,([-18,27,11,-25,110,-35][i%6] if asset=='PatioChair' else 0))
    # Long runs: geometry-only segmented cable with bulbs; runtime may rebuild a continuous sag.
    strings=[((-7.8,4.6,-2.2),(4.2,4.6,-2.2),.6),((-7.8,4.8,-8),(4.2,4.8,-8),.7),((-6.8,4.6,-14.2),(3.2,4.6,-14.2),.6),((-3,3.75,3.5),(3,3.75,3.5),.3)]
    for a,b,sag in strings:
        span=b[0]-a[0]; n=round(span/2)
        for i in range(n):
            t=(i+.5)/n; y=a[1]-4*sag*t*(1-t)
            put('Festoon2m',(a[0]+span*t,y-.377, a[2]),0,span/n/2.005,run_anchor_y=y)
    # Stable scatter, authored pocket centres; never inside the main crowd or pool.
    rng=random.Random(1787)
    pockets=[(-10.5,.82,-2.8),(-11.1,0,-4.7),(-10,0,-8.9),(-2,0,-19.4),(8.8,5.5,10.8),(10.8,5.5,11.8),(11.35,.08,-5.5),(5.1,.08,-9.6),(8.1,.75,2.5),(12.6,0,6.4)]
    toppled=0
    for i in range(80):
        x,y,z=pockets[i%len(pockets)]
        roll=90 if toppled<18 and y<.1 else 0
        toppled+=bool(roll)
        put('BeerCup',(x+rng.uniform(-.35,.35),y+(.04 if roll else 0),z+rng.uniform(-.3,.3)),rng.uniform(0,360),1,roll_degrees=roll)
    for i in range(18):
        x,y,z=pockets[i%len(pockets)]
        put('Bottle',(x+rng.uniform(-.4,.4),y,z+rng.uniform(-.35,.35)),rng.uniform(0,360))
    band=[dict(id=n,position=p,facing=[0,0,-1]) for n,p in [('drums',[0,.8,5.3]),('guitar',[-3.7,.35,2.4]),('bass',[3.7,.35,2.6]),('vocals',[-.3,.35,.9]),('keys',[-5,.35,5.2])]]
    crowd=[dict(id=i,x=x,z=z,floor_y=y,heads=h,facing=[0,0,f],minimum_centre_separation_m=.65) for i,x,z,y,h,f in [
        ('C1',[-6.8,3.3],[-5.8,-1.3],0,68,1),('C2',[-7.6,3.3],[-12.4,-7.2],0,76,1),('C3',[-6.8,3.4],[-18,-13.8],0,46,1),('C4',[5,10.5],[-13,-11.3],0,20,1),('C5',[12,13.1],[-9.4,-2.4],0,16,1),('R1',[6.5,10.5],[9,11.5],5.5,10,-1)]]
    for index,centres in [(0,[(1.8,-2),(-6,-1)]),(1,[(-7.8,-8)]),(2,[(-6.8,-14.2),(3.2,-14.2)]),(5,[(9,9.2),(9.8,11.4),(8.5,11.8)])]:
        crowd[index]['exclude_circles_xz']=[dict(centre=list(c),radius=.65) for c in centres]
    primitives=[
        dict(id='lawn_west',centre=[-4.5,-.05,-7],size=[19,.1,30],colour='#263e35'),dict(id='lawn_east',centre=[12.5,-.05,-7],size=[3,.1,30],colour='#263e35'),
        dict(id='lawn_rear',centre=[8,-.05,-16],size=[6,.1,12],colour='#263e35'),dict(id='lawn_front',centre=[8,-.05,3],size=[6,.1,10],colour='#263e35'),
        dict(id='pave_west',centre=[4.7,.02,-6],size=[.6,.04,9.2],colour='#607480'),dict(id='pave_east',centre=[11.3,.02,-6],size=[.6,.04,9.2],colour='#607480'),
        dict(id='pave_north',centre=[8,.02,-1.7],size=[6,.04,.6],colour='#607480'),dict(id='pave_south',centre=[8,.02,-10.3],size=[6,.04,.6],colour='#607480'),
        dict(id='patio_step',centre=[0,.0875,-.3],size=[3,.175,.6],colour='#b1a078'),
        dict(id='street',centre=[0,-.08,22],size=[56,.12,6],colour='#202b40'),dict(id='side_alley',centre=[16.5,-.08,16],size=[5,.12,16],colour='#202b40')]
    counts={key:sum(p['asset_id']==key for p in props) for key in assets}
    total=sum(assets[key]['triangles']*n for key,n in counts.items())+len(primitives)*12
    layout=dict(format='Drumsmith backyard art plan v1; NOT runtime scene schema',units='metres',axes='+X crowd right; +Y up; +Z toward band/house',origin='venue-local; apply VenueLayout origin exactly once tomorrow',seed=1787,
                band=band,crowd=crowd,props=props,primitives=primitives,festoon_runs=[dict(start=a,end=b,sag_m=s) for a,b,s in strings],
                assets=list(assets.values()),planned_static_triangles=total,counts=counts,
                pending=['runtime-facing and emission overrides','scene-framework adapter','roof spectators when elevated groups supported','support poles for strings and screen/worklight mounts','dark earth/coping corner infill around exact pool polygon'])
    (HERE/'layout.json').write_text(json.dumps(layout,indent=2)+'\n')
    lines=['# Asset schedule','', 'Measured mesh counts, not guesses. Sizes are X×Y×Z in metres at scale1; the quantities below are the current art manifest. See `layout.json` for individual placements. Existing assets remain references; new copies and originals remain in this art package. Runtime facing/material verification is still pending.','',
      'All Town references use `PolygonTown_01_A.png` (2048×2048). Original geometry samples that same atlas. Synty assets and atlas retain their original licence, as already recorded in `Assets/Models/Venue/README.md`; the game code being GPL does not change their provenance. No external downloaded assets were needed.','',
      '| Prop | Count | Target size X×Y×Z m | Source / prepared file | Atlas | Triangles each | Placed triangles |','|---|---:|---|---|---|---:|---:|']
    for key,a in assets.items():
        source=a['source']
        path=Path(a['path'])
        label=str(path.relative_to('Art/Venues/Backyard')) if str(path).startswith('Art/Venues/Backyard') else str(path)
        lines.append(f'| {key} | {counts[key]} | '+ '×'.join(f'{v:.3f}' for v in a['size_xyz_m'])+f' | `{label}`; {source} | `{a["atlas"]}` | {a["triangles"]:,} | {a["triangles"]*counts[key]:,} |')
    lines += ['',f'**Measured placed mesh subtotal: {total-len(primitives)*12:,} triangles.** Eleven simple ground/paving/street/tread boxes add {len(primitives)*12} triangles, for **{total:,} planned static triangles** before the small finishing allowances below. The cap is about 150,000; band, crowd and particles are separate. Count repeated mesh triangles per instance, even when instanced.','',
      '| Remaining item | Count | Target size | Source / action | Atlas | Triangle allowance |','|---|---:|---|---|---|---:|',
      '| String support poles | 6 | .12×4.8×.12m | To model: plain timber poles at the six endpoints of the first three runs; last run clips to pergola; no stage truss | Town wood texel | 72 total |',
      '| Screen support frame + TV stand | 2 | 3×3.2m sheet frame; .8m TV pedestal | To model: four square posts/crossbars and a short stand; screen meshes already ready | Town wood/black texels | 120 total |',
      '| Worklight mounts | 7 | .08m arms and slim 3.8m poles | To model: simple household stand/bracket geometry at LIGHTING fixture mounts | Town steel texel | 252 total |',
      '| Pool aperture corner infill | 1 | Fit basin outer polygon in 6×8m opening | To model: flat stone triangles between rectangular ground cut and actual rounded coping; never across water | Town stone texel | 100 total |',
      '| Flame-gag housings | 2 | .5×.6×.5m | To model: barrel-like decorative gag housings at FX positions, separate from occupied BBQ table | Town black/wood texels | 480 total |',
      '| Confetti tube housings | 3 | .15×.4×.15m | To model: 8-sided capped tubes on roof corners and left patio | Town black texel | 96 total |',
      '| CO2 nozzle boxes | 2 | .3×.4×.3m | To model: plain nozzle on a compact box at FX03/04, supply indicated by existing cases | Town black/steel texels | 128 total |',
      '| Spark fountain pots | 2 | .22×.2×.22m | To model: 8-sided low pot at FX05/06 | Town black texel | 96 total |',
      '| Torch flame silhouettes | 4 | .1×.25×.1m | To model: low-poly flame mesh or use capped existing particles instead | Town orange texel, emission later | 64 total |',
      '| Roof phone silhouettes | 6 | .07×.14×.012m | To model: simple dark frame and emissive screen, or existing crowd phone pieces | Town black texel | 72 total |',
      '| Helicopter body | 0 (optional) | approx 9m rotor span | To model only if a future shot actually sees it; offscreen searchlight is enough for this design | Town atlas | 0 committed; <5,000 if later added |','',
      f'With the **1,480-triangle finishing reserve**, the proposed static total is **{total+1480:,}**, leaving **{150000-total-1480:,}** below 150,000. This is geometry accounting, not a runtime performance measurement. No custom high-resolution textures or new character rigs are required.','',
      'Prepared alternatives FloatBed and DivingBoard are included in the current manifest. If the pool looks crowded, remove those two placements first. The patrol silhouette reuses the imported convertible with the original lightbar: it is a distant unbranded cue, not a newly sourced police sedan. A proper sedan can replace it later without holding up the first build.','',
      'All small NEW props are under 500 triangles; hero props are under 5,000. Existing referenced assets retain their existing geometry and may exceed the small-prop target. The complete local mesh provenance, transformation notes and UV conventions are in `Models/README.md` and the three child inventories.']
    (HERE/'ASSETS.md').write_text('\n'.join(lines)+'\n')
    draw_plan(layout)
    print(f'Wrote layout.json and ASSETS.md: {len(assets)} asset kinds, {len(props)} placements, {total:,} static triangles before finishing reserve.')


def draw_plan(layout):
    # Diagram is code-native vector artwork; coordinates are the same art manifest.
    w,h=1260,1180; scale=23; cx=490; top=160
    def project(x,z): return cx+x*scale,top+(18-z)*scale
    svg=[f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',
         '<rect width="100%" height="100%" fill="#0d1521"/><g font-family="Arial,sans-serif">',
         '<text x="50" y="55" fill="#eff7ed" font-size="36" font-weight="bold">LAST HOUSE AWAKE</text>',
         '<text x="52" y="86" fill="#95a8b5" font-size="15">BACKYARD VENUE / ART PLAN 01 / METRES / +Z UP THE PAGE</text>']
    def rect(x0,x1,z0,z1,colour,label=None):
        x,y=project(x0,z1)
        svg.append(f'<rect x="{x}" y="{y}" width="{(x1-x0)*scale}" height="{(z1-z0)*scale}" fill="{colour}" stroke="#adc7c2" stroke-width="1"/>')
        if label: svg.append(f'<text x="{x+7}" y="{y+19}" fill="#f4f2de" font-size="12">{html.escape(label)}</text>')
    rect(-14,14,-22,8,'#243c35')
    rect(-12,12,8,17,'#625d6b','HOUSE / warm windows')
    rect(6,11,8.5,12,'#7a6959','ROOF 10')
    rect(-7,7,0,7.8,'#8c785e','PATIO +.35')
    rect(-3.5,3.5,3.5,7.3,'#574a46','PERGOLA')
    rect(-1.9,1.9,3.7,6.9,'#c59b63')
    rect(4.4,11.6,-10.6,-1.4,'#586879')
    rect(5,11,-10,-2,'#23b5c6','POOL')
    rect(-13,-8,-17.5,-12.5,'#bb4278','BOUNCE')
    rect(-12.8,-8.2,-8.89,-6.71,'#596bad','LAWN CAR')
    rect(-12.5,-9,-4.8,-1,'#775c45','DRINKS')
    rect(-4.5,1.5,-21,-18.8,'#66516a','SOFA')
    x,y=project(9,-17.5);svg.append(f'<circle cx="{x}" cy="{y}" r="46" fill="#223051" stroke="#46a7bb" stroke-width="6"/>')
    for c in layout['crowd']:
        if c['id']=='R1':continue
        rect(*c['x'],*c['z'],'#3c514a',c['id']+' / '+str(c['heads']))
        rng=random.Random(c['heads']);n=c['heads']
        columns=math.ceil(math.sqrt(n*(c['x'][1]-c['x'][0])/(c['z'][1]-c['z'][0])))
        rows=math.ceil(n/columns)
        for j in range(n):
            x0=c['x'][0]+((j%columns)+.5)*(c['x'][1]-c['x'][0])/columns
            z0=c['z'][0]+((j//columns)+.5)*(c['z'][1]-c['z'][0])/rows
            x,y=project(x0,z0);svg.append(f'<circle cx="{x}" cy="{y}" r="3.8" fill="{rng.choice(["#c9c0ae","#deab79","#cf7d9a","#87c0c3"])}"/>')
    for member in layout['band']:
        x,y=project(member['position'][0],member['position'][2]);svg.append(f'<circle cx="{x}" cy="{y}" r="10" fill="#f7e0a3"/><text x="{x+13}" y="{y+4}" fill="#fff3cd" font-size="12">{member["id"].upper()}</text>')
    for run in layout['festoon_runs']:
        x,y=project(run['start'][0],run['start'][2]);xx,yy=project(run['end'][0],run['end'][2]);svg.append(f'<path d="M{x},{y} Q{(x+xx)/2},{y+12} {xx},{yy}" fill="none" stroke="#edc981" stroke-dasharray="3 8" stroke-width="2"/>')
    notes=['226 lawn + pool spectators','10 on roof / 5 performers','Pool leaves band sightline open','Two cross aisles remain clear','Warm house / cyan pool / pink castle','32 local lights + 1 moon','Drummer framed by four-post pergola','Original design, shared Town palette','Numbers in DESIGN.md are authoritative','Art preparation only; no game run']
    svg.append('<text x="860" y="180" fill="#e9d5aa" font-size="18">COMPOSITION / INTENT</text>')
    for i,n in enumerate(notes): svg.append(f'<text x="860" y="{216+i*35}" fill="#b2c7cb" font-size="13">{html.escape(n)}</text>')
    svg += ['<text x="50" y="1140" fill="#90a8b5" font-size="13">Last House Awake · exact placement manifest: layout.json · main crowd faces +Z / band faces −Z</text>','</g></svg>']
    (HERE/'Previews'/'TopDown.svg').write_text('\n'.join(svg))


if __name__=='__main__':main()
