#!/usr/bin/env python3
"""Merge the song folders of one song into one folder with chart versions.

A song that exists as several folders under Assets/DLC (a charter's chart, a ChartGen chart, a
"(sheetmusic)" copy, the legacy folder its audio came from) becomes one folder: the primary chart
at its root and the others under Versions/<id>/ (Docs/Songs-and-DLC.md -> Chart versions).

    merge_versions.py --plan [--out DIR]     work out the merge and write plan.json + plan.md
    merge_versions.py --apply plan.json      do it; the old folders are MOVED to the backup
    merge_versions.py --undo BACKUP_DIR      put everything back as it was

Nothing is ever deleted: every folder a merge replaces is moved, whole, to the backup
(.tmp/DLCMergeBackup/<time>/ by default), and --undo moves it back.

The plan is the decision: --apply does what plan.json says and nothing else, so it can be read and
corrected by hand first. merge_overrides.json beside this script holds the calls a rule can't make
(two folders that are one song under different names, a chart to drop, a field's right value).
Standard library only.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
DEFAULT_DLC = REPO / "Assets" / "DLC"
DEFAULT_BACKUP = REPO / ".tmp" / "DLCMergeBackup"
DEFAULT_OVERRIDES = Path(__file__).resolve().with_name("merge_overrides.json")
STAGING = ".merge-staging"
VERSIONS = "Versions"
PLAN_FORMAT = 1

# Never part of a chart version: caches the engine rebuilds, desktop litter, the DLC install note.
JUNK_NAMES = {"desktop.ini", "thumbs.db", ".dlc.json", ".ds_store"}
JUNK_SUFFIXES = (".dds", ".meta")
ART_NAMES = ("album.png", "album.jpg", "album.jpeg")
# What makes a folder a chart: a version keeps these whatever the root has.
CHART_FILES = {"trackdata.txt", "notedata.txt", "notes.mid", "song.ini", "chartgen.json", "score.json", "score-report.md", "drums-merged.json"}
TITLE_MARKS = re.compile(r"\s*\((?:sheetmusic|chartgen)\)\s*$", re.IGNORECASE)
FOLDER_MARKS = re.compile(r"\s*\((?:sheetmusic|chartgen)\)\s*$", re.IGNORECASE)
# A chart with fewer notes than this is a placeholder, not a chart anybody plays.
MIN_NOTES = 50


def read_json(path):
    try:
        return json.loads(Path(path).read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        return None


def write_json(path, data):
    Path(path).write_text(json.dumps(data, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")


def read_ini(path):
    """song.ini's [song] keys, lower case. Empty when there is none."""
    try:
        raw = Path(path).read_bytes()
    except OSError:
        return {}
    try:
        text = raw.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = raw.decode("latin-1")
    values = {}
    section = ""
    for line in text.splitlines():
        line = line.strip()
        if not line or line[0] in "/;#":
            continue
        if line.startswith("["):
            section = line.lower()
            continue
        if section == "[song]" and "=" in line:
            key, value = line.split("=", 1)
            values[key.strip().lower()] = value.strip()
    return values


def match_name(text, artist):
    """Progression.cpp's MatchName: how the game matches a chart to a recording."""
    text = text or ""
    if artist:
        text = text.split(",")[0]
    else:
        text = text.split(" - ")[0].split("(")[0]
    return "".join(c.lower() for c in text if c.isascii() and c.isalnum())


def plain_name(text):
    return "".join(c.lower() for c in (text or "") if c.isascii() and c.isalnum())


def md5(path):
    digest = hashlib.md5()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def fingerprint(folder):
    """What a folder holds, cheaply: every file's path, size and time. A plan made against one
    fingerprint isn't applied to another."""
    digest = hashlib.sha256()
    for root, dirs, files in os.walk(folder):
        dirs.sort()
        for name in sorted(files):
            path = Path(root) / name
            try:
                stat = path.stat()
            except OSError:
                continue
            digest.update(f"{path.relative_to(folder).as_posix()}|{stat.st_size}|{stat.st_mtime_ns}\n".encode())
    return digest.hexdigest()[:32]


