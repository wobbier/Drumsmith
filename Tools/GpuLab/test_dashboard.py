import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import dashboard


class TimingTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        location = patch.object(dashboard, "LAB", Path(tmp.name))
        location.start()
        self.addCleanup(location.stop)
        data = patch.object(dashboard, "DATA", dashboard.LAB / "data")
        data.start()
        self.addCleanup(data.stop)
        dashboard.DATA.mkdir()

    def run_log(self, name, *, frames=range(140, 250), gpu=10, log="[editor-exec] PASSED",
                prefix="", scene="steel", version="before", triangles=None):
        folder = dashboard.LAB / "runs" / (prefix + scene + "-" + version + "-" + name)
        folder.mkdir(parents=True)
        (folder / "Engine.txt").write_text(log)
        with (folder / "frame.csv").open("w") as output:
            print("frame,frame_ms,gpu_ms,draws" + (",triangles" if triangles is not None else ""), file=output)
            for frame in frames:
                ms = frame - 149 if 150 <= frame < 240 else 1000
                counts = "950" if triangles is None else f"{950 + ms},{triangles + ms}"
                print(f"{frame},{ms},{gpu},{counts}", file=output)

    def test_pooled_window(self):
        self.run_log("1")
        self.run_log("2", gpu=12)
        self.run_log("warm", gpu=70)
        self.run_log("3-bad", gpu=70)
        self.assertEqual(dashboard.timings("steel", "before"),
                         dict(count=180, gpu=11, frame=45.5, p95=86))
        self.assertIsNone(dashboard.timings("steel", "after"))

    def test_omits_incomplete_or_instrumented_runs(self):
        self.run_log("1", log="[RenderDoc] Loaded\n[editor-exec] PASSED")
        self.run_log("2", frames=range(150, 239))
        self.run_log("3", log="[editor-exec] FAILED")
        self.run_log("4", gpu="NaN")
        self.run_log("5", frames=[150] * 90)
        self.assertIsNone(dashboard.timings("steel", "before"))

    def test_separate_shadows_and_latest_data(self):
        self.run_log("1")
        self.run_log("1", prefix="shadow-", gpu=8)
        with patch.object(dashboard, "telemetry", return_value={}):
            initial = json.loads(dashboard.state())
            self.assertNotIn("shadows", initial)
            self.assertEqual(initial["runs"]["steel"][0]["gpu"], 10)
            self.assertEqual(initial["shadowRuns"]["steel"][0]["gpu"], 8)
            self.assertEqual(initial["shadowRuns"]["drive"], [None, None])
            self.assertEqual(initial["htmlVersion"], dashboard.html_version(dashboard.HTML.read_bytes()))
            shadows = dashboard.DATA / "shadows.json"
            shadows.write_text('{"steel":{"before":{"vertices":123}}}')
            changed = int(initial["updatedAt"]) + 10
            os.utime(shadows, (changed, changed))
            current = json.loads(dashboard.state())
            self.assertEqual(current["shadows"]["steel"]["before"]["vertices"], 123)
            self.assertEqual(current["updatedAt"], changed)

    def test_open_tab_picks_up_changed_files_for_same_run(self):
        self.run_log("1")
        folder = dashboard.LAB / "runs/steel-before-1"
        self.assertEqual(dashboard.timings("steel", "before")["gpu"], 10)
        csv = folder / "frame.csv"
        csv.write_text(csv.read_text().replace(",10,950", ",8,950"))
        self.assertEqual(dashboard.timings("steel", "before")["gpu"], 8)
        (folder / "Engine.txt").write_text("[editor-exec] FAILED")
        self.assertIsNone(dashboard.timings("steel", "before"))

    def test_song_allowlist_and_independent_benchmarks(self):
        self.run_log("1", scene="kickstart", prefix="shadow-", gpu=9)
        self.run_log("1", scene="kickstart", gpu=11)
        config = {"kickstart": {"title": "Kickstart My Heart"}, "freebird": {"shadows": False}}
        invalid = ("steel", "drive", "shadow-steel", "lighting-kickstart", "geometry-kickstart", "visibility-kickstart",
                   "../escape", "wild*", "x/y", "x" * 41)
        (dashboard.DATA / "songs.json").write_text(json.dumps({**config, **dict.fromkeys(invalid, {})}))
        previews = {"kickstart-frame", "kickstart-before", "kickstart-after"}
        for image in previews | {"unknown-frame", "unknown-before"}:
            (dashboard.DATA / (image + ".png")).touch()
        path = dashboard.atlas_path("kickstart-paired-after")
        path.parent.mkdir()
        with path.open("wb") as depth:
            depth.truncate(dashboard.ATLAS_BYTES)
        with patch.object(dashboard, "telemetry", return_value={}):
            current = json.loads(dashboard.state())
        self.assertEqual(current["songs"], config)
        self.assertEqual(set(current["images"]), previews)
        self.assertEqual(list(current["atlases"]), ["kickstart-paired-after"])
        self.assertEqual(current["runs"]["kickstart"][0]["gpu"], 11)
        self.assertEqual(current["shadowRuns"]["kickstart"][0]["gpu"], 9)
        self.assertEqual(current["shadowRuns"]["freebird"], [None, None])

    @patch.object(dashboard, "telemetry", return_value={})
    def test_pacing_progress_and_results_leave_benchmarks_unchanged(self, _):
        (dashboard.DATA / "songs.json").write_text('{"kickstart":{"lightingTest":true}}')
        self.run_log("1", scene="kickstart", prefix="lighting-")
        initial = json.loads(dashboard.state())
        self.assertNotIn("pacing", initial)
        path = dashboard.DATA / "pacing.json"
        progress = {"kickstart": {"status": "Measuring"}}
        path.write_text(json.dumps(progress))
        self.assertEqual(json.loads(dashboard.state())["pacing"], progress)
        mode = dict(label="Single · off", runs=2, frame=27.12, p95=31.29, gpu=24.1, over=0, submitAge=4.25)
        progress["kickstart"]["modes"] = [mode]
        path.write_text(json.dumps(progress))
        changed = int(initial["updatedAt"]) + 10
        os.utime(path, (changed, changed))
        current = json.loads(dashboard.state())
        self.assertEqual(current["updatedAt"], changed)
        self.assertEqual(current["pacing"], progress)
        for key in ("lightingRuns", "runs", "shadowRuns", "images"):
            self.assertEqual(current[key], initial[key])

    @patch.object(dashboard, "telemetry", return_value={})
    def test_lighting_requires_opt_in_and_uses_separate_runs(self, _):
        shot = {"lightingTest": True, "lightingStatus": "Measuring", "lightingMatched": False}
        config = dashboard.DATA / "songs.json"
        config.write_text(json.dumps({"kickstart": shot, "freebird": {}}))
        for name in ("lighting-kickstart-before", "lighting-kickstart-after", "lighting-freebird-after"):
            (dashboard.DATA / (name + ".png")).touch()
        self.run_log("1", scene="kickstart", prefix="shadow-", gpu=11)
        self.run_log("1", scene="kickstart", prefix="lighting-", gpu=9)
        self.run_log("1", scene="kickstart", prefix="lighting-", version="after", gpu=8)
        self.run_log("2", scene="kickstart", prefix="lighting-", version="after", frames=range(150, 239))
        current = json.loads(dashboard.state())
        self.assertEqual(current["songs"]["kickstart"], shot)
        self.assertEqual(set(current["images"]), {"lighting-kickstart-before", "lighting-kickstart-after"})
        self.assertEqual(list(current["lightingRuns"]), ["kickstart"])
        self.assertEqual([(r["gpu"], r["count"]) for r in current["lightingRuns"]["kickstart"]], [(9, 90), (8, 90)])
        self.assertEqual(current["shadowRuns"]["kickstart"][0]["gpu"], 11)
        config.write_text('{"kickstart":{"lightingTest":false}}')
        disabled = json.loads(dashboard.state())
        self.assertEqual(disabled["lightingRuns"], {})
        self.assertEqual(disabled["images"], {})

    @patch.object(dashboard, "telemetry", return_value={})
    def test_geometry_uses_its_own_captures_and_timings(self, _):
        shot = {"lightingTest": True, "geometryTest": True, "geometryStatus": "Ready"}
        (dashboard.DATA / "songs.json").write_text(json.dumps({"kickstart": shot, "freebird": {}}))
        for name in ("lighting-kickstart-before", "geometry-kickstart-before", "geometry-freebird-after"):
            (dashboard.DATA / (name + ".png")).touch()
        self.run_log("1", scene="kickstart", prefix="lighting-", gpu=17)
        self.run_log("1", scene="kickstart", prefix="geometry-", gpu=16)
        self.run_log("1", scene="kickstart", prefix="geometry-", version="after", gpu=13)
        self.run_log("1", scene="freebird", prefix="geometry-", gpu=2)
        current = json.loads(dashboard.state())
        self.assertEqual(set(current["images"]), {"lighting-kickstart-before", "geometry-kickstart-before"})
        self.assertEqual(list(current["geometryRuns"]), ["kickstart"])
        self.assertEqual([r["gpu"] for r in current["geometryRuns"]["kickstart"]], [16, 13])
        self.assertEqual(current["lightingRuns"]["kickstart"][0]["gpu"], 17)

    @patch.object(dashboard, "telemetry", return_value={})
    def test_visibility_requires_opt_in_and_matches_one_window_per_build(self, _):
        shot = {"geometryTest": True, "visibilityTest": True, "visibilityStatus": "Measuring"}
        config = {"kickstart": shot, "freebird": {"visibilityTest": True}, "clouds": {"visibilityTest": "true"}}
        (dashboard.DATA / "songs.json").write_text(json.dumps(config))
        for name in ("visibility-kickstart-before", "visibility-kickstart-after", "visibility-clouds-before"):
            (dashboard.DATA / (name + ".png")).touch()
        self.run_log("1", scene="kickstart", prefix="geometry-", gpu=17)
        self.run_log("1", scene="kickstart", prefix="visibility-", gpu=14, triangles=5000)
        self.run_log("2", scene="kickstart", prefix="visibility-", gpu=50, triangles=10000)
        self.run_log("1", scene="kickstart", prefix="visibility-", version="after", gpu=11, triangles=2500)
        self.run_log("1", scene="freebird", prefix="visibility-")
        self.run_log("1", scene="freebird", prefix="visibility-", version="after", triangles=5000, frames=range(150, 239))
        current = json.loads(dashboard.state())
        self.assertEqual(set(current["images"]), {"visibility-kickstart-before", "visibility-kickstart-after"})
        self.assertEqual(set(current["visibilityRuns"]), {"kickstart", "freebird"})
        self.assertEqual(current["visibilityRuns"]["freebird"], [None, None])
        self.assertEqual(current["geometryRuns"]["kickstart"][0]["gpu"], 17)
        self.assertEqual(current["visibilityRuns"]["kickstart"], [
            dict(count=90, gpu=14, frame=45.5, p95=86, triangles=5045.5, draws=995.5),
            dict(count=90, gpu=11, frame=45.5, p95=86, triangles=2545.5, draws=995.5)])

    def test_only_complete_known_depth_buffers_are_published(self):
        path = dashboard.atlas_path("drive-paired-before")
        path.parent.mkdir()
        path.write_bytes(b"partial")
        with patch.object(dashboard, "telemetry", return_value={}):
            self.assertEqual(json.loads(dashboard.state())["atlases"], {})
            for file in (path, path.with_name("unrelated.raw")):
                with file.open("wb") as depth:
                    depth.truncate(dashboard.ATLAS_BYTES)
            self.assertEqual(list(json.loads(dashboard.state())["atlases"]), ["drive-paired-before"])

    def test_sensor_refresh_does_not_advance_session(self):
        events = dashboard.DATA / "events.log"
        events.write_text("03:44:02 Waiting for a capture.\n")
        os.utime(events, (1234, 1234))
        with patch.object(dashboard, "telemetry", return_value={}), patch("dashboard.time.time", side_effect=[2000, 2002]):
            first, second = json.loads(dashboard.state()), json.loads(dashboard.state())
        self.assertEqual(second["events"], ["03:44:02 Waiting for a capture."])
        self.assertEqual((first["updatedAt"], second["updatedAt"]), (1234, 1234))
        self.assertEqual((first["sampledAt"], second["sampledAt"]), (2000, 2002))
