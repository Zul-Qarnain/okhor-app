// Okhor TSF text input processor (Windows): a system-wide
// Bangla keyboard shown in the Windows language bar / IME list.
//
// Implements ITfTextInputProcessor + ITfKeyEventSink: keystrokes
// feed the Okhor engine through the libokhor C ABI (loaded
// dynamically from okhor-bridge.dll next to this DLL, see
// bridge/okhor_abi.h), the live Bangla shows as a TSF
// composition, Space/Enter commit the top candidate (learning
// it), digit keys 1-9 pick candidates while composing,
// Backspace edits, Escape cancels. On MSVC builds (the real
// Windows SDK) a candidate list UI element is also shown;
// with MinGW headers (no ITfCandidateListUIElement) the
// composition plus digit picks carry the same behaviour.
//
// Registration: DllRegisterServer writes the COM class and
// the TSF language profile (Bengali, bn-BD 0x0445) under
// HKLM\SOFTWARE\Microsoft\CTF\TIP. Run regsvr32 elevated
// (windows/register-okhor.cmd). Layout cycle: Ctrl+Alt+T.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <msctf.h>
#include <objbase.h>
#include <shlwapi.h>
#include <functional>
#include <string>
#include <vector>
#include <mutex>

#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "ole32.lib")

// ------------------------------------------------------------------
// GUIDs (original to Okhor)
static const GUID CLSID_OkhoraTIP = {
    0xA31C8E2D, 0x5F6B, 0x4E7A, {0x9C, 0x1D, 0x2B, 0x3E, 0x4F, 0x5A, 0x6B, 0x7C}};
static const GUID GUID_OkhoraProfile = {
    0xB42D9F3E, 0x6A7C, 0x5F8B, {0xAD, 0x2E, 0x3C, 0x4F, 0x5B, 0x6C, 0x7D, 0x8E}};
// Bengali (Bangladesh): LANG_BANGLA | SUBLANG_DEFAULT<<10
static const LANGID LANGID_BANGLA_BD = 0x0445;
static const char *LAYOUT_IDS[] = {"phonetic", "probhat", "national",
                                   "munir-optima", "avro-easy", "bornona"};
static const int LAYOUT_COUNT = 6;

// ------------------------------------------------------------------
// Engine client: dynamic load of the Blood-built bridge DLL.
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
typedef int32_t (*PFN_learn)(uint64_t, const uint8_t *, size_t,
                             const uint8_t *, size_t);
typedef int32_t (*PFN_export)(uint64_t, uint8_t *, size_t);
typedef int32_t (*PFN_import)(uint64_t, const uint8_t *, size_t);
typedef int32_t (*PFN_reset)(uint64_t);
typedef int32_t (*PFN_thread_enter)();
typedef void (*PFN_thread_leave)();

struct EngineApi {
    HMODULE dll = nullptr;
    PFN_abi_version abi_version = nullptr;
    PFN_session_new session_new = nullptr;
    PFN_free free_fn = nullptr;
    PFN_feed feed = nullptr;
    PFN_backspace backspace = nullptr;
    PFN_backspace_word backspace_word = nullptr;
    PFN_commit commit = nullptr;
    PFN_input input = nullptr;
    PFN_composition composition = nullptr;
    PFN_cand_count cand_count = nullptr;
    PFN_cand cand = nullptr;
    PFN_set_layout set_layout = nullptr;
    PFN_learn learn = nullptr;
    PFN_export export_fn = nullptr;
    PFN_import import_fn = nullptr;
    PFN_reset reset = nullptr;
    PFN_thread_enter thread_enter = nullptr;
    PFN_thread_leave thread_leave = nullptr;
    bool ok() const { return dll && session_new && feed && commit; }
};

