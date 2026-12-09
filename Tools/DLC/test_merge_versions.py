#!/usr/bin/env python3
"""Tests for merge_versions.py, on a library made in a temp folder. Run: python3 test_merge_versions.py"""
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import merge_versions as mv  # noqa: E402

NOTES = {"Notes": [{"EditorLane": 1, "NoteName": "snare1", "TriggerTime": i * 0.5, "TriggerTimeMS": i * 500} for i in range(60)]}


def song(dlc, name, track, files=None, notes=NOTES, ini=None):
    folder = dlc / name
    folder.mkdir(parents=True)
    if track is not None:
        (folder / "TrackData.txt").write_text(json.dumps(track), encoding="utf-8")
    if notes is not None:
        (folder / "NoteData.txt").write_text(json.dumps(notes), encoding="utf-8")
    if ini is not None:
        (folder / "song.ini").write_text("[song]\r\n" + "".join(f"{k} = {v}\r\n" for k, v in ini.items()), encoding="utf-8")
    for file, content in (files or {}).items():
        (folder / file).write_bytes(content)
    return folder


def library(root):
    dlc = root / "DLC"
    dlc.mkdir()
    # A charter's chart with a sheet-music copy on the same audio.
    song(dlc, "Band - Song (Harmonix)", {"Title": " Song", "Artist": " Band", "Album": "Record", "Year": 2001, "Genre": "Rock", "TrackFileName": "song.ogg",
                                         "AlbumArtFileName": "album.jpg", "AlbumArtPath": "Assets/DLC/x/album.jpg", "NoteCount": 120, "Links": {"Spotify": "https://example.invalid/t/1"}},
         {"song.ogg": b"audio", "drums.ogg": b"drums", "album.jpg": b"cover", "album.jpg.dds": b"cache", "notes.mid": b"mid", "desktop.ini": b"x"}, ini={"name": "Song", "artist": "Band", "charter": "Harmonix"})
    song(dlc, "Band - Song (Harmonix) (sheetmusic)", {"Title": "Song (sheetmusic)", "Artist": "Band", "Album": "Record", "Year": 2001, "TrackFileName": "song.ogg", "AlbumArtFileName": "album.jpg"},
         {"song.ogg": b"audio", "drums.ogg": b"drums", "album.jpg": b"cover", "notes.mid": b"mid from the tab", "score.json": b"{}", "score-report.md": b"ok"},
         ini={"name": "Song (sheetmusic)", "artist": "Band", "charter": "Harmonix"})
    (dlc / "Band - Song (Harmonix).songsterr.json").write_text("{}")
    # A generated chart beside the legacy folder its audio came from.
    song(dlc, "Act - Tune (ChartGen)", {"Title": "Tune (ChartGen)", "Artist": "Act", "Album": "", "Year": 0, "Genre": "Pop", "TrackFileName": "song.ogg", "AlbumArtFileName": "album.png", "DLCSource": "DS"},
         {"song.ogg": b"backing", "drums.ogg": b"stem", "album.png": b"placeholder", "notes.mid": b"mid", "chartgen.json": json.dumps({"cover": "placeholder"}).encode()},
         ini={"name": "Tune (ChartGen)", "artist": "Act", "charter": "ChartGen"})
    song(dlc, "Act - Tune", {"Title": "Tune", "Artist": "Act", "Album": "First", "Year": 1999, "Genre": "Punk", "TrackFileName": "Tune.mp3", "AlbumArtFileName": "Album.jpg"},
         {"Tune.mp3": b"mix", "Album.jpg": b"real cover"}, notes={"Notes": []})
    (dlc / "Act - Tune (ChartGen).songsterr.json").write_text("{}")
    # A charter's chart, a generated one with its own audio, and a legacy folder.
    song(dlc, "Trio - Piece (Harmonix)", {"Title": "Piece", "Artist": "Trio", "TrackFileName": "song.ogg", "AlbumArtFileName": "album.png"},
         {"song.ogg": b"original audio", "album.png": b"art", "notes.mid": b"mid"}, ini={"name": "Piece", "artist": "Trio", "charter": "Harmonix"})
    song(dlc, "Trio - Piece (ChartGen)", {"Title": "Piece (ChartGen)", "Artist": "Trio", "TrackFileName": "song.ogg", "AlbumArtFileName": "album.png", "Links": {"Spotify": "https://example.invalid/t/3"}},
         {"song.ogg": b"generated audio", "drums.ogg": b"generated stem", "album.png": b"placeholder", "notes.mid": b"mid", "chartgen.json": b"{}"}, ini={"name": "Piece", "artist": "Trio", "charter": "ChartGen"})
    song(dlc, "TrioPiece", {"Title": "Piece", "Artist": "The Trio", "TrackFileName": "Track.mp3"}, {"Track.mp3": b"mix"}, notes={"Notes": []})
    # Two charters' charts of one song: nobody has said which stays.
    song(dlc, "Duo - Number", {"Title": "Number", "Artist": "Duo", "TrackFileName": "song.ogg"}, {"song.ogg": b"a", "notes.mid": b"m"}, ini={"name": "Number", "artist": "Duo", "charter": "Harmonix"})
    song(dlc, "The Duo - Number", {"Title": "Number", "Artist": "The Duo", "TrackFileName": "song.ogg"}, {"song.ogg": b"b", "notes.mid": b"m"}, ini={"name": "Number", "artist": "The Duo", "charter": "Neversoft"})
    # A song by itself, the campaign's stand-ins and a cache folder: none of the tool's business.
    song(dlc, "Solo - Alone", {"Title": "Alone", "Artist": "Solo", "TrackFileName": "song.ogg"}, {"song.ogg": b"a", "notes.mid": b"m"}, ini={"name": "Alone", "artist": "Solo"})
    song(dlc, "Story/Band - Song", {"Title": "Song", "Artist": "Band", "DLCSource": "story-stub", "TrackFileName": "song.ogg"}, {"song.ogg": b"click"})
    song(dlc, ".catalogue/Band - Song", None, {"album.png": b"x"}, notes=None)
    return dlc


