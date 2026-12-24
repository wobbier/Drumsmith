"""Rasterize the gig board's original 600 x 800 printing plates for RmlUi.

Requires librsvg (rsvg-convert), ImageMagick 7, DejaVu Sans / Sans Mono / Serif
and TeX Gyre Heros Cn / Termes. Run from anywhere. Only the PNGs ship.
"""
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

HERE = Path(__file__).resolve().parent
OUTPUT = HERE.parents[1] / "Assets/UI/img/gigs"


def bake(source):
    svg = ET.parse(source).getroot()
    if svg.get("viewBox") != "0 0 600 800":
        raise ValueError(f"Unexpected poster format in {source.name}")
    if svg.find("{*}defs/{*}g[@id='spot']") is None:
        raise ValueError(f"Missing spot highlights in {source.name}")
    # Supersample the type, then quantise each limited ink palette. Keep the
    # paper tooth on a separate shared layer so it also covers the live text.
    raster = subprocess.check_output(["rsvg-convert", "-w", "1200", "-h", "1600", source])
    subprocess.run(["magick", "png:-", "-resize", "600x800", "+dither", "-colors", "256",
                    "-strip", "PNG8:" + str(OUTPUT / (source.stem + ".png"))],
                   input=raster, check=True)
    # Keep all defs so lights can reuse the exact bulbs, glints and stars
    # from the illustration. Only the open poster samples this second ink.
    for child in list(svg):
        if child.tag != "{http://www.w3.org/2000/svg}defs":
            svg.remove(child)
    ET.SubElement(svg, "{http://www.w3.org/2000/svg}use",
                  {"{http://www.w3.org/1999/xlink}href": "#spot"})
    highlights = subprocess.check_output(["rsvg-convert", "-w", "600", "-h", "800"],
                                          input=ET.tostring(svg))
    (OUTPUT / (source.stem + "Light.png")).write_bytes(highlights)


def main():
    OUTPUT.mkdir(exist_ok=True, parents=True)
    for source in sorted((HERE / "Posters").glob("*.svg")):
        bake(source)
    # Fine specks of dark ink and unprinted fibres, stretched across both
    # leaves of the poster. One-channel texture, low opacity in the stylesheet.
    subprocess.run(["magick", "-size", "640x400", "xc:gray", "-seed", "1983",
                    "-attenuate", "0.75", "+noise", "Uniform", "-colorspace", "Gray",
                    "-normalize", "-ordered-dither", "threshold", "-strip",
                    str(OUTPUT / "Grain.png")], check=True)


if __name__ == "__main__":
    main()
