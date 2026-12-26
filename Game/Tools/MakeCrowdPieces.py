"""Lists the rigged characters under Assets/Models/People and cuts each into the rigid pieces the
crowd is built from (Docs/Venue-and-Band.md -> The crowd).

The crowd is too many figures to skin (skinned meshes draw one by one), so each is five rigid
pieces of a character instead, which instance: legs (with the hips), torso, head and two arms.
A piece is the faces whose vertices mostly follow that part of the skeleton. Each is written as
an OBJ around its own pivot (feet, hips, neck, shoulder; the arms turned from the T-pose to hang
straight down), at full detail and decimated (_Lo) for figures further back, plus Body_Lo (legs,
torso and head as one) for the back of the house. Every FBX in the folder with the Rigify
skeleton gets a folder of pieces under Crowd/, and a row in
Game/Source/Venue/People.generated.h: its model (for the band), its pieces and their pivots.

It also packs the character atlas variants (Assets/Models/Venue/PolygonTown_NN_L.png) into one
texture, PolygonTown_Crowd.png beside them, and lists its tiles in the header: the crowd draws
from that atlas, each figure picking its tile through per-instance data, so figures in different
clothes still share one instanced draw (ME-365). Tiles keep their size and order, so each tile's
mips are the variant's own. Run from the repository root with Blender after adding or changing a
character or an atlas variant:

    blender -b --python Game/Tools/MakeCrowdPieces.py
"""
import glob
import math
import os
import struct
import zlib

import bpy
import numpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

PEOPLE = "Assets/Models/People"
HEADER = "Game/Source/Venue/People.generated.h"
ATLAS = "../../../Venue/PolygonTown_01_A.png"   # from a character's folder of pieces
SKINS = "Assets/Models/Venue"
SKIN_ATLAS = "Assets/Models/Venue/PolygonTown_Crowd.png"
LO_RATIO = 0.3
PALM = 0.07                                    # the palm's centre past the wrist, metres
FRONT_COUNT = 12                               # the body's front, sampled upward
FRONT_BASE = -0.10                             # from this far under the hips (a skirt's flare)
FRONT_STEP = 0.05                              # metres between samples
FRONT_HALF_WIDTH = 0.14                        # each across this much of the body's middle
MOUTH_WIDTH = 0.05                             # the mouth piece, metres across
MOUTH_PROUD = 0.0035                            # its front, off the face's surface
MOUTH_DEPTH = 0.008                            # and how far its back sinks into the head
NEEDED = ("spine", "spine.004", "spine.006", "upper_arm.L", "upper_arm.R", "hand.L", "hand.R", "thigh.L", "toe.L")

ARM_BONES = ("upper_arm", "forearm", "hand", "palm", "f_", "thumb")
HEAD_BONES = ("spine.004", "spine.005", "spine.006")
TORSO_BONES = ("spine.001", "spine.002", "spine.003", "shoulder", "breast")


def piece_of(bone):
    if bone.startswith(ARM_BONES):
        return "ArmL" if bone.endswith(".L") else "ArmR"
    if bone.startswith(HEAD_BONES):
        return "Head"
    if bone.startswith(TORSO_BONES):
        return "Torso"
    return "Legs"


def to_figure(v):
    # Blender: +x the character's left, +z up, facing -y. Figure space (Puppet's): +x its right
    # hand, +y up, facing +z.
    return Vector((-v.x, v.z, -v.y))


def rotation_between(a, b):
    return a.normalized().rotation_difference(b.normalized())


def vec(v):
    return "glm::vec3( %.4ff, %.4ff, %.4ff )" % (v.x, v.y, v.z)


