#!/usr/bin/env python3
"""Okhor IBus engine: a system-wide Bangla input method for
Linux desktops using IBus (GNOME/KDE and most other desktops).

Thin shell over okhor_engine.EngineCore (libokhor C ABI):
letters feed the engine and show as preedit with a candidate
lookup table; Space/Enter commit the top candidate (and
learn it); keys 1-9 pick a candidate while composing;
Backspace edits the raw input; Escape abandons the word.
Layout switches from the engine property in the IBus panel
(it cycles Avro Phonetic -> Probhat -> National -> Munir
Optima -> Avro Easy -> Bornona).

Requires python3-gi + IBus at runtime (present on a desktop
with IBus installed). Importing this module without gi
raises ImportError by design: the headless tests cover
okhor_engine.py instead, which needs no gi.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import gi
gi.require_version("IBus", "1.0")
from gi.repository import IBus, GObject  # noqa: E402

from okhor_engine import EngineCore, LAYOUTS  # noqa: E402

_HERE = os.path.dirname(os.path.abspath(__file__))
_LIB_CANDIDATES = [
    os.environ.get("OKHOR_LIB", ""),
    os.path.join(_HERE, "libokhor.so"),
    os.path.join(_HERE, "..", "bridge", "libokhor.so"),
    "/usr/lib/libokhor.so",
    os.path.expanduser("~/.local/share/okhor/libokhor.so"),
]
_USERDICT = os.path.join(
    os.environ.get("XDG_DATA_HOME", os.path.expanduser("~/.local/share")),
    "okhor", "userdict.tsv")


def _load_core(layout="phonetic"):
    for path in _LIB_CANDIDATES:
        if path and os.path.exists(path):
            return EngineCore(path, layout=layout, userdict_path=_USERDICT)
    raise RuntimeError(
        "libokhor.so not found; run linux/install-linux.sh first")


class OkhorEngine(IBus.Engine):
    def __init__(self):
        super().__init__()
        self.core = _load_core()
        self._prop_layout = IBus.Property.new(
            "layout", IBus.PropType.NORMAL,
            IBus.Text.new_from_string(
                "Layout: " + LAYOUTS[self.core.layout_idx][1]),
            "", "", True, True, True, None)
        self.connect("candidate-selected", self._on_candidate_selected)

    # -- IBus callbacks -------------------------------------------------
    def do_focus_in(self):
        self.register_properties([self._prop_layout])

    def do_focus_out(self):
        self._reset_ui()

    def do_property_activate(self, prop_name, prop_state):
        if prop_name == "layout":
            self.core.cycle_layout()
            self._prop_layout.set_label(IBus.Text.new_from_string(
                "Layout: " + LAYOUTS[self.core.layout_idx][1]))
            self.update_property(self._prop_layout)
            self._refresh()

    def do_process_key_event(self, keyval, keycode, state):
        if state & (IBus.ModifierType.CONTROL_MASK
                    | IBus.ModifierType.MOD1_MASK):
            return False  # leave shortcuts (Ctrl+C etc.) alone
        key = None
        if keyval == IBus.KEY_backspace:
            key = ("delete_word" if state & IBus.ModifierType.CONTROL_MASK
                   else "backspace")
        elif keyval == IBus.KEY_space:
            key = "space"
        elif keyval in (IBus.KEY_Return, IBus.KEY_KP_Enter):
            key = "enter"
        elif keyval == IBus.KEY_Escape:
            key = "escape"
        else:
            uchar = IBus.keyval_to_unicode(keyval)
            if uchar:
                key = chr(uchar)
        if key is None:
            return False
        r = self.core.handle_key(key)
        if not r["consumed"]:
            return False
        if r["commit"] is not None:
            self.commit_text(IBus.Text.new_from_string(r["commit"]))
        self._refresh(r)
        return True

    # -- helpers ---------------------------------------------------------
    def _on_candidate_selected(self, table, index, cursor_pos):
        r = self.core.handle_key(str(index + 1))
        if r["commit"] is not None:
            self.commit_text(IBus.Text.new_from_string(r["commit"]))
        self._refresh(r)

    def _reset_ui(self):
        self.hide_preedit_text()
        self.hide_aux_text()
        self.hide_lookup_table()

    def _refresh(self, r=None):
        if r is None:
            r = {"preedit": self.core.composition()
                 if self.core.input_text() else "",
                 "candidates": self.core.candidates()}
        if r["preedit"]:
            text = IBus.Text.new_from_string(r["preedit"])
            text.setunderline(IBus.AttrUnderline.SINGLE)
            self.update_preedit_text(text, r["preedit"].__len__(), True)
        else:
            self.hide_preedit_text()
        if r["candidates"]:
            table = IBus.LookupTable.new(len(r["candidates"]), 0, True, True)
            for cand in r["candidates"]:
                table.append_candidate(IBus.Text.new_from_string(cand))
            self.update_lookup_table(table, True)
        else:
            self.hide_lookup_table()
        self.hide_aux_text()


class OkhorFactory(IBus.Factory):
    def __init__(self, bus, *args):
        super().__init__(bus, *args)
        self._bus = bus

    def do_create_engine(self, engine_name):
        return OkhorEngine()


def main():
    IBus.init()
    bus = IBus.Bus()
    bus.request_name("org.freedesktop.IBus.Okhora", 0)
    factory = OkhorFactory(bus)
    factory.add_engine("okhor", None, "Okhor Bangla")
    bus.connect("disconnected", lambda b: IBus.quit())
    IBus.main()


if __name__ == "__main__":
    main()