def is_junk(name):
    lower = name.lower()
    return lower in JUNK_NAMES or lower.endswith(JUNK_SUFFIXES)


def note_count(folder):
    data = read_json(Path(folder) / "NoteData.txt")
    notes = data.get("Notes") if isinstance(data, dict) else None
    return len(notes) if isinstance(notes, list) else 0


def art_file(folder, track):
    """The folder's cover: the file TrackData names, else album.png / album.jpg in any case."""
    files = {p.name.lower(): p.name for p in Path(folder).iterdir() if p.is_file()}
    named = (track or {}).get("AlbumArtFileName") or ""
    if named and named.lower() in files:
        return files[named.lower()]
    for name in ART_NAMES:
        if name in files:
            return files[name]
    return ""


class Folder:
    def __init__(self, path):
        self.path = Path(path)
        self.name = self.path.name
        self.track = read_json(self.path / "TrackData.txt")
        if not isinstance(self.track, dict):
            self.track = None
        self.ini = read_ini(self.path / "song.ini")
        self.files = sorted(p.name for p in self.path.iterdir() if p.is_file())
        self.subfolders = sorted(p.name for p in self.path.iterdir() if p.is_dir())
        lower = {name.lower() for name in self.files}
        self.provenance = read_json(self.path / "chartgen.json") or {}
        self.notes = note_count(self.path)
        if self.track is None:
            self.kind = "unconverted"
        elif "score.json" in lower:
            self.kind = "sheetmusic"
        elif "chartgen.json" in lower or "drums-merged.json" in lower:
            self.kind = "chartgen"
        elif "song.ini" not in lower and "notes.mid" not in lower:
            self.kind = "legacy"
        elif self.notes < MIN_NOTES:
            self.kind = "empty"
        else:
            self.kind = "original"
        track = self.track or {}
        self.title = str(track.get("Title") or track.get("SongName") or self.ini.get("name") or "").strip()
        self.artist = str(track.get("Artist") or track.get("SongArtist") or self.ini.get("artist") or "").strip()
        self.charter = str(track.get("Charter") or self.ini.get("charter") or self.ini.get("frets") or "").strip()
        if not self.charter and "chartgen.json" in lower:
            self.charter = "ChartGen"
        self.art = art_file(self.path, self.track)

    def key(self):
        title = match_name(TITLE_MARKS.sub("", self.title), False) or plain_name(self.title)
        return match_name(self.artist, True) + "\n" + title

    def clean_title(self):
        return TITLE_MARKS.sub("", self.title).strip()


def scan(dlc):
    folders = []
    for entry in sorted(Path(dlc).iterdir(), key=lambda p: p.name.lower()):
        # Story/ holds the campaign's stand-ins; a dot-folder is a cache or somebody's staging.
        if not entry.is_dir() or entry.name.startswith(".") or entry.name == "Story":
            continue
        if not (entry / "TrackData.txt").exists() and not (entry / "song.ini").exists():
            continue
        folders.append(Folder(entry))
    return folders


def load_overrides(path):
    data = read_json(path) if path else None
    data = data if isinstance(data, dict) else {}
    return {
        "join": dict(data.get("join") or {}),
        "retire": dict(data.get("retire") or {}),
        "separate": list(data.get("separate") or []),
        "metadata": dict(data.get("metadata") or {}),
        "name": dict(data.get("name") or {}),
    }


