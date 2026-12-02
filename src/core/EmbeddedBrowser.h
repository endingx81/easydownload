#pragma once
// EmbeddedBrowser: hosts a WebView2 (Edge/Chromium) control inside EasyDownload
// so filecrypt containers are handled entirely in-program, with no external
// Chrome and no extension.
//
// Why: filecrypt.cc blocks non-browser clients with Cloudflare 403, so the
// program can never fetch a container itself. A real browser engine is
// required. The old approach used the user's Chrome + extension, but that
// was fragile (background tabs freeze requestAnimationFrame countdowns,
// 30s give-ups, runaway 90s timers opening tabs without downloading).
// WebView2 is a real Chromium running inside our own window, so the
// countdown runs, the button appears, and we control the whole flow.
//
// Flow: StartContainer(url) -> navigate to the container -> extract the
// /Link/... rows via JS -> for each link, navigate (it redirects to
// filekeeper.net/download) -> poll for the "Free download" button and click
// it via JS -> the form POST redirects to a download, which fires
// DownloadStarting -> cancel the browser download, grab cookies, and post a
// DownloadRequest to the main window (WM_EXT_DOWNLOAD, the same path the
// extension used), chained sequentially via the filecrypt group.
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include <wrl.h>
#include <WebView2.h>

namespace EasyDownload {

class EmbeddedBrowser {
public:
    static EmbeddedBrowser& Instance();

    // Opens (or focuses) the embedded browser window and starts the
    // filecrypt container flow for the given container URL.
    void StartContainer(HWND hMainWnd, const std::wstring& containerUrl);
    // Closes the browser window and stops the flow.
    void Close();
    bool IsRunning() const { return m_hWnd != NULL; }

private:
    EmbeddedBrowser();
    ~EmbeddedBrowser();
    EmbeddedBrowser(const EmbeddedBrowser&) = delete;
    EmbeddedBrowser& operator=(const EmbeddedBrowser&) = delete;

    enum class State {
        Idle,
        CreatingWebView,
        LoadingContainer,
        ExtractingLinks,
        LoadingLink,
        WaitingButton,
        WaitingDownload,
        Done
    };

    struct Link {
        std::wstring url;
        std::wstring name;
    };

    static LRESULT CALLBACK BrowserWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam);
    bool CreateBrowserWindow();
    void EnsureWebView();
    void OnWebViewReady(HRESULT hr);
    void Navigate(const std::wstring& url);
    void RunScript(const std::wstring& js, std::function<void(const std::wstring&)> onResult);
    void OnContainerLoaded();
    void OnLinksExtracted(const std::wstring& jsonResult);
    void OnLinkPageLoaded();
    void StartButtonPoll();
    void StopButtonPoll();
    void PollButton();
    void OnButtonClicked();
    void OnDownloadStarting(ICoreWebView2DownloadOperation* op);
    void OnCookiesReady(const std::wstring& cookies);
    void PostCurrentDownload(const std::wstring& cookies);
    void AdvanceToNextLink();
    void Finish(const std::wstring& message);
    void Log(const std::wstring& msg);

    static std::wstring JsonUnescape(const std::wstring& s);
    static std::wstring ExtractContainerId(const std::wstring& url);
    static std::wstring FileNameFromPath(const std::wstring& path);
    static std::wstring GetUserDataFolder();

    HWND m_hMainWnd{ NULL };
    HWND m_hWnd{ NULL };
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> m_controller;
    Microsoft::WRL::ComPtr<ICoreWebView2> m_webView;
    // Versioned interfaces: DownloadStarting lives on ICoreWebView2_4,
    // CookieManager on ICoreWebView2_2 (not on the base ICoreWebView2).
    Microsoft::WRL::ComPtr<ICoreWebView2_4> m_webView4;
    Microsoft::WRL::ComPtr<ICoreWebView2_2> m_webView2;
    EventRegistrationToken m_navCompletedToken{};
    EventRegistrationToken m_downloadStartingToken{};
    bool m_handlersAdded{ false };

    State m_state{ State::Idle };
    std::wstring m_containerUrl;
    std::wstring m_containerId;
    std::wstring m_group;
    std::vector<Link> m_links;
    size_t m_linkIndex{ 0 };
    std::wstring m_currentPageUrl;

    // Pending download (filled in DownloadStarting, completed in the cookie callback).
    std::wstring m_pendingUrl;
    std::wstring m_pendingName;

    UINT_PTR m_pollTimerId{ 0 };
    int m_pollCount{ 0 };
    bool m_webViewCreating{ false };
};

} // namespace EasyDownload
