"""Generate stage cabinets and room furnishings at their authored placement pivots."""
import math

from make_stage_gear import FOLDER, amp_head, amp_shell, speaker_cone
from story_afterlife_mesh import Mesh


def back_plate(mesh, y, z):
    mesh.box((0, y, z), (0.16, 0.08, 0.008), "steel_dark")
    for x in (-0.045, 0.045):
        mesh.lathe((x, y, z), [(0.016, -0.008), (0.016, -0.005)], "chrome", axis="z")
        mesh.lathe((x, y, z), [(0.010, -0.011), (0.010, -0.008)], "black", axis="z")


def guitar_cabinet():
    mesh = Mesh("TourGuitarCab")
    amp_shell(mesh, 0.75, 0.026, 0.75, -0.19, 0.174, 0.032, "amp")
    amp_shell(mesh, 0.715, 0.045, 0.731, 0.172, 0.181, 0.025, "bone")
    amp_shell(mesh, 0.70, 0.052, 0.724, 0.18, 0.188, 0.02, "grille")
    for x in (-0.17, 0.17):
        for y in (0.22, 0.55):
            speaker_cone(mesh, x, y, 0.189, 0.15)
    for x in (-0.31, 0.31):
        for z in (-0.14, 0.14):
            mesh.box((x, 0.013, z), (0.065, 0.026, 0.057), "rubber")
        mesh.box((x * 1.21, 0.43, 0), (0.008, 0.14, 0.18), "steel_dark")
        mesh.box((x * 1.226, 0.43, 0), (0.01, 0.024, 0.14), "rail")
    mesh.box((0, 0.38, 0.197), (0.09, 0.024, 0.012), "brass")
    back_plate(mesh, 0.43, -0.193)
    return mesh


def tour_head():
    mesh = Mesh("TourAmpHead")
    for x in (-0.24, 0.24):
        mesh.box((x, 0.009, 0), (0.06, 0.018, 0.24), "rubber")
    amp_head(mesh, 0.64, 0.018, 0.213, False)
    back_plate(mesh, 0.095, -0.16)
    return mesh


def pa_cabinet(tall):
    mesh = Mesh("TwoWayPA" if tall else "TourBassBin")
    height, width = (1.2, 0.48) if tall else (1.0, 0.66)
    amp_shell(mesh, width, 0, height, -0.255, 0.216, 0.043, "steel_dark")
    amp_shell(mesh, width - 0.04, 0.025, height - 0.025, 0.213, 0.223, 0.025, "amp")
    if tall:
        # Compression horn with a recessed throat above the pair of mid-bass drivers.
        rings = [[(x * w, y * h + 1.02, z) for x, y in ((-1,-1),(1,-1),(1,1),(-1,1))]
                 for w, h, z in ((0.065, 0.028, 0.226), (0.185, 0.105, 0.245))]
        mesh.loft(rings, "grille", inward=True)
        for y in (0.27, 0.68):
            speaker_cone(mesh, 0, y, 0.224, 0.177)
    else:
        speaker_cone(mesh, 0, 0.54, 0.224, 0.277)
        for x in (-0.13, 0.13):
            mesh.box((x, 0.13, 0.228), (0.19, 0.078, 0.008), "grille")
            mesh.box((x, 0.13, 0.235), (0.167, 0.058, 0.008), "black")
    for side in (-1, 1):
        mesh.box((side * width / 2, height * 0.54, -0.015), (0.009, 0.15, 0.18), "black")
        mesh.box((side * (width / 2 + 0.004), height * 0.54, -0.015), (0.012, 0.023, 0.14), "post")
    back_plate(mesh, height * 0.45, -0.259)
    return mesh


def floor_monitor():
    mesh = Mesh("FloorMonitor")
    # The front baffle slopes up from the musician's side, in local -Z.
    profile = [(-0.23, 0.02), (0.22, 0.02), (0.22, 0.37), (0.155, 0.42), (-0.23, 0.12)]
    rings = [[(x, y, z) for z, y in profile] for x in (-0.285, 0.285)]
    mesh.loft(rings, "amp", cap_start=True, cap_end=True, inward=True)
    face = Mesh("Baffle")
    face.box((0, 0, 0), (0.53, 0.445, 0.01), "grille")
    speaker_cone(face, -0.071, 0, 0.006, 0.153)
    face.box((0.157, 0, 0.009), (0.126, 0.145, 0.01), "black")
    face.box((0.157, 0, 0.016), (0.07, 0.045, 0.006), "steel_dark")
    mesh.merge(face, pos=(0, 0.274, -0.043), euler=(-52.1, 180, 0))
    for x in (-0.23, 0.23):
        mesh.box((x, 0.01, 0), (0.066, 0.02, 0.35), "rubber")
    return mesh


