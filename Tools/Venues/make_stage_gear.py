"""Build the small stage and busking props in Assets/Models/Venue, in scene metres."""
import math
from pathlib import Path

from story_afterlife_mesh import Mesh, palette_png, write_mtl

FOLDER = Path(__file__).resolve().parents[2] / "Assets/Models/Venue"


def clamp_lamp():
    # The origin is at the mouth of the reflector. Light leaves it in local +Z.
    mesh = Mesh("ClampLamp")
    mesh.lathe((0, 0, 0), [(0.032, -0.18), (0.045, -0.15), (0.045, -0.11),
                           (0.099, -0.015), (0.10, -0.004)], "steel_dark", axis="z")
    mesh.lathe((0, 0, 0), [(0.093, -0.004), (0.093, -0.002)], "rail", axis="z")
    mesh.lathe((0, 0, 0), [(0.027, -0.002), (0.035, 0.004), (0.025, 0.016)], "lamp", axis="z")
    mesh.tube([(-0.05, 0, -0.13), (-0.06, 0.064, -0.13), (-0.038, 0.085, -0.13),
               (0.038, 0.085, -0.13), (0.06, 0.064, -0.13), (0.05, 0, -0.13)], 0.009, "rail", sides=6)
    mesh.box((0, 0.12, -0.13), (0.023, 0.07, 0.022), "steel_dark")
    mesh.tube([(-0.025, 0.149, -0.13), (0.021, 0.149, -0.13), (0.021, 0.18, -0.13),
               (-0.025, 0.18, -0.13)], 0.008, "steel", sides=6)
    return mesh


def busking_speaker():
    mesh = Mesh("BuskingSpeaker")
    mesh.lathe((0, 0.036, 0), [(0.028, -0.077), (0.035, -0.069), (0.035, 0.069),
                                (0.028, 0.077)], "grille", sides=16, axis="x")
    for x in (-0.068, 0.068):
        mesh.lathe((x, 0.036, 0), [(0.032, -0.008), (0.037, -0.005), (0.037, 0.005),
                                   (0.032, 0.008)], "rubber", sides=16, axis="x")
    for i in range(13):
        x = (i - 6) * 0.009
        mesh.lathe((x, 0.036, 0), [(0.035, -0.0015), (0.036, 0), (0.035, 0.0015)],
                   "steel_dark", sides=16, axis="x")
    mesh.box((0, 0.005, 0), (0.116, 0.01, 0.045), "rubber")
    for x in (-0.018, 0, 0.018):
        mesh.box((x, 0.071, 0), (0.009, 0.004, 0.01), "rail")
    return mesh


def stick_bag():
    mesh = Mesh("CanvasStickBag")
    # An oval zippered bag resting on its broad side, with a stitched outside pocket.
    rings = []
    for z, fullness in ((-0.29, 0.62), (-0.263, 1), (0.245, 1), (0.29, 0.73)):
        rings.append([(0.093 * fullness * math.cos(i * math.tau / 12),
                       0.052 + 0.052 * fullness * math.sin(i * math.tau / 12), z) for i in range(12)])
    mesh.loft(rings, "deck", cap_start=True, cap_end=True)
    mesh.tube([(0, 0.085, -0.29), (0, 0.106, -0.263), (0, 0.106, 0.245), (0, 0.09, 0.29)],
              0.0035, "brass", sides=6)
    mesh.box((0.013, 0.106, -0.24), (0.028, 0.004, 0.01), "rail", euler=(0, 20, 0))
    mesh.box((-0.072, 0.078, -0.12), (0.042, 0.013, 0.15), "deck_dark", euler=(0, 0, 32))
    mesh.tube([(0.084, 0.058, -0.095), (0.134, 0.053, -0.07), (0.138, 0.053, 0.07),
               (0.084, 0.058, 0.095)], 0.008, "soot", sides=6)
    return mesh


def amp_shell(mesh, width, bottom, top, back, front, bevel, ink):
    # Octagonal face and bevelled front/back lips. The floor and stacking heights stay exact.
    rings = []
    lip = min(bevel / 3, (front - back) / 3)
    for z, inset in ((back, lip), (back + lip, 0), (front - lip, 0), (front, lip)):
        x, lo, hi = width / 2 - inset, bottom + inset, top - inset
        rings.append([(px, py, z) for px, py in (
            (-x + bevel, lo), (x - bevel, lo), (x, lo + bevel), (x, hi - bevel),
            (x - bevel, hi), (-x + bevel, hi), (-x, hi - bevel), (-x, lo + bevel))])
    mesh.loft(rings, ink, cap_start=True, cap_end=True)


def speaker_cone(mesh, x, y, z, radius):
    # A raised surround, recessed paper cone and convex dust cap, visible between the guard bars.
    profile = [(1.0, 0), (1.0, 0.012), (0.91, 0.02), (0.84, 0.028), (0.74, 0.02),
               (0.32, 0.006), (0.23, 0.025), (0.09, 0.032)]
    rings = [[(x + r * radius * math.cos(i * math.tau / 20), y + r * radius * math.sin(i * math.tau / 20),
               z + depth) for i in range(20)] for r, depth in profile]
    mesh.loft(rings[:3], "rubber")
    mesh.loft(rings[2:6], "grille")
    mesh.loft(rings[5:], "steel_dark", cap_end=True)