def group_folders(folders, overrides):
    by_name = {folder.name: folder for folder in folders}
    groups = {}
    home = {}
    for folder in folders:
        if folder.name in overrides["separate"]:
            continue
        key = folder.key()
        if not key.strip():
            continue
        groups.setdefault(key, []).append(folder)
        home[folder.name] = key
    # Two folders a name can't tell are one song.
    for name, target in overrides["join"].items():
        if name not in by_name or target not in by_name or name not in home or target not in home:
            continue
        source, destination = home[name], home[target]
        if source == destination:
            continue
        for folder in groups.pop(source):
            groups[destination].append(folder)
            home[folder.name] = destination
    return [sorted(members, key=lambda f: f.name.lower()) for members in groups.values() if len(members) > 1]


def version_files(version, root):
    """What a version keeps: its own files, less litter and whatever is the root's byte for byte."""
    kept, same, dropped = [], [], []
    root_md5 = {}
    for name in version.files:
        if is_junk(name):
            dropped.append(name)
            continue
        # Its chart is its own, even where it happens to read the same as the root's.
        if name.lower() in CHART_FILES:
            kept.append(name)
            continue
        # Art is the song's: a generated chart's own cover (a placeholder, or the same picture) goes.
        if version.kind == "chartgen" and name.lower() in ART_NAMES:
            dropped.append(name)
            continue
        other = root.path / name
        if other.is_file() and other.stat().st_size == (version.path / name).stat().st_size:
            if name not in root_md5:
                root_md5[name] = md5(other)
            if md5(version.path / name) == root_md5[name]:
                same.append(name)
                continue
        kept.append(name)
    return kept, same, dropped