def cut(source):
    """Writes one character's pieces; returns its row of the header, or None if it isn't rigged."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=source)
    armature = next((o for o in bpy.data.objects if o.type == "ARMATURE"), None)
    body = next((o for o in bpy.data.objects if o.type == "MESH"), None)
    if not armature or not body or any(bone not in armature.data.bones for bone in NEEDED):
        return None
    # The same character exported twice (BodyType1.fbx and BodyType1_Rigged.fbx) counts once.
    if body.name in seen:
        return None
    seen.add(body.name)
    armature.data.pose_position = "REST"
    name = os.path.splitext(os.path.basename(source))[0].split("_", 1)[-1]
    out_dir = os.path.join(PEOPLE, "Crowd", name)
    os.makedirs(out_dir, exist_ok=True)

    def joint(bone):
        return to_figure(armature.matrix_world @ armature.data.bones[bone].head_local)

    hips = joint("spine")
    neck = joint("spine.004")
    head = joint("spine.006")
    shoulders = [joint("upper_arm.L"), joint("upper_arm.R")]
    wrists = [joint("hand.L"), joint("hand.R")]
    arm_length = (wrists[0] - shoulders[0]).length + PALM
    down = Vector((0.0, -1.0, 0.0))
    pivots = {
        "Legs": (Vector((0.0, 0.0, 0.0)), None),
        "Torso": (hips, None),
        "Head": (neck, None),
        "ArmL": (shoulders[0], rotation_between(wrists[0] - shoulders[0], down)),
        "ArmR": (shoulders[1], rotation_between(wrists[1] - shoulders[1], down)),
        "Body": (Vector((0.0, 0.0, 0.0)), None),
    }

    def read(decimate):
        """The mesh's triangles as (piece, [(position, normal, uv) x 3]), in figure space."""
        for modifier in list(body.modifiers):
            if modifier.type == "DECIMATE":
                body.modifiers.remove(modifier)
        if decimate:
            modifier = body.modifiers.new("Lo", "DECIMATE")
            modifier.ratio = LO_RATIO
        evaluated = body.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        names = [group.name for group in body.vertex_groups]
        uvs = next(layer for layer in mesh.uv_layers if layer.active_render).data
        world = body.matrix_world
        turn = world.to_3x3()
        pieces = []
        for vertex in mesh.vertices:
            weights = sorted(((g.weight, names[g.group]) for g in vertex.groups), reverse=True)
            pieces.append(piece_of(weights[0][1]) if weights else "Torso")
        triangles = []
        for triangle in mesh.loop_triangles:
            votes = [pieces[v] for v in triangle.vertices]
            piece = max(set(votes), key=votes.count)
            normal = to_figure(turn @ triangle.normal).normalized()
            corners = []
            for vertex, loop in zip(triangle.vertices, triangle.loops):
                corners.append((to_figure(world @ mesh.vertices[vertex].co), normal, tuple(uvs[loop].uv)))
            triangles.append((piece, corners))
        evaluated.to_mesh_clear()
        return triangles

    def write(piece_name, triangles, pieces):
        pivot, turn = pivots[piece_name.split("_")[0]]
        count = 0
        with open(os.path.join(out_dir, piece_name + ".obj"), "w") as out:
            out.write("# Generated by Game/Tools/MakeCrowdPieces.py from %s: a piece of a crowd figure.\n" % source)
            out.write("mtllib Crowd.mtl\nusemtl Crowd\n")
            index = 1
            for piece, corners in triangles:
                if piece not in pieces:
                    continue
                for position, normal, uv in corners:
                    p = position - pivot
                    n = normal
                    if turn:
                        p = turn @ p
                        n = turn @ n
                    # The file is right-handed (the importer flips z to the engine's left-handed space).
                    out.write("v %.5f %.5f %.5f\nvn %.4f %.4f %.4f\nvt %.5f %.5f\n" % (p.x, p.y, -p.z, n.x, n.y, -n.z, uv[0], uv[1]))
                out.write("f %d/%d/%d %d/%d/%d %d/%d/%d\n" % tuple(i for corner in range(3) for i in (index + corner,) * 3))
                index += 3
                count += 1
        return count

    with open(os.path.join(out_dir, "Crowd.mtl"), "w") as out:
        out.write("newmtl Crowd\nKd 1 1 1\nKs 0 0 0\nmap_Kd %s\n" % ATLAS)
    counts = {}
    full = read(False)
    for suffix, triangles in (("", full), ("_Lo", read(True))):
        for piece in ("Legs", "Torso", "Head", "ArmL", "ArmR"):
            counts[piece + suffix] = write(piece + suffix, triangles, (piece,))
        if suffix:
            counts["Body_Lo"] = write("Body_Lo", triangles, ("Legs", "Torso", "Head"))
    # The mouth: the face's surface beside the centre line (clear of a nose or a beard's point),
    # level with the head bone.
    lips = [p.z for piece, corners in full for p, n, uv in corners if 0.02 < abs(p.x) < 0.045 and -0.035 < p.y - head.y < 0.02]
    mouth = Vector((0.0, -0.008, (max(lips) if lips else head.z + 0.13) - head.z))
    tilt = write_mouth(out_dir, source, full, head + mouth)
    # The front of the body from the top of the thighs up (skirt, belly, chest): what a
    # strapped-on guitar rests on.
    # Sampled across each forward-facing triangle: the corners alone miss a band on big facets.
    grid = [(a / 6.0, b / 6.0) for a in range(7) for b in range(7 - a)]
    surface = [corners[0][0] * (1.0 - a - b) + corners[1][0] * a + corners[2][0] * b
               for piece, corners in full if piece in ("Legs", "Torso") and corners[0][1].z > 0.1 for a, b in grid]
    surface = [p for p in surface if abs(p.x) < FRONT_HALF_WIDTH]
    front = []
    for i in range(FRONT_COUNT):
        level = hips.y + FRONT_BASE + FRONT_STEP * i
        band = [p.z for p in surface if abs(p.y - level) <= FRONT_STEP * 0.5]
        front.append((max(band) - hips.z) if band else (front[-1] if front else 0.12))
    print("PIECES", name, sum(v for k, v in counts.items() if "_" not in k), "triangles,", sum(v for k, v in counts.items() if k.endswith("_Lo") and k != "Body_Lo"), "decimated, mouth", round(mouth.z, 3))

    def both(piece):
        return '{ "%s/%s.obj", "%s/%s_Lo.obj" }' % (out_dir, piece, out_dir, piece)

    return '        { "%s", %s, %s, %s,\n            { %s, %s }, "%s/Body_Lo.obj",\n            %s, %s, { %s, %s }, %.4ff, %s, "%s/Mouth.obj", %.2ff,\n            { %s } },\n' % (
        source, both("Legs"), both("Torso"), both("Head"), both("ArmL"), both("ArmR"), out_dir,
        vec(hips), vec(neck), vec(shoulders[0]), vec(shoulders[1]), arm_length, vec(mouth), out_dir, tilt,
        ", ".join("%.4ff" % depth for depth in front))