static EngineApi &Engine() {
    static EngineApi api;
    static std::once_flag once;
    std::call_once(once, [api_ptr = &api]() {
        char path[MAX_PATH];
        HMODULE self = nullptr;
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)&Engine, &self);
        std::string dir;
        if (self && GetModuleFileNameA(self, path, MAX_PATH)) {
            char *slash = strrchr(path, '\\');
            if (slash) *slash = 0;
            dir = path;
            dir += "\\okhor-bridge.dll";
        }
        api_ptr->dll = LoadLibraryA(dir.empty() ? "okhor-bridge.dll" : dir.c_str());
        if (!api_ptr->dll) api_ptr->dll = LoadLibraryA("okhor-bridge.dll");
        if (!api_ptr->dll) return;
        auto sym = [&](const char *n) { return (void *)GetProcAddress(api_ptr->dll, n); };
        api_ptr->abi_version = (PFN_abi_version)sym("okhor_abi_version");
        api_ptr->session_new = (PFN_session_new)sym("okhor_session_new");
        api_ptr->free_fn = (PFN_free)sym("okhor_free");
        api_ptr->feed = (PFN_feed)sym("okhor_feed");
        api_ptr->backspace = (PFN_backspace)sym("okhor_backspace");
        api_ptr->backspace_word = (PFN_backspace_word)sym("okhor_backspace_word");
        api_ptr->commit = (PFN_commit)sym("okhor_commit");
        api_ptr->input = (PFN_input)sym("okhor_input");
        api_ptr->composition = (PFN_composition)sym("okhor_composition");
        api_ptr->cand_count = (PFN_cand_count)sym("okhor_candidate_count");
        api_ptr->cand = (PFN_cand)sym("okhor_candidate");
        api_ptr->set_layout = (PFN_set_layout)sym("okhor_set_layout");
        api_ptr->learn = (PFN_learn)sym("okhor_learn");
        api_ptr->export_fn = (PFN_export)sym("okhor_userdict_export");
        api_ptr->import_fn = (PFN_import)sym("okhor_userdict_import");
        api_ptr->reset = (PFN_reset)sym("okhor_reset");
        api_ptr->thread_enter = (PFN_thread_enter)sym("blood_thread_enter");
        api_ptr->thread_leave = (PFN_thread_leave)sym("blood_thread_leave");
    });
    return api;
}

static std::string CallText(int32_t (*fn)(uint64_t, uint8_t *, size_t),
                            uint64_t h) {
    std::vector<uint8_t> buf(65536);
    int32_t n = fn(h, buf.data(), buf.size());
    if (n < 0) return "";
    if ((size_t)n >= buf.size()) n = (int32_t)buf.size() - 1;
    return std::string((const char *)buf.data(), (size_t)n);
}

static std::wstring UserdictPath() {
    wchar_t buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    std::wstring dir = (n && n < MAX_PATH) ? buf : L".";
    dir += L"\\Okhor";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir + L"\\userdict.tsv";
}

struct Session {
    uint64_t h = 0;
    int layout = 0;
    Session() {
        EngineApi &a = Engine();
        if (!a.ok()) return;
        thread_local bool entered = false;
        if (!entered && a.thread_enter) { a.thread_enter(); entered = true; }
        h = a.session_new((const uint8_t *)"", 0);
        if (!h || !a.import_fn) return;
        FILE *f = _wfopen(UserdictPath().c_str(), L"rb");
        if (!f) return;
        std::string text;
        char chunk[8192];
        size_t got;
        while ((got = fread(chunk, 1, sizeof chunk, f)) > 0)
            text.append(chunk, got);
        fclose(f);
        if (!text.empty())
            a.import_fn(h, (const uint8_t *)text.data(), text.size());
    }
    ~Session() {
        if (h && Engine().free_fn) Engine().free_fn(h);
    }
    void persist() {
        EngineApi &a = Engine();
        if (!h || !a.export_fn) return;
        std::string text = CallText(a.export_fn, h);
        FILE *f = _wfopen(UserdictPath().c_str(), L"wb");
        if (!f) return;
        fwrite(text.data(), 1, text.size(), f);
        fclose(f);
    }
    std::string input() { return Engine().input ? CallText(Engine().input, h) : ""; }
    std::string composition() {
        return Engine().composition ? CallText(Engine().composition, h) : "";
    }
    std::vector<std::string> candidates(int limit = 9) {
        std::vector<std::string> out;
        EngineApi &a = Engine();
        if (!h || !a.cand_count || !a.cand) return out;
        int32_t count = a.cand_count(h);
        for (int32_t i = 0; i < count && (int)i < limit; i++) {
            std::vector<uint8_t> buf(65536);
            int32_t n = a.cand(h, (uint64_t)i, buf.data(), buf.size());
            if (n <= 0) break;
            out.emplace_back((const char *)buf.data(), (size_t)n);
        }
        return out;
    }
};

