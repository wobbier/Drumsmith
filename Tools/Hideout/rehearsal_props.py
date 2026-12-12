"""Fixed hardware for the rehearsal room's story rewards, in local metres."""
import math

from story_afterlife_mesh import Mesh


def tape_reel():
    mesh = Mesh("PledgeTapeReel")
    # The flanges have three open windows around a spindle and a short winding of tape.
    for z in (-0.006, 0.006):
        rim = [(0.048 * math.cos(t * math.tau / 48), 0.048 * math.sin(t * math.tau / 48), z)
               for t in range(49)]
        mesh.tube(rim, 0.0025, "rail", sides=8, caps=False)
        for i in range(3):
            a = i * math.tau / 3
            mesh.tube([(r * math.cos(a + offset), r * math.sin(a + offset), z)
                       for r, offset in ((0.01, 0), (0.028, 0.14), (0.048, 0.24))],
                      [0.006, 0.004, 0.003], "chrome", sides=6)
    mesh.lathe((0, 0, 0), [(0.023, -0.004), (0.023, 0.004)], "deck_dark", sides=32, axis="z")
    mesh.lathe((0, 0, 0), [(0.012, -0.008), (0.012, 0.008)], "rail", sides=16, axis="z")
    mesh.lathe((0, 0, 0), [(0.004, -0.0085), (0.004, -0.008)], "black", axis="z")
    return mesh


def signed_head_hoop():
    mesh = Mesh("SignedHeadHoop")
    # Rolled black counterhoop with chrome claws around the signed membrane.
    for radius, z, thickness, ink in ((0.29, -0.014, 0.010, "amp"), (0.283, -0.023, 0.004, "rail")):
        ring = [(radius * math.cos(i * math.tau / 64), radius * math.sin(i * math.tau / 64), z)
                for i in range(65)]
        mesh.tube(ring, thickness, ink, sides=8, caps=False)
    for i in range(10):
        claw = Mesh("claw")
        claw.tube([(0, 0.276, -0.024), (0, 0.282, -0.030), (0, 0.298, -0.026),
                   (0, 0.303, -0.011)], 0.005, "chrome", sides=6)
        mesh.merge(claw, euler=(0, 0, 36 * i))
    return mesh


def count_in_lamp():
    mesh = Mesh("CountInLamp")
    for i in range(3):
        leg = Mesh("leg")
        leg.tube([(0, 0.32, 0), (0.20, 0.03, 0), (0.22, 0.009, 0)],
                 [0.013, 0.009, 0.008], "steel_dark")
        leg.tube([(0.049, 0.25, 0), (0, 0.18, 0)], 0.005, "rail")
        leg.blob((0.22, 0.009, 0), 1, "rubber", scale=(0.02, 0.009, 0.013))
        mesh.merge(leg, euler=(0, 120 * i + 30, 0))
    mesh.lathe((0, 0, 0), [(0.015, 0.16), (0.015, 0.85), (0.021, 0.853),
                           (0.021, 0.885), (0.010, 0.887), (0.010, 1.42)], "rail")
    mesh.box((0, 1.50, 0), (0.158, 0.166, 0.117), "steel_dark", taper=0.96)
    mesh.box((0, 1.409, -0.052), (0.128, 0.025, 0.016), "amp")
    # Raised bezel surrounds the independently pulsing lens.
    rim = [(0.071 * math.cos(i * math.tau / 40), 1.50 + 0.071 * math.sin(i * math.tau / 40), -0.061)
           for i in range(41)]
    mesh.tube(rim, 0.005, "rail", caps=False)
    mesh.box((0, 1.582, -0.066), (0.162, 0.007, 0.085), "amp", euler=(-12, 0, 0))
    mesh.tube([(0.10, 0.004, 0.08), (0.19, 0.004, 0.13), (0.25, 0.004, 0.3)], 0.004, "rubber")
    mesh.tube([(0, 1.46, 0.055), (0.012, 1.34, 0.065), (0.016, 0.32, 0.028),
               (0.10, 0.004, 0.08)], 0.004, "rubber")
    mesh.tube([(0.060, 1.442, -0.057), (0.060, 1.452, -0.073)], 0.004, "chrome")
    return mesh


def tour_road_case():
    mesh = Mesh("TourRoadCase")
    mesh.box((0, 0.31, 0), (0.90, 0.62, 0.56), "amp")
    for y in (0.014, 0.434, 0.606):
        for z in (-0.28, 0.28):
            mesh.box((0, y, z), (0.906, 0.026, 0.012), "rail")
        for x in (-0.45, 0.45):
            mesh.box((x, y, 0), (0.012, 0.026, 0.565), "rail")
    for x in (-0.45, 0.45):
        for z in (-0.28, 0.28):
            mesh.box((x, 0.31, z), (0.018, 0.59, 0.018), "rail")
            for y in (0.026, 0.594):
                mesh.blob((x, y, z), 1, "chrome", scale=(0.03, 0.026, 0.03))
        side = 1 if x > 0 else -1
        mesh.box((x, 0.32, 0), (0.012, 0.102, 0.205), "steel_dark")
        mesh.tube([(x + side * dx, y, z) for dx, y, z in
                   ((0.008, 0.35, -0.072), (0.027, 0.301, -0.072),
                    (0.027, 0.301, 0.072), (0.008, 0.35, 0.072))], 0.009, "rail")
    for x in (-0.225, 0.225):
        mesh.box((x, 0.432, -0.286), (0.080, 0.098, 0.012), "steel_dark")
        mesh.box((x, 0.433, -0.294), (0.034, 0.066, 0.008), "rail")
        mesh.box((x, 0.426, -0.300), (0.044, 0.012, 0.008), "chrome", euler=(0, 0, 15))
    return mesh
