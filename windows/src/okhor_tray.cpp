// Okhor tray app (Windows): system-tray icon (অ) with the
// same menu family as the Linux GUI — layout switch (Avro
// Phonetic + five fixed layouts), Bijoy toggle, Settings,
// About, Quit — plus a Settings window with a live typing
// test (composition + clickable candidates), autocorrect /
// candidate-count controls and the learned-dictionary list.
//
// The keyboard itself is the TSF text service (okhor-tip.dll,
// Windows/src/okhor_tsf.cpp); this exe is its control
// centre, like Avro Keyboard's tray app. It drives the same
// engine through okhor-bridge.dll (libokhor C ABI, loaded
// dynamically from next to this exe). Settings persist to
// %APPDATA%\Okhor\okhor-tray.ini; learned words to
// %APPDATA%\Okhor\userdict.tsv.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <mutex>
#include <functional>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comctl32.lib")

static const wchar_t *kTrayClass = L"OkhorTrayWindow";
static const wchar_t *kSettingsClass = L"OkhorSettingsWindow";
static const wchar_t *kEditSubclass = L"OkhorComposeEdit";
#define WM_TRAYICON (WM_USER + 1)
#define IDM_LAYOUT_BASE 100
#define IDM_BIJOY 200
#define IDM_SETTINGS 201
#define IDM_ABOUT 202
#define IDM_QUIT 203

static const wchar_t *LAYOUT_LABELS_W[] = {L"Avro Phonetic", L"Probhat",
                                           L"National", L"Munir Optima",
                                           L"Avro Easy", L"Bornona"};
static const char *LAYOUT_IDS[] = {"phonetic", "probhat", "national",
                                   "munir-optima", "avro-easy", "bornona"};
static const int LAYOUT_COUNT = 6;

// ---------------------------------------------------------------- engine
typedef uint32_t (*PFN_abi_version)();
typedef uint64_t (*PFN_session_new)(const uint8_t *, size_t);
typedef void (*PFN_free)(uint64_t);
typedef int32_t (*PFN_feed)(uint64_t, const uint8_t *, size_t);
typedef int32_t (*PFN_backspace)(uint64_t);
typedef int32_t (*PFN_backspace_word)(uint64_t);
typedef int32_t (*PFN_commit)(uint64_t, uint64_t, uint8_t *, size_t);
typedef int32_t (*PFN_input)(uint64_t, uint8_t *, size_t);
typedef int32_t (*PFN_composition)(uint64_t, uint8_t *, size_t);
typedef int32_t (*PFN_cand_count)(uint64_t);
typedef int32_t (*PFN_cand)(uint64_t, uint64_t, uint8_t *, size_t);
typedef int32_t (*PFN_set_layout)(uint64_t, const uint8_t *, size_t);
typedef int32_t (*PFN_export)(uint64_t, uint8_t *, size_t);
typedef int32_t (*PFN_import)(uint64_t, const uint8_t *, size_t);
typedef int32_t (*PFN_reset)(uint64_t);
typedef int32_t (*PFN_bijoy)(const uint8_t *, size_t, uint8_t *, size_t);
typedef int32_t (*PFN_thread_enter)();

struct EngineApi {
    HMODULE dll = nullptr;
    PFN_session_new session_new = nullptr;
    PFN_free free_fn = nullptr;
    PFN_feed feed = nullptr;
    PFN_backspace backspace = nullptr;
    PFN_backspace_word backspace_word = nullptr;
    PFN_reset reset = nullptr;
    PFN_input input = nullptr;
    PFN_composition composition = nullptr;
    PFN_cand_count cand_count = nullptr;
    PFN_cand cand = nullptr;
    PFN_commit commit = nullptr;
    PFN_set_layout set_layout = nullptr;
    PFN_export export_fn = nullptr;
    PFN_import import_fn = nullptr;
    PFN_bijoy to_bijoy = nullptr;
    PFN_thread_enter thread_enter = nullptr;
    bool ok() const { return dll && session_new && feed && commit && composition; }
};