def amp_head(mesh, width, bottom, top, bass):
    amp_shell(mesh, width, bottom, top, -0.155, 0.157, 0.024, "steel_dark" if bass else "cab_dark")
    y = bottom + (top - bottom) * 0.45
    mesh.box((0, y, 0.161), (width - 0.065, 0.083, 0.009), "steel" if bass else "brass")
    for i in range(5 if bass else 6):
        x = -width / 2 + 0.154 + i * 0.057
        mesh.lathe((x, y, 0.166), [(0.017, 0), (0.017, 0.012), (0.014, 0.018)], "amp", axis="z")
        mesh.box((x + 0.003, y + 0.006, 0.185), (0.003, 0.011, 0.002), "bone", euler=(0, 0, -25))
    for dy in (-0.016, 0.016):
        mesh.lathe((-width / 2 + 0.076, y + dy, 0.167), [(0.011, 0), (0.011, 0.004)], "chrome", axis="z")
        mesh.lathe((-width / 2 + 0.076, y + dy, 0.172), [(0.006, 0), (0.006, 0.002)], "black", axis="z")
    mesh.box((width / 2 - 0.126, y, 0.169), (0.021, 0.034, 0.014), "amp")
    # Raised strap over the head and vent slots behind it, visible from the drummer's camera.
    mesh.tube([(-0.10, top, 0), (-0.077, top + 0.028, 0), (0.077, top + 0.028, 0),
               (0.10, top, 0)], 0.009, "rubber", sides=6)
    for i in range(7):
        mesh.box(((i - 3) * 0.040, top + 0.001, -0.077), (0.019, 0.002, 0.061), "black")


def band_amp(bass):
    mesh = Mesh("BandBassAmp" if bass else "BandGuitarAmp")
    width = 0.76 if bass else 0.89
    cab_top = 0.88 if bass else 0.81
    for x in (-width / 2 + 0.08, width / 2 - 0.08):
        for z in (-0.15, 0.15):
            mesh.box((x, 0.02, z), (0.082, 0.04, 0.066), "rubber", taper=1.12)
    amp_shell(mesh, width, 0.038, cab_top, -0.215, 0.156, 0.046, "navy" if bass else "cab_dark")
    amp_shell(mesh, width - 0.047, 0.061, cab_top - 0.023, 0.155, 0.167, 0.029, "rail" if bass else "bone")
    amp_shell(mesh, width - 0.063, 0.069, cab_top - 0.031, 0.167, 0.18, 0.023, "amp")
    if bass:
        speaker_cone(mesh, 0, 0.428, 0.181, 0.264)
        mesh.box((0, 0.751, 0.182), (0.23, 0.081, 0.009), "steel_dark")
        mesh.box((0, 0.751, 0.188), (0.172, 0.04, 0.006), "black")
        for x in (-0.218, 0.218):
            mesh.lathe((x, 0.139, 0.181), [(0.046, 0), (0.046, 0.006)], "steel", axis="z")
            mesh.lathe((x, 0.139, 0.188), [(0.038, 0), (0.038, 0.003)], "black", axis="z")
        for y in (0.31, 0.43, 0.55):
            mesh.tube([(-0.266, y, 0.183), (-0.236, y, 0.221), (0.236, y, 0.221),
                       (0.266, y, 0.183)], 0.006, "steel_dark", sides=6)
    else:
        for x in (-0.197, 0.197):
            for y in (0.254, 0.598):
                speaker_cone(mesh, x, y, 0.181, 0.164)
        # A cream maker's badge bridges the four cones.
        mesh.box((0, 0.426, 0.19), (0.103, 0.025, 0.012), "bone", euler=(0, 0, 7))
    for side in (-1, 1):
        x = side * width / 2
        mesh.box((x, 0.50, -0.015), (0.008, 0.124, 0.174), "black")
        mesh.tube([(x, 0.51, -0.08), (x + side * 0.008, 0.488, -0.068),
                   (x + side * 0.008, 0.488, 0.039), (x, 0.51, 0.05)], 0.009, "post", sides=6)
    mesh.box((0, cab_top * 0.7, -0.217), (0.139, 0.089, 0.006), "steel_dark")
    for x in (-0.032, 0.032):
        mesh.lathe((x, cab_top * 0.7, -0.222), [(0.012, -0.003), (0.012, 0.002)], "rail", axis="z")
    head_width = 0.60 if bass else 0.72
    for x in (-head_width * 0.38, head_width * 0.38):
        mesh.box((x, cab_top + 0.012, 0), (0.048, 0.024, 0.19), "rubber")
    amp_head(mesh, head_width, cab_top + 0.024, 1.062, bass)
    return mesh


if __name__ == "__main__":
    palette_png(FOLDER / "StageGearPalette.png")
    write_mtl(FOLDER, "StageGear", "StageGearPalette.png")
    for mesh in (clamp_lamp(), busking_speaker(), stick_bag(), band_amp(False), band_amp(True)):
        mesh.write(FOLDER, "StageGear")
