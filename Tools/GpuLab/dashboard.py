"""Run from the project root to follow a Drumsmith GPU session on localhost."""
import argparse
import csv
import json
import math
import re
import statistics
import time
import zlib
from functools import lru_cache
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

LAB = Path(".tmp/gpulab")
DATA = LAB / "data"
HTML = Path(__file__).with_name("dashboard.html")
IMAGES = ("before", "after", "drive-before", "drive-after")
ATLAS_BYTES = 2048 * 2048 * 4
VENUES = ("steel", "drive")
STAGES = ("lighting", "geometry", "visibility")
RESERVED_PREFIXES = tuple(stage + "-" for stage in ("shadow", *STAGES))


def songs(updates=None):
    path = DATA / "songs.json"
    if not path.is_file():
        return {}
    if updates is not None:
        updates.append(path.stat().st_mtime)
    entries = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(entries, dict):
        raise ValueError("Expected a map of song IDs")
    return {key: info for key, info in entries.items()
            if re.fullmatch(r"[a-z][a-z0-9_-]{0,39}", key) and isinstance(info, dict)
            and key not in VENUES and not key.startswith(RESERVED_PREFIXES)}


def stage_songs(extra, stage):
    return [name for name, info in extra.items() if info.get(stage + "Test") is True]


def assets(extra):
    images = (*IMAGES, *(f"{name}-{suffix}" for name in extra for suffix in ("frame", "before", "after")),
              *(f"{stage}-{name}-{v}" for stage in STAGES
                for name in stage_songs(extra, stage) for v in ("before", "after")))
    atlases = [f"{s}-paired-{v}" for s in (*VENUES, *extra) for v in ("before", "after")]
    return images, atlases


def atlas_path(name):
    return LAB / "shadows-replay" / (name + ".raw")


def telemetry():
    for gpu in sorted(Path("/sys/class/drm").glob("card[0-9]*/device")):
        if not (gpu / "gpu_busy_percent").exists():
            continue

        def read(pattern, scale=1):
            try:
                return round(int(next(gpu.glob(pattern)).read_text()) / scale)
            except (OSError, StopIteration, ValueError):
                return None

        return dict(busy=read("gpu_busy_percent"), temp=read("hwmon/*/temp1_input", 1000),
                    memory=read("mem_info_vram_used", 1048576), capacity=read("mem_info_vram_total", 1048576))
    return {}


@lru_cache(maxsize=128)
def run_sample(path, csv_revision, report_revision, include_counts=False):
    """Cache a run until either file changes, including when a run name is reused."""
    log = path.with_name("Engine.txt").read_text(errors="replace")
    if "[editor-exec] PASSED" not in log or "[RenderDoc] Loaded" in log:
        return ()
    with path.open() as source:
        rows = [row for row in csv.DictReader(source) if 150 <= int(row["frame"]) < 240]
    if [int(row["frame"]) for row in rows] != list(range(150, 240)):
        return ()
    draws = tuple(int(row["draws"]) for row in rows)
    if min(draws) < 100:
        return ()
    sample = tuple((float(row["frame_ms"]), float(row["gpu_ms"])) for row in rows)
    if not all(math.isfinite(x) and x > 0 for pair in sample for x in pair):
        return ()
    if include_counts:
        triangles = tuple(int(row["triangles"]) for row in rows)
        if min(triangles) < 0:
            return ()
        return tuple((*pair, t, d) for pair, t, d in zip(sample, triangles, draws))
    return sample


