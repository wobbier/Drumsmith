"""Room 14's rubber-backed runner and the souvenirs that come home from the hired-gun shows.

Run with ImageMagick 7 on PATH. The little prints have their own files so that the base game
can load the room even when the campaign is absent. No campaign paths go into the level.
"""
import sys
from pathlib import Path

from make_textures import magick, out

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import content_paths  # noqa: E402


def runner():
    # Factory-woven diamonds between the two bound edges, rubbed down in the walk to the riser.
    cream, gold, rust, teal = "#cfb18c", "#c28844", "#9d4130", "#2b5360"
    draws = []
    for i, ink in enumerate((teal, rust, gold, cream)):
        edge = (10, 26, 35, 48)[i]
        draws += ["-stroke", ink, "-strokewidth", (9, 11, 3, 2)[i],
                  "-draw", f"rectangle {edge},{edge} {512-edge},{1024-edge}"]
    draws += ["-stroke", "none"]
    for cy in range(128, 1024, 192):
        for r, ink in ((94, rust), (73, gold), (64, teal), (40, cream), (31, "#24303b"), (13, rust)):
            top, bottom = max(52, cy - r), min(972, cy + r)
            draws += ["-fill", ink, "-draw", f"polygon {256-2*r},{cy} 256,{top} {256+2*r},{cy} 256,{bottom}"]
        for x in (86, 426):
            for dy in (-53, 53):
                y = cy + dy
                draws += ["-fill", teal, "-draw", f"polygon {x-25},{y} {x},{y-22} {x+25},{y} {x},{y+22}",
                          "-fill", cream, "-draw", f"rectangle {x-5},{y-6} {x+5},{y+6}"]
    magick("-size", "512x1024", "xc:#212b35", "-fill", "none", *draws,
           "(", "-size", "32x64", "-seed", 114, "xc:grey50", "+noise", "Random",
           "-colorspace", "gray", "+level", "55%,102%", "-resize", "512x1024!", ")",
           "-compose", "multiply", "-composite", "(", "-size", "512x1024", "pattern:horizontal2",
           "+level", "67%,100%", ")", "-compose", "multiply", "-composite",
           "-depth", 8, "-strip", "-colors", 128, "-define", "png:exclude-chunks=date,time", out("Room14Runner"))


def prints():
    # The mill's sheet files were authored upside down for its stage meshes.
    pictures = [("ShiftPaid", "StoryRadioStation/Textures/RentSheet", 224),
                ("DropIn", "StoryFoodCourt/Models/BannerSkate", 512),
                ("NoSkating", "StoryFoodCourt/Models/NoSkate", 192),
                ("DriveInCard", "StoryDriveIn/Textures/FMCard", 384)]
    for i in range(1, 6):
        pictures.append((f"MillAct{i}", f"StorySteelMill/Textures/Sheet{i}", 192))
    for name, artwork, width in pictures:
        source = content_paths.assets("Venues", artwork + ".png")
        magick(source, "-resize", f"{width}x", *(["-flip"] if name.startswith("MillAct") else []),
               "-depth", 8, "-strip", "-colors", 96, "-define", "png:exclude-chunks=date,time", out(name))


if __name__ == "__main__":
    runner()
    prints()