class MergeVersions(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.dlc = library(self.root)
        self.overrides = {"join": {}, "retire": {}, "separate": [], "metadata": {}, "name": {}}

    def tearDown(self):
        self.temp.cleanup()

    def plan(self):
        return mv.make_plan(self.dlc, self.overrides)

    def group(self, plan, song):
        return next(g for g in plan["groups"] if g["song"] == song)

    def test_match_name_is_the_games(self):
        self.assertEqual(mv.match_name("Song (sheetmusic)", False), "song")
        self.assertEqual(mv.match_name("Song - Remastered 2011", False), "song")
        self.assertEqual(mv.match_name("Rosa Walton, Hallie Coggins", True), "rosawalton")
        self.assertEqual(mv.match_name("P!nk", True), "pnk")

    def test_plan_groups_and_classifies(self):
        plan = self.plan()
        self.assertEqual(sorted(g["song"] for g in plan["groups"]), ["Act - Tune", "Band - Song (Harmonix)", "Trio - Piece (Harmonix)"])
        self.assertTrue(all(g["status"] == "merge" for g in plan["groups"]))
        # The legacy folder with a name of its own isn't found by name: it needs a join.
        self.assertNotIn("TrioPiece", self.group(plan, "Trio - Piece (Harmonix)")["folders"])

        sheet = self.group(plan, "Band - Song (Harmonix)")
        self.assertEqual(sheet["root"]["folder"], "Band - Song (Harmonix)")
        self.assertEqual([v["id"] for v in sheet["versions"]], ["sheetmusic"])
        version = sheet["versions"][0]
        # Its audio and cover are the root's byte for byte: they stay out of the version.
        self.assertEqual(sorted(version["same_as_root"]), ["album.jpg", "drums.ogg", "song.ogg"])
        self.assertEqual(sorted(version["files"]), ["NoteData.txt", "TrackData.txt", "notes.mid", "score-report.md", "score.json", "song.ini"])
        self.assertEqual(version["own_audio"], [])
        self.assertEqual(version["track_data"]["Title"], "Song")
        self.assertEqual(version["track_data"]["ChartKind"], "sheetmusic")
        self.assertEqual(version["track_data"]["FormerKeys"], ["Band - Song (Harmonix) (sheetmusic)"])
        root = sheet["root"]["track_data"]
        self.assertEqual((root["Title"], root["Artist"]), ("Song", "Band"))
        self.assertEqual(root["ChartKind"], "original")
        self.assertEqual(root["Charter"], "Harmonix")
        self.assertEqual(root["NoteCount"], 60)
        self.assertNotIn("AlbumArtPath", root)
        self.assertNotIn("FormerKeys", root)

    def test_generated_root_takes_the_legacy_cover_and_details(self):
        group = self.group(self.plan(), "Act - Tune")
        self.assertEqual(group["root"]["folder"], "Act - Tune (ChartGen)")
        self.assertEqual(group["root"]["new_name"], "Act - Tune")
        self.assertEqual([r["folder"] for r in group["retired"]], ["Act - Tune"])
        track = group["root"]["track_data"]
        self.assertEqual(track["Title"], "Tune")
        # Empty fields are filled from the legacy folder; the ones the chart's file has stand.
        self.assertEqual((track["Album"], track["Year"], track["Genre"]), ("First", 1999, "Pop"))
        self.assertEqual(group["fields"]["Genre"]["others"], {"Act - Tune": "Punk"})
        self.assertEqual(track["AlbumArtFileName"], "album.jpg")
        self.assertEqual(group["art"]["from"], "Act - Tune")
        self.assertEqual(track["FormerKeys"], ["Act - Tune (ChartGen)"])
        # The retired folder had the name the song has now: nothing to move.
        self.assertNotIn("RetiredKeys", track)
        self.assertEqual(group["tab"], {"from": "Act - Tune (ChartGen).songsterr.json", "to": "Act - Tune.songsterr.json"})

    def test_overrides_join_retire_and_set_fields(self):
        self.overrides["join"] = {"TrioPiece": "Trio - Piece (Harmonix)", "The Duo - Number": "Duo - Number"}
        plan = self.plan()
        duo = self.group(plan, "Duo - Number")
        self.assertEqual(duo["status"], "needs-decision")
        with self.assertRaises(SystemExit):
            mv.apply_plan(plan, self.root / "backup", log=lambda _: None)

        self.overrides["retire"] = {"The Duo - Number": "the other charter's"}
        self.overrides["metadata"] = {"Trio - Piece (Harmonix)": {"Year": 1984}}
        plan = self.plan()
        self.assertEqual(self.group(plan, "Duo - Number")["status"], "merge")
        trio = self.group(plan, "Trio - Piece (Harmonix)")
        self.assertEqual(sorted(r["folder"] for r in trio["retired"]), ["TrioPiece"])
        version = trio["versions"][0]
        self.assertEqual(version["id"], "chartgen")
        self.assertEqual(sorted(version["own_audio"]), ["drums.ogg", "song.ogg"])
        self.assertIn("album.png", version["dropped"])
        track = trio["root"]["track_data"]
        self.assertEqual(track["Year"], 1984)
        self.assertEqual(track["Links"], {"Spotify": "https://example.invalid/t/3"})
        self.assertEqual(track["RetiredKeys"], ["TrioPiece"])

    def test_apply_moves_nothing_away_and_undo_puts_it_back(self):
        self.overrides["join"] = {"TrioPiece": "Trio - Piece (Harmonix)"}
        before = sorted(p.relative_to(self.dlc).as_posix() for p in self.dlc.rglob("*") if p.is_file())
        plan = self.plan()
        backup = mv.apply_plan(plan, self.root / "backup", log=lambda _: None)

        names = sorted(p.name for p in self.dlc.iterdir())
        self.assertEqual(names, [".catalogue", "Act - Tune", "Act - Tune.songsterr.json", "Band - Song (Harmonix)", "Band - Song (Harmonix).songsterr.json",
                                 "Duo - Number", "Solo - Alone", "Story", "The Duo - Number", "Trio - Piece (Harmonix)"])
        self.assertFalse((self.dlc / mv.STAGING).exists())
        # Every old folder is in the backup, whole.
        for name in ["Act - Tune", "Act - Tune (ChartGen)", "Band - Song (Harmonix)", "Band - Song (Harmonix) (sheetmusic)", "Trio - Piece (ChartGen)", "Trio - Piece (Harmonix)", "TrioPiece"]:
            self.assertTrue((backup / name / "TrackData.txt").is_file(), name)
        self.assertEqual((backup / "Act - Tune" / "Tune.mp3").read_bytes(), b"mix")

        merged = self.dlc / "Band - Song (Harmonix)"
        self.assertEqual(sorted(p.name for p in (merged / "Versions" / "sheetmusic").iterdir()), ["NoteData.txt", "TrackData.txt", "notes.mid", "score-report.md", "score.json", "song.ini"])
        self.assertEqual((merged / "Versions" / "sheetmusic" / "notes.mid").read_bytes(), b"mid from the tab")
        self.assertEqual((merged / "song.ogg").read_bytes(), b"audio")
        self.assertEqual(json.loads((merged / "TrackData.txt").read_text())["Title"], "Song")
        self.assertEqual(mv.verify_song(merged), [])

        tune = self.dlc / "Act - Tune"
        self.assertEqual((tune / "album.jpg").read_bytes(), b"real cover")
        self.assertFalse((tune / "album.png").exists())
        self.assertEqual((tune / "song.ogg").read_bytes(), b"backing")
        self.assertFalse((tune / "Versions").exists())

        piece = self.dlc / "Trio - Piece (Harmonix)" / "Versions" / "chartgen"
        self.assertEqual((piece / "song.ogg").read_bytes(), b"generated audio")
        self.assertFalse((piece / "album.png").exists())

        # A second plan finds nothing left to merge.
        self.assertEqual(self.plan()["groups"], [])

        mv.undo(backup, log=lambda _: None)
        after = sorted(p.relative_to(self.dlc).as_posix() for p in self.dlc.rglob("*") if p.is_file())
        self.assertEqual(after, before)
        self.assertTrue((backup / "_merged" / "Act - Tune" / "TrackData.txt").is_file())

    def test_apply_refuses_a_plan_made_for_other_files(self):
        plan = self.plan()
        (self.dlc / "Band - Song (Harmonix)" / "extra.txt").write_text("new")
        with self.assertRaises(SystemExit):
            mv.apply_plan(plan, self.root / "backup", log=lambda _: None)
        self.assertTrue((self.dlc / "Band - Song (Harmonix) (sheetmusic)").is_dir())

    def test_report_names_every_song(self):
        report = mv.plan_report(self.plan())
        for name in ["Band - Song (Harmonix)", "Act - Tune", "Versions/sheetmusic", "retired `Act - Tune`"]:
            self.assertIn(name, report)


if __name__ == "__main__":
    unittest.main()
