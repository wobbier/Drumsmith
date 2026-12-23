import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import pacing


class PacingTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.path = Path(temp.name)

    def write_run(self, folder, threaded, end=241):
        (folder / "perf.json").write_text(json.dumps({
            "Renderer": {"Threaded": threaded, "MaxFrameLatency": 2}}))
        rows = ["frame,frame_ms,gpu_ms,draws,pacing_delay_ms,frame_start_clock_ms,submit_end_clock_ms"]
        for i in range(150, end):
            # A submit timestamp describes the preceding frame.
            rows.append(f"{i},{40 if i >= 235 else 20},16,120,5,{i*20},{(i-1)*20+9}")
        (folder / "frame.csv").write_text("\n".join(rows) + "\n")

    def test_backend_delay_and_threshold(self):
        self.write_run(self.path, True)
        result = pacing.summarize("threaded", [pacing.samples(self.path, True)])
        self.assertEqual(result["count"], 90)
        self.assertEqual(result["submitAge"], 9)
        self.assertEqual(result["p95"], 40)
        self.assertAlmostEqual(result["over"], 500 / 90)

    def test_reject_incomplete_or_unsupported_modes(self):
        self.write_run(self.path, False, end=240)
        with self.assertRaisesRegex(ValueError, "incomplete"):
            pacing.samples(self.path, False)
        with self.assertRaisesRegex(ValueError, "not applied"):
            pacing.samples(self.path, True)
        with self.assertRaisesRegex(ValueError, "conflicts"):
            pacing.launch(["game", "--no-threads"], self.path)

    def test_launch_keeps_pacing_fixed_and_reverses_order(self):
        order = []

        def fake_game(args, **kwargs):
            threaded = "--render-thread" in args
            self.assertEqual(args[args.index("--frame-pacing") + 1], "full")
            self.assertEqual("--no-render-thread" in args, not threaded)
            order.append(threaded)
            self.write_run(Path(args[args.index("--perf-report") + 1]).parent, threaded)
            kwargs["stdout"].write(b"Highway: playing expected track\n")

        with patch("subprocess.run", side_effect=fake_game), contextlib.redirect_stdout(io.StringIO()):
            result = pacing.launch(["game", "--play-track", "0"], self.path, pairs=2)
        self.assertEqual(order, [False, True, True, False])
        self.assertEqual([row["runs"] for row in result], [2, 2])