static EngineApi &Engine() {
    static EngineApi api;
    static std::once_flag once;
    std::call_once(once, [api_ptr = &api]() {
        wchar_t path[MAX_PATH];
        HMODULE self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCWSTR)&Engine, &self);
        std::wstring dir;
        if (self && GetModuleFileNameW(self, path, MAX_PATH)) {
            std::wstring full(path);
            size_t slash = full.find_last_of(L'\\');
            if (slash != std::wstring::npos) dir = full.substr(0, slash + 1);
        }
        std::wstring dll = dir + L"okhor-bridge.dll";
        api_ptr->dll = LoadLibraryW(dll.c_str());
        if (!api_ptr->dll) api_ptr->dll = LoadLibraryW(L"okhor-bridge.dll");
        if (!api_ptr->dll) return;
        auto sym = [&](const char *n) { return (void *)GetProcAddress(api_ptr->dll, n); };
        api_ptr->session_new = (PFN_session_new)sym("okhor_session_new");
        api_ptr->free_fn = (PFN_free)sym("okhor_free");
        api_ptr->feed = (PFN_feed)sym("okhor_feed");
        api_ptr->backspace = (PFN_backspace)sym("okhor_backspace");
        api_ptr->backspace_word = (PFN_backspace_word)sym("okhor_backspace_word");
        api_ptr->reset = (PFN_reset)sym("okhor_reset");
        api_ptr->input = (PFN_input)sym("okhor_input");
        api_ptr->composition = (PFN_composition)sym("okhor_composition");
        api_ptr->cand_count = (PFN_cand_count)sym("okhor_candidate_count");
        api_ptr->cand = (PFN_cand)sym("okhor_candidate");
        api_ptr->commit = (PFN_commit)sym("okhor_commit");
        api_ptr->set_layout = (PFN_set_layout)sym("okhor_set_layout");
        api_ptr->export_fn = (PFN_export)sym("okhor_userdict_export");
        api_ptr->import_fn = (PFN_import)sym("okhor_userdict_import");
        api_ptr->to_bijoy = (PFN_bijoy)sym("okhor_unicode_to_bijoy");
        api_ptr->thread_enter = (PFN_thread_enter)sym("blood_thread_enter");
        if (api_ptr->thread_enter) api_ptr->thread_enter();
    });
    return api;
}

static std::string ToUtf8(const std::wstring &w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static std::wstring ToWide(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

// ---------------------------------------------------------------- settings
struct TraySettings {
    int layoutIdx = 0;
    bool autocorrect = true;
    int candidateCount = 6;
    bool bijoy = false;
};

static std::wstring AppDataDir() {
    wchar_t buf[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, buf))) {
        std::wstring d = std::wstring(buf) + L"\\Okhor";
        CreateDirectoryW(d.c_str(), nullptr);
        return d;
    }
    return L".";
}

static std::wstring IniPath() { return AppDataDir() + L"\\okhor-tray.ini"; }
static std::wstring UserdictPath() { return AppDataDir() + L"\\userdict.tsv"; }

static TraySettings g_settings;
static uint64_t g_session = 0;
static std::wstring g_output;   // committed Unicode Bangla (typing test)
static HWND g_hwndTray = nullptr;
static HWND g_hwndSettings = nullptr;
static HICON g_trayIcon = nullptr;
static NOTIFYICONDATAW g_nid = {};

static void LoadSettings() {
    wchar_t buf[64];
    auto getInt = [&](const wchar_t *k, int def) {
        GetPrivateProfileStringW(L"gui", k, L"", buf, 64, IniPath().c_str());
        return buf[0] ? _wtoi(buf) : def;
    };
    g_settings.layoutIdx = getInt(L"layout", 0);
    if (g_settings.layoutIdx < 0 || g_settings.layoutIdx >= LAYOUT_COUNT)
        g_settings.layoutIdx = 0;
    g_settings.autocorrect = getInt(L"autocorrect", 1) != 0;
    g_settings.candidateCount = getInt(L"candidateCount", 6);
    if (g_settings.candidateCount < 1 || g_settings.candidateCount > 9)
        g_settings.candidateCount = 6;
    g_settings.bijoy = getInt(L"bijoy", 0) != 0;
}

static void SaveSettings() {
    auto put = [&](const wchar_t *k, int v) {
        wchar_t buf[32];
        wsprintfW(buf, L"%d", v);
        WritePrivateProfileStringW(L"gui", k, buf, IniPath().c_str());
    };
    put(L"layout", g_settings.layoutIdx);
    put(L"autocorrect", g_settings.autocorrect ? 1 : 0);
    put(L"candidateCount", g_settings.candidateCount);
    put(L"bijoy", g_settings.bijoy ? 1 : 0);
}

