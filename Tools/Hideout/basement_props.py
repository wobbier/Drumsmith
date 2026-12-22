"""Basement appliances, plumbing, recording gear and the things brought back from town."""
import math

from story_afterlife_mesh import Mesh


def service_runs():
    """The pipework is in room space. One mesh for all the fixed fittings overhead."""
    m = Mesh("CellarServices")
    # Iron straps fixed through the joists, duct seams, a patched joint and a suspended cable.
    for z in (0.2, 1.4, 2.6, 3.8, 5.0):
        for x in (1.74, 2.08):
            m.box((x, 2.04, z), (.018, .23, .057), "steel")
            m.box((x, 1.929, z), (.031, .024, .075), "steel_dark")
        m.box((1.91, 1.922, z), (.36, .016, .054), "steel")
        m.box((-.88, 2.082, z), (.16, .013, .037), "rail")
        for x in (-.95, -.81):
            m.box((x, 2.119, z), (.013, .075, .037), "steel")
        for x in (-.92, -.84):
            m.lathe((x, 2.1, z+.09), [(.016, -.035), (.017, .035)], "gold_dark", axis="z")
        sag = [math.sin(math.pi*i/10) for i in range(11)]
        m.tube([(.42-.055*t, 2.126-.113*t, z+.12*i) for i, t in enumerate(sag)], .008, "rubber", sides=5)
    # The two copper lines turn behind the boiler, with red and blue wheel valves.
    for x, y, ink in ((1.94, 1.63, "cab_red"), (2.10, 1.69, "iris")):
        m.lathe((x, y, 5.62), [(.023, -.052), (.027, -.025), (.027, .027), (.023, .05)], "brass", sides=6)
        m.tube([(x, y, 5.62), (x, y, 5.543)], .011, "steel")
        m.tube([(x+.055*math.cos(i*math.pi/8), y+.055*math.sin(i*math.pi/8), 5.545)
                for i in range(17)], .008, ink, sides=5, caps=False)
        for a in (0, math.pi/2):
            m.tube([(x+t*math.cos(a), y+t*math.sin(a), 5.545) for t in (-.054, .054)], .005, ink)
    # Threaded cap and slip collars on the post. Rust collects just above the shoe.
    for y, ink in ((.035, "bark"), (1.99, "steel_dark"), (2.10, "steel_dark")):
        m.lathe((-1.65, y, 2.65), [(.055, 0), (.057, .015), (.052, .028)], ink)
    for x in (-1.725, -1.575):
        for z in (2.575, 2.725):
            m.lathe((x, .02, z), [(.012, 0), (.012, .012)], "rail", sides=6)
    return m


def practice_leads():
    """Coax from the camcorder, a loose instrument lead and the taped crossing on the slab."""
    m = Mesh("PracticeLeads")
    m.tube([(-.95, 1.025, 3.05), (-1.03, .89, 3.01), (-1.06, .53, 3),
            (-1.07, .09, 2.93), (-1.04, .021, 2.91), (-.94, .009, 2.86),
            (-.35, .009, 2.75), (.21, .009, 2.75), (.57, .009, 2.86),
            (.74, .009, 3.03), (.97, .009, 3.21), (1.36, .009, 3.4)],
           .007, "rubber", sides=6)
    m.tube([(1.25, .51, 4.474), (1.25, .51, 4.412), (1.24, .45, 4.39),
            (1.2, .08, 4.35), (1.17, .024, 4.30), (1.08, .016, 4.16),
            (1.05, .013, 3.9), (1.19, .009, 3.7), (1.39, .009, 3.65)] +
           [(1.39+.155*math.sin(a), .009+.001*k, 3.79-.14*math.cos(a)+k*.001)
            for k in range(1, 39) for a in [k*math.pi/10]] + [(1.6, .06, 4.03), (1.67, .14, 4.37)],
           .007, "cab_red", sides=6)
    for x, z, yaw in ((-.58, 2.79, 9), (.18, 2.755, -5), (.915, 3.163, -39)):
        strip = Mesh("tape")
        for t in (-1, 1):
            strip.box((0, .01, t*.034), (.042, .002, .048), "steel_dark", euler=(t*18, 0, 0))
        strip.box((0, .017, 0), (.042, .002, .022), "steel_dark")
        m.merge(strip, (x, 0, z), (0, yaw, 0))
    # Narrow slotted drain and its retaining ring on the low side of the floor.
    for k in range(-3, 4):
        width = 2 * math.sqrt(.08**2 - (k*.02)**2)
        m.box((.95, .005, 2.9+k*.02), (width, .003, .008), "steel")
    m.tube([(.95+.086*math.cos(i*math.pi/14), .005, 2.9+.086*math.sin(i*math.pi/14))
            for i in range(29)], .005, "rail", sides=6, caps=False)
    return m


