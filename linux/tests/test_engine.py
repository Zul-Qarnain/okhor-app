"""Headless tests for the IBus engine core (linux/okhor_engine.py)
plus component-XML validity. These run without IBus/gi: they
drive the real libokhor.so through ctypes, exactly as the IBus
engine does. Run:

    OKHOR_LIB=/path/to/libokhor.so python3 -m unittest discover -s linux/tests

or via `make`-style: python3 linux/tests/test_engine.py [lib]
"""
import os
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

_HERE = os.path.dirname(os.path.abspath(__file__))
_ROOT = os.path.dirname(os.path.dirname(_HERE))
sys.path.insert(0, os.path.join(_ROOT, "linux"))

from okhor_engine import EngineCore  # noqa: E402

_LIB = (os.environ.get("OKHOR_LIB")
        or (sys.argv[1] if len(sys.argv) > 1 and sys.argv[1].endswith(".so") else None)
        or os.path.join(_ROOT, "bridge", "libokhor.so"))


def type_word(core, word):
    r = None
    for ch in word:
        r = core.handle_key(ch)
    return r


class TestEngineCore(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not os.path.exists(_LIB):
            raise unittest.SkipTest(f"libokhor.so missing at {_LIB}")

    def make(self, userdict=None):
        return EngineCore(_LIB, userdict_path=userdict)

    def test_ami_preedit(self):
        c = self.make()
        r = type_word(c, "ami")
        self.assertTrue(r["consumed"])
        self.assertEqual(r["preedit"], "আমি")
        self.assertIn("আমি", r["candidates"])
        c.close()

    def test_space_commits_and_learns(self):
        with tempfile.TemporaryDirectory() as d:
            ud = os.path.join(d, "userdict.tsv")
            c = self.make(ud)
            type_word(c, "bhalo")
            r = c.handle_key("space")
            self.assertEqual(r["commit"], "ভালো")
            self.assertEqual(r["preedit"], "")
            c.close()
            # learned pair persisted and reloads ranking-first
            c2 = self.make(ud)
            type_word(c2, "bhalo")
            self.assertEqual(c2.candidates()[0], "ভালো")
            c2.close()

    def test_digit_pick(self):
        c = self.make()
        type_word(c, "ami")
        cands = c.candidates()
        self.assertGreaterEqual(len(cands), 2)
        r = c.handle_key("2")
        self.assertEqual(r["commit"], cands[1])
        c.close()

    def test_backspace_and_escape(self):
        c = self.make()
        type_word(c, "ami")
        r = c.handle_key("backspace")
        self.assertEqual(c.input_text(), "am")
        self.assertTrue(r["consumed"])
        r = c.handle_key("escape")
        self.assertEqual(c.input_text(), "")
        self.assertEqual(r["preedit"], "")
        c.close()

    def test_layout_switch_keeps_input(self):
        c = self.make()
        type_word(c, "ami")
        c.set_layout(1)  # probhat
        self.assertEqual(c.input_text(), "ami")
        self.assertEqual(c.layout_idx, 1)
        c.close()

    def test_capitalized_names_any_case(self):
        # v0.5.1 regression: sentence-case/all-caps typing must
        # commit the dictionary word, never the raw scheme
        # capital phonemes (ষিহাব, আমড়) or replacement glyphs.
        cases = [
            ("mohammad", "মোহাম্মদ"), ("Mohammad", "মোহাম্মদ"),
            ("MOHAMMAD", "মোহাম্মদ"),
            ("shihab", "শিহাব"), ("Shihab", "শিহাব"), ("SHIHAB", "শিহাব"),
            ("hossain", "হোসাইন"), ("Hossain", "হোসাইন"),
            ("HOSSAIN", "হোসাইন"),
            ("amar", "আমার"), ("Amar", "আমার"), ("AMAR", "আমার"),
        ]
        for typed, expected in cases:
            c = self.make()
            r = type_word(c, typed)
            self.assertEqual(r["preedit"], expected, typed)
            self.assertEqual(c.candidates()[0], expected, typed)
            for text in [r["preedit"]] + c.candidates():
                self.assertNotIn("\ufffd", text)
                self.assertFalse(
                    any(0xE000 <= ord(ch) <= 0xF8FF for ch in text), text)
            r2 = c.handle_key("space")
            self.assertEqual(r2["commit"], expected, typed)
            c.close()

    def test_full_name_sentence(self):
        c = self.make()
        r = None
        for ch in "Amar nam Mohammad Shihab Hossain":
            r = c.handle_key(ch)
        self.assertEqual(r["preedit"], "আমার নাম মোহাম্মদ শিহাব হোসাইন")
        c.close()

    def test_not_composing_space_passes_through(self):
        c = self.make()
        r = c.handle_key("space")
        self.assertFalse(r["consumed"])
        self.assertIsNone(r["commit"])
        c.close()


class TestComponentXml(unittest.TestCase):
    def test_component_valid(self):
        tree = ET.parse(os.path.join(_ROOT, "linux", "okhor.xml"))
        root = tree.getroot()
        self.assertEqual(root.tag, "component")
        engine = root.find("./engines/engine")
        self.assertIsNotNone(engine)
        self.assertEqual(engine.findtext("name"), "okhor")
        self.assertEqual(engine.findtext("language"), "bn")
        self.assertTrue(root.findtext("exec"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