// ---------------------------------------------------------------- engine helpers
static std::wstring ReadTextFn(std::function<int32_t(uint8_t *, size_t)> call) {
    std::vector<uint8_t> buf(65536);
    int32_t n = call(buf.data(), buf.size());
    if (n < 0) return L"";
    if ((size_t)n > buf.size()) {
        buf.assign((size_t)n, 0);
        n = call(buf.data(), buf.size());
        if (n < 0) return L"";
    }
    size_t len = (size_t)n < buf.size() ? (size_t)n : buf.size();
    return ToWide(std::string((const char *)buf.data(), len));
}

static int32_t CallStrArg(std::function<int32_t(const uint8_t *, size_t)> fn,
                          const std::wstring &w) {
    if (!fn || g_session == 0) return -1;
    std::string s = ToUtf8(w);
    return fn((const uint8_t *)s.data(), s.size());
}

static void EngSetLayout(int idx) {
    if (idx < 0 || idx >= LAYOUT_COUNT) return;
    EngineApi &a = Engine();
    if (a.set_layout)
        CallStrArg([&](const uint8_t *p, size_t n) { return a.set_layout(g_session, p, n); },
                   ToWide(LAYOUT_IDS[idx]));
    g_settings.layoutIdx = idx;
    SaveSettings();
}

static std::wstring EngComposition() {
    EngineApi &a = Engine();
    if (!a.composition || g_session == 0) return L"";
    return ReadTextFn([&](uint8_t *p, size_t n) { return a.composition(g_session, p, n); });
}
static std::wstring EngInput() {
    EngineApi &a = Engine();
    if (!a.input || g_session == 0) return L"";
    return ReadTextFn([&](uint8_t *p, size_t n) { return a.input(g_session, p, n); });
}
static std::vector<std::wstring> EngCandidates() {
    std::vector<std::wstring> out;
    EngineApi &a = Engine();
    if (!a.cand_count || !a.cand || g_session == 0) return out;
    int32_t count = a.cand_count(g_session);
    int upto = count < g_settings.candidateCount ? (int)count : g_settings.candidateCount;
    for (int i = 0; i < upto; ++i) {
        std::wstring c = ReadTextFn([&](uint8_t *p, size_t n) {
            return a.cand(g_session, (uint64_t)i, p, n);
        });
        if (!c.empty()) out.push_back(c);
    }
    return out;
}
static std::wstring EngExport() {
    EngineApi &a = Engine();
    if (!a.export_fn || g_session == 0) return L"";
    return ReadTextFn([&](uint8_t *p, size_t n) { return a.export_fn(g_session, p, n); });
}
static void EngImport(const std::wstring &tsv) {
    EngineApi &a = Engine();
    if (!a.import_fn) return;
    CallStrArg([&](const uint8_t *p, size_t n) { return a.import_fn(g_session, p, n); }, tsv);
}
static void PersistUserdict() {
    HANDLE f = CreateFileW(UserdictPath().c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    std::string s = ToUtf8(EngExport());
    DWORD wrote = 0;
    WriteFile(f, s.data(), (DWORD)s.size(), &wrote, nullptr);
    CloseHandle(f);
}
static void LoadUserdictFile() {
    HANDLE f = CreateFileW(UserdictPath().c_str(), GENERIC_READ, FILE_SHARE_READ,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    std::string s;
    char buf[8192];
    DWORD got = 0;
    while (ReadFile(f, buf, sizeof(buf), &got, nullptr) && got > 0) s.append(buf, got);
    CloseHandle(f);
    if (!s.empty()) EngImport(ToWide(s));
}
static std::wstring ToBijoyText(const std::wstring &unicode) {
    EngineApi &a = Engine();
    if (!a.to_bijoy) return unicode;
    std::string in = ToUtf8(unicode);
    std::vector<uint8_t> buf(65536);
    int32_t n = a.to_bijoy((const uint8_t *)in.data(), in.size(), buf.data(), buf.size());
    if (n < 0) return unicode;
    if ((size_t)n > buf.size()) {
        buf.assign((size_t)n, 0);
        n = a.to_bijoy((const uint8_t *)in.data(), in.size(), buf.data(), buf.size());
        if (n < 0) return unicode;
    }
    size_t len = (size_t)n < buf.size() ? (size_t)n : buf.size();
    return ToWide(std::string((const char *)buf.data(), len));
}
static std::wstring DisplayOutput() {
    return g_settings.bijoy ? ToBijoyText(g_output) : g_output;
}

// Commit candidate idx in the typing test; appends to output.
static std::wstring EngCommit(int idx) {
    EngineApi &a = Engine();
    if (!a.commit || g_session == 0) return L"";
    std::wstring before;
    if (!g_settings.autocorrect) before = EngExport();
    std::wstring committed = ReadTextFn([&](uint8_t *p, size_t n) {
        return a.commit(g_session, (uint64_t)(idx < 0 ? 0 : idx), p, n);
    });
    if (!g_settings.autocorrect) EngImport(before);
    else PersistUserdict();
    return committed;
}

// ---------------------------------------------------------------- tray icon
// Brand-green rounded square with অ, painted with GDI (same
// artwork as linux/okhor.svg; no .ico resource needed).
static HICON MakeOkhorIcon() {
    const int S = 32;
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP color = CreateCompatibleBitmap(screen, S, S);
    HBITMAP mask = CreateBitmap(S, S, 1, 1, nullptr);
    HGDIOBJ oldBmp = SelectObject(dc, color);

    HBRUSH brush = CreateSolidBrush(RGB(0x0b, 0x3d, 0x2e));
    HPEN pen = CreatePen(PS_NULL, 0, RGB(0, 0, 0));
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, 0, 0, S, S, 8, 8);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);

    HFONT font = CreateFontW(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                             DEFAULT_QUALITY, DEFAULT_PITCH | FF_DONTCARE,
                             L"Nirmala UI");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    RECT rc = {0, 1, S, S};
    DrawTextW(dc, L"\x0985", 1, &rc, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, oldFont);
    DeleteObject(font);
    SelectObject(dc, oldBmp);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);

    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmMask = mask;
    ii.hbmColor = color;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(mask);
    DeleteObject(color);
    return icon;
}

