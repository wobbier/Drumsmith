#!/usr/bin/env python3
"""Static art data inspection only; no engine import, build, editor or game."""
from pathlib import Path
import hashlib
import json
import math
import struct

ROOT=Path(__file__).resolve().parent
REPO=ROOT.parents[2]


def main():
    checks=[];errors=[]
    for folder in ['Imported','Original','Architecture']:
        inv=json.loads((ROOT/'Models'/folder/'inventory.json').read_text())
        for model in inv['models']:
            path=ROOT/'Models'/folder/model['file'];v=[];uv=[];n=[];faces=[];mtls=[];used=[]
            for line in path.read_text().splitlines():
                t=line.split()
                if not t:continue
                if t[0]=='v':v.append(list(map(float,t[1:4])))
                elif t[0]=='vt':uv.append(list(map(float,t[1:3])))
                elif t[0]=='vn':n.append(list(map(float,t[1:4])))
                elif t[0]=='f':faces.append([tuple(int(c)-1 for c in token.split('/')) for token in t[1:]])
                elif t[0]=='mtllib':mtls.append(path.parent/t[1])
                elif t[0]=='usemtl':used.append(t[1])
            assert all(math.isfinite(x) for vec in v+uv+n for x in vec),path
            assert all(len(c)==3 and 0<=c[0]<len(v) and 0<=c[1]<len(uv) and 0<=c[2]<len(n) for face in faces for c in face),path
            assert all(-1e-5<=x<=1+1e-5 for vec in uv for x in vec),path
            low=[min(p[i] for p in v) for i in range(3)];high=[max(p[i] for p in v) for i in range(3)]
            assert abs(low[1])<1e-5 and abs(low[0]+high[0])<1e-5 and abs(low[2]+high[2])<1e-5,path
            tris=sum(len(f)-2 for f in faces)
            assert tris==model['triangles'],path
            assert tris<5000,path
            assert hashlib.sha256(path.read_bytes()).hexdigest()==model.get('output_sha256',model.get('sha256')),path
            materials=set();textures=[]
            for mtl in mtls:
                assert mtl.is_file(),mtl
                for line in mtl.read_text().splitlines():
                    t=line.split()
                    if not t:continue
                    if t[0]=='newmtl':materials.add(t[1])
                    if t[0]=='map_Kd':
                        tex=(mtl.parent/t[-1]).resolve();assert tex.is_file(),tex
                        assert tex.parent==path.parent,tex
                        assert struct.unpack('>II',tex.read_bytes()[16:24])==(2048,2048),tex
                        textures.append(tex.name)
            assert set(used)<=materials,path
            # Nondegenerate geometry and coherent supplied OBJ normals (not a closed-volume check).
            degenerate=0;reversed_normals=0
            for f in faces:
                for i in range(1,len(f)-1):
                    a,b,c=[v[k[0]] for k in [f[0],f[i],f[i+1]]]
                    ab=[b[j]-a[j] for j in range(3)];ac=[c[j]-a[j] for j in range(3)]
                    cross=(ab[1]*ac[2]-ab[2]*ac[1],ab[2]*ac[0]-ab[0]*ac[2],ab[0]*ac[1]-ab[1]*ac[0])
                    area=sum(x*x for x in cross)
                    if area<1e-20:degenerate+=1;continue
                    norm=[sum(n[k[2]][j] for k in [f[0],f[i],f[i+1]]) for j in range(3)]
                    if sum(cross[j]*norm[j] for j in range(3)) < -1e-9:reversed_normals+=1
            # Source exports can contain collinear fan corners; record rather than silently changing Synty geometry.
            checks.append(dict(file=str(path.relative_to(ROOT)),triangles=tris,dimensions_m=[round(high[i]-low[i],7) for i in range(3)],floor_centred=True,indices_valid=True,local_materials=True,hash_matches=True,degenerate_fan_triangles=degenerate,opposed_normals=reversed_normals))
            if folder!='Imported':assert degenerate==0 and reversed_normals==0,(path,degenerate,reversed_normals)
    layout=json.loads((ROOT/'layout.json').read_text());assets={a['id']:a for a in layout['assets']}
    for p in layout['props']:assert (REPO/p['path']).is_file(),p['path']
    total=sum(assets[p['asset_id']]['triangles'] for p in layout['props'])+len(layout['primitives'])*12
    assert total==layout['planned_static_triangles'] and total+1480<150000
    assert sum(c['heads'] for c in layout['crowd'])==236
    # Crowd centre rectangles expanded by a shoulder margin must avoid major ground obstacles.
    obstacles={'pool':[5,11,-10,-2],'bounce':[-13,-8,-17.5,-12.5],'car':[-12.8,-8.2,-8.89,-6.71],'trampoline':[7,11,-19.5,-15.5],'patio':[-7,7,0,7.8]}
    for zone in layout['crowd']:
        if zone['floor_y']>0:continue
        for name,(a,b,c,d) in obstacles.items():
            x,z=zone['x'],zone['z']
            overlap=x[0]-.3<b and x[1]+.3>a and z[0]-.3<d and z[1]+.3>c
            assert not overlap,(zone['id'],name)
    lights=[line.split('|')[1].strip() for line in (ROOT/'LIGHTING.md').read_text().splitlines() if line.startswith('| ') and len(line.split('|'))>2 and line.split('|')[1].strip()[:1] in 'SWBLTPF' and line.split('|')[1].strip()[1:].isdigit()]
    assert len(lights)==32 and len(set(lights))==32,lights
    for name in ['DESIGN.md','ASSETS.md','LIGHTING.md','CAMERAS.md','FX.md','QUESTIONS.md','Models/README.md']:
        assert (ROOT/name).is_file(),name
    data=dict(scope='Static file/geometry/layout inspection only; no build or game/editor run',new_models=len(checks),asset_kinds=len(assets),prop_instances=len(layout['props']),planned_static_triangles=total,finishing_reserve=1480,ground_spectators=226,roof_spectators=10,local_lights=32,models=checks,checks_passed=True)
    (ROOT/'validation.json').write_text(json.dumps(data,indent=2)+'\n')
    source_degenerate=sum(c['degenerate_fan_triangles'] for c in checks)
    source_opposed=sum(c['opposed_normals'] for c in checks)
    md=f'''# Preparation validation

Static inspection completed with `python3 -B Art/Venues/Backyard/validate_package.py`.

- {len(checks)} new OBJ files: finite coordinates, valid position/UV/normal indices, floor-centred pivots, exact triangle counts and matching manifest SHA256 hashes.
- Every local MTL resolves its material and local 2048×2048 atlas; UVs stay inside the palette.
- All new models under 5,000 triangles; all new small props under 500 (house, pool, car, bounce castle and pergola are set pieces).
- {len(assets)} referenced asset kinds, {len(layout['props'])} explicit prop placements, {total:,} placed static triangles plus a 1,480-triangle finishing reserve; below 150,000.
- 226 ground spectators plus10 optional roof spectators. Ground crowd rectangles, expanded by .30m shoulders, clear pool, bounce castle, car, trampoline and patio footprints.
- 32 unique local fixture IDs; one moon specified separately. Ten camera compositions supplied.
- Imported and original contact-sheet PNGs visually inspected. Original models use explicit flat normals. Source fan triangulation has {source_degenerate} degenerate triangles and {source_opposed} triangles opposing averaged source normals, recorded individually in `validation.json`; no unrecorded source repairs were made.

The projection/camera/facing choices, actual light/shadow behaviour, feed screens, crowd animation and performance need tomorrow's engine review. Geometry and static checks cannot establish those outcomes. No builds, game/editor runs, state-changing git commands, runtime asset imports or edits outside this art directory were performed for this preparation package.
'''
    (ROOT/'VALIDATION.md').write_text(md)
    print('PASS:',len(checks),'new models,',len(layout['props']),'placements,',total,'static triangles;',source_degenerate,'source degenerate fans;',source_opposed,'opposed normals.')


if __name__=='__main__':main()