def studio_monitor():
    mesh = Mesh("StudioMonitor")
    amp_shell(mesh, 0.235, 0, 0.366, -0.125, 0.099, 0.013, "amp")
    speaker_cone(mesh, 0, 0.13, 0.10, 0.091)
    mesh.lathe((0, 0.279, 0.10), [(0.052, 0), (0.044, 0.007), (0.022, 0.009),
                                   (0.014, 0.014)], "grille", axis="z")
    mesh.box((0.083, 0.034, 0.102), (0.009, 0.004, 0.004), "iris")
    back_plate(mesh, 0.15, -0.13)
    return mesh


def platform_bench():
    mesh = Mesh("PlatformBench")
    for i in range(5):
        mesh.box((0, 0.455, -0.18 + i * 0.09), (2.2, 0.05, 0.081), "wood")
    for i in range(3):
        mesh.box((0, 0.665 + i * 0.125, 0.22 + i * 0.025), (2.2, 0.112, 0.04), "wood",
                 euler=(11, 0, 0))
    for x in (-0.84, 0.84):
        mesh.box((x, 0.022, 0), (0.14, 0.044, 0.46), "steel_dark")
        mesh.tube([(x, 0.04, -0.12), (x, 0.41, -0.19), (x, 0.416, 0.16),
                   (x, 0.48, 0.20), (x, 0.94, 0.29)], 0.028, "iron", sides=8)
        mesh.tube([(x, 0.04, 0.14), (x, 0.411, 0.13)], 0.028, "iron", sides=8)
    return mesh


def coffee_grinder():
    mesh = Mesh("BurrGrinder")
    mesh.box((0, 0.025, 0), (0.22, 0.05, 0.29), "rubber")
    amp_shell(mesh, 0.19, 0.044, 0.40, -0.045, 0.125, 0.016, "steel_dark")
    mesh.lathe((0, 0, 0.035), [(0.075, 0.395), (0.085, 0.435)], "chrome")
    mesh.lathe((0, 0, 0.035), [(0.047, 0.436), (0.108, 0.53), (0.108, 0.65)], "deck_dark", sides=16)
    mesh.lathe((0, 0, 0.035), [(0.112, 0.65), (0.112, 0.665), (0.093, 0.678)], "amp", sides=16)
    mesh.box((0, 0.31, -0.062), (0.091, 0.085, 0.09), "steel", euler=(16, 0, 0))
    for x in (-0.037, 0.037):
        mesh.tube([(x, 0.21, -0.043), (x, 0.20, -0.111), (x, 0.213, -0.122)], 0.006, "chrome", sides=6)
    for i in range(5):
        mesh.box(((i-2)*0.025, 0.052, -0.08), (0.009, 0.004, 0.094), "rail")
    return mesh


def pool_lamp():
    mesh = Mesh("PoolTableLamp")
    # Three enamel reflectors on a brass rail below the original suspension chains.
    for x in (-0.58, 0, 0.58):
        # Flared shades with an ivory diffuser visible from below.
        mesh.lathe((x, 0, 0), [(0.215, -0.055), (0.17, 0.011), (0.077, 0.08),
                               (0.051, 0.10)], "sign_green", sides=20)
        # The lathe has a closed lower end. A white recessed lens covers that end.
        mesh.lathe((x, 0, 0), [(0.203, -0.06), (0.207, -0.056)], "paper", sides=20)
        mesh.lathe((x, 0, 0), [(0.219, -0.056), (0.218, -0.048)], "brass", sides=20)
        mesh.lathe((x, 0, 0), [(0.061, 0.077), (0.047, 0.109)], "brass")
    return mesh


def cash_register():
    mesh = Mesh("CounterTill")
    amp_shell(mesh, 0.42, 0, 0.095, -0.16, 0.165, 0.012, "steel_dark")
    mesh.box((0, 0.05, 0.17), (0.37, 0.064, 0.012), "grille")
    mesh.box((0, 0.058, 0.18), (0.17, 0.017, 0.019), "chrome")
    # Key rows rise from the operator's edge toward the display.
    mesh.box((0.012, 0.133, 0), (0.36, 0.073, 0.23), "bone")
    for row in range(4):
        for col in range(5):
            mesh.box((-.11 + col * .045, .174, .082 - row * .041), (.038, .01, .032),
                     "cab_red" if col == 4 else "steel_dark")
    mesh.box((0, .215, -.094), (.32, .103, .052), "bone", euler=(-12, 0, 0))
    mesh.box((0, .221, -.064), (.254, .049, .008), "glass", euler=(-12, 0, 0))
    for x in (-.069, -.03, .009, .048):
        mesh.box((x, .22, -.058), (.022, .023, .005), "sign_green", euler=(-12, 0, 0))
    return mesh


