// EmbeddedBrowser: WebView2-based in-program browser for filecrypt containers.
// See EmbeddedBrowser.h for the design. All WebView2 work runs on the UI thread.
#include "EmbeddedBrowser.h"
#include "DownloadManager.h"
#include "LocalServer.h"
#include "Settings.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <functional>
#include <sstream>

#pragma comment(lib, "shlwapi.lib")

namespace EasyDownload {

// Same message id as MainWindow.cpp (WM_APP + 201): the main window's
// WM_EXT_DOWNLOAD handler turns a DownloadRequest into a real task.
#define WM_EXT_DOWNLOAD_MSG (WM_APP + 201)
#define IDT_BUTTON_POLL 1
#define MAX_BUTTON_POLL 120

static const wchar_t* kBrowserClass = L"EasyDownloadBrowserWindow";

EmbeddedBrowser& EmbeddedBrowser::Instance() {
    static EmbeddedBrowser inst;
    return inst;
}

EmbeddedBrowser::EmbeddedBrowser() {}
EmbeddedBrowser::~EmbeddedBrowser() { Close(); }

void EmbeddedBrowser::Log(const std::wstring& msg) {
    // Reuse the program debug log so the flow is traceable.
    std::wstring line = L"[EmbeddedBrowser] " + msg + L"\n";
    OutputDebugStringW(line.c_str());
    // Also append to the same debug log file the rest of the program uses.
    wchar_t tmp[MAX_PATH] = { 0 };
    if (GetTempPathW(MAX_PATH, tmp)) {
        std::wstring path = std::wstring(tmp) + L"easydownload-debug.log";
        FILE* f = nullptr;
        if (_wfopen_s(&f, path.c_str(), L"a, ccs=UTF-8") == 0 && f) {
            // Timestamp HH:MM:SS like the other log lines.
            SYSTEMTIME st{};
            GetLocalTime(&st);
            fwprintf(f, L"%d:%d:%d [EmbeddedBrowser] %s\n", st.wHour, st.wMinute, st.wSecond, msg.c_str());
            fclose(f);
        }
    }
}

std::wstring EmbeddedBrowser::GetUserDataFolder() {
    wchar_t* p = nullptr;
    std::wstring folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, NULL, &p)) && p) {
        folder = std::wstring(p) + L"\\EasyDownload\\WebView2";
        CoTaskMemFree(p);
    } else {
        wchar_t exe[MAX_PATH] = { 0 };
        GetModuleFileNameW(NULL, exe, MAX_PATH);
        std::wstring dir = exe;
        size_t pos = dir.find_last_of(L"\\/");
        if (pos != std::wstring::npos) dir = dir.substr(0, pos);
        folder = dir + L"\\WebView2Data";
    }
    return folder;
}

void EmbeddedBrowser::StartContainer(HWND hMainWnd, const std::wstring& containerUrl) {
    m_hMainWnd = hMainWnd;
    m_containerUrl = containerUrl;
    m_containerId = ExtractContainerId(containerUrl);
    m_group = L"filecrypt:" + m_containerId;
    m_links.clear();
    m_linkIndex = 0;
    m_state = State::CreatingWebView;
    Log(L"StartContainer url=" + containerUrl + L" group=" + m_group);

    if (!CreateBrowserWindow()) {
        MessageBoxW(m_hMainWnd, L"내장 브라우저 창을 만들 수 없습니다.", L"EasyDownload", MB_OK | MB_ICONWARNING);
        return;
    }
    ShowWindow(m_hWnd, SW_SHOW);
    SetForegroundWindow(m_hWnd);
    if (m_webView) {
        // WebView2 already ready (a previous container ran): navigate
        // straight to the new container.
        m_state = State::LoadingContainer;
        Log(L"WebView2 already ready, navigating to container");
        Navigate(m_containerUrl);
    } else {
        EnsureWebView();
    }
}

