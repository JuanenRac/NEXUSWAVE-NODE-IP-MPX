"""NEXUSWAVE-NODE-IP-MPX - every panel text exists in the eight languages.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
"""
import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class PanelTextTest(unittest.TestCase):
    def test_languages(self):
        source = (ROOT / "panel" / "text.js").read_text(encoding="utf-8")
        table = json.loads(source.split("const TEXTS = ", 1)[1].strip().rstrip(";"))
        self.assertEqual(sorted(table), sorted(["en", "es", "de", "fr", "it", "ja", "zh", "pt"]))
        for language, texts in table.items():
            self.assertEqual(set(texts), set(table["en"]), language)
            self.assertTrue(all(texts.values()), language)


if __name__ == "__main__":
    unittest.main()