def plan_group(members, overrides, dlc):
    notes = []
    retired = []
    charts = []
    for folder in members:
        if folder.name in overrides["retire"]:
            retired.append((folder, overrides["retire"][folder.name]))
        elif folder.kind == "legacy":
            retired.append((folder, "legacy folder: its chart is dropped, its cover and details are kept where the song's are missing"))
        elif folder.kind == "empty":
            retired.append((folder, f"no chart to speak of ({folder.notes} notes)"))
        elif folder.kind == "unconverted":
            retired.append((folder, "never converted (no TrackData.txt)"))
            notes.append(f"{folder.name} was never converted and no override retires it")
        else:
            charts.append(folder)

    originals = [f for f in charts if f.kind == "original"]
    generated = [f for f in charts if f.kind == "chartgen"]
    sheets = [f for f in charts if f.kind == "sheetmusic"]
    entry = {"song": "", "status": "merge", "notes": notes, "folders": {f.name: {"kind": f.kind, "notes": f.notes, "charter": f.charter, "fingerprint": fingerprint(f.path)} for f in members}}
    problems = []
    if len(originals) > 1:
        problems.append("two charters' charts: " + ", ".join(f.name for f in originals))
    if len(generated) > 1:
        problems.append("two generated charts: " + ", ".join(f.name for f in generated))
    if len(sheets) > 1:
        problems.append("two sheet-music charts: " + ", ".join(f.name for f in sheets))
    if any("never converted" in why and folder.name not in overrides["retire"] for folder, why in retired):
        problems.append("an unconverted folder with no override")
    root = originals[0] if originals else generated[0] if generated else None
    if root is None:
        problems.append("no chart to be the song's own")
    if problems:
        entry["status"] = "needs-decision"
        entry["notes"] = notes + problems
        entry["song"] = members[0].name
        return entry
    versions = [f for f in charts if f is not root]
    if not versions and not retired:
        return None

    # The song folder's name: a charter's folder keeps its own (ChartGen's splits and the DLC
    # server know it by that); a generated root loses a "(ChartGen)" mark.
    new_name = overrides["name"].get(root.name) or (root.name if root.kind == "original" else FOLDER_MARKS.sub("", root.name).strip())
    taken = Path(dlc) / new_name
    if new_name != root.name and taken.exists() and new_name not in {f.name for f in members}:
        entry["status"] = "needs-decision"
        entry["notes"] = notes + [f"{new_name} is another song's folder already"]
        entry["song"] = root.name
        return entry
    entry["song"] = new_name

    # --- The definitive TrackData.txt -------------------------------------------------------
    track = dict(root.track)
    fields = {}

    def decide(key, value, source, others):
        differing = {name: other for name, other in others.items() if other not in (None, "", value)}
        fields[key] = {"value": value, "from": source, "others": differing}
        track[key] = value

    donors = [folder for folder, _ in retired if folder.track] + versions
    decide("Title", root.clean_title(), root.name, {f.name: f.clean_title() for f in donors})
    decide("Artist", root.artist, root.name, {f.name: f.artist for f in donors})
    for key in ("SongName", "SongArtist"):
        track.pop(key, None)

    def missing(key, value):
        if key == "Year":
            return not isinstance(value, int) or value <= 0
        return value is None or str(value).strip() == ""

    for key in ("Album", "Genre", "Year"):
        value = root.track.get(key)
        source = root.name
        if missing(key, value):
            for donor in donors:
                if not missing(key, donor.track.get(key)):
                    value, source = donor.track.get(key), donor.name
                    break
        if isinstance(value, str):
            value = value.strip()
        if missing(key, value):
            value = 0 if key == "Year" else ""
        decide(key, value, source, {f.name: (f.track.get(key).strip() if isinstance(f.track.get(key), str) else f.track.get(key)) for f in donors})

    links = {}
    link_from = {}
    for folder in [root] + donors:
        found = (folder.track or {}).get("Links")
        for service, link in (found.items() if isinstance(found, dict) else []):
            if isinstance(link, str) and link and service not in links:
                links[service] = link
                link_from[service] = folder.name
    if links:
        track["Links"] = links
        fields["Links"] = {"value": links, "from": link_from, "others": {}}

    # The cover: a real one over a generated placeholder.
    art = {"file": root.art, "from": root.name}
    placeholder = root.kind == "chartgen" and root.provenance.get("cover") != "embedded" and "chartgen.json" in root.files
    if placeholder or not root.art:
        own = md5(root.path / root.art) if root.art else ""
        for donor in [folder for folder, _ in retired] + versions:
            # (Not another generated placeholder, and not the root's own picture under another name.)
            if donor.art and not (donor.kind == "chartgen" and donor.provenance.get("cover") != "embedded") and md5(donor.path / donor.art) != own:
                extension = Path(donor.art).suffix.lower()
                art = {"file": "album" + (".jpg" if extension == ".jpeg" else extension), "from": donor.name, "source_file": donor.art, "replaces": root.art}
                break
    if art["file"]:
        track["AlbumArtFileName"] = art["file"]
    # (A path with the old folder's name in it; the game stopped reading the key.)
    track.pop("AlbumArtPath", None)

    track["NoteCount"] = root.notes
    track["ChartKind"] = root.kind
    if root.charter:
        track["Charter"] = root.charter
    former = sorted(set(root.track.get("FormerKeys") or []) | ({root.name} if root.name != new_name else set()))
    retired_keys = sorted((set(root.track.get("RetiredKeys") or []) | {folder.name for folder, _ in retired}) - {new_name})
    if former:
        track["FormerKeys"] = former
    if retired_keys:
        track["RetiredKeys"] = retired_keys

    for key, value in (overrides["metadata"].get(root.name) or overrides["metadata"].get(new_name) or {}).items():
        fields[key] = {"value": value, "from": "merge_overrides.json", "others": {root.name: root.track.get(key)} if root.track.get(key) != value else {}}
        track[key] = value

    entry["root"] = {"folder": root.name, "new_name": new_name, "kind": root.kind, "charter": root.charter, "notes": root.notes, "track_data": track}
    entry["fields"] = fields
    entry["art"] = art

    entry["versions"] = []
    used = set()
    for version in versions:
        version_id = version.kind
        if version_id in used:
            version_id = plain_name(version.charter) or version.kind + "2"
        used.add(version_id)
        kept, same, dropped = version_files(version, root)
        data = dict(version.track)
        data["Title"] = version.clean_title() or track["Title"]
        data["Artist"] = version.artist or track["Artist"]
        data.pop("AlbumArtPath", None)
        data.pop("Links", None)
        if any(name.lower() in ART_NAMES for name in same + dropped) or not version.art:
            data["AlbumArtFileName"] = ""
        data["NoteCount"] = version.notes
        data["ChartKind"] = version.kind
        if version.charter:
            data["Charter"] = version.charter
        data["FormerKeys"] = sorted(set(version.track.get("FormerKeys") or []) | {version.name})
        own_audio = [name for name in kept if name.lower().endswith((".ogg", ".mp3", ".wav", ".opus"))]
        entry["versions"].append({"id": version_id, "folder": version.name, "kind": version.kind, "charter": version.charter, "notes": version.notes,
                                  "files": kept, "same_as_root": same, "dropped": dropped, "own_audio": own_audio, "track_data": data})
        if version.subfolders:
            entry["notes"].append(f"{version.name} has subfolders that stay behind in the backup: {', '.join(version.subfolders)}")
        if version.notes < MIN_NOTES:
            entry["notes"].append(f"{version.name} has only {version.notes} notes")
    entry["retired"] = [{"folder": folder.name, "kind": folder.kind, "notes": folder.notes, "why": why} for folder, why in retired]

    # The loose tab ChartGen keeps beside a song's folder follows the folder's name.
    tab = Path(dlc) / (root.name + ".songsterr.json")
    if new_name != root.name and tab.exists():
        entry["tab"] = {"from": tab.name, "to": new_name + ".songsterr.json"}
    return entry