def write_mouth(out_dir, source, triangles, centre):
    """Writes the mouth piece, Mouth.obj: a dark strip MOUTH_WIDTH across that sits on the face.

    The faces aren't flat (a Synty face is a ridge down the middle, falling back toward the
    cheeks), so a flat piece sinks into the face at the middle and stands off it at the corners.
    The strip's front follows the face across instead, MOUTH_PROUD off it, and its back sinks
    MOUTH_DEPTH into the head. It's a unit tall about its pivot (centre, the header's Mouth) and
    the Performer scales its height as it opens; how the face leans (chin forward or back) is the
    returned tilt, in degrees about x, which stands that height along the face rather than
    straight up. Positions are figure space at a scale of 1 from the pivot, like the pieces."""
    tree = BVHTree.FromPolygons([p for piece, corners in triangles for p, n, uv in corners],
                                [(3 * i, 3 * i + 1, 3 * i + 2) for i in range(len(triangles))])
    # Which way round the importer wants a face, from the body's own: the sign of its corners'
    # turn against its normal (figure space is mirrored from Blender's).
    a, b, c = (p for p, n, uv in triangles[0][1])
    winding = 1.0 if (b - a).cross(c - a).dot(triangles[0][1][0][1]) >= 0.0 else -1.0
    columns = 17
    xs = [MOUTH_WIDTH * (i / (columns - 1) - 0.5) for i in range(columns)]
    # The face along each column, through the height the mouth opens to (the Performer's widest
    # is 34 mm; a hit far forward of the rest is a nose or a beard, not the lips).
    rows = [0.004 * i for i in range(-5, 6)]
    samples = []
    for x in xs:
        column = []
        for dy in rows:
            hit = tree.ray_cast(Vector((x, centre.y + dy, centre.z + 0.2)), Vector((0.0, 0.0, -1.0)))
            if hit[0] is not None and abs(hit[0].z - centre.z) < 0.02:
                column.append((dy, hit[0].z - centre.z))
        samples.append(column)
    # One lean for the whole mouth (z = depth(x) + slope * dy, least squares), then each column's
    # depth at dy = 0: as far forward as clears the face all the way up it.
    pairs = [(dy - sum(d for d, zz in column) / len(column), z - sum(zz for d, zz in column) / len(column))
             for column in samples if len(column) > 1 for dy, z in column]
    spread = sum(dy * dy for dy, z in pairs)
    slope = sum(dy * z for dy, z in pairs) / spread if spread > 0.0 else 0.0
    depth = [max(z - slope * dy for dy, z in column) if column else 0.0 for column in samples]
    tilt = math.atan(slope)
    lean = 1.0 / math.sqrt(1.0 + slope * slope)
    front = [Vector((x, 0.0, (d + MOUTH_PROUD) * lean)) for x, d in zip(xs, depth)]
    back = [p - Vector((0.0, 0.0, MOUTH_DEPTH)) for p in front]
    # Round off the corners, retaining a small end cap even at the narrowest opening.
    halves = [Vector((0, 0.5 * math.sqrt(1 - 0.94 * (2 * x / MOUTH_WIDTH) ** 2), 0)) for x in xs]
    faces = []

    def quad(p0, p1, p2, p3, outward):
        faces.append((p0, p1, p2, outward.normalized()))
        faces.append((p0, p2, p3, outward.normalized()))

    for i in range(columns - 1):
        along = front[i + 1] - front[i]
        ahead = Vector((-along.z, 0.0, along.x))
        left, right = halves[i:i + 2]
        quad(front[i] - left, front[i + 1] - right, front[i + 1] + right, front[i] + left, ahead)
        quad(back[i] - left, back[i] + left, back[i + 1] + right, back[i + 1] - right, -ahead)
        quad(front[i] + left, front[i + 1] + right, back[i + 1] + right, back[i] + left, Vector((0.0, 1.0, 0.0)))
        quad(front[i] - left, back[i] - left, back[i + 1] - right, front[i + 1] - right, Vector((0.0, -1.0, 0.0)))
    for i, side in ((0, -1.0), (columns - 1, 1.0)):
        up = halves[i]
        quad(front[i] - up, front[i] + up, back[i] + up, back[i] - up, Vector((side, 0.0, 0.0)))
    with open(os.path.join(out_dir, "Mouth.mtl"), "w") as out:
        out.write("newmtl Mouth\nKd 0.09 0.02 0.02\nKs 0 0 0\n")
    with open(os.path.join(out_dir, "Mouth.obj"), "w") as out:
        out.write("# Generated by Game/Tools/MakeCrowdPieces.py from %s: the band's mouth, shaped to the face.\n" % source)
        out.write("mtllib Mouth.mtl\nusemtl Mouth\n")
        index = 1
        for p0, p1, p2, n in faces:
            corners = (p0, p1, p2) if (p1 - p0).cross(p2 - p0).dot(n) * winding >= 0.0 else (p0, p2, p1)
            for p in corners:
                out.write("v %.5f %.5f %.5f\nvn %.4f %.4f %.4f\nvt 0 0\n" % (p.x, p.y, -p.z, n.x, n.y, -n.z))
            out.write("f %d/%d/%d %d/%d/%d %d/%d/%d\n" % tuple(i for corner in range(3) for i in (index + corner,) * 3))
            index += 3
    print("MOUTH", out_dir, "ridge %.1f mm," % ((max(depth) - min(depth)) * 1000.0), "tilt %.1f degrees" % math.degrees(tilt))
    return math.degrees(tilt)