def home_video():
    """A VHS cassette resting on a creased sleeve, spool windows and a blank spine label."""
    m = Mesh("HomeVideo")
    m.box((0, .016, 0), (.193, .032, .107), "bone", taper=.99)
    for x, width, ink in ((-.063, .047, "cab_red"), (-.025, .02, "cone"), (.004, .024, "brass")):
        m.box((x, .016, -.054), (width, .031, .002), ink, euler=(0, 0, -8))
    m.box((0, .045, 0), (.187, .025, .103), "rubber", taper=.985)
    m.box((0, .045, -.052), (.15, .017, .002), "paper")
    m.box((0, .058, 0), (.081, .002, .046), "paper")
    for x in (-.060, .060):
        m.box((x, .058, 0), (.034, .002, .041), "glass")
        m.lathe((x, .059, 0), [(.014, 0), (.014, .001)], "marble")
        m.lathe((x, .060, 0), [(.007, 0), (.007, .001)], "rubber", sides=6)
    return m


def cafe_breakfast():
    """An unwrapped breakfast sandwich in a nest of foil and the paper cup from the café."""
    m = Mesh("EarlyShift")
    for r, h, ink in [(.12, .016, "rail"), (.078, .024, "chrome")]:
        edge = [(r*math.cos(i*.31416), h*(1.1+math.sin(4.21*i)), .86*r*math.sin(i*.31416))
                for i in range(20)]
        for i in range(20):
            m.face([edge[i-1], edge[i], (0, .001, 0)], ink, both=True)
    for ink, section in (("wood", [(.045, .014), (.06, .028), (.061, .034)]),
                         ("paper", [(.066, .035), (.066, .043)]),
                         ("bark", [(.062, .043), (.062, .056)]),
                         ("gold_dark", [(.064, .056), (.062, .07), (.044, .082), (.017, .086)])):
        m.lathe((0, 0, 0), section, ink)
    for ink, section in (("paper", [(.026, 0), (.04, .118)]),
                         ("sign_green", [(.031, .03), (.038, .085)]),
                         ("amp", [(.043, .117), (.043, .122), (.037, .13)])):
        m.lathe((.14, 0, .02), section, ink, sides=16)
    return m


def mini_fridge():
    mesh = Mesh("MiniFridge")
    # The door faces +X. The bench clutter rests on the flat enamel top at 84 cm.
    mesh.box((0, 0.025, 0), (0.43, 0.05, 0.44), "rubber")
    mesh.box((-0.027, 0.44, 0), (0.446, 0.80, 0.50), "paper")
    mesh.box((0.199, 0.44, 0), (0.012, 0.775, 0.476), "rubber")
    # Stamped door with radiused shoulders and a rolled edge around its face.
    profile = [(-0.229, 0.052), (0.229, 0.052), (0.247, 0.070), (0.247, 0.815),
               (0.225, 0.837), (-0.225, 0.837), (-0.247, 0.815), (-0.247, 0.070)]
    rings = [[(x, 0.44 + (y - 0.44) * scale, z * scale) for z, y in reversed(profile)]
             for x, scale in ((0.203, 0.98), (0.214, 1), (0.24, 1), (0.25, 0.974))]
    mesh.loft(rings, "marble", cap_start=True, cap_end=True)
    mesh.tube([(0.246, 0.49, 0.183), (0.279, 0.505, 0.183),
               (0.279, 0.702, 0.183), (0.246, 0.717, 0.183)], 0.012, "chrome")
    mesh.box((0.251, 0.754, -0.164), (0.004, 0.018, 0.086), "rail")
    return mesh


