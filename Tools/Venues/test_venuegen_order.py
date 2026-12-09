#!/usr/bin/env python3
"""Tests for Scene.to_json parent ordering. Run: python3 test_venuegen_order.py"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from venuegen import Scene  # noqa: E402


def names(scene):
    return [e["Name"] for e in scene.to_json()["Entities"]]


class OrderTests(unittest.TestCase):
    def test_valid_order_unchanged(self):
        s = Scene("t")
        a = s.group("A", None)
        s.group("B", a)
        s.group("C", None)
        self.assertEqual(names(s), [e.name for e in s.entities])

    def test_late_reparent_fixed(self):
        s = Scene("t")
        child = s.group("Child", None)
        other = s.group("Other", None)
        late = s.group("Late", None)
        child.parent = late
        late.parent = other
        self.assertEqual(names(s), ["Other", "Late", "Child"])
        self.assertEqual([e.name for e in s.entities], ["Child", "Other", "Late"])

    def test_prefab_parts_stay_with_root(self):
        s = Scene("t")
        child = s.group("Child", None)
        late = s.group("Late", None)
        late.prefab_parts.append({"GUID": "p", "Name": "Part", "Parent": late.guid})
        child.parent = late
        self.assertEqual(names(s), ["Late", "Part", "Child"])


if __name__ == "__main__":
    unittest.main()