// ---------------------------------------------------------------- settings window controls
#define IDC_LAYOUT 1001
#define IDC_AUTOCORRECT 1002
#define IDC_CANDCOUNT 1003
#define IDC_BIJOY 1004
#define IDC_COMPOSE 1005
#define IDC_COMPOSITION 1006
#define IDC_CANDIDATES 1007
#define IDC_OUTPUT 1008
#define IDC_USERDICT 1009
#define IDC_COPY 1010
#define IDC_CLEAROUT 1011
#define IDC_DICTREFRESH 1012
#define IDC_DICTCLEAR 1013
#define IDC_STATUS 1014

static HWND Ctl(int id) { return GetDlgItem(g_hwndSettings, id); }

static void SetStatus(const wchar_t *text) {
    if (g_hwndSettings && Ctl(IDC_STATUS)) SetWindowTextW(Ctl(IDC_STATUS), text);
}

static void RefreshUserdictView() {
    if (!g_hwndSettings || !Ctl(IDC_USERDICT)) return;
    std::wstring tsv = EngExport();
    std::wstring shown;
    size_t pos = 0;
    int count = 0;
    while (pos <= tsv.size()) {
        size_t nl = tsv.find(L'\n', pos);
        std::wstring line = tsv.substr(pos, nl == std::wstring::npos ? std::wstring::npos : nl - pos);
        if (!line.empty()) {
            // typed \t bangla \t count  ->  typed -> bangla (xN)
            std::wstring out;
            size_t a = line.find(L'\t');
            if (a != std::wstring::npos) {
                size_t b = line.find(L'\t', a + 1);
                out = line.substr(0, a) + L"  ->  " +
                      line.substr(a + 1, b == std::wstring::npos ? std::wstring::npos : b - a - 1);
                if (b != std::wstring::npos && b + 1 < line.size())
                    out += L"  (x" + line.substr(b + 1) + L")";
            } else {
                out = line;
            }
            if (!shown.empty()) shown += L"\r\n";
            shown += out;
            ++count;
        }
        if (nl == std::wstring::npos) break;
        pos = nl + 1;
    }
    SetWindowTextW(Ctl(IDC_USERDICT), shown.c_str());
    wchar_t buf[128];
    wsprintfW(buf, L"%d learned word(s)", count);
    SetStatus(buf);
}