def timings(scene, version, updates=None):
    """Collect only complete, unhooked runs, before the screenshot and editor teardown."""
    # Visibility compares one matched pair. Keep additional launches out of these medians.
    visibility = scene.startswith("visibility-")
    suffix = "1" if visibility else "[0-9]*"
    samples = []
    for path in sorted((LAB / "runs").glob(f"{scene}-{version}-{suffix}/frame.csv")):
        if not path.parent.name.rsplit("-", 1)[-1].isdigit():
            continue
        try:
            data = path.stat()
            report = path.with_name("Engine.txt").stat()
            sample = run_sample(path, (data.st_mtime_ns, data.st_ctime_ns, data.st_size),
                                (report.st_mtime_ns, report.st_ctime_ns, report.st_size), visibility)
            if sample:
                if updates is not None:
                    updates.extend((data.st_mtime, report.st_mtime))
                samples.extend(sample)
        except (OSError, ValueError, TypeError, KeyError):
            continue
    if samples:
        frames, gpu, *counts = zip(*samples)
        result = dict(count=len(frames), gpu=statistics.median(gpu), frame=statistics.median(frames),
                      p95=sorted(frames)[math.ceil(len(frames) * .95) - 1])
        if visibility:
            triangles, draws = counts
            result.update(triangles=statistics.median(triangles), draws=statistics.median(draws))
        return result


def html_version(source):
    return str(zlib.crc32(source))


def state():
    updates = []
    result = {"htmlVersion": html_version(HTML.read_bytes()), "events": [], "images": {}}
    for name in ("events.log", "session.json", "shadows.json", "pacing.json"):
        path = DATA / name
        if path.is_file():
            updates.append(path.stat().st_mtime)
            content = path.read_text(encoding="utf-8")
            result[path.stem] = content.splitlines()[-60:] if name == "events.log" else json.loads(content)
    result["songs"] = songs(updates)
    images, atlases = assets(result["songs"])
    for key in images:
        path = DATA / (key + ".png")
        if path.is_file() and not path.is_symlink():
            stamp = path.stat()
            result["images"][key] = str(stamp.st_mtime_ns)
            updates.append(stamp.st_mtime)
    result["atlases"] = {}
    for key in atlases:
        path = atlas_path(key)
        if path.is_file() and not path.is_symlink() and (stamp := path.stat()).st_size == ATLAS_BYTES:
            result["atlases"][key] = str(stamp.st_mtime_ns)
            updates.append(stamp.st_mtime)
    scenes = (*VENUES, *result["songs"])
    stages = [(s + "Runs", s + "-", stage_songs(result["songs"], s)) for s in STAGES]
    for key, prefix, shots in (("runs", "", scenes), ("shadowRuns", "shadow-", scenes), *stages):
        result[key] = {scene: [timings(prefix + scene, v, updates) for v in ("before", "after")]
                       for scene in shots}
    result.update(updatedAt=max(updates, default=None), gpu=telemetry(), sampledAt=time.time())
    return json.dumps(result, allow_nan=False).encode()


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        path = self.path.partition("?")[0]
        if path == "/":
            source = HTML.read_bytes()
            body, mime = source.replace(b"__HTML_VERSION__", html_version(source).encode()), "text/html; charset=utf-8"
        elif path == "/live":
            try:
                body, mime = state(), "application/json"
            except (OSError, ValueError):
                return self.send_error(503, "Session data is being updated")
        elif path.endswith((".raw", ".png")):
            try:
                images, atlases = assets(songs())
            except (OSError, ValueError):
                return self.send_error(503, "Song list is being updated")
            raw, key = path.endswith(".raw"), path[1:-4]
            if not path.startswith("/") or key not in (atlases if raw else images):
                return self.send_error(404)
            file = atlas_path(key) if raw else DATA / (key + ".png")
            if not file.is_file() or file.is_symlink() or (raw and file.stat().st_size != ATLAS_BYTES):
                return self.send_error(404)
            body, mime = file.read_bytes(), "application/octet-stream" if raw else "image/png"
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass  # Browser cancelled a poll or switched frames.

    def log_message(self, *args):
        pass


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=4190)
    parser.add_argument("--note", help="Append a timestamped session update and exit")
    args = parser.parse_args()
    DATA.mkdir(parents=True, exist_ok=True)
    if args.note:
        with (DATA / "events.log").open("a") as log:
            print(time.strftime("%H:%M:%S"), args.note, file=log)
    else:
        print(f"http://127.0.0.1:{args.port}", flush=True)
        ThreadingHTTPServer(("127.0.0.1", args.port), Handler).serve_forever()