// ------------------------------------------------------------------
// Edit session helper: runs a lambda inside a TSF edit lock.
class EditSession : public ITfEditSession {
    LONG ref = 1;
    ITfContext *ctx;
    TfEditCookie cookie = 0;
    std::function<HRESULT(ITfContext *, TfEditCookie)> fn;
public:
    EditSession(ITfContext *c, std::function<HRESULT(ITfContext *, TfEditCookie)> f)
        : ctx(c), fn(std::move(f)) { ctx->AddRef(); }
    virtual ~EditSession() { ctx->Release(); }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppv = this; AddRef(); return S_OK;
        }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = InterlockedDecrement(&ref);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override {
        return fn(ctx, ec);
    }
};

static HRESULT WithEdit(ITfContext *ctx, TfClientId tid, bool readOnly,
                        std::function<HRESULT(ITfContext *, TfEditCookie)> fn) {
    EditSession *sess = new EditSession(ctx, std::move(fn));
    HRESULT phr = E_FAIL;
    HRESULT hr = ctx->RequestEditSession(
        tid, sess, TF_ES_SYNC | (readOnly ? TF_ES_READ : TF_ES_READWRITE), &phr);
    sess->Release();
    return FAILED(hr) ? hr : phr;
}

static std::wstring ToWide(const std::string &utf8) {
    if (utf8.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(),
                                  nullptr, 0);
    std::wstring out((size_t)len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), (int)utf8.size(), &out[0], len);
    return out;
}

// ------------------------------------------------------------------
// Candidate UI element. Full ITfCandidateListUIElement exists in
// the MSVC Windows SDK; MinGW headers stop at ITfUIElement, so
// the candidate methods are compiled only under MSVC and the
// generic element below still compiles/runs as a description.
class CandidateUIElement
#if defined(_MSC_VER)
    : public ITfCandidateListUIElement
#else
    : public ITfUIElement
#endif
{
    LONG ref = 1;
public:
    std::vector<std::string> cands;
    ULONG selected = 0;
    bool shown = true;

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfUIElement)) {
            *ppv = this; AddRef(); return S_OK;
        }
#if defined(_MSC_VER)
        if (IsEqualIID(riid, IID_ITfCandidateListUIElement)) {
            *ppv = this; AddRef(); return S_OK;
        }
