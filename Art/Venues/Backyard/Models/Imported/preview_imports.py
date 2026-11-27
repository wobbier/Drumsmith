#!/usr/bin/env python3
"""Offline mesh contact sheet. Standard library only; never invokes the game/editor.

Palette sampling and orthographic flat shading are illustrative, not an engine preview.
PNG sheet uses numeric labels; SVG uses full labels and is directly browser viewable.
"""
from pathlib import Path
import json
import math
import struct
import zlib
from prepare_imports import read_obj

HERE = Path(__file__).resolve().parent


def read_png(path):
    data = path.read_bytes()
    width, height, depth, color, comp, filt, interlace = struct.unpack('>IIBBBBB', data[16:29])
    assert (depth, color, interlace) == (8, 2, 0)
    pos, chunks = 8, []
    while pos < len(data):
        length = struct.unpack('>I', data[pos:pos + 4])[0]
        if data[pos + 4:pos + 8] == b'IDAT':
            chunks.append(data[pos + 8:pos + 8 + length])
        pos += 12 + length
    raw = zlib.decompress(b''.join(chunks))
    rows, prev, stride = [], bytearray(width * 3), width * 3
    for y in range(height):
        kind = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a, b, c = (row[i - 3] if i >= 3 else 0), prev[i], (prev[i - 3] if i >= 3 else 0)
            if kind == 1:
                predict = a
            elif kind == 2:
                predict = b
            elif kind == 3:
                predict = (a + b) // 2
            elif kind == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                predict = a if pa <= pb and pa <= pc else b if pb <= pc else c
            else:
                predict = 0
            row[i] = (row[i] + predict) & 255
        rows.append(row)
        prev = row
    return width, height, rows


def png_write(path, w, h, pixels):
    def chunk(tag, body):
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', zlib.crc32(tag + body) & 0xffffffff)
    data = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0))
    raw = b''.join(b'\0' + pixels[y * w * 3:(y + 1) * w * 3] for y in range(h))
    path.write_bytes(data + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


def main():
    inventory = json.loads((HERE / 'inventory.json').read_text())
    aw, ah, atlas = read_png(HERE / inventory['atlas']['file'])
    w, h, cell = 1250, 1040, 250
    pixels = bytearray(bytes((21, 28, 39)) * (w * h))
    depths = [-1e30] * (w * h)
    polygons = []
    labels = []
    def dot(a, b): return sum(x * y for x, y in zip(a, b))
    view_x = (.7071068, 0, -.7071068)
    view_y = (-.3481553, .8703883, -.3481553)
    view_z = (.6154575, .492366, .6154575)
    for number, model in enumerate(inventory['models']):
        vertices, uvs, normals, faces = read_obj(HERE / model['file'])
        projected = [(dot(v, view_x), dot(v, view_y), dot(v, view_z)) for v in vertices]
        lo = [min(v[i] for v in projected) for i in range(3)]
        hi = [max(v[i] for v in projected) for i in range(3)]
        scale = 208 / max(hi[0] - lo[0], hi[1] - lo[1], .001)
        ox, oy = number % 5 * cell, number // 5 * cell + 30
        p = [(ox + cell / 2 + (v[0] - (lo[0] + hi[0]) / 2) * scale,
              oy + 108 - (v[1] - (lo[1] + hi[1]) / 2) * scale, v[2]) for v in projected]
        labels.append(f'<text x="{ox + 10}" y="{oy + 232}" fill="#c8d4e4" font-size="13">{number + 1:02d} {model["name"]} · {model["triangles"]} tris</text>')
        for face in faces:
            for j in range(1, len(face) - 1):
                tri = [face[k] for k in (0, j, j + 1)]
                a, b, c = [p[k[0]] for k in tri]
                uv = [sum(uvs[k[1]][i] for k in tri) / 3 for i in range(2)]
                tx = max(0, min(aw - 1, int(uv[0] * (aw - 1))))
                ty = max(0, min(ah - 1, int((1 - uv[1]) * (ah - 1))))
                rgb = atlas[ty][tx * 3:tx * 3 + 3]
                normal = [sum(normals[k[2]][i] for k in tri) / 3 for i in range(3)]
                intensity = .48 + .52 * max(0, dot(normal, (-.2, .8, .56)))
                color = tuple(min(255, round(v * intensity)) for v in rgb)
                depth = (a[2] + b[2] + c[2]) / 3
                polygons.append((number, depth, f'<polygon points="{a[0]:.2f},{a[1]:.2f} {b[0]:.2f},{b[1]:.2f} {c[0]:.2f},{c[1]:.2f}" fill="#{color[0]:02x}{color[1]:02x}{color[2]:02x}"/>'))
                den = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
                if abs(den) < 1e-9:
                    continue
                xmin, xmax = max(0, math.floor(min(a[0], b[0], c[0]))), min(w - 1, math.ceil(max(a[0], b[0], c[0])))
                ymin, ymax = max(0, math.floor(min(a[1], b[1], c[1]))), min(h - 1, math.ceil(max(a[1], b[1], c[1])))
                for y in range(ymin, ymax + 1):
                    for x in range(xmin, xmax + 1):
                        u = ((b[1] - c[1]) * (x + .5 - c[0]) + (c[0] - b[0]) * (y + .5 - c[1])) / den
                        v = ((c[1] - a[1]) * (x + .5 - c[0]) + (a[0] - c[0]) * (y + .5 - c[1])) / den
                        t = 1 - u - v
                        if min(u, v, t) < 0:
                            continue
                        z = a[2] * u + b[2] * v + c[2] * t
                        idx = y * w + x
                        if z > depths[idx]:
                            depths[idx] = z
                            pixels[idx * 3:idx * 3 + 3] = bytes(color)
    png_write(HERE / 'CONTACT-SHEET.png', w, h, pixels)
    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">', '<rect width="100%" height="100%" fill="#151c27"/>', '<g font-family="sans-serif">', '<text x="16" y="22" fill="#edf4ff" font-size="17">BACKYARD / LOCAL SYNTY MESH PROOFS · orthographic art preview, not runtime lighting</text>']
    svg += [row[2] for row in sorted(polygons)] + labels + ['</g></svg>']
    (HERE / 'CONTACT-SHEET.svg').write_text('\n'.join(svg))
    print('Wrote CONTACT-SHEET.png and CONTACT-SHEET.svg (19 meshes).')


if __name__ == '__main__':
    main()
