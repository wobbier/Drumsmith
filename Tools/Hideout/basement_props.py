"""Basement appliances in scene metres, with their pivots on the floor."""
from story_afterlife_mesh import Mesh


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
