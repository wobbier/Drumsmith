"""Audit authored visibility hierarchies in local venue levels. No game or GPU required."""
import argparse
from collections import Counter
from functools import lru_cache
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
STORY = ("Show", "Play", "SlowMotion", "Clock")
MOOD = ("Always", "Good", "Bad")


def mode(value, names):
    if isinstance(value, int):
        return names[value]
    return value or names[0]


@lru_cache(maxsize=None)
def read_clip(path):
    return json.loads(path.read_text(encoding="utf-8")).get("Tracks", [])


def tiny_scale(values):
    """Flag potential scale-based hiding for review. Thin geometry can be intentional."""
    return len(values) >= 3 and max(map(abs, values[:3])) <= 0.001


def sequences(path, root, entities, markers, counts):
    """Resolve a clip's slot separately in every instance, or use the inline target GUID."""
    owner = next(p.parent for p in path.parents if p.name == "Assets")
    tracks, warnings = [], []
    for e in entities:
        for seq in e["Components"]:
            if seq["Type"] != "Sequence":
                continue
            source = seq.get("Clip")
            if source:
                clip = owner / source
                if not clip.is_file():
                    clip = root / source
                if not clip.is_file():
                    warnings.append(f"{e['Name']} cannot resolve {source}")
                    continue
                items = read_clip(clip)
            else:
                items = seq.get("Tracks", [])
            slots = {b["Slot"]: b["Target"] for b in seq.get("Bindings", [])}
            for track in items:
                if track.get("Component") == "Transform" and track.get("Property") == "Scale":
                    counts["tinyScaleKeys"] += sum(tiny_scale(k["Value"]) for k in track.get("Keys", []))
                if track.get("Component") != "VenueVisibility" or track.get("Property") != "Shown":
                    continue
                binding = track.get("Binding")
                target = slots.get(binding) if binding else track.get("Target")
                keys = track.get("Keys", [])
                values = [k["Value"][0] for k in keys]
                tracks.append(dict(owner=e["GUID"], source=source, slot=binding, target=target,
                                   keys=len(keys), frames=[k["Frame"] for k in keys], values=values))
                label = f"{e['Name']} ({e['GUID']})"
                if target not in markers:
                    warnings.append(f"{label} has no VenueVisibility target for {binding or target}")
                elif not values or not all(isinstance(x, (int, float)) and math.isfinite(x) for x in values):
                    warnings.append(f"{label} has empty or invalid Shown keys")
                elif markers[target] != values[0]:
                    warnings.append(f"{label} starts at {values[0]} but the target defaults to {markers[target]}")
                if any(k.get("Interpolation") != "Hold" for k in keys):
                    warnings.append(f"{label} interpolates a visibility switch")
    return tracks, warnings