#endif
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = InterlockedDecrement(&ref);
        if (r == 0) delete this;
        return r;
    }
    // ITfUIElement
    HRESULT STDMETHODCALLTYPE GetDescription(BSTR *pbstr) override {
        if (!pbstr) return E_INVALIDARG;
        std::string s = cands.empty() ? std::string()
                                      : cands[selected < cands.size() ? selected : 0];
        *pbstr = SysAllocString(ToWide(s).c_str());
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetGUID(GUID *pguid) override {
        if (!pguid) return E_INVALIDARG;
        *pguid = CLSID_OkhoraTIP;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Show(BOOL show) override {
        shown = show != FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE IsShown(BOOL *pshow) override {
        if (!pshow) return E_INVALIDARG;
        *pshow = shown ? TRUE : FALSE;
        return S_OK;
    }
#if defined(_MSC_VER)
    // ITfCandidateListUIElement (Windows SDK msctf.h). The
    // system candidate UI queries count/string/selection and
    // paging through these; GetUpdatedFlags reports what
    // changed since the last query (TF_CLUIE_* flags).
    DWORD updatedFlags = TF_CLUIE_COUNTCHANGED | TF_CLUIE_SELECTIONCHANGED |
                         TF_CLUIE_STRINGCHANGED;
    ITfDocumentMgr *docMgr = nullptr;
    UINT currentPage = 0;

    ~CandidateUIElement() { if (docMgr) docMgr->Release(); }

    void SetCandidates(const std::vector<std::string> &newCands) {
        cands = newCands;
        selected = 0;
        currentPage = 0;
        updatedFlags |= TF_CLUIE_COUNTCHANGED | TF_CLUIE_SELECTIONCHANGED |
                        TF_CLUIE_STRINGCHANGED | TF_CLUIE_PAGEINDEXCHANGED |
                        TF_CLUIE_CURRENTPAGECHANGED;
    }
    void SetDocMgr(ITfDocumentMgr *dim) {
        if (dim == docMgr) return;
        if (docMgr) docMgr->Release();
        docMgr = dim;
        if (docMgr) docMgr->AddRef();
        updatedFlags |= TF_CLUIE_DOCUMENTMGRCHANGED;
    }
    UINT PageCount(UINT uPageSize) const {
        return cands.empty() ? 0
                             : (UINT)((cands.size() + uPageSize - 1) / uPageSize);
    }

    HRESULT STDMETHODCALLTYPE GetUpdatedFlags(DWORD *pdwUpdatedFlags) override {
        if (!pdwUpdatedFlags) return E_INVALIDARG;
        *pdwUpdatedFlags = updatedFlags;
        updatedFlags = 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDocumentMgr(ITfDocumentMgr **ppDocMgr) override {
        if (!ppDocMgr) return E_INVALIDARG;
        if (!docMgr) { *ppDocMgr = nullptr; return E_FAIL; }
        *ppDocMgr = docMgr;
        docMgr->AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCount(UINT *puCount) override {
        if (!puCount) return E_INVALIDARG;
        *puCount = (UINT)cands.size();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetSelection(UINT *puSelectedIndex) override {
        if (!puSelectedIndex) return E_INVALIDARG;
        *puSelectedIndex = (UINT)selected;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetString(UINT uIndex, BSTR *pbstr) override {
        if (!pbstr || uIndex >= cands.size()) return E_INVALIDARG;
        *pbstr = SysAllocString(ToWide(cands[uIndex]).c_str());
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetPageIndex(UINT *puPageIdx, UINT uPageSize,
                                           UINT *puCount) override {
        if (!puCount || uPageSize == 0) return E_INVALIDARG;
        UINT pages = PageCount(uPageSize);
        if (puPageIdx)
            for (UINT i = 0; i < pages; i++) puPageIdx[i] = i * uPageSize;
        *puCount = pages;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetPageIndex(UINT *puPageIdx, UINT uPageSize) override {
        if (!puPageIdx || uPageSize == 0) return E_INVALIDARG;
        // puPageIdx[i] is the first candidate index on page i
        // (as filled by GetPageIndex); the current page is the
        // last page whose first index is <= the selection.
        UINT pages = PageCount(uPageSize);
        UINT page = 0;
        for (UINT i = 0; i < pages; i++)
            if (puPageIdx[i] <= selected) page = i;
        currentPage = page;
        updatedFlags |= TF_CLUIE_PAGEINDEXCHANGED | TF_CLUIE_CURRENTPAGECHANGED;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentPage(UINT *puPage) override {
        if (!puPage) return E_INVALIDARG;
        *puPage = currentPage;
        return S_OK;
    }
#endif
};

// ------------------------------------------------------------------
class OkhorTIP : public ITfTextInputProcessor,
                 public ITfKeyEventSink,
                 public ITfCompositionSink {
    LONG ref = 1;
    ITfThreadMgr *threadMgr = nullptr;
    TfClientId clientId = 0;
    ITfKeystrokeMgr *keystrokeMgr = nullptr;
    ITfUIElementMgr *uiMgr = nullptr;
    DWORD uiCookie = TF_INVALID_COOKIE;
    ITfComposition *composition = nullptr;
    ITfContext *compContext = nullptr;
    bool composing = false;
    bool keyEaten_ = false;
    Session *session = nullptr;
    CandidateUIElement *candElem = nullptr;

    void EnsureSession() {
        if (!session) session = new Session();
    }
    void EndNow(TfEditCookie ec) {
        if (composition) composition->EndComposition(ec);
        // OnCompositionTerminated clears the pointers.
    }
    void HideCandidates() {
        if (uiMgr && uiCookie != TF_INVALID_COOKIE) {
            uiMgr->EndUIElement(uiCookie);
            uiCookie = TF_INVALID_COOKIE;
        }
        if (candElem) { delete candElem; candElem = nullptr; }
    }
    void ShowCandidates(ITfContext *ctx, TfEditCookie ec) {
        (void)ctx; (void)ec;
        if (!uiMgr || !session) return;
        std::vector<std::string> cands = session->candidates();
#if defined(_MSC_VER)
        if (cands.size() < 2) { HideCandidates(); return; }
        if (!candElem) candElem = new CandidateUIElement();
        candElem->SetCandidates(cands);
        candElem->shown = true;
        ITfDocumentMgr *dim = nullptr;
        if (threadMgr && SUCCEEDED(threadMgr->GetFocus(&dim)) && dim) {
            candElem->SetDocMgr(dim);
            dim->Release();
        }
        BOOL show = TRUE;
        if (uiCookie == TF_INVALID_COOKIE)
            uiMgr->BeginUIElement(candElem, &show, &uiCookie);
        else
            candElem->Show(TRUE);
#else
        (void)cands;  // MinGW build: composition + digit keys only (see header)
#endif
    }

    // Set the composition text, starting a composition if needed.
    HRESULT SetCompositionText(ITfContext *ctx, TfEditCookie ec,
                               const std::wstring &text) {
        ITfRange *range = nullptr;
        HRESULT hr;
        if (composition) {
            hr = composition->GetRange(&range);
            if (FAILED(hr) || !range) return E_FAIL;
        } else {
            TF_SELECTION sel;
            ULONG fetched = 0;
            hr = ctx->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched);
            if (FAILED(hr) || fetched == 0) return E_FAIL;
            ITfContextComposition *compMgr = nullptr;
            hr = ctx->QueryInterface(IID_ITfContextComposition, (void **)&compMgr);
            if (SUCCEEDED(hr) && compMgr) {
                hr = compMgr->StartComposition(ec, sel.range, this, &composition);
                compMgr->Release();
            }
            if (sel.range) {
                if (SUCCEEDED(hr) && composition)
                    hr = composition->GetRange(&range);
                sel.range->Release();
            }
            if (FAILED(hr) || !composition) return E_FAIL;
            composing = true;
            if (ctx != compContext) {
                if (compContext) compContext->Release();
                compContext = ctx; ctx->AddRef();
            }
        }
        if (!range) return E_FAIL;
        hr = range->SetText(ec, 0, text.c_str(), (LONG)text.size());
        if (SUCCEEDED(hr)) {
            range->Collapse(ec, TF_ANCHOR_END);
            TF_SELECTION sel;
            sel.range = range; range->AddRef();
            sel.style.ase = TF_AE_END;
            sel.style.fInterimChar = FALSE;
            hr = ctx->SetSelection(ec, 1, &sel);
            sel.range->Release();
        }
        range->Release();
        return hr;
    }
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, IID_ITfTextInputProcessor)) *ppv = this;
        else if (IsEqualIID(riid, IID_ITfKeyEventSink)) *ppv = this;
        else if (IsEqualIID(riid, IID_ITfCompositionSink)) *ppv = this;
        else return E_NOINTERFACE;
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = InterlockedDecrement(&ref);
        if (r == 0) delete this;
        return r;
    }

    // ITfTextInputProcessor
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr *ptim, TfClientId tid) override {
        threadMgr = ptim; threadMgr->AddRef();
        clientId = tid;
        EnsureSession();
        HRESULT hr = ptim->QueryInterface(IID_ITfKeystrokeMgr, (void **)&keystrokeMgr);
        if (FAILED(hr) || !keystrokeMgr) return E_FAIL;
        hr = keystrokeMgr->AdviseKeyEventSink(tid, this, TRUE);
        ptim->QueryInterface(IID_ITfUIElementMgr, (void **)&uiMgr);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Deactivate() override {
        if (composing) ResetComposition();
        if (keystrokeMgr) {
            keystrokeMgr->UnadviseKeyEventSink(clientId);
            keystrokeMgr->Release(); keystrokeMgr = nullptr;
        }
        HideCandidates();
        if (uiMgr) { uiMgr->Release(); uiMgr = nullptr; }
        if (threadMgr) { threadMgr->Release(); threadMgr = nullptr; }
        if (session) { delete session; session = nullptr; }
        return S_OK;
    }

    // ITfKeyEventSink
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL fActive) override {
        if (!fActive && composing) ResetComposition();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext *, WPARAM wParam, LPARAM, BOOL *pfEaten) override {
        if (pfEaten) *pfEaten = KeyWouldHandle(wParam) ? TRUE : FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext *, WPARAM, LPARAM, BOOL *pfEaten) override {
        if (pfEaten) *pfEaten = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext *pic, WPARAM wParam, LPARAM lParam, BOOL *pfEaten) override {
        HRESULT hr = HandleKey(pic, wParam, lParam);
        if (pfEaten) *pfEaten = keyEaten_ ? TRUE : FALSE;
        keyEaten_ = false;
        return hr;
    }
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext *, WPARAM, LPARAM, BOOL *pfEaten) override {
        if (pfEaten) *pfEaten = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext *, REFGUID, BOOL *pfEaten) override {
        if (pfEaten) *pfEaten = FALSE;
        return S_OK;
    }

    // ITfCompositionSink
    HRESULT STDMETHODCALLTYPE OnCompositionTerminated(TfEditCookie, ITfComposition *pComp) override {
        if (composition == pComp) {
            composition->Release(); composition = nullptr;
            composing = false;
            HideCandidates();
        }
        return S_OK;
    }

private:
    bool KeyWouldHandle(WPARAM wParam) {
        if (!session || !session->h) return false;
        bool comp = composing && !session->input().empty();
        if (wParam == VK_BACK || wParam == VK_ESCAPE) return comp;
        if (wParam == VK_RETURN || wParam == VK_SPACE) return comp;
        if (wParam >= '1' && wParam <= '9') return comp;
        if (comp) return true;  // characters extend the word
        return wParam >= 0x41 && wParam <= 0x5A;  // letters start a word
    }

    void ResetComposition() {
        EnsureSession();
        if (session && session->h && Engine().reset) Engine().reset(session->h);
        if (composing && compContext) {
            ITfContext *ctx = compContext; ctx->AddRef();
            WithEdit(ctx, clientId, FALSE, [&](ITfContext *, TfEditCookie ec) -> HRESULT {
                EndNow(ec);
                return S_OK;
            });
            ctx->Release();
        }
    }

    HRESULT HandleKey(ITfContext *pic, WPARAM wParam, LPARAM lParam) {
        if (!pic) return E_INVALIDARG;
        EnsureSession();
        if (!session || !session->h) return S_OK;  // no engine: pass through
        EngineApi &a = Engine();
        bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        bool handled = false;
        std::wstring commitText;
        bool wantCommit = false;
        bool wantReset = false;

        // Ctrl+Alt+T cycles the engine layout.
        if (ctrl && alt && wParam == 'T') {
            session->layout = (session->layout + 1) % LAYOUT_COUNT;
            if (a.set_layout)
                a.set_layout(session->h, (const uint8_t *)LAYOUT_IDS[session->layout],
                             strlen(LAYOUT_IDS[session->layout]));
            handled = true;
            if (composing) { /* fall through to refresh preedit */ }
            else return S_OK;
        } else if (wParam == VK_BACK) {
            if (composing && a.backspace) a.backspace(session->h);
            handled = composing;
        } else if (wParam == VK_ESCAPE) {
            if (composing) { wantReset = true; handled = true; }
        } else if (wParam == VK_RETURN || wParam == VK_SPACE) {
            if (composing) {
                std::vector<uint8_t> buf(65536);
                int32_t n = a.commit(session->h, 0, buf.data(), buf.size());
                if (n > 0) commitText = ToWide(std::string((const char *)buf.data(), (size_t)n));
                if (wParam == VK_SPACE) commitText += L" ";
                session->persist();
                wantCommit = true; handled = true;
            }
        } else if (wParam >= '1' && wParam <= '9' && composing) {
            uint64_t idx = (uint64_t)(wParam - '1');
            if (a.cand_count && idx < (uint64_t)a.cand_count(session->h)) {
                std::vector<uint8_t> buf(65536);
                int32_t n = a.commit(session->h, idx, buf.data(), buf.size());
                if (n > 0) commitText = ToWide(std::string((const char *)buf.data(), (size_t)n));
                session->persist();
                wantCommit = true; handled = true;
            }
        } else if (!ctrl && !alt) {
            // Regular characters via the active keyboard layout.
            BYTE kb[256]; GetKeyboardState(kb);
            WCHAR wc[2] = {0, 0};
            int mapped = ToUnicodeEx((UINT)wParam, (UINT)((lParam >> 16) & 0xFF),
                                     kb, wc, 2, 0, nullptr);
            if (mapped == 1 && wc[0] != 0 && wc[0] != L' ') {
                char utf8[8];
                int len = WideCharToMultiByte(CP_UTF8, 0, wc, 1, utf8, 8, nullptr, nullptr);
                if (len > 0 && a.feed && a.feed(session->h, (const uint8_t *)utf8, (size_t)len) == 0)
                    handled = true;
            }
        }
        keyEaten_ = handled;
        if (!handled) return S_OK;

        std::string pre = wantReset ? "" : session->composition();
        bool nowComposing = !wantReset && !wantCommit && !session->input().empty();
        HRESULT hr = WithEdit(pic, clientId, FALSE, [&](ITfContext *ctx, TfEditCookie ec) -> HRESULT {
            if (wantReset) {
                if (composition) EndNow(ec);
                return S_OK;
            }
            if (wantCommit) {
                HRESULT h2 = SetCompositionText(ctx, ec, commitText);
                if (composition) EndNow(ec);
                return h2;
            }
            if (nowComposing) {
                HRESULT h2 = SetCompositionText(ctx, ec, ToWide(pre));
                ShowCandidates(ctx, ec);
                return h2;
            }
            if (composition) EndNow(ec);
            return S_OK;
        });
        return hr;
    }
};

// ------------------------------------------------------------------
// COM server plumbing
static LONG volatile g_refs = 0;
static HINSTANCE g_hinst = nullptr;

BOOL APIENTRY DllMain(HMODULE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hinst = hinst;
        DisableThreadLibraryCalls(hinst);
    }
    return TRUE;
}
static HMODULE _self_module() { return g_hinst; }

class ClassFactory : public IClassFactory {
    LONG ref = 1;
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppv = this; AddRef(); return S_OK;
        }
        *ppv = nullptr; return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&ref); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = InterlockedDecrement(&ref);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown *, REFIID riid, void **ppv) override {
        if (!ppv) return E_INVALIDARG;
        OkhorTIP *tip = new OkhorTIP();
        HRESULT hr = tip->QueryInterface(riid, ppv);
        tip->Release();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL fLock) override {
        if (fLock) InterlockedIncrement(&g_refs);
        else InterlockedDecrement(&g_refs);
        return S_OK;
    }
};