static void RefreshSettingsAfterEngine() {
    if (!g_hwndSettings) return;
    std::wstring comp = EngComposition();
    std::wstring label = L"-> " + (comp.empty() ? std::wstring(L"(type English)") : comp);
    if (Ctl(IDC_COMPOSITION)) SetWindowTextW(Ctl(IDC_COMPOSITION), label.c_str());

    // Keep compose text == engine raw input (single-word model).
    std::wstring engIn = EngInput();
    if (Ctl(IDC_COMPOSE)) {
        wchar_t buf[1024];
        GetWindowTextW(Ctl(IDC_COMPOSE), buf, 1024);
        if (engIn != buf) {
            SetWindowTextW(Ctl(IDC_COMPOSE), engIn.c_str());
            // caret to end
            SendMessageW(Ctl(IDC_COMPOSE), EM_SETSEL, engIn.size(), engIn.size());
        }
    }

    if (Ctl(IDC_CANDIDATES)) {
        SendMessageW(Ctl(IDC_CANDIDATES), LB_RESETCONTENT, 0, 0);
        auto cands = EngCandidates();
        for (size_t i = 0; i < cands.size(); ++i) {
            std::wstring item = std::to_wstring(i + 1) + L". " + cands[i];
            SendMessageW(Ctl(IDC_CANDIDATES), LB_ADDSTRING, 0, (LPARAM)item.c_str());
        }
    }
    if (Ctl(IDC_OUTPUT))
        SetWindowTextW(Ctl(IDC_OUTPUT), DisplayOutput().c_str());
}

static void CommitPicked(int idx, bool trailingSpace) {
    if (EngInput().empty()) return;
    std::wstring committed = EngCommit(idx);
    g_output += committed;
    if (trailingSpace) g_output += L" ";
    if (Ctl(IDC_COMPOSE)) SetWindowTextW(Ctl(IDC_COMPOSE), L"");
    RefreshSettingsAfterEngine();
    RefreshUserdictView();
    std::wstring st = L"committed: " + committed;
    if (!g_settings.autocorrect) st += L" (not learned - autocorrect off)";
    SetStatus(st.c_str());
}

static WNDPROC g_origComposeProc = nullptr;
static LRESULT CALLBACK ComposeSubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_CHAR) {
        wchar_t ch = (wchar_t)wp;
        EngineApi &a = Engine();
        (void)a;
        if (ch == L' ' || ch == L'\r' || ch == L'\n') {
            if (!EngComposition().empty() || ch == L' ') {
                CommitPicked(0, ch == L' ');
                return 0;
            }
        }
        if (ch >= L'1' && ch <= L'9') {
            int idx = ch - L'1';
            if (idx < (int)EngCandidates().size()) {
                CommitPicked(idx, true);
                return 0;
            }
        }
        if (ch == 27) {  // Esc
            EngineApi &a2 = Engine();
            if (a2.reset && g_session) a2.reset(g_session);
            SetWindowTextW(hwnd, L"");
            RefreshSettingsAfterEngine();
            return 0;
        }
    }
    if (msg == WM_KEYDOWN && wp == VK_BACK && (GetKeyState(VK_CONTROL) & 0x8000)) {
        EngineApi &a = Engine();
        if (a.backspace_word && g_session) a.backspace_word(g_session);
        RefreshSettingsAfterEngine();
        return 0;
    }
    return CallWindowProcW(g_origComposeProc, hwnd, msg, wp, lp);
}

static void SyncComposeFromEdit() {
    // EN_CHANGE handler: mirror the edit text into the engine.
    EngineApi &a = Engine();
    if (!a.ok() || g_session == 0 || !Ctl(IDC_COMPOSE)) return;
    wchar_t buf[1024];
    GetWindowTextW(Ctl(IDC_COMPOSE), buf, 1024);
    std::wstring text(buf);
    std::wstring current = EngInput();
    if (text == current) return;
    if (text.rfind(current, 0) == 0) {
        std::wstring suffix = text.substr(current.size());
        if (!suffix.empty())
            CallStrArg([&](const uint8_t *p, size_t n) { return a.feed(g_session, p, n); }, suffix);
    } else if (current.rfind(text, 0) == 0) {
        size_t excess = current.size() - text.size();
        for (size_t i = 0; i < excess && a.backspace; ++i) a.backspace(g_session);
    } else {
        if (a.reset) a.reset(g_session);
        CallStrArg([&](const uint8_t *p, size_t n) { return a.feed(g_session, p, n); }, text);
    }
    RefreshSettingsAfterEngine();
}

static HWND MakeChild(HWND parent, const wchar_t *cls, const wchar_t *text,
                      DWORD style, int x, int y, int w, int h, int id) {
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                           x, y, w, h, parent, (HMENU)(INT_PTR)id,
                           (HINSTANCE)GetWindowLongPtrW(parent, GWLP_HINSTANCE), nullptr);
}

static LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_hwndSettings = hwnd;
        MakeChild(hwnd, L"STATIC", L"Okhor - type English, read Bangla. Control centre; the keyboard works in every app.", 0, 12, 10, 520, 32, -1);
        MakeChild(hwnd, L"STATIC", L"Layout:", 0, 12, 48, 70, 20, -1);
        HWND combo = MakeChild(hwnd, WC_COMBOBOXW, L"", CBS_DROPDOWNLIST | WS_TABSTOP, 90, 46, 220, 180, IDC_LAYOUT);
        for (int i = 0; i < LAYOUT_COUNT; ++i)
            SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)LAYOUT_LABELS_W[i]);
        SendMessageW(combo, CB_SETCURSEL, g_settings.layoutIdx, 0);

        HWND ac = MakeChild(hwnd, L"BUTTON", L"Autocorrect: learn committed words", BS_AUTOCHECKBOX, 90, 78, 330, 20, IDC_AUTOCORRECT);
        SendMessageW(ac, BM_SETCHECK, g_settings.autocorrect ? BST_CHECKED : BST_UNCHECKED, 0);
        HWND bj = MakeChild(hwnd, L"BUTTON", L"Bijoy output (legacy encoding)", BS_AUTOCHECKBOX, 90, 102, 300, 20, IDC_BIJOY);
        SendMessageW(bj, BM_SETCHECK, g_settings.bijoy ? BST_CHECKED : BST_UNCHECKED, 0);

        MakeChild(hwnd, L"STATIC", L"Candidates (1-9):", 0, 12, 130, 90, 20, -1);
        wchar_t candBuf[16];
        wsprintfW(candBuf, L"%d", g_settings.candidateCount);
        MakeChild(hwnd, L"EDIT", candBuf, WS_BORDER | ES_NUMBER | WS_TABSTOP, 110, 128, 48, 22, IDC_CANDCOUNT);

        MakeChild(hwnd, L"STATIC", L"Typing test (live)", 0, 12, 162, 220, 20, -1);
        HWND comp = MakeChild(hwnd, L"EDIT", L"type here, e.g. ami bangla bhalobashi",
                              ES_AUTOHSCROLL | WS_TABSTOP, 12, 182, 520, 24, IDC_COMPOSE);
        g_origComposeProc = (WNDPROC)SetWindowLongPtrW(comp, GWLP_WNDPROC, (LONG_PTR)ComposeSubclassProc);
        MakeChild(hwnd, L"STATIC", L"->", 0, 12, 212, 520, 24, IDC_COMPOSITION);
        MakeChild(hwnd, L"LISTBOX", L"", WS_BORDER | LBS_NOTIFY, 12, 240, 520, 84, IDC_CANDIDATES);
        MakeChild(hwnd, L"EDIT", L"", WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, 12, 332, 520, 84, IDC_OUTPUT);
        MakeChild(hwnd, L"BUTTON", L"Copy output", BS_PUSHBUTTON, 12, 422, 110, 26, IDC_COPY);
        MakeChild(hwnd, L"BUTTON", L"Clear output", BS_PUSHBUTTON, 130, 422, 110, 26, IDC_CLEAROUT);

        MakeChild(hwnd, L"STATIC", L"Learned dictionary (your words)", 0, 12, 458, 300, 20, -1);
        MakeChild(hwnd, L"EDIT", L"", WS_BORDER | ES_MULTILINE | ES_READONLY | WS_VSCROLL, 12, 480, 520, 88, IDC_USERDICT);
        MakeChild(hwnd, L"BUTTON", L"Refresh", BS_PUSHBUTTON, 12, 574, 90, 26, IDC_DICTREFRESH);
        MakeChild(hwnd, L"BUTTON", L"Clear dictionary", BS_PUSHBUTTON, 110, 574, 140, 26, IDC_DICTCLEAR);
        MakeChild(hwnd, L"STATIC", L"", 0, 12, 608, 520, 20, IDC_STATUS);
        RefreshSettingsAfterEngine();
        RefreshUserdictView();
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        int code = HIWORD(wp);
        if (id == IDC_LAYOUT && code == CBN_SELCHANGE) {
            int sel = (int)SendMessageW(Ctl(IDC_LAYOUT), CB_GETCURSEL, 0, 0);
            EngSetLayout(sel);
            RefreshSettingsAfterEngine();
            wchar_t buf[128];
            wsprintfW(buf, L"Layout: %s", LAYOUT_LABELS_W[sel]);
            SetStatus(buf);
        } else if (id == IDC_AUTOCORRECT) {
            g_settings.autocorrect = SendMessageW(Ctl(IDC_AUTOCORRECT), BM_GETCHECK, 0, 0) == BST_CHECKED;
            SaveSettings();
        } else if (id == IDC_BIJOY) {
            g_settings.bijoy = SendMessageW(Ctl(IDC_BIJOY), BM_GETCHECK, 0, 0) == BST_CHECKED;
            SaveSettings();
            RefreshSettingsAfterEngine();
            SetStatus(g_settings.bijoy ? L"Output encoding: Bijoy (legacy)" : L"Output encoding: Unicode Bangla");
        } else if (id == IDC_CANDCOUNT && code == EN_CHANGE) {
            wchar_t buf[16];
            GetWindowTextW(Ctl(IDC_CANDCOUNT), buf, 16);
            int v = _wtoi(buf);
            if (v >= 1 && v <= 9) {
                g_settings.candidateCount = v;
                SaveSettings();
                RefreshSettingsAfterEngine();
            }
        } else if (id == IDC_COMPOSE && code == EN_CHANGE) {
            SyncComposeFromEdit();
        } else if (id == IDC_CANDIDATES && code == LBN_SELCHANGE) {
            int sel = (int)SendMessageW(Ctl(IDC_CANDIDATES), LB_GETCURSEL, 0, 0);
            if (sel >= 0) CommitPicked(sel, true);
        } else if (id == IDC_COPY) {
            std::string s = ToUtf8(DisplayOutput());
            if (OpenClipboard(hwnd)) {
                EmptyClipboard();
                HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, s.size() + 1);
                if (h) {
                    memcpy(GlobalLock(h), s.c_str(), s.size() + 1);
                    GlobalUnlock(h);
                    SetClipboardData(CF_TEXT, h);  // ANSI fallback; wide below is primary on modern apps via CF_UNICODETEXT in real use
                }
                // Also provide wide text.
                std::wstring w = DisplayOutput();
                HGLOBAL hw = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
                if (hw) {
                    memcpy(GlobalLock(hw), w.c_str(), (w.size() + 1) * sizeof(wchar_t));
                    GlobalUnlock(hw);
                    SetClipboardData(CF_UNICODETEXT, hw);
                }
                CloseClipboard();
            }
            SetStatus(L"Copied output to clipboard");
        } else if (id == IDC_CLEAROUT) {
            g_output.clear();
            EngineApi &a = Engine();
            if (a.reset && g_session) a.reset(g_session);
            SetWindowTextW(Ctl(IDC_COMPOSE), L"");
            RefreshSettingsAfterEngine();
        } else if (id == IDC_DICTREFRESH) {
            RefreshUserdictView();
        } else if (id == IDC_DICTCLEAR) {
            int r = MessageBoxW(hwnd, L"Forget every word Okhor learned from your typing? This cannot be undone.",
                                L"Clear learned dictionary", MB_YESNO | MB_ICONQUESTION);
            if (r == IDYES) {
                EngImport(L"");
                PersistUserdict();
                RefreshUserdictView();
                SetStatus(L"Learned dictionary cleared.");
            }
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_DESTROY:
        g_hwndSettings = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ShowSettingsWindow(HINSTANCE hinst) {
    if (!g_hwndSettings) {
        WNDCLASSW wc = {};
        wc.lpfnWndProc = SettingsProc;
        wc.hInstance = hinst;
        wc.lpszClassName = kSettingsClass;
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        RegisterClassW(&wc);
        g_hwndSettings = CreateWindowExW(
            0, kSettingsClass, L"Okhor Settings",
            WS_OVERLAPPED | WS_SYSMENU | WS_MINIMIZEBOX,
            CW_USEDEFAULT, CW_USEDEFAULT, 560, 680,
            nullptr, nullptr, hinst, nullptr);
    }
    ShowWindow(g_hwndSettings, SW_SHOW);
    SetForegroundWindow(g_hwndSettings);
    HWND comp = Ctl(IDC_COMPOSE);
    if (comp) SetFocus(comp);
}

// ---------------------------------------------------------------- tray wndproc
static void ShowTrayMenu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, L"Okhor Bangla keyboard");
    HMENU layoutMenu = CreatePopupMenu();
    for (int i = 0; i < LAYOUT_COUNT; ++i) {
        UINT flags = MF_STRING;
        if (i == g_settings.layoutIdx) flags |= MF_CHECKED;
        AppendMenuW(layoutMenu, flags, IDM_LAYOUT_BASE + i, LAYOUT_LABELS_W[i]);
    }
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)layoutMenu, L"Layout");
    AppendMenuW(menu, (g_settings.bijoy ? MF_CHECKED : 0) | MF_STRING, IDM_BIJOY, L"Bijoy output");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_SETTINGS, L"Settings...");
    AppendMenuW(menu, MF_STRING, IDM_ABOUT, L"About...");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_QUIT, L"Quit Okhor");

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    DestroyMenu(menu);
}

