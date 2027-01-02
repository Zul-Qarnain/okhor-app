"""Okhor engine core for the IBus shell: pure typing logic over
the libokhor C ABI (see bridge/okhor_abi.h), with no IBus/GI
dependency, so it is unit-testable headless.

One core owns one bridge session (composition + learned user
dictionary). The IBus engine (okhor_ibus.py) is a thin shell:
key events become handle_key() calls and the returned dict
drives preedit, candidate lookup table and commit_text.
"""

import ctypes
import os
import threading

LAYOUTS = [
    ("phonetic", "Avro Phonetic"),
    ("probhat", "Probhat"),
    ("national", "National"),
    ("munir-optima", "Munir Optima"),
    ("avro-easy", "Avro Easy"),
    ("bornona", "Bornona"),
]

_thread_local = threading.local()
_lib_cache = {}


def _load_lib(path):
    if path in _lib_cache:
        return _lib_cache[path]
    lib = ctypes.CDLL(path)
    u64 = ctypes.c_uint64
    i32 = ctypes.c_int32
    u8p = ctypes.POINTER(ctypes.c_ubyte)
    csz = ctypes.c_size_t
    lib.okhor_abi_version.restype = ctypes.c_uint32
    lib.okhor_session_new.restype = u64
    lib.okhor_session_new.argtypes = [u8p, csz]
    lib.okhor_free.argtypes = [u64]
    lib.okhor_feed.argtypes = [u64, u8p, csz]
    lib.okhor_feed.restype = i32
    lib.okhor_backspace.argtypes = [u64]
    lib.okhor_backspace.restype = i32
    lib.okhor_backspace_word.argtypes = [u64]
    lib.okhor_backspace_word.restype = i32
    lib.okhor_commit.argtypes = [u64, u64, u8p, csz]
    lib.okhor_commit.restype = i32
    lib.okhor_input.argtypes = [u64, u8p, csz]
    lib.okhor_input.restype = i32
    lib.okhor_composition.argtypes = [u64, u8p, csz]
    lib.okhor_composition.restype = i32
    lib.okhor_candidate_count.argtypes = [u64]
    lib.okhor_candidate_count.restype = i32
    lib.okhor_candidate.argtypes = [u64, u64, u8p, csz]
    lib.okhor_candidate.restype = i32
    lib.okhor_set_layout.argtypes = [u64, u8p, csz]
    lib.okhor_set_layout.restype = i32
    lib.okhor_learn.argtypes = [u64, u8p, csz, u8p, csz]
    lib.okhor_learn.restype = i32
    lib.okhor_userdict_export.argtypes = [u64, u8p, csz]
    lib.okhor_userdict_export.restype = i32
    lib.okhor_userdict_import.argtypes = [u64, u8p, csz]
    lib.okhor_userdict_import.restype = i32
    lib.okhor_reset.argtypes = [u64]
    lib.okhor_reset.restype = i32
    lib.blood_thread_enter.restype = i32
    _lib_cache[path] = lib
    return lib


def _ensure_thread(lib):
    # The Blood cdylib runtime attaches per thread; register
    # this thread once (threading.local marker).
    if not getattr(_thread_local, "entered", False):
        lib.blood_thread_enter()
        _thread_local.entered = True


def _buf_create(text=""):
    data = text.encode("utf-8")
    buf = (ctypes.c_ubyte * max(len(data), 1)).from_buffer_copy(data)
    return buf, len(data)


def _read_text(fn, handle, extra=None, cap=65536):
    buf = (ctypes.c_ubyte * cap)()
    if extra is not None:
        n = fn(handle, extra, buf, cap)
    else:
        n = fn(handle, buf, cap)
    if n < 0:
        return None
    return bytes(buf[:n]).decode("utf-8", "replace")