void EmbeddedBrowser::Close() {
    StopButtonPoll();
    if (m_webView) {
        if (m_handlersAdded) {
            m_webView->remove_NavigationCompleted(m_navCompletedToken);
            if (m_webView4) m_webView4->remove_DownloadStarting(m_downloadStartingToken);
            m_handlersAdded = false;
        }
        m_webView.Reset();
    }
    m_webView4.Reset();
    m_webView2.Reset();
    m_controller.Reset();
    m_state = State::Idle;
    if (m_hWnd) {
        HWND h = m_hWnd;
        m_hWnd = NULL;
        DestroyWindow(h);
    }
}

bool EmbeddedBrowser::CreateBrowserWindow() {
    if (m_hWnd) return true;
    HINSTANCE hInst = GetModuleHandleW(NULL);
    WNDCLASSW wc{};
    if (!GetClassInfoW(hInst, kBrowserClass, &wc)) {
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = BrowserWndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        wc.lpszClassName = kBrowserClass;
        if (!RegisterClassW(&wc)) return false;
    }
    int w = 1100, h = 750;
    int x = (GetSystemMetrics(SM_CXSCREEN) - w) / 2;
    int y = (GetSystemMetrics(SM_CYSCREEN) - h) / 2;
    m_hWnd = CreateWindowExW(0, kBrowserClass, L"EasyDownload 브라우저 - filecrypt",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        x, y, w, h, NULL, NULL, hInst, this);
    return m_hWnd != NULL;
}

LRESULT CALLBACK EmbeddedBrowser::BrowserWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    EmbeddedBrowser* self = nullptr;
    if (uMsg == WM_NCCREATE) {
        auto cs = (CREATESTRUCTW*)lParam;
        self = (EmbeddedBrowser*)cs->lpCreateParams;
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)self);
        self->m_hWnd = hWnd;
    } else {
        self = (EmbeddedBrowser*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    }
    if (self) {
        LRESULT r = self->HandleMessage(uMsg, wParam, lParam);
        if (uMsg == WM_NCDESTROY) self->m_hWnd = NULL;
        return r;
    }
    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

LRESULT EmbeddedBrowser::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_SIZE:
        if (m_controller) {
            RECT r{};
            GetClientRect(m_hWnd, &r);
            m_controller->put_Bounds(r);
        }
        return 0;
    case WM_TIMER:
        if (wParam == IDT_BUTTON_POLL) PollButton();
        else if (wParam == 2) { KillTimer(m_hWnd, 2); Close(); }
        return 0;
    case WM_CLOSE:
        Close();
        return 0;
    case WM_DESTROY:
        m_hWnd = NULL;
        return 0;
    }
    return DefWindowProcW(m_hWnd, uMsg, wParam, lParam);
}

void EmbeddedBrowser::EnsureWebView() {
    if (m_webView || m_webViewCreating) return;
    m_webViewCreating = true;
    std::wstring userData = GetUserDataFolder();
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, userData.c_str(), nullptr,
        Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [this](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
                m_webViewCreating = false;
                if (FAILED(hr) || !env) {
                    Log(L"CreateCoreWebView2Environment failed hr=" + std::to_wstring(hr));
                    MessageBoxW(m_hWnd, L"WebView2를 초기화할 수 없습니다. Microsoft Edge WebView2 Runtime이 필요합니다.", L"EasyDownload", MB_OK | MB_ICONWARNING);
                    return S_OK;
                }
                env->CreateCoreWebView2Controller(m_hWnd,
                    Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                        [this](HRESULT hr, ICoreWebView2Controller* controller) -> HRESULT {
                            if (FAILED(hr) || !controller) {
                                Log(L"CreateCoreWebView2Controller failed hr=" + std::to_wstring(hr));
                                return S_OK;
                            }
                            m_controller = controller;
                            Microsoft::WRL::ComPtr<ICoreWebView2> webView;
                            HRESULT hr2 = controller->get_CoreWebView2(&webView);
                            if (FAILED(hr2) || !webView) return S_OK;
                            m_webView = webView;
                            // DownloadStarting is on ICoreWebView2_4, CookieManager on ICoreWebView2_2.
                            webView.As(&m_webView4);
                            webView.As(&m_webView2);
                            RECT r{};
                            GetClientRect(m_hWnd, &r);
                            controller->put_Bounds(r);
                            OnWebViewReady(S_OK);
                            return S_OK;
                        }).Get());
                return S_OK;
            }).Get());
    if (FAILED(hr)) {
        m_webViewCreating = false;
        Log(L"CreateCoreWebView2EnvironmentWithOptions call failed hr=" + std::to_wstring(hr));
    }
}

