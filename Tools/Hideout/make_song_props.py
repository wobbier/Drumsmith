"""Build the song library's hand-held props using the hideout palette."""
import json
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "Venues"))
from story_afterlife_mesh import Mesh

FOLDER = Path(__file__).resolve().parents[2] / "Assets/Hideout/Models"


def outline(width, height, radius, depth, cy=0):
    points = []
    for corner, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        for step in range(4):
            angle = math.radians(90 * corner + 30 * step)
            points.append((sx * (width / 2 - radius) + radius * math.cos(angle),
                           cy + sy * (height / 2 - radius) + radius * math.sin(angle), depth))
    return points


def player():
    mesh = Mesh("PocketPlayer")
    # Dimensions in mm. The dark gasket remains visible between the two moldings.
    shell = [(-6, 57, 99, 7), (-4, 61, 103, 8), (-1, 62, 104, 8),
             (0, 61, 103, 8), (1, 62, 104, 8), (4, 62, 104, 8), (6, 58, 100, 7)]
    rings = [outline(w, h, r, z) for z, w, h, r in shell]
    for i, ink in enumerate(("steel", "steel", "rubber", "rubber", "rail", "white")):
        mesh.loft(rings[i:i + 2], ink, cap_start=i == 0, cap_end=i == 5)
    mesh.loft([outline(52, 52, 5, 6, 23), outline(50, 50, 4, 7, 23)],
              "glass", cap_end=True)
    mesh.lathe((0, -24, 6), [(20, 0), (20, 0.45), (19, 1.25)], "steel_dark", sides=32, axis="z")
    mesh.lathe((0, -24, 7.25), [(8, 0), (7, 0.8)], "rail", sides=24, axis="z")
    # Raised transport legends, seen with local +X on the viewer's left.
    for side in (-1, 1):
        for shift in (-1.4, 1.4):
            x = side * 14 + shift
            mesh.face([(x + side * dx, -24 + dy, 7.32) for dx, dy in ((1.6, 0), (-1, 1.8), (-1, -1.8))],
                      "white", outward=(0, 0, 1))
    mesh.box((0, -10, 7.32), (5, 0.85, 0.15), "white")
    for x in (-1.2, 1.2):
        mesh.box((x, -38, 7.32), (1.2, 3, 0.15), "white")
    mesh.box((30.9, 11, 1.6), (1.4, 13, 2.5), "steel_dark")
    mesh.box((-13, 51.8, 0), (10, 1.5, 3), "cone")
    return mesh


def circle(radius, depth, sides=64):
    return [(radius * math.cos(math.tau * i / sides), radius * math.sin(math.tau * i / sides), depth)
            for i in range(sides)]


def pressing():
    mesh = Mesh("VinylPressing")
    # Radius and depth in mm. Each track has a shallow sloped shoulder and a narrow land.
    profile = [(3.6, 0.84, "rail"), (62, 0.84, "white"), (65, 0.67, "rail")]
    for r in (71, 79, 85, 93, 102, 108, 116, 125, 132, 140):
        profile.extend(((r, 0.72, "white"), (r + 0.65, 0.50, "rail"), (r + 1.4, 0.72, "chrome")))
    profile.extend(((146, 0.72, "white"), (148.5, 1, "chrome"), (149.6, 0.78, "white"), (150, 0.32, "rail")))
    for side in (-1, 1):
        for (r, z, _), (rr, zz, ink) in zip(profile, profile[1:]):
            mesh.loft([circle(r, side * z), circle(rr, side * zz)], ink, inward=side > 0)
    for radius, depth in ((150, 0.32), (3.6, 0.84)):
        mesh.loft([circle(radius, -depth), circle(radius, depth)], "steel", inward=radius < 4)
    return mesh


def label():
    mesh = Mesh("VinylLabel")
    for side in (-1, 1):
        inner, outer = circle(3.6, side * 0.94), circle(63, side * 0.94)
        for i in range(len(inner)):
            j = (i + 1) % len(inner)
            points = [inner[i], outer[i], outer[j], inner[j]]
            mesh.face(points, uvs=[(0.5 + side * x / 126, 0.5 - y / 126) for x, y, _ in points],
                      outward=(0, 0, side))
    return mesh


def jacket():
    mesh = Mesh("RecordJacket")
    # Two boards with folded seams on the spine and bottom. Top and right open for the animated disc.
    for side in (-1, 1):
        mesh.loft([outline(300, 300, 1.7, side * 1.6), outline(300, 300, 1.7, side * 2.5)],
                  "paper", cap_start=True, cap_end=True, inward=side < 0)
    mesh.box((-149, 0, 0), (2, 296, 3.2), "paper")
    mesh.box((0, -149, 0), (296, 2, 3.2), "paper")
    return mesh


if __name__ == "__main__":
    for mesh, guid in ((player(), "fe835f917970af56"), (pressing(), "c9dfbc2dc5c19add"),
                       (label(), "70f94a92b9e3c825"), (jacket(), "fe82f4c37979b250")):
        path = FOLDER / mesh.write(FOLDER, "HideoutProps")
        path.with_suffix(".obj.meta").write_text(json.dumps(
            {"ConvertUnits": False, "FileType": "obj", "GUID": guid}, indent=4) + "\n")