class EngineCore:
    """One bridge session + userdict persistence."""

    def __init__(self, lib_path, layout="phonetic", userdict_path=None):
        self.lib = _load_lib(lib_path)
        _ensure_thread(self.lib)
        b, n = _buf_create(layout)
        self.handle = self.lib.okhor_session_new(b, n)
        if not self.handle:
            raise RuntimeError("okhor_session_new failed (bad libokhor?)")
        self.layout_idx = next(
            (i for i, (lid, _) in enumerate(LAYOUTS) if lid == layout), 0)
        # Candidate selection cursor (OpenBangla/Avro behaviour):
        # arrows/Tab move it; Space/Enter commit the selected
        # candidate; a new typed character resets it to 0.
        self._sel = 0
        self.userdict_path = userdict_path
        if userdict_path and os.path.exists(userdict_path):
            try:
                with open(userdict_path, encoding="utf-8") as f:
                    text = f.read()
                b, n = _buf_create(text)
                self.lib.okhor_userdict_import(self.handle, b, n)
            except OSError:
                pass

    def reset(self):
        self.lib.okhor_reset(self.handle)
        self._sel = 0

    def selected(self):
        return self._sel

    def close(self):
        if self.handle:
            self.lib.okhor_free(self.handle)
            self.handle = 0

    # -- bridge reads -------------------------------------------------
    def input_text(self):
        return _read_text(self.lib.okhor_input, self.handle) or ""

    def composition(self):
        return _read_text(self.lib.okhor_composition, self.handle) or ""

    def candidates(self, limit=9):
        count = self.lib.okhor_candidate_count(self.handle)
        out = []
        for i in range(max(0, min(count, limit))):
            t = _read_text(self.lib.okhor_candidate, self.handle, extra=i)
            if t is None or t == "":
                break
            out.append(t)
        return out

    # -- bridge writes ------------------------------------------------
    def _feed(self, ch):
        b, n = _buf_create(ch)
        return self.lib.okhor_feed(self.handle, b, n) == 0

    def _persist(self):
        if not self.userdict_path:
            return
        text = _read_text(self.lib.okhor_userdict_export, self.handle)
        if text:
            try:
                d = os.path.dirname(self.userdict_path)
                if d:
                    os.makedirs(d, exist_ok=True)
                with open(self.userdict_path, "w", encoding="utf-8") as f:
                    f.write(text)
            except OSError:
                pass

    def set_layout(self, index):
        if 0 <= index < len(LAYOUTS):
            self.layout_idx = index
            b, n = _buf_create(LAYOUTS[index][0])
            self.lib.okhor_set_layout(self.handle, b, n)

    def cycle_layout(self):
        self.set_layout((self.layout_idx + 1) % len(LAYOUTS))
        return self.layout_idx

    def learn(self, typed, bangla):
        tb, tn = _buf_create(typed)
        bb, bn = _buf_create(bangla)
        rc = self.lib.okhor_learn(self.handle, tb, tn, bb, bn)
        if rc == 0:
            self._persist()

    # -- key handling --------------------------------------------------
    def handle_key(self, key):
        """Process one key. `key` is a single character, or one of
        "backspace", "space", "enter", "escape", "delete_word",
        "left", "right", "up", "down", "tab".

        Returns dict(consumed, commit, preedit, candidates, aux,
        selected, layout): commit is text to insert (or None);
        preedit is the *selected candidate* shown under the
        cursor (OpenBangla behaviour), aux is the raw typed
        code (its preview/auxiliary text), selected the index.
        """
        result = {"consumed": False, "commit": None, "preedit": "",
                  "candidates": [], "aux": "", "selected": self._sel,
                  "layout": self.layout_idx}
        composing = self.input_text() != ""

        def commit_pick(index):
            buf = (ctypes.c_ubyte * 65536)()
            n = self.lib.okhor_commit(self.handle, index, buf, 65536)
            text = bytes(buf[:n]).decode("utf-8", "replace") if n >= 0 else ""
            self._persist()  # commit_learn already learned the pair
            self._sel = 0
            result.update(consumed=True, commit=text, preedit="",
                          candidates=[], aux="", selected=0)

        if composing:
            if key == "escape":
                self.reset()
                result.update(consumed=True, selected=0)
                return result
            if len(key) == 1 and key.isdigit() and key != "0":
                idx = int(key) - 1
                if idx < self.lib.okhor_candidate_count(self.handle):
                    commit_pick(idx)
                    return result
                # digit out of candidate range: fall through to feed
            if key in ("space", "enter"):
                n = self.lib.okhor_candidate_count(self.handle)
                commit_pick(max(0, min(self._sel, n - 1)) if n else 0)
                return result
            if key in ("left", "up"):
                n = self.lib.okhor_candidate_count(self.handle)
                if n:
                    self._sel = (self._sel - 1) % n
                    result["consumed"] = True
                    self._fill_live(result)
                return result
            if key in ("right", "down", "tab"):
                n = self.lib.okhor_candidate_count(self.handle)
                if n:
                    self._sel = (self._sel + 1) % n
                    result["consumed"] = True
                    self._fill_live(result)
                elif key != "tab":
                    return result
                else:
                    commit_pick(0)
                return result
            if key == "backspace":
                self.lib.okhor_backspace(self.handle)
                result["consumed"] = True
            elif key == "delete_word":
                self.lib.okhor_backspace_word(self.handle)
                result["consumed"] = True
            elif len(key) == 1:
                if not self._feed(key):
                    return result
                self._sel = 0
                result["consumed"] = True
            else:
                return result
            if self.input_text():
                self._fill_live(result)
            return result

        # Not composing: only a printable character starts a word.
        if len(key) == 1 and key != " ":
            if self._feed(key):
                self._sel = 0
                result.update(consumed=True)
                self._fill_live(result)
        return result

    def _fill_live(self, result):
        cands = self.candidates()
        if cands:
            self._sel = max(0, min(self._sel, len(cands) - 1))
        else:
            self._sel = 0
        result["candidates"] = cands
        result["aux"] = self.input_text()
        result["selected"] = self._sel
        # Preedit = selected candidate (falls back to the raw
        # composition when the engine offers no candidates).
        # A buffer containing a fed space is a multi-word
        # composition (only reachable by feeding ' ' directly;
        # the IBus shell commits on Space instead) -- keep the
        # whole applied composition there for API compat.
        raw = self.input_text()
        if cands and " " not in raw and "\t" not in raw:
            result["preedit"] = cands[self._sel]
        else:
            result["preedit"] = self.composition() if raw else "" 