class OkhorTIPFactorySink {};  // (TIP activation is via CLSID only)

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, void **ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (!IsEqualCLSID(rclsid, CLSID_OkhoraTIP)) return CLASS_E_CLASSNOTAVAILABLE;
    ClassFactory *f = new ClassFactory();
    HRESULT hr = f->QueryInterface(riid, ppv);
    f->Release();
    return hr;
}

STDAPI DllCanUnloadNow() { return g_refs == 0 ? S_OK : S_FALSE; }

// ------------------------------------------------------------------
// Registration (DllRegisterServer / regsvr32)
static std::wstring GuidString(const GUID &g) {
    wchar_t buf[64];
    swprintf(buf, 64, L"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
             g.Data1, g.Data2, g.Data3,
             g.Data4[0], g.Data4[1], g.Data4[2], g.Data4[3],
             g.Data4[4], g.Data4[5], g.Data4[6], g.Data4[7]);
    return buf;
}

static bool RegSetSz(HKEY root, const std::wstring &sub, const wchar_t *name,
                     const std::wstring &value) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return false;
    LONG r = RegSetValueExW(k, name, 0, REG_SZ, (const BYTE *)value.c_str(),
                            (DWORD)(value.size() + 1) * sizeof(wchar_t));
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}
static bool RegSetDword(HKEY root, const std::wstring &sub, const wchar_t *name, DWORD v) {
    HKEY k = nullptr;
    if (RegCreateKeyExW(root, sub.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr) != ERROR_SUCCESS)
        return false;
    LONG r = RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE *)&v, sizeof v);
    RegCloseKey(k);
    return r == ERROR_SUCCESS;
}
static void RegDeleteTree(const std::wstring &sub) {
    SHDeleteKeyW(HKEY_LOCAL_MACHINE, sub.c_str());
}

