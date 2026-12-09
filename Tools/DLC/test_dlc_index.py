#!/usr/bin/env python3
"""Tests for Assets/DLC/DLCParser.py's handling of chart versions. Run: python3 test_dlc_index.py"""
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path

PARSER = Path(__file__).resolve().parents[2] / "Assets" / "DLC" / "DLCParser.py"
spec = importlib.util.spec_from_file_location("DLCParser", PARSER)
parser = importlib.util.module_from_spec(spec)
spec.loader.exec_module(parser)


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(content if isinstance(content, bytes) else json.dumps(content).encode())


class DlcIndex(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        song = self.root / "Band - Song"
        write(song / "TrackData.txt", {"Title": "Song", "Artist": "Band", "TrackFileName": "song.ogg", "NoteCount": 100, "Charter": "Harmonix"})
        write(song / "NoteData.txt", {"Notes": []})
        write(song / "song.ogg", b"audio")
        write(song / "album.png", b"art")
        write(self.root / "Solo - Alone" / "TrackData.txt", {"Title": "Alone", "Artist": "Solo"})
        write(self.root / "Solo - Alone" / "song.ogg", b"a")

    def tearDown(self):
        self.temp.cleanup()

    def entry(self, folder):
        return next(e for e in parser.scan(str(self.root)) if e["FolderPath"] == folder)

    def test_a_song_without_versions_is_listed_as_before(self):
        entry = self.entry("Band - Song")
        self.assertNotIn("Versions", entry)
        self.assertEqual(entry["FilesInFolder"], ["NoteData.txt", "TrackData.txt", "album.png", "song.ogg"])
        self.assertEqual(entry["Version"], parser.song_version(str(self.root / "Band - Song"), entry["FilesInFolder"]))

    def test_versions_are_part_of_their_song(self):
        before = self.entry("Band - Song")
        version = self.root / "Band - Song" / "Versions" / "sheetmusic"
        write(version / "TrackData.txt", {"Title": "Song", "NoteCount": 80, "Charter": "Harmonix"})
        write(version / "NoteData.txt", {"Notes": []})
        write(version / "score.json", {})
        write(version / ".scratch", b"x")
        # Not versions: the root's own name, a dot-folder, a folder with no chart.
        write(self.root / "Band - Song" / "Versions" / "root" / "TrackData.txt", {})
        write(self.root / "Band - Song" / "Versions" / ".staging" / "TrackData.txt", {})
        write(self.root / "Band - Song" / "Versions" / "empty" / "notes.mid", b"m")

        index = parser.scan(str(self.root))
        self.assertEqual(sorted(e["FolderPath"] for e in index), ["Band - Song", "Solo - Alone"])
        entry = self.entry("Band - Song")
        # The song folder's own files are what an older game downloads: unchanged.
        self.assertEqual(entry["FilesInFolder"], before["FilesInFolder"])
        self.assertEqual(entry["ChartKind"], "original")
        files = ["NoteData.txt", "TrackData.txt", "score.json"]
        self.assertEqual(entry["Versions"], [{"Id": "sheetmusic", "Kind": "sheetmusic", "Charter": "Harmonix", "NoteCount": 80,
                                              "Files": files, "FileSizes": [(version / name).stat().st_size for name in files]}])
        # A version's files are part of what the song is: its hash moves with them.
        self.assertNotEqual(entry["Version"], before["Version"])
        with_version = entry["Version"]
        write(version / "NoteData.txt", {"Notes": [1]})
        self.assertNotEqual(self.entry("Band - Song")["Version"], with_version)
        self.assertEqual(self.entry("Solo - Alone")["Version"], parser.song_version(str(self.root / "Solo - Alone"), ["TrackData.txt", "song.ogg"]))


if __name__ == "__main__":
    unittest.main()