def make_plan(dlc, overrides):
    folders = scan(dlc)
    groups = []
    for members in sorted(group_folders(folders, overrides), key=lambda m: m[0].name.lower()):
        entry = plan_group(members, overrides, dlc)
        if entry:
            groups.append(entry)
    return {"format": PLAN_FORMAT, "created": time.strftime("%Y-%m-%d %H:%M:%S"), "dlc": str(Path(dlc).resolve()), "song_folders": len(folders), "groups": groups}


def plan_report(plan):
    lines = [f"# Chart version merge plan ({plan['created']})", "",
             f"{plan['song_folders']} song folders in `{plan['dlc']}`; {len(plan['groups'])} groups to merge.", ""]
    blocked = [g for g in plan["groups"] if g["status"] != "merge"]
    if blocked:
        lines += ["## Needs a decision (--apply refuses the plan while any of these stand)", ""]
        for group in blocked:
            lines += [f"- **{group['song']}**: " + "; ".join(group["notes"]), "  - folders: " + ", ".join(f"`{name}` ({info['kind']}, {info['notes']} notes)" for name, info in group["folders"].items())]
        lines.append("")
    for group in plan["groups"]:
        if group["status"] != "merge":
            continue
        root = group["root"]
        renamed = "" if root["folder"] == root["new_name"] else f" (was `{root['folder']}`)"
        lines += [f"## {root['new_name']}{renamed}", "",
                  f"- root: {root['kind']}, charter {root['charter'] or '-'}, {root['notes']} notes"]
        for version in group["versions"]:
            audio = "own audio: " + ", ".join(version["own_audio"]) if version["own_audio"] else "the song's audio"
            lines.append(f"- `Versions/{version['id']}` from `{version['folder']}`: charter {version['charter'] or '-'}, {version['notes']} notes, {audio}; "
                         f"{len(version['files'])} files kept, {len(version['same_as_root'])} the same as the root's")
        for retired in group["retired"]:
            lines.append(f"- retired `{retired['folder']}` ({retired['kind']}, {retired['notes']} notes): {retired['why']}")
        art = group["art"]
        if art.get("from") != root["folder"]:
            lines.append(f"- cover from `{art['from']}` (`{art.get('source_file', '')}`), replacing `{art.get('replaces', '')}`")
        for key, field in group["fields"].items():
            if field["others"]:
                others = "; ".join(f"`{name}`: {json.dumps(value, ensure_ascii=False)}" for name, value in field["others"].items())
                lines.append(f"- {key}: **{json.dumps(field['value'], ensure_ascii=False)}** from `{field['from']}`. Others: {others}")
        for note in group["notes"]:
            lines.append(f"- note: {note}")
        lines.append("")
    return "\n".join(lines) + "\n"