def skins():
    """The atlas variants, in VenueKit::Skin's order: palette 1-9, then letter A-F, whichever exist."""
    found = []
    for palette in range(1, 10):
        for letter in "ABCDEF":
            path = os.path.join(SKINS, "PolygonTown_0%d_%s.png" % (palette, letter))
            if os.path.exists(path):
                found.append(path)
    return found


def write_png(path, pixels):
    """An 8-bit RGB PNG of pixels (rows from the top), unfiltered: the bytes go in as they are."""
    height, width, _ = pixels.shape
    raw = numpy.zeros((height, width * 3 + 1), dtype=numpy.uint8)
    raw[:, 1:] = pixels.reshape(height, width * 3)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    with open(path, "wb") as out:
        out.write(b"\x89PNG\r\n\x1a\n")
        out.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)))
        out.write(chunk(b"sRGB", b"\x00"))
        out.write(chunk(b"IDAT", zlib.compress(raw.tobytes(), 6)))
        out.write(chunk(b"IEND", b""))


def pack_skins():
    """Packs the variants into one atlas, a grid as square as fits, tiles left to right and top to
    bottom; returns (paths, columns, rows, tile size) for the header, or None without variants."""
    paths = skins()
    if not paths:
        return None
    images = [bpy.data.images.load(os.path.abspath(path)) for path in paths]
    tile = images[0].size[0]
    if any(tuple(image.size) != (tile, tile) for image in images):
        raise SystemExit("MakeCrowdPieces: the atlas variants must be square and the same size")
    columns = math.ceil(math.sqrt(len(paths)))
    rows = math.ceil(len(paths) / columns)
    atlas = numpy.zeros((rows * tile, columns * tile, 3), dtype=numpy.uint8)
    pixels = numpy.empty(tile * tile * 4, dtype=numpy.float32)
    for index, image in enumerate(images):
        # An 8-bit image's pixels are its bytes / 255, rows from the bottom.
        image.pixels.foreach_get(pixels)
        rgb = numpy.rint(pixels.reshape(tile, tile, 4)[::-1, :, :3] * 255.0).astype(numpy.uint8)
        column, row = index % columns, index // columns
        atlas[row * tile:(row + 1) * tile, column * tile:(column + 1) * tile] = rgb
        bpy.data.images.remove(image)
    write_png(SKIN_ATLAS, atlas)
    print("SKINS", len(paths), "variants packed into", SKIN_ATLAS, "%dx%d" % (columns * tile, rows * tile))
    return paths, columns, rows, tile