def audit_level(path, root):
    entities = json.loads(path.read_text(encoding="utf-8"))["Entities"]
    by_id = {e["GUID"]: e for e in entities}
    if len(by_id) != len(entities):
        raise ValueError(f"Duplicate entity GUID in {path}")
    counts = Counter(entities=len(entities))
    components = {key: Counter() for key in ("all", "show", "mood", "both", "visibility")}
    groups, markers = {}, {}
    for e in entities:
        for c in e["Components"]:
            if c["Type"] == "VenueStory":
                kind = mode(c.get("Mode"), STORY)
                counts[kind] += 1
                if kind != "Show" or not c.get("Flag"):
                    continue
                counts["Cull"] += bool(c.get("Cull"))
                counts["inverted"] += not c.get("WhenSet", True)
                counts["unless"] += bool(c.get("Unless"))
                counts["instant"] += c.get("FadeSeconds", 0.75) <= 0
            elif c["Type"] == "VenueMood":
                kind = mode(c.get("Show"), MOOD)
                counts[kind] += 1
                if kind == "Always":
                    continue
                counts["mood"] += 1
            elif c["Type"] == "VenueVisibility":
                kind = "Visibility"
                counts["visibility"] += 1
                markers[e["GUID"]] = c.get("Shown", 1.0)
            else:
                continue
            groups.setdefault(e["GUID"], []).append(dict(name=e["Name"], mode=kind, marker=c,
                                                        components=Counter()))
    tracks, warnings = sequences(path, root, entities, markers, counts)
    targets = {t["target"] for t in tracks if t["target"] in markers}
    counts["targets"] = len(targets)
    counts["tracks"] = len(tracks)
    counts["inline"] = sum(not t["source"] for t in tracks)
    counts["keys"] = sum(t["keys"] for t in tracks)
    counts["initiallyHidden"] = sum(value <= 0 for value in markers.values())
    counts["warnings"] = len(warnings)
    risks = []
    for e in entities:
        # Walk by GUID so the inventory is independent of scene serialization order.
        chain, visited, node = [], set(), e
        while node:
            guid = node["GUID"]
            if guid in visited:
                raise ValueError(f"Circular parent chain in {path} at {guid}")
            visited.add(guid)
            chain.extend(groups.get(guid, []))
            node = by_id[node["Parent"]] if node.get("Parent") else None

        parts = {c["Type"]: c for c in e["Components"]}
        counts["tinyTransforms"] += tiny_scale(parts.get("Transform", {}).get("Scale", []))
        types = Counter(c["Type"] for c in e["Components"])
        components["all"].update(types)
        if not chain:
            continue
        for group in chain:
            group["components"].update(types)
        show = sum(g["mode"] == "Show" for g in chain)
        mood = any(g["mode"] in ("Good", "Bad") for g in chain)
        visibility = any(g["mode"] == "Visibility" for g in chain)
        for key, applies in (("show", show), ("mood", mood), ("both", show and mood),
                             ("visibility", visibility)):
            if applies:
                components[key].update(types)
        counts["affected"] += 1
        counts["nestedEntities"] += len(chain) > 1
        counts["maxDepth"] = max(counts["maxDepth"], len(chain))
        counts["nestedShow"] += show > 1 and any(g["mode"] == "Show" for g in groups.get(e["GUID"], []))
        counts["mixed"] += bool(mood and show)
        if "Model" in parts:
            counts["compact" if parts["Model"].get("Compact", False) else "expanded"] += 1
        seq = parts.get("Sequence", {})
        counts["loops"] += bool(seq.get("PlayOnStart", True) and seq.get("Loop"))
        if "ParticleSystem" in parts:
            counts["particles" + parts["ParticleSystem"].get("SimulationSpace", "Unspecified")] += 1
        if "Light" in parts:
            counts["light" + parts["Light"].get("LightType", "Unspecified")] += 1
        watch = sorted(parts.keys() & {"VenueSpot", "VenueHold", "VenueCameraSpot", "VenueSound",
                                       "AudioSource", "VenueAccent", "VenueAim", "TextRenderer"})
        if parts.get("Light", {}).get("LightType") == "Directional":
            watch.append("Directional")
        if watch:
            risks.append(dict(name=e["Name"], guid=e["GUID"], kinds=watch,
                              ancestors=[g["name"] for g in chain]))
    return dict(path=path.relative_to(root).as_posix(), counts=counts, components=components,
                groups=groups, watch=risks, tracks=tracks, warnings=warnings)


def audit(root):
    read_clip.cache_clear()
    paths = sorted([*(root / "Assets/Venues").rglob("*.lvl"),
                    *(root / "Mods").glob("**/Assets/Venues/**/*.lvl")])
    if not paths:
        raise ValueError(f"No venue levels under {root}")
    levels = [audit_level(path, root) for path in paths]
    totals = Counter(levels=len(levels), venues=sum(bool(v["groups"]) for v in levels))
    components = {k: Counter() for k in levels[0]["components"]}
    for level in levels:
        totals.update(level["counts"])
        for key in components:
            components[key].update(level["components"][key])
    totals["maxDepth"] = max(level["counts"]["maxDepth"] for level in levels)
    return dict(totals=totals, components=components, levels=levels)