def food_warmer():
    mesh = Mesh("CounterWarmer")
    # An open-front heated display with two removable trays and paper food boats.
    amp_shell(mesh, 1.26, 0, 0.17, -0.28, 0.28, 0.026, "steel")
    for x in (-0.59, 0.59):
        for z in (-0.245, 0.245):
            mesh.box((x, 0.46, z), (0.034, 0.58, 0.034), "chrome")
    mesh.box((0, 0.473, -0.249), (1.16, 0.59, 0.023), "steel_dark")
    for shelf in (0.187, 0.422):
        mesh.box((0, shelf, 0), (1.17, 0.021, 0.49), "rail")
        mesh.box((0, shelf + 0.013, 0.24), (1.17, 0.029, 0.014), "chrome")
        for i in range(4):
            x = (i - 1.5) * 0.25
            mesh.box((x, shelf + 0.033, 0.022), (0.20, 0.045, 0.24), "paper", taper=0.84)
            mesh.blob((x, shelf + 0.07, 0.022), 0.091, "wood", detail=1, scale=(1.0, 0.48, 1.12))
    amp_shell(mesh, 1.26, 0.746, 0.84, -0.282, 0.28, 0.023, "cab_red")
    mesh.box((0, 0.739, 0), (1.05, 0.012, 0.13), "lamp")
    for x in (0.4, 0.5):
        mesh.lathe((x, 0.087, 0.28), [(0.028, 0), (0.026, 0.014)], "amp", axis="z")
    return mesh


def scoreboard_case():
    mesh = Mesh("ScoreboardHousing")
    # Clipped vertical corners leave four flat mounting planes for the existing score faces.
    def octagon(y, half, clip):
        return [(x, y, z) for x, z in ((-half + clip, -half), (-half, -half + clip),
                (-half, half - clip), (-half + clip, half), (half - clip, half),
                (half, half - clip), (half, -half + clip), (half - clip, -half))]
    mesh.loft([octagon(-2.12, 3.03, 0.19), octagon(-1.94, 3.10, 0.19),
               octagon(1.94, 3.10, 0.19), octagon(2.12, 2.98, 0.19)], "steel_dark",
              cap_start=True, cap_end=True)
    for side in (-1, 1):
        for end in (-1, 1):
            mesh.box((side * 3.003, 0, end * 3.003), (0.185, 3.93, 0.225), "rail",
                     euler=(0, side * end * 45, 0))
        for y in (-2.014, 1.975):
            mesh.box((0, y, side * 3.10), (5.88, 0.115, 0.084), "amp")
            mesh.box((side * 3.10, y, 0), (0.084, 0.115, 5.88), "amp")
    # Ventilated underside visible from the ice, just below the red skirt.
    mesh.box((0, -2.71, 0), (4.75, 0.13, 4.75), "steel_dark", taper=1.05)
    for x in (-1.25, 1.25):
        for i in range(8):
            mesh.box((x, -2.786, (i - 3.5) * 0.395), (1.64, 0.038, 0.16), "grille")
    return mesh


def phone_receiver():
    mesh = Mesh("PhoneReceiver")
    # The two cups face the cheek (-X). The grip bows out away from the ear and jaw.
    mesh.tube([(0, 0, -.081), (.019, 0, -.059), (.024, 0, -.035),
               (.024, 0, .04), (.018, 0, .061), (0, 0, .081)],
              [.018, .015, .013, .013, .016, .018], "amp", sides=8, squash=1.24)
    for z in (-.084, .084):
        mesh.lathe((0, 0, z), [(.026, -.023), (.029, -.018), (.028, -.008),
                                (.023, .009), (.017, .013)], "steel_dark", axis="x")
        mesh.lathe((0, 0, z), [(.023, -.025), (.026, -.023)], "grille", axis="x")
    return mesh


