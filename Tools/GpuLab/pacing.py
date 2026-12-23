"""Compare timing captures from separate renderer launches. All durations are ms."""
import csv
import json
import math
import statistics
from pathlib import Path


def samples(folder, threaded, latency=2, first=150, stop=240):
    """Use complete CPU clock windows. Never join timestamps across launches."""
    folder = Path(folder)
    renderer = json.loads((folder / "perf.json").read_text())["Renderer"]
    if renderer["Threaded"] is not threaded or renderer["MaxFrameLatency"] != latency:
        raise ValueError(f"{folder}: requested render settings were not applied")
    with (folder / "frame.csv").open(newline="") as source:
        data = [r for r in csv.DictReader(source) if first <= int(r['frame']) < stop + 1]
    if [int(r["frame"]) for r in data] != list(range(first, stop + 1)):
        raise ValueError(f"{folder}: incomplete frame log")
    result = []
    for current, following in zip(data, data[1:]):
        # bgfx reports the backend recording end one row late, in both modes.
        start = float(current["frame_start_clock_ms"])
        gap = float(following["frame_start_clock_ms"]) - start
        age = float(following["submit_end_clock_ms"]) - start
        frame, gpu, sleep = (float(current[k]) for k in ("frame_ms", "gpu_ms", "pacing_delay_ms"))
        if (not all(map(math.isfinite, (start, gap, age, frame, gpu, sleep)))
                or min(start, gap, age, frame, gpu) <= 0 or sleep < 0):
            raise ValueError(f"{folder}: invalid timestamps at frame {current['frame']}")
        if int(current["draws"]) <= 0:
            raise ValueError(f"{folder}: empty frame {current['frame']}")
        result.append(dict(frame=frame, gpu=gpu, gap=gap, submitAge=age, sleep=sleep))
    return result


def summarize(label, runs):
    rows = [row for run in runs for row in run]
    if not rows:
        raise ValueError("No frames to compare")

    def median(key):
        return statistics.median(row[key] for row in rows)

    def p95(key):
        return sorted(row[key] for row in rows)[math.ceil(len(rows) * 0.95) - 1]

    return dict(label=label, runs=len(runs), count=len(rows), frame=median("frame"),
                p95=p95("frame"), gpu=median("gpu"), submitAge=median("submitAge"),
                submitP95=p95("submitAge"), sleep=median("sleep"), interval=median("gap"),
                intervalP95=p95("gap"), over=100 * sum(r["frame"] > 1000 / 30 for r in rows) / len(rows))


def launch(command, output, pairs=1, settings=None):
    """Run a local, opt-in A/B. The caller supplies the game and the workload."""
    import shutil
    import subprocess
    import tempfile

    controlled = {"--render-thread", "--no-render-thread", "--no-threads", "--frame-pacing",
                  "--frame-pacing-ab", "--max-frame-latency", "--frames", "--warmup",
                  "--perf-report", "--frame-log", "--user-dir", "--profile", "--recent-projects"}
    if not command or pairs < 1:
        raise ValueError("Provide an executable and a positive number of pairs")
    for arg in command[1:]:
        if arg.split("=", 1)[0] in controlled:
            raise ValueError(f"{arg} conflicts with settings controlled by the comparison")
    output = Path(output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    session = Path(tempfile.mkdtemp(prefix="pacing-", dir=output))
    user = session / "user"
    user.mkdir()
    print(f"Local results in {session}", flush=True)
    modes = {"single": [], "threaded": []}
    track = None
    if "--play-track" in command and "--highway-log" not in command:
        command = [*command, "--highway-log"]
    for pair in range(pairs):
        # Reverse alternate pairs so neither mode always gets a warmer cache.
        for mode in (reversed(modes) if pair % 2 else modes):
            folder = session / f"{mode}-{pair + 1}"
            folder.mkdir()
            if settings:
                shutil.copyfile(settings, user / "Settings.json")
            args = [*command, "--render-thread" if mode == "threaded" else "--no-render-thread",
                    "--frame-pacing", "full", "--max-frame-latency", "2", "--warmup", "125",
                    "--frames", "260", "--user-dir", str(user), "--profile", str(folder / "Profile.json"),
                    "--recent-projects", str(folder / "recent.json"), "--perf-report", str(folder / "perf.json"),
                    "--frame-log", str(folder / "frame.csv")]
            print(f"Pair {pair + 1} of {pairs} · {mode}", flush=True)
            with (folder / "console.log").open("wb") as log:
                subprocess.run(args, check=True, stdout=log, stderr=subprocess.STDOUT, timeout=300)
            if "--play-track" in command:
                with (folder / "console.log").open(errors="replace") as log:
                    playing = next((line.partition("Highway: playing ")[2].strip()
                                    for line in log if "Highway: playing " in line), None)
                if not playing or (track is not None and playing != track):
                    raise ValueError(f"{folder}: failed to verify the same track and chart")
                track = playing
            modes[mode].append(samples(folder, mode == "threaded"))
    results = [summarize(mode, runs) for mode, runs in modes.items()]
    (session / "comparison.json").write_text(json.dumps(results, indent=2) + "\n")
    return results


def main():
    import argparse
    import subprocess

    parser = argparse.ArgumentParser(description="Compare single and threaded rendering with full pacing. "
                                     "Pass the executable and a repeatable gameplay scene after --.")
    parser.add_argument("--output", type=Path, default=Path(".tmp/gpulab"))
    parser.add_argument("--pairs", type=int, default=1)
    parser.add_argument("--settings", type=Path, help="Optional engine user Settings.json to copy")
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    try:
        results = launch(command, args.output, args.pairs, args.settings)
    except (OSError, ValueError, KeyError, subprocess.SubprocessError) as exc:
        parser.exit(1, f"No valid comparison. {exc}\n")
    for row in results:
        print(f"{row['label']} · median frame {row['frame']:.2f} ms · p95 {row['p95']:.2f} ms · "
              f"start to backend recording end {row['submitAge']:.2f} ms")


if __name__ == "__main__":
    main()