void EmbeddedBrowser::OnWebViewReady(HRESULT /*hr*/) {
    if (!m_webView) return;
    // NavigationCompleted: drive the state machine.
    m_webView->add_NavigationCompleted(
        Microsoft::WRL::Callback<ICoreWebView2NavigationCompletedEventHandler>(
            [this](ICoreWebView2* /*sender*/, ICoreWebView2NavigationCompletedEventArgs* args) -> HRESULT {
                BOOL ok = FALSE;
                if (args) args->get_IsSuccess(&ok);
                if (!ok) { Log(L"Navigation failed"); return S_OK; }
                LPWSTR uri = nullptr;
                if (SUCCEEDED(m_webView->get_Source(&uri)) && uri) {
                    m_currentPageUrl = uri;
                    CoTaskMemFree(uri);
                }
                if (m_state == State::LoadingContainer) {
                    OnContainerLoaded();
                } else if (m_state == State::LoadingLink) {
                    OnLinkPageLoaded();
                }
                return S_OK;
            }).Get(), &m_navCompletedToken);
    // DownloadStarting: intercept the filekeeper download, cancel the
    // browser download, and hand the URL to the program downloader.
    // (DownloadStarting lives on ICoreWebView2_4.)
    if (m_webView4) {
        m_webView4->add_DownloadStarting(
            Microsoft::WRL::Callback<ICoreWebView2DownloadStartingEventHandler>(
                [this](ICoreWebView2* /*sender*/, ICoreWebView2DownloadStartingEventArgs* args) -> HRESULT {
                    if (!args) return S_OK;
                    Microsoft::WRL::ComPtr<ICoreWebView2DownloadOperation> op;
                    if (FAILED(args->get_DownloadOperation(&op)) || !op) return S_OK;
                    OnDownloadStarting(op.Get());
                    args->put_Cancel(TRUE);
                    return S_OK;
                }).Get(), &m_downloadStartingToken);
    }
    m_handlersAdded = true;
    m_state = State::LoadingContainer;
    Log(L"WebView2 ready, navigating to container");
    Navigate(m_containerUrl);
}

void EmbeddedBrowser::Navigate(const std::wstring& url) {
    if (m_webView) m_webView->Navigate(url.c_str());
}

void EmbeddedBrowser::RunScript(const std::wstring& js, std::function<void(const std::wstring&)> onResult) {
    if (!m_webView) { if (onResult) onResult(L""); return; }
    m_webView->ExecuteScript(js.c_str(),
        Microsoft::WRL::Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
            [onResult](HRESULT hr, LPCWSTR result) -> HRESULT {
                if (onResult) onResult(FAILED(hr) || !result ? L"" : std::wstring(result));
                return S_OK;
            }).Get());
}