seen = set()
atlas = pack_skins()
if not atlas:
    raise SystemExit("MakeCrowdPieces: no atlas variants in " + SKINS)
rows = sorted(row for row in (cut(source) for source in sorted(glob.glob(os.path.join(PEOPLE, "*.fbx")), reverse=True)) if row)
with open(HEADER, "w") as out:
    out.write("""#pragma once
#include <glm/vec3.hpp>

// Generated by Game/Tools/MakeCrowdPieces.py from the rigged characters in %s: do not edit.
namespace People
{
    // A character: its rigged model (the band's Performer), and the rigid pieces a crowd figure is
    // made of (Puppet; each [0] at full detail, [1] decimated) with where they join, in figure
    // space at a scale of 1.
    constexpr int kFrontCount = %d;
    constexpr float kFrontBase = %.3ff;
    constexpr float kFrontStep = %.3ff;
    struct Person
    {
        const char* Model;
        const char* Legs[2];        // pivot: the feet
        const char* Torso[2];       // pivot: the hips
        const char* Head[2];        // pivot: the neck
        const char* Arms[2][2];     // by side (0 left), hanging straight down from the shoulder
        const char* Body;           // legs, torso and head as one, decimated: the back of the house
        glm::vec3 Hips;
        glm::vec3 Neck;
        glm::vec3 Shoulders[2];
        float ArmLength;            // shoulder to the palm's centre
        glm::vec3 Mouth;            // from the head bone
        const char* MouthModel;     // the mouth piece, shaped to the face around Mouth (its pivot)
        float MouthTilt;            // degrees about x that stand the piece's height along the face
        float Front[kFrontCount];   // the body's front ahead of Hips, every kFrontStep up from kFrontBase above them
    };

    inline const Person kPeople[] = {
%s    };
    constexpr int kCount = %d;

    // The atlas variants (VenueKit::Skin) packed into one texture for the crowd (VenueKit::Part):
    // kSkins[i] is the tile at column i %% kSkinColumns, row i / kSkinColumns from the top, each
    // kSkinTile texels square, so a figure picks its clothes by a uv offset instead of a texture.
    inline constexpr const char* kSkinAtlas = "%s";
    constexpr int kSkinColumns = %d;
    constexpr int kSkinRows = %d;
    constexpr int kSkinTile = %d;
    inline const char* const kSkins[] = {
%s    };
    constexpr int kSkinCount = %d;
}
""" % (PEOPLE, FRONT_COUNT, FRONT_BASE, FRONT_STEP, "".join(rows), len(rows), SKIN_ATLAS, atlas[1], atlas[2], atlas[3], "".join('        "%s",\n' % path for path in atlas[0]), len(atlas[0])))