def verify_song(folder):
    """A merged folder is a song the game can load: every chart has its two files and audio."""
    problems = []
    track = read_json(folder / "TrackData.txt")
    if not isinstance(track, dict):
        return ["TrackData.txt doesn't read"]
    audio = track.get("TrackFileName") or ""
    if not audio or not (folder / audio).is_file():
        problems.append(f"the song's audio ({audio or 'none named'}) isn't there")
    if note_count(folder) <= 0:
        problems.append("NoteData.txt has no notes")
    art = track.get("AlbumArtFileName") or ""
    if art and not (folder / art).is_file():
        problems.append(f"the cover ({art}) isn't there")
    versions = folder / VERSIONS
    if versions.is_dir():
        for version in sorted(p for p in versions.iterdir() if p.is_dir()):
            data = read_json(version / "TrackData.txt")
            if not isinstance(data, dict):
                problems.append(f"{version.name}: TrackData.txt doesn't read")
                continue
            if note_count(version) <= 0:
                problems.append(f"{version.name}: NoteData.txt has no notes")
            own = data.get("TrackFileName") or ""
            if not (own and (version / own).is_file()) and not (audio and (folder / audio).is_file()):
                problems.append(f"{version.name}: no audio of its own and none in the song")
    return problems


def apply_plan(plan, backup_root, log=print):
    dlc = Path(plan["dlc"])
    if plan.get("format") != PLAN_FORMAT:
        raise SystemExit("this plan is of another format; make a new one")
    blocked = [g["song"] for g in plan["groups"] if g["status"] != "merge"]
    if blocked:
        raise SystemExit("the plan has groups that need a decision: " + ", ".join(blocked))
    for group in plan["groups"]:
        for name, info in group["folders"].items():
            if not (dlc / name).is_dir():
                raise SystemExit(f"{name} is gone since the plan was made; make a new plan")
            if fingerprint(dlc / name) != info["fingerprint"]:
                raise SystemExit(f"{name} changed since the plan was made; make a new plan")

    backup = Path(backup_root) / time.strftime("%Y%m%d-%H%M%S")
    backup.mkdir(parents=True, exist_ok=False)
    staging = dlc / STAGING
    if staging.exists():
        raise SystemExit(f"{staging} exists: an earlier run stopped part-way. Look at it, then remove it.")
    staging.mkdir()
    journal = {"format": PLAN_FORMAT, "dlc": str(dlc), "groups": []}
    journal_file = backup / "journal.json"
    write_json(backup / "plan.json", plan)
    try:
        for group in plan["groups"]:
            root = group["root"]
            staged = staging / root["new_name"]
            shutil.copytree(dlc / root["folder"], staged, symlinks=True)
            art = group["art"]
            if art.get("from") != root["folder"] and art.get("source_file"):
                # The placeholder and what the engine cached of it go; the real cover comes in.
                replaced = art.get("replaces") or ""
                for stale in ([replaced, replaced + ".dds", replaced + ".meta"] if replaced else []):
                    if (staged / stale).is_file():
                        (staged / stale).unlink()
                shutil.copy2(dlc / art["from"] / art["source_file"], staged / art["file"])
            write_json(staged / "TrackData.txt", root["track_data"])
            for version in group["versions"]:
                target = staged / VERSIONS / version["id"]
                target.mkdir(parents=True)
                for name in version["files"]:
                    shutil.copy2(dlc / version["folder"] / name, target / name)
                write_json(target / "TrackData.txt", version["track_data"])
            problems = verify_song(staged)
            if problems:
                raise RuntimeError(f"{root['new_name']}: " + "; ".join(problems))

            record = {"song": root["new_name"], "moved": [], "tab": None}
            journal["groups"].append(record)
            for name in group["folders"]:
                shutil.move(str(dlc / name), str(backup / name))
                record["moved"].append(name)
                write_json(journal_file, journal)
            shutil.move(str(staged), str(dlc / root["new_name"]))
            record["placed"] = True
            tab = group.get("tab")
            if tab and (dlc / tab["from"]).is_file() and not (dlc / tab["to"]).exists():
                (dlc / tab["from"]).rename(dlc / tab["to"])
                record["tab"] = tab
            write_json(journal_file, journal)
            log(f"merged {root['new_name']}: {1 + len(group['versions'])} chart(s), {len(group['retired'])} folder(s) retired")
    finally:
        write_json(journal_file, journal)
        if staging.is_dir() and not any(staging.iterdir()):
            staging.rmdir()
    log(f"{len(journal['groups'])} songs merged; the old folders are in {backup}")
    return backup