void EmbeddedBrowser::OnContainerLoaded() {
    m_state = State::ExtractingLinks;
    Log(L"Container loaded, extracting links");
    // One line per link: absoluteUrl|displayName. Newlines inside names are stripped.
    const std::wstring js =
        L"(() => { const lines = []; "
        L"document.querySelectorAll('a[href*=\"/Link/\"]').forEach(a => { "
        L"const href = a.getAttribute('href') || ''; "
        L"if (!/\\/Link\\/[A-F0-9]+\\.html?$/i.test(href)) return; "
        L"const url = new URL(href, location.href).href; "
        L"let name = (a.textContent || '').trim(); "
        L"if (!name) { const row = a.closest('tr') || a.parentElement; "
        L"name = row ? (row.textContent || '').trim().split('\\n')[0] : ''; } "
        // Row text concatenates filename + host + size, e.g. "Game.part01.rarfilekeeper.net5.00 GB".
        // Keep only the filename part (up to and including its extension).
        L"const m = name.match(/^(.*?\.(?:tar\.gz|tar\.bz2|tar\.xz|tar\.zst|tbz2|txz|tgz|rar|zip|7z|tar|gz|bz2|xz|iso|img|exe|msi|pdf|mp4|mkv|avi|mov|mp3|flac|epub|cbz|cbr|nsp|nsz|xci|pkg|wbfs|rvz|nds|3ds|cia|wad|elf|bin|cue|apk|ipa|dmg|deb|rpm|cab|lz4|zst|par2|srt|ass|vtt|txt|doc|docx|xls|xlsx|ppt|pptx|jpg|jpeg|png|gif|webp|bmp|tiff|svg|psd|ai|ttf|otf|woff|woff2|eot|001|002|003|004|005|006|007|008|009|010))/i); "
        L"if (m) name = m[1]; "
        L"lines.push(url + '|' + name.replace(/[\\r\\n|]/g, ' ')); }); "
        L"return lines.join('\\n'); })()";
    RunScript(js, [this](const std::wstring& result) { OnLinksExtracted(result); });
}

void EmbeddedBrowser::OnLinksExtracted(const std::wstring& jsonResult) {
    std::wstring text = JsonUnescape(jsonResult);
    m_links.clear();
    std::wstringstream ss(text);
    std::wstring line;
    while (std::getline(ss, line)) {
        if (line.empty()) continue;
        size_t sep = line.find(L'|');
        Link lk;
        lk.url = (sep == std::wstring::npos) ? line : line.substr(0, sep);
        lk.name = (sep == std::wstring::npos) ? L"" : line.substr(sep + 1);
        // Trim name.
        size_t a = lk.name.find_first_not_of(L" \t");
        size_t b = lk.name.find_last_not_of(L" \t");
        if (a != std::wstring::npos) lk.name = lk.name.substr(a, b - a + 1);
        else lk.name.clear();
        if (!lk.url.empty()) m_links.push_back(lk);
    }
    Log(L"Extracted links=" + std::to_wstring(m_links.size()));
    if (m_links.empty()) {
        MessageBoxW(m_hWnd, L"컨테이너에서 파일 링크를 찾지 못했습니다.", L"EasyDownload", MB_OK | MB_ICONWARNING);
        Finish(L"링크를 찾지 못했습니다.");
        return;
    }
    m_linkIndex = 0;
    AdvanceToNextLink();
}

void EmbeddedBrowser::AdvanceToNextLink() {
    if (m_linkIndex >= m_links.size()) {
        Finish(L"컨테이너 다운로드가 모두 큐에 들어갔습니다.");
        return;
    }
    const Link& lk = m_links[m_linkIndex];
    Log(L"Opening link " + std::to_wstring(m_linkIndex + 1) + L"/" + std::to_wstring(m_links.size()) + L" " + lk.url);
    m_state = State::LoadingLink;
    Navigate(lk.url);
}

void EmbeddedBrowser::OnLinkPageLoaded() {
    // filekeeper page loaded (the /Link/ redirects here). The 5s countdown
    // runs on requestAnimationFrame, which works because this is a real,
    // visible browser window. Poll for the button and click it.
    m_state = State::WaitingButton;
    StartButtonPoll();
}

void EmbeddedBrowser::StartButtonPoll() {
    StopButtonPoll();
    m_pollCount = 0;
    m_pollTimerId = SetTimer(m_hWnd, IDT_BUTTON_POLL, 1000, NULL);
}

