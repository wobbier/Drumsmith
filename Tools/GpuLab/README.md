# Drumsmith GPU dashboard

From the project root run `python3 Tools/GpuLab/dashboard.py` and open
[the dashboard](http://127.0.0.1:4190/). It binds only to loopback. Use
`--port` to choose a different port. The browser refreshes every two seconds.
The sensors show whole-device activity on Linux when the driver exposes AMD
sysfs counters. A dash means that sensor is unavailable.

The sensor timestamp tracks polling. **Last data change** tracks file
updates to notes, replay images, metadata and accepted timings. If the
connection drops, the last results stay on screen with a stale warning.
The page retries automatically and refreshes when the tab regains focus.
It also reloads changed dashboard HTML and keeps the venue and version
in the URL. Reload once if your tab predates this feature.

```sh
python3 Tools/GpuLab/dashboard.py --note 'Comparing shadow passes'
python3 -B -m unittest discover -s Tools/GpuLab
```

## Gameplay timings

The dashboard reads local, ignored files under `.tmp/gpulab/`. For each
editor automation run, collect `--frame-log` as `frame.csv` and copy the
completed `Engine.txt` into the same folder. For example, the first Steel
Mill baseline goes in `runs/steel-before-1/`. Use `steel` or `drive`,
`before` or `after`, and a distinct run number. Move old runs aside before
changing hardware, settings, or shots.

The table pools frames 150–239 to exclude warmup, screenshots and teardown.
A run needs a passed editor script, all 90 frames, finite positive timings
and at least 100 draws per frame. RenderDoc runs and folders with a
non-numeric suffix such as `-warm` are excluded. The p95 column uses the
nearest rank. Lower times are better.

The MacBook session used Havana Editor Release with Vulkan, a separate
profile, Low at a fixed 70% scale, a maximized game view, a fixed simulation
step of 1/60 s and audio off. Both versions used the same sky cache. Each
venue had a warmup per build, then six launches in A B B A A B order.
The shots were `StorySteelMill` / `coop_g_near` and `StoryDriveIn` /
`fallback_foh` with `--story s09-drive-in --story-song 5`.

## RenderDoc

The original and optimized captures live in `.tmp/Captures/RenderDoc/`.
The comparisons use the same original capture replayed with and without
replacement shaders. This isolates shader changes from variation between
launches. The quality check compares presented RGB bytes and all D32
values in the sun atlas. Instrumented pass times are useful for locating
work, while the gameplay table shows separate runs with capture disabled.

The replay panels read `data/session.json` with top-level `device` and
`scene` descriptions plus `steel` and `drive` objects. Each object contains
`frame`, `draws`, `primitives`, `matched` and `passes`. Each pass is
`[label, before_ms, after_ms]` from three replays per version. Only set
`matched` after verifying both color and depth. Put replay exports beside
the JSON as `before.png`, `after.png`, `drive-before.png` and
`drive-after.png`. The server exposes its HTML, the live metrics endpoint,
these images and the optional depth and song files described below. Capture and replay run separately.

Before and After switch the shader replay image and highlight the
corresponding timing and pass columns. An exact match means the two
images look identical.

## Shadow pass

For a second comparison using the optimized shaders as the baseline, use
`runs/shadow-steel-before-1/`, `runs/shadow-steel-after-1/` and the equivalent
`drive` folders. The same gameplay timing filters apply independently.
Optional `data/shadows.json` supplies a text `status` and per-venue
`steel` and `drive` objects. Each has optional `before` and `after` objects
with `draws`, `triangles` and `vertices` (vertex shader invocations).
Set `matched` on the venue only after comparing the D32 shadow maps.

The **Shadow atlas** view loads a 2048 × 2048 little-endian float32 depth
buffer on demand from `shadows-replay/{steel,drive}-paired-{before,after}.raw`
under `.tmp/gpulab/`. The four squares are the near-to-far sun cascades.
The display scales contrast independently per tile. Point at a texel for
the raw depth. The match flag comes from a byte comparison of both full
buffers. The paired GPU capture draws all four cascades twice using the
same poses, instance lists, light and camera. The separate gameplay
benchmarks draw them once per version.

## Additional songs

Register shots in `data/songs.json`. For example, a single entry looks like this.

```json
{"kickstart":{"label":"Kickstart","title":"Kickstart My Heart","venue":"StoryHighway","shot":"Helicopter chase","time":42,"threeBuilds":true}}
```

IDs match `[a-z][a-z0-9_-]{0,39}` and exclude `steel`, `drive` and the
`shadow-` and `lighting-` prefixes. Use the same ID for the `data/shadows.json` object, the
paired depth filenames and the run folders. For a three-build comparison
set `"threeBuilds":true` and populate the following folders under `runs/`.

| Folder | Build |
| --- | --- |
| `kickstart-before-1/` | Original renderer |
| `kickstart-after-1/` | Updated shaders with original shadow geometry |
| `shadow-kickstart-before-1/` | Same shader-only run, linked to the previous folder's files |
| `shadow-kickstart-after-1/` | Updated shaders and shadow geometry |

Increment the suffix for each repetition. Stage 01 compares the first two
rows, stage 02 compares the last two, and **All changes** compares the
first and last. The song comparison shows the overall GPU medians.

Provide separate `data/kickstart-before.png` and `data/kickstart-after.png`
for the gameplay preview. The dashboard falls back to a shared
`data/kickstart-frame.png` when a build's screenshot is unavailable.
Set `"shadows":false` for a shot without mesh shadow draws to hide the
atlas control. An optional per-song `status` in `data/shadows.json`
appears above the shadow measurements.
Set `"standardMatched":true` only after verifying both versions of
`Standard.frag` on the same capture and comparing the RGB output.

## Stage 03 · Materials and particles

Set `"lightingTest":true` on a shot in `data/songs.json`. For Kickstart,
`runs/lighting-kickstart-before-1/` measures the previous shaders with
shadow indexing. `runs/lighting-kickstart-after-1/` adds the lighting and
particle changes. The same frame window and filters apply. Earlier
comparisons remain below the stage 03 table.

The game view waits for both `data/lighting-kickstart-before.png` and
`data/lighting-kickstart-after.png`. Set optional `lightingStatus` for a
progress message. Set `lightingMatched` to true or false only after checking
the RGB output of both versions on the same RenderDoc frame.

## Stage 04 · Trees and vehicles

Enable `geometryTest` on a shot in `data/songs.json` to add another pair of
previews and timings. For example, Kickstart reads
`data/geometry-kickstart-before.png` and `data/geometry-kickstart-after.png`
with runs under `runs/geometry-kickstart-{before,after}-N/`. The preview
switches between this stage, earlier material shots and the shadow atlas
when available. Set `geometryStatus` for the timing summary and
`geometryNote` to describe how the pictures were captured.

For separate RenderDoc counts, add `geometryCounts` with `before` and
`after` objects. Each contains `trees` (submitted triangles), `clipped`
(fully clipped draws), `fragments` (tree fragment invocations) and
`shadows` (all shadow triangles). Count both depth and color for trees.

## Stage 05 · Visibility

Run `python3 Tools/GpuLab/venue_visibility.py` to inventory story, mood
and sequence visibility across the venue levels. The report in
`.tmp/gpulab/VisibilityAudit.md` lists nested conditions, broken animation
bindings and potential hidden objects with tiny scale. Add `--json` to
inspect the individual groups.

Set `visibilityTest` on a shot in `data/songs.json`. For Kickstart, put the
preview images in `data/visibility-kickstart-{before,after}.png` and the
two complete runs in `runs/visibility-kickstart-{before,after}-1/`.
Use identical camera paths and capture start times. Frames 150–239
supply the median submitted triangles, draw calls and GPU time. A single
run per build gives a useful geometry check. Treat small differences in
timing as inconclusive. Use `visibilityStatus` for the setup and
`visibilityNote` for the pixel comparison under the preview.

## Frame pacing

Optional `data/pacing.json` adds a card above the benchmark tables for
matching song IDs. Publish a `status` while measuring and add `modes` as
results arrive. For example, this single row illustrates the format.

```json
{"kickstart":{"status":"Measuring","modes":[{"label":"Single · off","runs":2,"frame":27.12,"p95":31.29,"gpu":24.1,"over":0,"submitAge":4.25}]}}
```

Times are in milliseconds. `frame` and `gpu` are medians, `p95` is the
95th percentile of frame times, and `over` is the percentage of frames
above 33.33 ms. `submitAge` is the median time from frame start to
the end of backend command recording, calculated with
`submit_end_clock_ms[k+1] - frame_start_clock_ms[k]`. bgfx reports that clock
one frame late. The measurement excludes the wait before input polling,
GPU completion, display scanout and input device latency.

For isolated tests, add an optional `experiments` array to the song entry.
Each row has a `label` and two median GPU times in milliseconds, `control`
and `gpu`. Use `experimentNote` on the song to describe the comparison.

### Comparing launch modes on another PC

Use the opt-in Python runner from a test build’s working directory. Pass
the executable and the same repeatable gameplay arguments after `--`.
For example, with a known track at index 0 and the Campaign mod available,

```sh
python3 Tools/GpuLab/pacing.py --pairs 2 -- ./Drumsmith --scene Assets/Example.lvl --play-track 0 --play-version root --venue StoryHighway --story highway-afterlife --story-song 1 --seek 42 --frame-time 0.016666667 --no-audio
```

Track indices depend on the installed library. Check the track and camera
in the first run’s console log. Use a representative song and a fixed
resolution, graphics preset and frame cap. An editor executable also needs
a play script via `--editor-exec`. The script should keep the game playing
through frame 240. Use a test workspace because game content, logs and
game-level Settings.json may still be written in the working directory.

Each pair runs separate processes with full pacing and a two-frame queue
limit, alternating launch order between pairs. The runner checks the actual
render mode and queue limit in the performance reports. Win64 and Linux
support both modes. Native macOS, UWP, headless and Noop force single-thread
rendering, so the comparison will be rejected. The runner keeps its local
logs, comparison.json, separate profiles and scratch engine user directory
under `.tmp/gpulab/pacing-*` or `--output DIR`. Use `--settings FILE` before
`--` to copy engine user Settings.json into that directory for each run.
The results leave the startup mode unchanged.

Before using this in a player-facing launcher, bundle a deterministic
workload independent of DLC and warm both shader caches. Repeat close
results and keep defaults on ties. A first run or a manual retest after
a GPU, driver or graphics settings change avoids repeating this startup
cost every time.