def laundry_basket():
    mesh = Mesh("LaundryBasket")
    # Horizontal rails follow an oval tub which flares outward from its flat foot.
    rings = []
    for y in (.012, .079, .15, .217, .275):
        width = .169 + y * .148
        depth = .118 + y * .15
        rings.append([(width * math.cos(i * math.tau / 24), y, depth * math.sin(i * math.tau / 24))
                      for i in range(24)])
    bottom = Mesh("Foot")
    bottom.lathe((0, 0, 0), [(1, 0), (1, .022)], "iris", sides=24)
    mesh.merge(bottom, scale=(.17, 1, .12))
    for i, ring in enumerate(rings):
        mesh.tube(ring + ring[:1], .009 if i == 4 else .0065, "iris", sides=6, caps=False)
    for i in range(24):
        # Open grip slots under the rim at either end.
        end = 3 if i % 12 in (0, 1, 11) else 4
        mesh.tube([ring[i] for ring in rings[:end + 1]], .0065, "iris", sides=6)
    # Two folded towels, with a hem crossing the open front and a sock draped over the lip.
    for y, ink, angle in ((.174, "cloud", -7), (.228, "drum_skin", 6)):
        mesh.box((0, y, 0), (.267, .049, .205), ink, euler=(0, angle, 0), taper=.96)
        mesh.box((0, y + .026, .019), (.257, .01, .166), ink, euler=(0, angle, 0))
    mesh.tube([(.08, .256, .052), (.083, .265, .105), (.096, .285, .141),
               (.104, .26, .151), (.113, .215, .151), (.139, .208, .143)],
              [.024, .026, .023, .021, .019, .012], "cab_red", sides=8, squash=.53)
    return mesh


def mill_pendant():
    mesh = Mesh("MillPendant")
    # Bell-shaped high-bay reflector and a wire guard around the song-cued glass.
    profile = [(.46, .145), (.45, .175), (.38, .195), (.29, .255), (.17, .375), (.105, .413)]
    rings = [[(r * math.cos(i * math.tau / 24), h, -r * math.sin(i * math.tau / 24))
              for i in range(24)] for r, h in profile]
    mesh.loft(rings, "steel_dark", cap_end=True)
    inside = [[(x * .985, y - .004, z * .985) for x, y, z in ring] for ring in rings]
    mesh.loft(inside, "rail", inward=True)
    mesh.tube(rings[0] + rings[0][:1], .011, "post", sides=6, caps=False)
    mesh.lathe((0, 0, 0), [(.11, .405), (.115, .426), (.074, .442), (.06, .457)], "post")
    for i in range(8):
        a = i * math.tau / 8
        guard = [(r * math.cos(a), h, r * math.sin(a)) for r, h in
                 ((.248, .143), (.266, .038), (.254, -.082), (.172, -.145), (.056, -.161))]
        mesh.tube(guard, .009, "steel", sides=6)
    for radius, y in ((.263, .04), (.236, -.09), (.06, -.161)):
        ring = [(radius * math.cos(i * math.tau / 20), y, radius * math.sin(i * math.tau / 20))
                for i in range(21)]
        mesh.tube(ring, .009, "post", sides=6, caps=False)
    mesh.lathe((0, 0, 0), [(.085, -.115), (.206, -.05), (.23, .01), (.197, .073),
                            (.12, .108), (.102, .149)], "glass", sides=16)
    return mesh


def road_rack():
    mesh = Mesh("RoadRack")
    # A floor rack on four casters. The rails accept 19-inch faceplates.
    for x in (-.213, .213):
        for z in (-.225, .225):
            mesh.lathe((x, .052, z), [(.044, -.018), (.052, -.014), (.052, .014),
                                      (.044, .018)], "rubber", axis="x")
            mesh.box((x, .104, z), (.043, .108, .041), "steel")
    amp_shell(mesh, .565, .133, 1.30, -.267, .270, .022, "amp")
    for x in (-.272, .272):
        mesh.box((x, .716, .279), (.022, 1.16, .023), "rail")
    for y in (.147, 1.283):
        mesh.box((0, y, .279), (.56, .024, .024), "rail")
    for i in range(6):
        y = .252 + i * .142
        mesh.box((0, y, .278), (.489, .137, .015), "steel_dark" if i % 2 else "grille")
        for x in (-.226, .226):
            mesh.tube([(x, y - .041, .286), (x, y - .034, .312), (x, y + .034, .312),
                       (x, y + .041, .286)], .006, "rail", sides=6)
        if i < 3:
            for j in range(7):
                mesh.box((-.14 + j * .028, y, .288), (.015, .073, .008), "black")
            for x in (.108, .162):
                mesh.lathe((x, y, .286), [(.017, 0), (.016, .014)], "amp", axis="z")
        else:
            mesh.box((-.06, y + .005, .287), (.18, .038, .007), "glass")
            for j in range(5):
                mesh.box((-.127 + j * .032, y + .006, .292), (.016, .012, .005), "iris")
            mesh.lathe((.116, y, .286), [(.023, 0), (.021, .015)], "steel", axis="z")
    for i in range(8):
        x = -.175 + i * .05
        mesh.lathe((x, 1.176, .272), [(.017, 0), (.017, .008)], "rail", axis="z")
        mesh.lathe((x, 1.176, .281), [(.010, 0), (.010, .002)], "black", axis="z")
    mesh.tube([(-.125, 1.176, .285), (-.125, 1.15, .321), (-.07, 1.076, .328),
               (.043, 1.093, .327), (.075, 1.147, .316), (.075, 1.176, .285)], .005, "cab_red")
    back_plate(mesh, .32, -.272)
    return mesh