void EmbeddedBrowser::StopButtonPoll() {
    if (m_pollTimerId) { KillTimer(m_hWnd, m_pollTimerId); m_pollTimerId = 0; }
}

void EmbeddedBrowser::PollButton() {
    if (m_state != State::WaitingButton) { StopButtonPoll(); return; }
    if (++m_pollCount > MAX_BUTTON_POLL) {
        Log(L"Button poll timeout for link " + std::to_wstring(m_linkIndex + 1) + L", skipping");
        StopButtonPoll();
        ++m_linkIndex;
        AdvanceToNextLink();
        return;
    }
    const std::wstring js =
        L"(() => { const b = document.querySelector('#download-button'); "
        L"if (!b) return 'waiting'; if (b.disabled) return 'waiting'; "
        L"b.click(); return 'clicked'; })()";
    RunScript(js, [this](const std::wstring& result) {
        if (m_state != State::WaitingButton) return;
        std::wstring r = JsonUnescape(result);
        if (r == L"clicked") {
            Log(L"Clicked Free download for link " + std::to_wstring(m_linkIndex + 1));
            StopButtonPoll();
            m_state = State::WaitingDownload;
        }
    });
}

void EmbeddedBrowser::OnButtonClicked() {
    // (Kept for clarity; the click is issued from PollButton's script.)
    m_state = State::WaitingDownload;
}

void EmbeddedBrowser::OnDownloadStarting(ICoreWebView2DownloadOperation* op) {
    if (m_state != State::WaitingDownload && m_state != State::WaitingButton) {
        // A download we did not trigger (e.g. an ad). Let WebView2 cancel it
        // anyway; we only forward downloads from the filekeeper click.
        Log(L"Ignoring unexpected download");
        return;
    }
    LPWSTR uri = nullptr;
    LPWSTR path = nullptr;
    if (op) {
        op->get_Uri(&uri);
        op->get_ResultFilePath(&path);
    }
    m_pendingUrl = uri ? uri : L"";
    std::wstring suggested = path ? FileNameFromPath(path) : L"";
    if (uri) CoTaskMemFree(uri);
    if (path) CoTaskMemFree(path);
    // Prefer the container link name (exact), fall back to the browser suggestion.
    m_pendingName = !m_links.empty() && m_linkIndex < m_links.size() && !m_links[m_linkIndex].name.empty()
        ? m_links[m_linkIndex].name : suggested;
    Log(L"DownloadStarting url=" + m_pendingUrl + L" name=" + m_pendingName);
    StopButtonPoll();
    // Fetch cookies for this download URL, then post the task.
    // (CookieManager lives on ICoreWebView2_2.)
    Microsoft::WRL::ComPtr<ICoreWebView2CookieManager> cm;
    if (m_webView2 && SUCCEEDED(m_webView2->get_CookieManager(&cm)) && cm) {
        cm->GetCookies(m_pendingUrl.c_str(),
            Microsoft::WRL::Callback<ICoreWebView2GetCookiesCompletedHandler>(
                [this](HRESULT hr, ICoreWebView2CookieList* list) -> HRESULT {
                    std::wstring cookies;
                    if (SUCCEEDED(hr) && list) {
                        UINT count = 0;
                        list->get_Count(&count);
                        for (UINT i = 0; i < count; ++i) {
                            Microsoft::WRL::ComPtr<ICoreWebView2Cookie> c;
                            if (SUCCEEDED(list->GetValueAtIndex(i, &c)) && c) {
                                LPWSTR n = nullptr, v = nullptr;
                                c->get_Name(&n);
                                c->get_Value(&v);
                                if (n && v) {
                                    if (!cookies.empty()) cookies += L"; ";
                                    cookies += std::wstring(n) + L"=" + std::wstring(v);
                                }
                                if (n) CoTaskMemFree(n);
                                if (v) CoTaskMemFree(v);
                            }
                        }
                    }
                    OnCookiesReady(cookies);
                    return S_OK;
                }).Get());
    } else {
        OnCookiesReady(L"");
    }
}