STDAPI DllRegisterServer() {
    wchar_t dllPath[MAX_PATH];
    if (!GetModuleFileNameW(_self_module(), dllPath, MAX_PATH)) return E_FAIL;
    std::wstring clsid = GuidString(CLSID_OkhoraTIP);
    std::wstring profile = GuidString(GUID_OkhoraProfile);
    std::wstring clsKey = L"CLSID\\" + clsid;
    bool ok = true;
    ok &= RegSetSz(HKEY_CLASSES_ROOT, clsKey, nullptr, L"Okhor Bangla TIP");
    ok &= RegSetSz(HKEY_CLASSES_ROOT, clsKey + L"\\InprocServer32", nullptr, dllPath);
    ok &= RegSetSz(HKEY_CLASSES_ROOT, clsKey + L"\\InprocServer32", L"ThreadingModel", L"Apartment");

    std::wstring tipKey = L"SOFTWARE\\Microsoft\\CTF\\TIP\\" + clsid;
    wchar_t langBuf[16];
    swprintf(langBuf, 16, L"%04X", LANGID_BANGLA_BD);
    std::wstring profKey = tipKey + L"\\LanguageProfile\\0x" + langBuf + L"\\" + profile;
    ok &= RegSetSz(HKEY_LOCAL_MACHINE, profKey, L"Description", L"Okhor Bangla");
    ok &= RegSetSz(HKEY_LOCAL_MACHINE, profKey, L"IconFile", dllPath);
    ok &= RegSetDword(HKEY_LOCAL_MACHINE, profKey, L"IconIndex", 0);
    ok &= RegSetDword(HKEY_LOCAL_MACHINE, profKey, L"Enable", 1);
    ok &= RegSetSz(HKEY_LOCAL_MACHINE, profKey, L"DisplayDescription", L"Okhor Bangla");

    // Keyboard category: GUID_TFCAT_TIP_KEYBOARD (from msctf.h)
    wchar_t catBuf[64];
    swprintf(catBuf, 64, L"{%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
             GUID_TFCAT_TIP_KEYBOARD.Data1, GUID_TFCAT_TIP_KEYBOARD.Data2,
             GUID_TFCAT_TIP_KEYBOARD.Data3,
             GUID_TFCAT_TIP_KEYBOARD.Data4[0], GUID_TFCAT_TIP_KEYBOARD.Data4[1],
             GUID_TFCAT_TIP_KEYBOARD.Data4[2], GUID_TFCAT_TIP_KEYBOARD.Data4[3],
             GUID_TFCAT_TIP_KEYBOARD.Data4[4], GUID_TFCAT_TIP_KEYBOARD.Data4[5],
             GUID_TFCAT_TIP_KEYBOARD.Data4[6], GUID_TFCAT_TIP_KEYBOARD.Data4[7]);
    std::wstring catKey = tipKey + L"\\Category\\Item\\" + catBuf;
    ok &= RegSetDword(HKEY_LOCAL_MACHINE, catKey, L"", 1);
    return ok ? S_OK : E_FAIL;
}

STDAPI DllUnregisterServer() {
    std::wstring clsid = GuidString(CLSID_OkhoraTIP);
    RegDeleteTree(L"CLSID\\" + clsid);
    // HKCR delete above goes through HKLM-backed Classes; TIP key:
    RegDeleteTree(L"SOFTWARE\\Microsoft\\CTF\\TIP\\" + clsid);
    return S_OK;
}