def rooftop_condenser():
    mesh = Mesh("RooftopCondenser")
    for x in (-.39, .39):
        mesh.box((x, .06, 0), (.10, .12, .91), "post")
    amp_shell(mesh, 1.14, .117, .89, -.428, .428, .028, "rail")
    # The coil grille wraps the front panel. The service section stays accessible on the right.
    mesh.box((-.13, .52, .433), (.76, .63, .012), "grille")
    for i in range(13):
        mesh.box((-.13, .233 + i * .046, .442), (.74, .017, .014), "post")
    mesh.box((.408, .52, .434), (.25, .64, .014), "steel")
    mesh.box((.46, .53, .447), (.022, .09, .016), "iron")
    mesh.lathe((0, .9, 0), [(.365, 0), (.358, .028), (.345, .035)], "black", sides=28)
    for i in range(5):
        angle = math.tau * i / 5
        blade = Mesh("Blade")
        blade.box((.145, 0, 0), (.24, .015, .115), "steel", euler=(13, -24, 0))
        mesh.merge(blade, pos=(0, .947, 0), euler=(0, math.degrees(angle), 0))
    mesh.lathe((0, .948, 0), [(.067, 0), (.06, .027)], "post")
    for radius in (.116, .193, .269, .343):
        path = [(radius * math.cos(i * math.tau / 24), .987, radius * math.sin(i * math.tau / 24))
                for i in range(25)]
        mesh.tube(path, .005, "rail", sides=5, caps=False)
    for i in range(4):
        angle = math.pi * i / 4
        x, z = .352 * math.cos(angle), .352 * math.sin(angle)
        mesh.tube([(-x, .98, -z), (x, .98, z)], .005, "steel", sides=5)
    return mesh


def uplink_dish():
    mesh = Mesh("UplinkDish")
    # Feed and reflector are one tilted assembly on a bolted roof mount.
    for x in (-.24, .24):
        mesh.box((x, .034, 0), (.115, .068, .46), "steel_dark")
        mesh.tube([(x, .065, -.18), (0, .43, 0), (x, .065, .18)], .024, "post")
    mesh.lathe((0, .15, 0), [(.052, 0), (.046, .47)], "steel")
    dish = Mesh("Reflector")
    rings = []
    for radius, z in ((.012, 0), (.15, .014), (.30, .056), (.45, .124), (.55, .183)):
        rings.append([(radius * math.cos(i * math.tau / 28), radius * math.sin(i * math.tau / 28), z)
                      for i in range(28)])
    dish.loft(rings, "paper", inward=True)
    dish.loft(rings, "rail", cap_start=True)
    dish.tube(rings[-1] + rings[-1][:1], .009, "white", sides=6, caps=False)
    for i in range(3):
        a = math.tau * i / 3
        dish.tube([(.466 * math.cos(a), .466 * math.sin(a), .139), (0, 0, .423)], .009, "post", sides=6)
    dish.lathe((0, 0, .40), [(.042, 0), (.048, .044), (.036, .078)], "steel_dark", axis="z")
    mesh.merge(dish, pos=(0, .85, 0), euler=(-28, 0, 0))
    mesh.tube([(0, .61, 0), (0, .815, -.046)], .041, "post")
    return mesh


if __name__ == "__main__":
    for mesh in (guitar_cabinet(), tour_head(), pa_cabinet(False), pa_cabinet(True),
                 floor_monitor(), studio_monitor(), platform_bench(), coffee_grinder(), pool_lamp(),
                 food_warmer(), cash_register(), scoreboard_case(), phone_receiver(), laundry_basket(),
                 mill_pendant(), road_rack(), rooftop_condenser(), uplink_dish()):
        mesh.write(FOLDER, "StageGear")
