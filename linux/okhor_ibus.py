#!/usr/bin/env python3
"""Okhor IBus engine: a system-wide Bangla input method for
Linux desktops using IBus (GNOME/KDE and most other desktops).

Thin shell over okhor_engine.EngineCore (libokhor C ABI),
matching OpenBangla Keyboard's IBus behaviour:
letters feed the engine; the *selected candidate* is the
preedit (underlined at the cursor), the raw typed code is
the auxiliary/preview text, and ranked candidates fill a
horizontal lookup table (10 per page) near the cursor.
Space commits the selected candidate and then passes
through (returns False, so the app also gets the space);
Enter commits; arrows/Tab move the selection while
composing; 1-9 pick a candidate; Backspace edits the raw
input (Ctrl+Backspace deletes a word); Escape abandons
the word; losing focus finishes the session without
committing. Layout switches from the engine property in
the IBus panel (Avro Phonetic -> Probhat -> National ->
Munir Optima -> Avro Easy -> Bornona). GNOME's top bar
shows the engine's অ icon (okhor.svg in the component)
when Okhor is the active input source.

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
    def __init__(self, connection=None, object_path=None):
        # The factory asserts the engine's object-path is
        # non-NULL after CreateEngine (ibusfactory.c:276);
        # C engines pass both to ibus_engine_new().
        kwargs = {}
        if connection is not None:
            kwargs["connection"] = connection
        if object_path is not None:
            kwargs["object_path"] = object_path
        super().__init__(**kwargs)
        self.core = _load_core()
        self._prop_layout = IBus.Property.new(
            "layout", IBus.PropType.NORMAL,
            IBus.Text.new_from_string(
                "Layout: " + LAYOUTS[self.core.layout_idx][1]),
            "", IBus.Text.new_from_string(""), True, True, True, None)
        self.connect("candidate-clicked", self._on_candidate_clicked)

    # -- IBus callbacks -------------------------------------------------
    def do_focus_in(self):
        props = IBus.PropList()
        props.append(self._prop_layout)
        self.register_properties(props)

    def do_focus_out(self):
        # OpenBangla: focus-out finishes the session (no commit).
        self.core.reset()
        self._reset_ui()

    def do_property_activate(self, prop_name, prop_state):
        if prop_name == "layout":
            self.core.cycle_layout()
            self._prop_layout.set_label(IBus.Text.new_from_string(
                "Layout: " + LAYOUTS[self.core.layout_idx][1]))
            self.update_property(self._prop_layout)
            self._refresh()

    def do_process_key_event(self, keyval, keycode, state):
        if state & IBus.ModifierType.RELEASE_MASK:
            return False  # key-release events are not input
        # Backspace first: Ctrl+Backspace = delete word must be
        # seen before the generic Ctrl rejection below.
        mods = state & (IBus.ModifierType.CONTROL_MASK
                        | IBus.ModifierType.MOD1_MASK)
        if mods and keyval != IBus.KEY_BackSpace:
            if self.core.input_text():
                # OpenBangla: Ctrl/Alt chord while composing
                # commits the word, then passes through.
                r = self.core.handle_key("space")
                if r["commit"] is not None:
                    self.commit_text(
                        IBus.Text.new_from_string(r["commit"]))
                self._refresh(r)
            return False  # leave shortcuts (Ctrl+C etc.) alone
        key = None
        if keyval == IBus.KEY_BackSpace:
            key = ("delete_word" if state & IBus.ModifierType.CONTROL_MASK
                   else "backspace")
        elif keyval == IBus.KEY_Up:
            key = "up"
        elif keyval == IBus.KEY_Down:
            key = "down"
        elif keyval == IBus.KEY_Left:
            key = "left"
        elif keyval == IBus.KEY_Right:
            key = "right"
        elif keyval == IBus.KEY_Tab:
            key = "tab"
        elif keyval == IBus.KEY_space:
            key = "space"
        elif keyval in (IBus.KEY_Return, IBus.KEY_KP_Enter):
            key = "enter"
        elif keyval == IBus.KEY_Escape:
            key = "escape"
        else:
            uchar = IBus.keyval_to_unicode(keyval)
            # gi builds differ: some return a one-char str,
            # others an int codepoint.
            if isinstance(uchar, str):
                key = uchar or None
            elif uchar:
                key = chr(uchar)
        if key is None:
            return False
        r = self.core.handle_key(key)
        if not r["consumed"]:
            return False
        if r["commit"] is not None:
            self.commit_text(IBus.Text.new_from_string(r["commit"]))
        self._refresh(r)
        # OpenBangla: Space commits but is NOT consumed, so the
        # focused app also receives the space character.
        if key == "space":
            return False
        return True

    # -- helpers ---------------------------------------------------------
    def _on_candidate_clicked(self, index, button, state):
        r = self.core.handle_key(str(index + 1))
        if r["commit"] is not None:
            self.commit_text(IBus.Text.new_from_string(r["commit"]))
        self._refresh(r)

    def _reset_ui(self):
        self.hide_preedit_text()
        self.hide_auxiliary_text()
        self.hide_lookup_table()

    def _refresh(self, r=None):
        if r is None:
            r = {"preedit": "", "candidates": [], "aux": "",
                 "selected": 0}
            if self.core.input_text():
                self.core._fill_live(r)
        if r["preedit"]:
            text = IBus.Text.new_from_string(r["preedit"])
            text.append_attribute(IBus.AttrType.UNDERLINE,
                                  IBus.AttrUnderline.SINGLE,
                                  0, len(r["preedit"]))
            self.update_preedit_text(text, len(r["preedit"]), True)
        else:
            self.hide_preedit_text()
        if r["candidates"]:
            # 10 per page, horizontal by default (OpenBangla
            # default); OKHOR_CANDIDATE_HORIZONTAL=0 = vertical.
            table = IBus.LookupTable.new(10, r.get("selected", 0),
                                         True, True)
            if os.environ.get("OKHOR_CANDIDATE_HORIZONTAL", "1") != "0":
                table.set_orientation(IBus.Orientation.HORIZONTAL)
            for i, cand in enumerate(r["candidates"]):
                table.append_label(IBus.Text.new_from_string(str(i + 1)))
                table.append_candidate(IBus.Text.new_from_string(cand))
            self.update_lookup_table(table, True)
        else:
            self.hide_lookup_table()
        # Auxiliary/preview text = the raw code being typed.
        if r.get("aux"):
            self.update_auxiliary_text(
                IBus.Text.new_from_string(r["aux"]), True)
        else:
            self.hide_auxiliary_text()


_engine_seq = [0]


def _create_engine(factory, engine_name):
    _engine_seq[0] += 1
    return OkhorEngine(
        connection=factory.get_connection(),
        object_path="/org/freedesktop/IBus/Engine/%d" % _engine_seq[0])


def main():
    IBus.init()
    bus = IBus.Bus()
    # Plain gi Factory + "create-engine" signal, mirroring
    # OpenBangla's C engine (g_signal_connect(factory,
    # "create-engine", ...)); the handler builds engines with
    # connection + object-path (see _create_engine).
    factory = IBus.Factory(bus)
    factory.connect("create-engine", _create_engine)
    factory.add_engine("okhor", OkhorEngine.__gtype__)
    # Request the name LAST: the daemon watches for it and
    # immediately calls /org/freedesktop/IBus/Factory, so the
    # factory object must already be registered by then.
    bus.request_name("org.freedesktop.IBus.Okhora", 0)
    bus.connect("disconnected", lambda b: IBus.quit())
    IBus.main()


if __name__ == "__main__":
    main()