def report(data):
    c, parts = data["totals"], data["components"]
    rows = [
        "# Venue visibility audit", "",
        f"**{c['venues']} of {c['levels']} levels** use story, mood or animated visibility. "
        f"{c['affected']:,} of {c['entities']:,} authored entities fall under these markers. "
        f"{c['nestedEntities']:,} have multiple visibility conditions, up to {c['maxDepth']} deep.", "",
        "The scan covers Assets/Venues and mod Assets/Venues folders. Counts include each marker's own entity "
        "and every descendant, counted once per column. Runtime attachments and expanded mesh parts are outside the file inventory.", "",
        "## Conditions by level", "",
        "| Level | Show | Nested Show | Cull | Play | Clock | SlowMotion | Mood gates | Shown tracks | Entities | Loops | Camera spots |",
        "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |",
    ]
    for level in data["levels"]:
        n = level["counts"]
        label = Path(level["path"]).stem
        values = [n[k] for k in ("Show", "nestedShow", "Cull", "Play", "Clock", "SlowMotion",
                                   "mood", "tracks", "affected", "loops")]
        values.append(sum("VenueCameraSpot" in item["kinds"] for item in level["watch"]))
        rows.append("| " + label + " | " + " | ".join(f"{v:,}" for v in values) + " |")
    rows.extend([
        "", f"Show has {c['Show']:,} markers, including {c['nestedShow']:,} inside another Show, "
        f"{c['inverted']:,} with WhenSet off, {c['unless']:,} with Unless, and {c['instant']:,} instant fades. "
        f"Other motion modes comprise {c['Play']:,} Play, {c['Clock']:,} Clock and {c['SlowMotion']:,} SlowMotion.",
        "", f"VenueMood has {c['Good']:,} Good, {c['Bad']:,} Bad and {c['Always']:,} Always markers. "
        f"Only Good and Bad control visibility. {c['mixed']:,} entities depend on both story and mood.",
        "", "## Animated visibility", "",
        f"{c['tracks']:,} `VenueVisibility.Shown` tracks bind to {c['targets']:,} unique targets across the levels. "
        "Each use of a shared clip counts separately. The audit resolves asset slots and inline GUIDs, "
        "then checks each target's initial value against its first key and verifies held interpolation.",
        "", f"The scan found {c['tinyTransforms']:,} authored transforms and {c['tinyScaleKeys']:,} "
        "animation keys with all three absolute scale values at or below 0.001. "
        "This check only covers values stored in levels and their referenced sequences.",
        "", "| Level | Markers | Initially hidden | Inline | External | Bound targets | Keys | Warnings |",
        "| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |"
    ])
    for level in data["levels"]:
        n = level["counts"]
        if n["visibility"] or n["tracks"] or n["warnings"]:
            values = (n["visibility"], n["initiallyHidden"], n["inline"], n["tracks"] - n["inline"],
                      n["targets"], n["keys"], n["warnings"])
            rows.append(f"| {Path(level['path']).stem} | " + " | ".join(f"{v:,}" for v in values) + " |")
    if c["warnings"]:
        rows.append("")
        for level in data["levels"]:
            rows.extend(f"- {Path(level['path']).stem} — {warning}" for warning in level["warnings"])
    rows.extend(["", "## Components within each hierarchy", "",
        "| Component | All authored | Show | Mood gates | Show and mood | VenueVisibility |",
        "| --- | ---: | ---: | ---: | ---: | ---: |",
    ])
    for k in sorted(parts["show"].keys() | parts["mood"].keys() | parts["visibility"].keys()
                    | {"VenueSound", "AudioSource", "Camera"}):
        rows.append("| " + k + " | " + " | ".join(f"{parts[col][k]:,}" for col in parts) + " |")
    rows.extend(["", "## Changes to verify", "",
        f"- **Animation.** Inactive entities pause {c['loops']:,} autoplay loops. Keep ordinary Show and Mood simulation running. "
        "Keep the existing three-second wake window for Cull groups with drawing suppressed until the first positive fade. "
        "Check forward and reverse seeks, nested flags and simultaneous cues.",
        f"- **Geometry.** Include {c['compact']:,} compact models, {c['expanded']:,} expanded models, direct meshes and text. "
        "Legacy imports add children asynchronously. Skinned figures attach during BuildFigures. "
        "Propagate visibility to newly attached descendants, depth draws, picking and shadow casters.",
        "- **Camera and performers.** Check inherited visibility and fade thresholds in CameraSpot::Shown, "
        "CarrySpots, UpdateHolds and UpdateFigures. A hidden rig must release its band spots and hands.",
        f"- **Lighting.** Preserve the nested fade multipliers for ordinary and cued lights. {c['lightDirectional']} "
        "directional lights under visibility markers can affect automatic sky fallback even at zero intensity. "
        "Compare the dark and lit phases in each affected level.",
        f"- **Effects.** Check {c['particlesLocal']:,} local systems for stale particles and {c['particlesWorld']:,} "
        "world systems for natural drift after emission stops. VenueAccent systems have separate cue ownership.",
        f"- **Audio.** {parts['show']['VenueSound']} VenueSound markers and {parts['show']['AudioSource']} AudioSource components "
        "are inside Show hierarchies. Keep root-level sound triggers synchronized to cue times on seeks.",
        "", "## Markers to exercise by venue", ""])
    for level in data["levels"]:
        cases = Counter(kind for item in level["watch"] for kind in item["kinds"])
        if cases:
            names = [item["name"] for item in level["watch"] if "Directional" in item["kinds"]]
            details = ', '.join(f'{k} × {v}' for k, v in sorted(cases.items()))
            rows.append(f"- **{Path(level['path']).stem}** has {details}." +
                        (f" Check {', '.join(names)}." if names else ""))
    rows.extend(["", "Run `python3 Tools/GpuLab/venue_visibility.py` to refresh this report. "
                 "Add `--json` for per-group data on standard output.", ""])
    return "\n".join(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=ROOT)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--json", action="store_true", help="Print machine-readable counts and group details")
    args = parser.parse_args()
    data = audit(args.root)
    if args.json:
        print(json.dumps(data, indent=2))
    else:
        path = args.output or args.root / ".tmp/gpulab/VisibilityAudit.md"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(report(data), encoding="utf-8")
        print(path)


if __name__ == "__main__":
    main()