def furnace():
    mesh = Mesh("Furnace")
    mesh.box((0, 0.045, 0), (0.59, 0.09, 0.78), "steel_dark")
    mesh.box((0, 0.712, 0), (0.62, 1.276, 0.8), "rail")
    for y, height in ((0.368, 0.55), (0.987, 0.65)):
        mesh.box((0, y, -0.401), (0.58, height, 0.014), "steel_dark")
        mesh.box((0, y, -0.407), (0.566, height - 0.014, 0.012), "rail")
        for x in (-0.255, 0.255):
            mesh.lathe((x, y + height / 2 - 0.035, -0.414),
                       [(0.009, -0.003), (0.009, 0)], "steel", axis="z", sides=6)
    for row in range(6):
        y = 0.877 + row * 0.061
        mesh.box((0, y, -0.415), (0.435, 0.033, 0.005), "steel_dark")
        mesh.box((0, y + 0.013, -0.426), (0.449, 0.015, 0.031), "rail", euler=(-18, 0, 0))
    mesh.box((0, 0.22, -0.415), (0.118, 0.084, 0.008), "amp")
    mesh.box((0.15, 0.52, -0.415), (0.13, 0.077, 0.004), "paper")
    mesh.box((0.15, 0.543, -0.419), (0.12, 0.016, 0.005), "cone")
    return mesh


def water_heater():
    mesh = Mesh("WaterHeater")
    mesh.lathe((0, 0, 0), [(0.23, 0), (0.262, 0.018), (0.262, 0.13)], "steel_dark", sides=40)
    mesh.lathe((0, 0, 0), [(0.259, 0.12), (0.276, 0.145), (0.276, 1.425),
                           (0.267, 1.46), (0.224, 1.488), (0.14, 1.497)], "paper", sides=40)
    for y in (0.15, 1.414):
        mesh.lathe((0, y, 0), [(0.276, 0), (0.281, 0.003), (0.281, 0.012), (0.276, 0.015)], "rail", sides=40)
    for x, ink in ((-0.08, "cab_red"), (0.08, "iris")):
        mesh.lathe((x, 1.497, 0), [(0.031, 0), (0.031, 0.012)], ink)
        mesh.lathe((x, 1.505, 0), [(0.019, 0), (0.019, 0.021)], "brass", sides=6)
    mesh.box((0, 0.307, -0.276), (0.123, 0.135, 0.067), "steel")
    mesh.lathe((0, 0.326, -0.31), [(0.028, -0.018), (0.031, 0)], "cab_red", axis="z")
    mesh.tube([(0.25, 1.31, -0.06), (0.303, 1.31, -0.06), (0.322, 1.289, -0.06),
               (0.322, 0.095, -0.06)], 0.012, "gold_dark")
    mesh.box((0, 0.89, -0.274), (0.116, 0.168, 0.008), "bone")
    mesh.box((0, 0.946, -0.28), (0.103, 0.027, 0.005), "brass")
    return mesh


def floor_heater():
    mesh = Mesh("FloorHeater")
    for x in (-0.092, 0.092):
        mesh.box((x, 0.014, 0), (0.048, 0.028, 0.173), "rubber")
    mesh.box((0, 0.178, 0), (0.263, 0.303, 0.137), "bone", taper=0.96)
    mesh.tube([(-0.078, 0.322, 0), (-0.068, 0.359, 0), (0.068, 0.359, 0),
               (0.078, 0.322, 0)], 0.009, "steel_dark")
    # Wire guard stands proud of the animated element mounted on the face.
    for bar in range(-4, 5):
        mesh.tube([(bar * 0.023, 0.054, -0.066), (bar * 0.023, 0.065, -0.089),
                   (bar * 0.023, 0.278, -0.089), (bar * 0.023, 0.288, -0.066)], 0.0026, "chrome", sides=6)
    for row in range(7):
        mesh.box((0, 0.077 + row * 0.031, -0.086), (0.204, 0.010, 0.006), "steel_dark")
    mesh.lathe((0.087, 0.329, -0.025), [(0.019, 0), (0.019, 0.014)], "amp")
    return mesh
