"""Live local gallery of gig board art and game captures. Run with Python 3.

The gallery at http://127.0.0.1:4178/ follows the original plates, the baked
textures and .tmp/gig-board/{captures/*.png,checks/*.json,updates}. Checks are
Havana editor-exec results. The optional updates file takes one note per line.
The last snapshot also works offline.
"""
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import shutil
import sys
from threading import Thread
import time
from xml.etree import ElementTree as ET

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import content_paths

LAB = Path(content_paths.ROOT) / ".tmp/gig-board"
LIVE = LAB / "live"
PRINTS = Path(content_paths.assets("UI", "img", "gigs"))


def publish(source, name):
    target = LIVE / name
    if not target.exists() or target.stat().st_mtime_ns != source.stat().st_mtime_ns:
        temp = target.with_suffix(".part")
        shutil.copy2(source, temp)
        temp.replace(target)
    return target.name


def poster(key, name, act, note=""):
    item = dict(name=name, act=act, note=note, img="", time=0)
    if not key.replace("-", "").replace("_", "").isalnum():
        return item
    plate = HERE / "Posters" / (key + ".svg")
    art = PRINTS / (key + ".png")
    light = PRINTS / (key + "Light.png")
    if plate.is_file() and (not art.is_file() or plate.stat().st_mtime_ns > art.stat().st_mtime_ns):
        ET.parse(plate)  # Keep the last good snapshot through partial saves.
        art = plate
    if art.is_file():
        item.update(img=publish(art, art.name), time=art.stat().st_mtime_ns)
        if light.is_file() and art.suffix == ".png":
            item.update(light=publish(light, light.name), time=max(item["time"], light.stat().st_mtime_ns))
    return item


def snapshot():
    LIVE.mkdir(parents=True, exist_ok=True)
    publish(HERE / "poster_dashboard.html", "index.html")
    story = Path(content_paths.assets("Progression", "Story.json"))
    tour = json.loads(story.read_text(encoding="utf-8")) if story.exists() else {}
    side = json.loads(Path(content_paths.assets("Progression", "Progression.json")).read_text(encoding="utf-8"))
    art = []
    for group, label in ((tour.get("Sets", []), ""), (side["Gigs"], "Side gig"), (tour.get("ProposedSets", []), "Proposed")):
        for gig in group:
            act = label or ("Encore" if gig.get("PostCredits") else f"Act {gig['Act']}")
            art.append(poster(gig["Venue"], gig["Name"], act, gig["Description"]))
    extras = [poster("Audition", "Bandmate wanted", "Audition"),
              poster("Campaign", "Get the campaign", "Store"),
              poster("OpenCall", "Open call", "Custom gig")]
    captures = []
    for file in sorted((LAB / "captures").glob("*.png"), key=lambda f: -f.stat().st_mtime_ns):
        if file.is_symlink() or time.time() - file.stat().st_mtime < 1:
            continue
        captures.append(dict(img=publish(file, "shot-" + file.name), name=file.stem.replace("-", " "),
                             time=file.stat().st_mtime_ns))
    checks = []
    for result in sorted((LAB / "checks").glob("*.json")):
        if result.is_symlink():
            continue
        test = json.loads(result.read_text(encoding="utf-8"))
        if isinstance(test, dict) and isinstance(test.get("Passed"), bool):
            checks.append(dict(name=result.stem.replace("-", " "), passed=test["Passed"]))
    updates = LAB / "updates"
    feed = updates.read_text(encoding="utf-8").splitlines()[::-1] if updates.exists() else []
    return dict(art=art, extras=extras, captures=captures, feed=feed, checks=checks)


class Gallery(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def end_headers(self):
        self.send_header("Cache-Control", "no-store")
        super().end_headers()


if __name__ == "__main__":
    server = ThreadingHTTPServer(("127.0.0.1", 4178), partial(Gallery, directory=str(LIVE)))
    print("Print room at http://127.0.0.1:4178/", flush=True)
    Thread(target=server.serve_forever, daemon=True).start()
    last = None
    try:
        while True:
            try:
                data = snapshot()
                if data != last:
                    temp = LAB / "state.tmp"
                    temp.write_text("update(" + json.dumps(data) + ");", encoding="utf-8")
                    temp.replace(LIVE / "state.js")
                    last = data
            except (FileNotFoundError, ET.ParseError, json.JSONDecodeError):
                pass  # A file was being written. Pick it up on the next pass.
            time.sleep(2)
    except KeyboardInterrupt:
        server.shutdown()