void EmbeddedBrowser::OnCookiesReady(const std::wstring& cookies) {
    PostCurrentDownload(cookies);
    // Move on to the next link only after this download was handed off.
    ++m_linkIndex;
    AdvanceToNextLink();
}

void EmbeddedBrowser::PostCurrentDownload(const std::wstring& cookies) {
    if (m_pendingUrl.empty() || !m_hMainWnd) return;
    auto* req = new DownloadRequest();
    req->url = m_pendingUrl;
    req->originalUrl = m_currentPageUrl;
    req->filename = m_pendingName;
    req->referer = m_currentPageUrl;
    req->cookies = cookies;
    req->group = m_group;
    // The main window's WM_EXT_DOWNLOAD handler does filename sanitizing,
    // sequential group chaining, and shows the progress dialog.
    PostMessageW(m_hMainWnd, WM_EXT_DOWNLOAD_MSG, (WPARAM)req, 0);
    Log(L"Posted download to main window: " + m_pendingName);
}

// Cookie-aware post: OnCookiesReady has the cookies, so stash them first.
void EmbeddedBrowser::Finish(const std::wstring& message) {
    m_state = State::Done;
    StopButtonPoll();
    Log(L"Finish: " + message);
    if (m_hMainWnd) {
        // Let the main window show the result; keep the browser window open
        // briefly so the user can see the last page, then close it.
        SetTimer(m_hWnd, 2, 1500, NULL);
    }
}

std::wstring EmbeddedBrowser::JsonUnescape(const std::wstring& s) {
    // ExecuteScript returns a JSON string literal: "..." with escapes.
    // Strip the outer quotes and decode \\, \", \n, \r, \t, \/, \uXXXX.
    if (s.size() < 2 || s.front() != L'"' || s.back() != L'"') return s;
    std::wstring out;
    out.reserve(s.size());
    for (size_t i = 1; i + 1 < s.size(); ++i) {
        wchar_t c = s[i];
        if (c == L'\\' && i + 1 < s.size() - 1) {
            wchar_t e = s[++i];
            switch (e) {
            case L'n': out += L'\n'; break;
            case L'r': out += L'\r'; break;
            case L't': out += L'\t'; break;
            case L'\\': out += L'\\'; break;
            case L'"': out += L'"'; break;
            case L'/': out += L'/'; break;
            case L'u': {
                if (i + 4 < s.size() - 1) {
                    unsigned v = 0;
                    for (int k = 0; k < 4; ++k) {
                        wchar_t h = s[++i];
                        v <<= 4;
                        if (h >= L'0' && h <= L'9') v |= (h - L'0');
                        else if (h >= L'a' && h <= L'f') v |= (h - L'a' + 10);
                        else if (h >= L'A' && h <= L'F') v |= (h - L'A' + 10);
                    }
                    out += (wchar_t)v;
                }
                break;
            }
            default: out += e; break;
            }
        } else {
            out += c;
        }
    }
    return out;
}

std::wstring EmbeddedBrowser::ExtractContainerId(const std::wstring& url) {
    // https://filecrypt.cc/Container/886DD23AE9.html -> 886DD23AE9
    size_t a = url.find(L"/Container/");
    if (a == std::wstring::npos) return L"unknown";
    a += 11; // strlen("/Container/")
    size_t b = url.find(L'.', a);
    size_t c = url.find_first_of(L"?#", a);
    size_t end = std::wstring::npos;
    if (b != std::wstring::npos) end = b;
    if (c != std::wstring::npos && (end == std::wstring::npos || c < end)) end = c;
    if (end == std::wstring::npos) end = url.size();
    if (end <= a) return L"unknown";
    return url.substr(a, end - a);
}

std::wstring EmbeddedBrowser::FileNameFromPath(const std::wstring& path) {
    size_t p = path.find_last_of(L"\\/");
    return (p == std::wstring::npos) ? path : path.substr(p + 1);
}

} // namespace EasyDownload