def undo(backup, log=print):
    backup = Path(backup)
    journal = read_json(backup / "journal.json")
    if not isinstance(journal, dict):
        raise SystemExit(f"no journal in {backup}")
    dlc = Path(journal["dlc"])
    undone = backup / "_merged"
    for record in reversed(journal["groups"]):
        if record.get("placed") and (dlc / record["song"]).is_dir():
            undone.mkdir(exist_ok=True)
            shutil.move(str(dlc / record["song"]), str(undone / record["song"]))
        for name in record["moved"]:
            if (backup / name).is_dir() and not (dlc / name).exists():
                shutil.move(str(backup / name), str(dlc / name))
        tab = record.get("tab")
        if tab and (dlc / tab["to"]).is_file() and not (dlc / tab["from"]).exists():
            (dlc / tab["to"]).rename(dlc / tab["from"])
        log(f"restored {', '.join(record['moved'])}")
    journal["undone"] = time.strftime("%Y-%m-%d %H:%M:%S")
    write_json(backup / "journal.json", journal)
    log(f"undone; the merged folders are kept in {undone}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--plan", action="store_true", help="work out the merge and write plan.json and plan.md")
    mode.add_argument("--apply", metavar="PLAN", help="carry out a plan.json")
    mode.add_argument("--undo", metavar="BACKUP", help="put back what an --apply moved")
    parser.add_argument("--dlc", default=str(DEFAULT_DLC), help="the song library (default: Assets/DLC)")
    parser.add_argument("--out", default=str(REPO / ".tmp" / "DLCMerge"), help="where --plan writes")
    parser.add_argument("--backup", default=str(DEFAULT_BACKUP), help="where --apply moves the old folders")
    parser.add_argument("--overrides", default=str(DEFAULT_OVERRIDES), help="the hand-made calls (merge_overrides.json)")
    args = parser.parse_args(argv)

    if args.plan:
        plan = make_plan(args.dlc, load_overrides(args.overrides))
        out = Path(args.out)
        out.mkdir(parents=True, exist_ok=True)
        write_json(out / "plan.json", plan)
        (out / "plan.md").write_text(plan_report(plan), encoding="utf-8")
        merging = [g for g in plan["groups"] if g["status"] == "merge"]
        blocked = len(plan["groups"]) - len(merging)
        print(f"{len(merging)} songs to merge ({sum(len(g['versions']) for g in merging)} versions, {sum(len(g['retired']) for g in merging)} folders retired), {blocked} needing a decision")
        print(f"plan: {out / 'plan.json'}\nread: {out / 'plan.md'}")
        return 1 if blocked else 0
    if args.apply:
        plan = read_json(args.apply)
        if not isinstance(plan, dict):
            raise SystemExit(f"{args.apply} isn't a plan")
        apply_plan(plan, args.backup)
        return 0
    undo(args.undo)
    return 0


if __name__ == "__main__":
    sys.exit(main())
