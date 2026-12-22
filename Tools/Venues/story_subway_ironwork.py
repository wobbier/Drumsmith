"""Bellwoods station fittings in venue metres. Repeated bays share a mesh."""

import math
from pathlib import Path

from story_afterlife_mesh import Mesh, palette_png, write_mtl
from venuegen import venue_folder

MODELS = Path(venue_folder('StorySubway', 'Models'))
LOCAL = 'Assets/Venues/StorySubway/Models/'


def export(mesh):
    return LOCAL + mesh.write(MODELS, 'Foundry')


def bracket():
    """Rolled steel and open spandrels on a square, tiled pier."""
    m = Mesh('Arcade')
    for y, span, height, ink in [
            (.13, .86, .26, 'glass'), (.26, .87, .024, 'brass'),
            (1.04, .818, .042, 'brass'), (1.5, .818, .04, 'brass'),
            (3.16, .84, .1, 'glass'), (3.24, .89, .057, 'brass'),
            (3.43, .92, .32, 'glass'), (3.62, 1.02, .06, 'steel'),
            (3.7, 1.1, .12, 'glass'), (4, .9, .49, 'steel_dark')]:
        m.box((0,y,0), (span,height,span), ink)
    for side in (-1, 1):
        for face in (-1, 1):
            m.box((side*.376, 2.33, face*.376), (.037,1.58,.037), 'steel')
            for i in range(5):
                m.box((side*(.08+i*.074),3.43,face*.46), (.031,.21,.029),'brass')
        for z in (-.26,.26):
            def arc(i, dy=0):
                a = math.pi * i / 16
                return (side*(.365+1.21*(1-math.cos(a))), 3.23+.92*math.sin(a)+dy, z)
            m.tube([arc(i) for i in range(9)], .086, 'glass', 6)
            m.tube([arc(i,-.08) for i in range(9)], .024, 'brass', 6)
            for i in range(2,7):
                x, y, _ = arc(i)
                m.tube([(x,y,z), (x,4.22,z)], .023, 'steel', 5)
                m.tube([(x,y,z-.093), (x,y,z+.093)], .023, 'brass', 6)
    m.box((0,4.23,0), (3.25,.16,.72), 'glass')
    m.box((0,4.14,0), (3.35,.044,.76), 'steel')
    return export(m)


def bay():
    """Five transverse spans over the platform. Negative Z is down the concourse."""
    m = Mesh('ConduitBay')
    for z, r, ink in [(-.51,.043,'cab_red'),(-.38,.05,'steel'),(.39,.077,'steel_dark'),(.61,.066,'steel')]:
        m.tube([(-2.16,4.4,z), (2.16,4.4,z)], r, ink, caps=False)
        for x in (-1.84,1.84):
            m.tube([(x-.048,4.4,z),(x+.048,4.4,z)],r+.019,'chrome',caps=False)
    for x in (-1.84,1.84):
        m.box((x,4.27,0),(.064,.052,1.5),'steel_dark')
    m.box((0,4.31,0),(4.32,.065,.48),'glass')
    for z in (-.21,.21):
        m.box((0,4.268,z),(4.32,.038,.025),'brass')
    return export(m)


def canopy():
    """The curved soffit above the track trench. Also hides the hard corner above the mural."""
    m = Mesh('VaultRib')
    for side in (-1,1):
        def pos(i, r):
            a = math.pi*i/20
            return (0,3.75+r*math.sin(a),side*(1.8+r*math.cos(a)))
        arc = [pos(i,2.37) for i in range(11)] + [(0,6.12,0)]
        m.tube(arc,.099,'steel',6)
        m.tube([pos(i,2.22) for i in range(11)] + [(0,5.97,0)],.035,'brass',6)
        for y, r, ink in [(3.87,.058,'steel_dark'),(4.16,.04,'cab_red'),(4.35,.072,'steel')]:
            z = side*(1.8+math.sqrt(2.53**2-(y-3.75)**2))
            m.tube([(-2.15,y,z),(2.15,y,z)],r,ink,6,caps=False)
    return export(m)


def timepiece():
    m = Mesh('PlatformClock')
    m.lathe((0,0,0),[(.405,-.031),(.445,.02),(.445,.14),(.39,.19)],'glass',32,'z')
    m.lathe((0,0,0),[(.382,-.06),(.402,-.045),(.414,-.025)],'brass',32,'z')
    for i in range(60):
        t = i*math.tau/60
        big = i % 5 == 0
        r = .312 if big else .342
        m.box((r*math.sin(t), r*math.cos(t), -.079),
              (.026 if big else .009,.082 if big else .025,.009),'black',(0,0,-6*i))
    m.tube([(0,0,-.129),(0,0,-.105)],.031,'cab_red',10)
    for side in (-1,1):
        m.tube([(side*.181,.34,.071),(side*.181,1.24,.071)],.023,'steel')
    return export(m)


def hardware():
    """The live camera gets close enough to see the catches and the rolled edge."""
    m = Mesh('CaseHardware')
    for side in (-1,1):
        for y in (.022,.111):
            m.box((0,y,side*.211),(.954,.012,.008),'steel')
            m.box((side*.474,y,0),(.009,.012,.431),'steel')
        m.box((side*.322,.081,-.216),(.065,.071,.018),'brass')
        m.box((side*.322,.076,-.229),(.038,.039,.011),'chrome')
        m.box((side*.34,.116,.216),(.112,.065,.019),'steel')
        m.box((side*.414,.068,-.212),(.033,.105,.008),'deck')
        for end in (-1,1):
            m.box((side*.459,.025,end*.196),(.05,.049,.05),'chrome')
        m.tube([(side*.086,.056,-.207),(side*.086,.056,-.258)],.012,'brass')
    m.tube([(-.099,.056,-.263),(.099,.056,-.263)],.016,'deck')
    return export(m)


def inlay():
    """Inset brass and blue-black terrazzo around the pitch, with a broken outer ring."""
    m = Mesh('PitchInlay')
    for i in range(96):
        a, b = i*math.tau/96, (i+1)*math.tau/96
        for inner, outer, ink in [(1.93,1.96,'brass'),(1.965,2.08,'glass'),(2.085,2.11,'brass')]:
            m.face([(r*math.sin(t),.002,r*math.cos(t)) for t,r in ((a,inner),(a,outer),(b,outer),(b,inner))],
                   ink, outward=(0,1,0))
        if i % 2 == 0:
            m.box((2.022*math.sin(a),.003,2.022*math.cos(a)),(.051,.002,.051),
                  'paper' if i%8 else 'cone',(0,45+i*3.75,0))
    return export(m)


def metalwork(s, root, pillars):
    """Run once after placing pillars, before adding the lamp housings."""
    palette_png(MODELS/'Foundry.png')
    write_mtl(MODELS, 'Foundry', 'Foundry.png')
    arc, beam, rib = bracket(), bay(), canopy()
    for column in pillars:
        s.prop('Fluted capital', column, arc, (0,0,0))
    g = s.group('Bellwoods ironworks', root)
    for i in range(-2,3):
        x = i*4.32
        for z in (-10.5,-6.5,-2.5,1.5):
            if i == 2 and z == -2.5:
                continue
            s.prop('Service lines',g,beam,(x,0,z))
        s.prop('Truss over the rails',g,rib,(x,0,9.25))
    s.prop('Terrazzo and brass', g, inlay(), (0,0,1.77))
    return g