static LRESULT CALLBACK TrayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        g_hwndTray = hwnd;
        memset(&g_nid, 0, sizeof(g_nid));
        g_nid.cbSize = sizeof(g_nid);
        g_nid.hWnd = hwnd;
        g_trayIcon = MakeOkhorIcon();
        g_nid.hIcon = g_trayIcon ? g_trayIcon : LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
        g_nid.uID = 1;
        g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        g_nid.uCallbackMessage = WM_TRAYICON;
        lstrcpynW(g_nid.szTip, L"Okhor Bangla keyboard (right-click for layouts)", 128);
        Shell_NotifyIconW(NIM_ADD, &g_nid);
        return 0;
    }
    case WM_TRAYICON: {
        UINT mouse = LOWORD(lp);
        if (mouse == WM_RBUTTONUP || mouse == WM_CONTEXTMENU) {
            ShowTrayMenu(hwnd);
        } else if (mouse == WM_LBUTTONDBLCLK || mouse == WM_LBUTTONUP) {
            HINSTANCE hinst = (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);
            ShowSettingsWindow(hinst);
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id >= IDM_LAYOUT_BASE && id < IDM_LAYOUT_BASE + LAYOUT_COUNT) {
            EngSetLayout(id - IDM_LAYOUT_BASE);
            if (g_hwndSettings) {
                SendMessageW(Ctl(IDC_LAYOUT), CB_SETCURSEL, g_settings.layoutIdx, 0);
                RefreshSettingsAfterEngine();
            }
        } else if (id == IDM_BIJOY) {
            g_settings.bijoy = !g_settings.bijoy;
            SaveSettings();
            if (g_hwndSettings && Ctl(IDC_BIJOY))
                SendMessageW(Ctl(IDC_BIJOY), BM_SETCHECK,
                             g_settings.bijoy ? BST_CHECKED : BST_UNCHECKED, 0);
            if (g_hwndSettings) RefreshSettingsAfterEngine();
        } else if (id == IDM_SETTINGS) {
            HINSTANCE hinst = (HINSTANCE)GetWindowLongPtrW(hwnd, GWLP_HINSTANCE);
            ShowSettingsWindow(hinst);
        } else if (id == IDM_ABOUT) {
            MessageBoxW(hwnd,
                        L"Okhor 0.5.0 - Bangla keyboard (type English, read Bangla).\r\n\r\n"
                        L"Layouts: Avro Phonetic, Probhat, National, Munir Optima, Avro Easy, Bornona.\r\n"
                        L"The keyboard itself is the TSF service (okhor-tip.dll); this tray app is its control centre.",
                        L"About Okhor", MB_OK | MB_ICONINFORMATION);
        } else if (id == IDM_QUIT) {
            DestroyWindow(hwnd);
        }
        return 0;
    }
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        if (g_trayIcon) DestroyIcon(g_trayIcon);
        if (g_session) {
            EngineApi &a = Engine();
            if (a.free_fn) a.free_fn(g_session);
            g_session = 0;
        }
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, PWSTR, int) {
    InitCommonControls();
    LoadSettings();

    EngineApi &a = Engine();
    if (a.ok()) {
        std::string id = LAYOUT_IDS[g_settings.layoutIdx];
        g_session = a.session_new((const uint8_t *)id.data(), id.size());
        LoadUserdictFile();
    }

    WNDCLASSW wc = {};
    wc.lpfnWndProc = TrayProc;
    wc.hInstance = hinst;
    wc.lpszClassName = kTrayClass;
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, kTrayClass, L"Okhor Tray", 0,
                                0, 0, 0, 0, nullptr, nullptr, hinst, nullptr);
    if (!hwnd) return 1;

    // Open Settings on first run (tray-only afterwards).
    ShowSettingsWindow(hinst);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!g_hwndSettings || !IsDialogMessageW(g_hwndSettings, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    SaveSettings();
    PersistUserdict();
    return 0;
}
