#!/usr/bin/env python3
"""Original venue geometry. Run with python3 -B; writes only beside this file.

Uses the adjacent original-prop generator's small mesh/palette utilities. No
third-party Python packages, engine, build system or editor are involved.
"""
from pathlib import Path
import importlib.util
import hashlib
import json
import shutil
import sys

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location('backyard_mesh', HERE.parent / 'Original/generate_original_props.py')
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
g.HERE = HERE


def house():
    m = g.Mesh('PartyHouse', 'Original broad suburban rear facade, gabled main house and flat roof party wing; no interior.')
    m.box((-3.25, 2.7, .05), (17.5, 5.4, 8.9), 'cream', 'main_house')
    m.box((8.75, 2.7, .05), (6.5, 5.4, 8.9), 'wood_light', 'garage_wing')
    m.box((8.75, 5.45, 0), (6.5, .10, 9), 'silver', 'flat_roof_surface')
    # Main gable ridge parallel to X, genuine pitched faces with flat normals.
    m.face([(-12,5.5,-4.5),(5.5,5.5,-4.5),(5.5,7.5,0),(-12,7.5,0)], 'navy', 'roof_front')
    m.face([(-12,7.5,0),(5.5,7.5,0),(5.5,5.5,4.5),(-12,5.5,4.5)], 'blue', 'roof_back')
    m.face([(-12,5.4,4.5),(-12,5.4,-4.5),(-12,7.5,0)], 'cream', 'gable_west')
    m.face([(5.5,5.4,-4.5),(5.5,5.4,4.5),(5.5,7.5,0)], 'cream', 'gable_east')
    for z in [-4.44, 4.44]:
        m.box((-3.25,5.42,z),(17.5,.16,.12),'white','roof_fascia')
    # Coarse siding course breaks, subordinate to the large silhouette.
    for y in [.6,1.2,1.8,2.4,3,3.6,4.2,4.8]:
        m.box((0,y,-4.415),(23.8,.025,.025),'wood_light','siding_courses')
    # Window lights are separate groups for tomorrow's emissive overlay/mask.
    for level, y in [('lower',1.75),('upper',4.05)]:
        for i,x in enumerate([-9,-5,-1,3,8.7]):
            if level == 'lower' and x in [-1,8.7]: continue
            m.box((x,y,-4.46),(1.85,1.45,.06),'white','window_trim')
            colour = 'yellow' if (i+(level=='upper'))%3 else 'navy'
            m.box((x,y,-4.495),(1.63,1.23,.01),colour,'window_'+level+'_'+str(i))
            m.box((x,y,-4.5),(.075,1.30,.002),'cream','window_mullions')
            m.box((x,y,-4.5),(1.7,.065,.002),'cream','window_mullions')
    m.box((-1,1.25,-4.45),(3.2,2.5,.08),'white','sliding_door_frame')
    m.box((-1,1.25,-4.495),(2.94,2.3,.01),'navy','sliding_door_glass')
    m.box((-1,1.25,-4.5),(.08,2.4,.002),'silver','sliding_door_centre')
    m.box((8.7,1.35,-4.46),(4.7,2.7,.06),'silver','garage_door')
    for y in [.45,.9,1.35,1.8,2.25]:
        m.box((8.7,y,-4.495),(4.5,.04,.01),'white','garage_door_seams')
    # Terrace rail only at edges; all R1 centres sit at least .5m inward.
    for x in [6,7,8,9,10,11]:
        m.box((x,5.9,-4.05),(.065,.8,.065),'white','roof_railing')
    m.box((8.5,6.3,-4.05),(5.1,.075,.075),'white','roof_rail_top')
    for x in [5.9,11.1]:
        m.box((x,5.9,-2.75),(.065,.8,2.6),'navy','roof_side_rail')
    m.box((-8,6.8,1.2),(.9,1.4,.8),'wood','chimney')
    return m.finish()


def deck():
    m=g.Mesh('PatioDeck','14 x 7.8m domestic patio, top .35m; no stage truss or giant fascia.')
    m.box((0,.13,0),(14,.26,7.8),'wood','foundation')
    for i in range(24):
        m.box((0,.305,-3.9+(i+.5)*7.8/24),(14,.09,7.8/24-.018),'wood_light','planks')
    return m.finish()


def riser():
    m=g.Mesh('DrumRiser','3.8 x 3.2m pallet-style drum platform, .45m high. Place on .35m patio.')
    for x in [-1.65,0,1.65]:
        m.box((x,.19,0),(.24,.38,3.2),'wood','runners')
    for z in [-1.45,0,1.45]:
        m.box((0,.14,z),(3.8,.18,.22),'wood_light','cross_runners')
    for i in range(12):
        m.box((-1.9+(i+.5)*3.8/12,.415,0),(3.8/12-.016,.07,3.2),'wood_light','slats')
    return m.finish()


def screen(name, w, h, frame):
    m=g.Mesh(name,'Original '+name+' frame. Surface group accepts live-feed material tomorrow; diffuse placeholder tonight.')
    m.box((0,h/2,0),(w,h,.05),frame,'frame')
    m.box((0,h/2,-.03),(w-.12,h-.12,.012),'cream','screen_surface')
    return m.finish()


def lightbar():
    m=g.Mesh('PatrolLightbar','Generic red/blue practical bar without logos; decorative lenses need runtime emission.')
    m.box((0,.035,0),(1.2,.07,.24),'rubber','base')
    m.box((-.32,.15,0),(.53,.16,.22),'pink','left_red_lens')
    m.box((.32,.15,0),(.53,.16,.22),'blue','right_blue_lens')
    return m.finish()


def main():
    shutil.copyfile(HERE.parent/'Original'/g.ATLAS,HERE/g.ATLAS)
    models=[house(),deck(),riser(),screen('ProjectionSheet',2.6,1.5,'white'),screen('PatioTV',1.1,.65,'black'),lightbar()]
    entries=[]
    for model in models:
        item=model.export()
        path=HERE/item['file']
        text=path.read_text().replace('Source: generate_original_props.py','Source: generate_architecture.py')
        path.write_text(text)
        item['source']='Original geometry authored by generate_architecture.py with ../Original/generate_original_props.py mesh utilities'
        item['sha256']=hashlib.sha256(path.read_bytes()).hexdigest()
        assert item['triangles'] < (5000 if model.name=='PartyHouse' else 500)
        entries.append(item)
    (HERE/'inventory.json').write_text(json.dumps({'atlas':g.ATLAS,'models':entries},indent=2)+'\n')
    print('Prepared',len(entries),'architecture meshes;',sum(m['triangles'] for m in entries),'unique triangles.')


if __name__=='__main__': main()
