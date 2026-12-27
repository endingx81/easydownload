#include "MainWindow.h"
#include "../../../common/AiOpenUpdater.h"
#include "SegmentBar.h"
#include "NewDownloadDialog.h"
#include "VideoDownloadDialog.h"
#include "SettingsDialog.h"
#include "DownloadProgressDialog.h"
#include "DownloadInfoDialog.h"
#include "FormatUtils.h"
#include "../resource.h"
#include "../core/DownloadManager.h"
#include "../core/HttpEngine.h"
#include "../core/LocalServer.h"
#include "../core/EmbeddedBrowser.h"
#include "../core/Settings.h"
#include "../core/DpiBypassManager.h"
#include "../core/HlsDownloader.h"
#include <shlwapi.h>
#include <shellapi.h>
#include <commdlg.h>
#include <sstream>
#include <algorithm>
#include <iomanip>

#define WM_TRAY_NOTIFY      (WM_APP + 100)
#define WM_EXT_DOWNLOAD     (WM_APP + 201)
#define WM_EXT_VIDEO        (WM_APP + 202)
#define WM_EXPORT_PARTIAL_DONE (WM_APP + 203)
#define ID_TIMER_UPDATE     1

namespace EasyDownload {

struct ExportPartialResult {
    bool success{ false };
    int64_t prefixBytes{ 0 };
    std::wstring outPath;
    std::wstring errorMsg;
};

static const WCHAR* MAIN_CLASS = L"EasyDownloadMainClass";

static void ApplyNewSourceAndResumeTask(
    const std::shared_ptr<DownloadTask>& task,
    const std::wstring& newUrl,
    const std::wstring& originalUrl,
    const std::wstring& pageUrl,
    const std::wstring& referer,
    const std::wstring& cookies,
    const std::wstring& userAgent,
    const std::wstring& playlistContent = L"",
    const std::wstring& playlistBaseUrl = L"",
    bool isHls = false
) {
    task->SetCookies(cookies);
    if (!userAgent.empty()) task->SetUserAgent(userAgent);
    if (!referer.empty()) task->SetReferer(referer);
    task->SetUrl(newUrl);
    if (!originalUrl.empty()) task->SetOriginalUrl(originalUrl);
    if (!pageUrl.empty()) task->SetPageUrl(pageUrl);
    if (isHls) task->SetIsHls(true);
    if (!playlistContent.empty()) task->SetPlaylistContent(playlistContent);
    if (!playlistBaseUrl.empty()) task->SetPlaylistBaseUrl(playlistBaseUrl);
    task->SetErrorMessage(L"");
    task->SaveResumeState();
    DownloadManager::Instance().SaveTasks();
    task->Resume();
}

MainWindow& MainWindow::Instance() {
    static MainWindow s_instance;
    return s_instance;
}

MainWindow::MainWindow() {}

MainWindow::~MainWindow() {
    DpiBypassManager::Instance().Stop();
    RemoveTrayIcon();
    if (m_hFont) DeleteObject(m_hFont);
    if (m_hBoldFont) DeleteObject(m_hBoldFont);
}

VOID CALLBACK MainWindow::UpdateTimerProc(HWND hWnd, UINT uMsg, UINT_PTR idEvent, DWORD dwTime) {
    MainWindow* pThis = (MainWindow*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    if (pThis && idEvent == ID_TIMER_UPDATE) {
        pThis->UpdateTasksRealtime();
    }
}

bool MainWindow::Create() {
    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = MAIN_CLASS;
    wc.hIcon = LoadIconW(GetModuleHandle(NULL), MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszMenuName = MAKEINTRESOURCEW(IDR_MAIN_MENU);

    if (!RegisterClassExW(&wc)) return false;

    m_dpi = 96;
    int initW = 1080;
    int initH = 580;

    m_hWnd = CreateWindowExW(
        WS_EX_WINDOWEDGE,
        MAIN_CLASS,
        L"EasyDownload",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        initW, initH,
        NULL, NULL,
        GetModuleHandle(NULL),
        this
    );

    if (!m_hWnd) return false;

    // High-DPI
    typedef UINT(WINAPI* PFN_GetDpiForWindow)(HWND);
    auto pGetDpiForWindow = (PFN_GetDpiForWindow)GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow");
    if (pGetDpiForWindow) {
        m_dpi = pGetDpiForWindow(m_hWnd);
    }
    UpdateDpiMetrics(m_dpi);

    InitControls();
    InitTrayIcon();

    // Hook LocalServer events
    LocalServer::Instance().SetOnDownloadRequest([this](const DownloadRequest& req) {
        auto pReq = new DownloadRequest(req);
        PostMessage(m_hWnd, WM_EXT_DOWNLOAD, (WPARAM)pReq, 0);
    });

    LocalServer::Instance().SetOnVideoDetected([this](const VideoDetectedInfo& info) {
        auto pInfo = new VideoDetectedInfo(info);
        PostMessage(m_hWnd, WM_EXT_VIDEO, (WPARAM)pInfo, 0);
    });

    // Start 250ms update timer using dedicated callback procedure to prevent freezing during modal mouse drag!
    SetTimer(m_hWnd, ID_TIMER_UPDATE, 250, UpdateTimerProc);

    // Auto start GoodbyeDPI bypass if enabled (default: true)
    if (Settings::Instance().GetDpiBypassEnabled()) {
        DpiBypassManager::Instance().Start(Settings::Instance().GetDpiBypassMode());
    }
    UpdateDpiBypassUi();

    // Auto update yt-dlp in background on application startup
    HlsDownloader::UpdateYtDlpInBackground();

    // Ensure Task Scheduler auto-start is registered with highest privileges if enabled
    if (Settings::Instance().GetAutoStartWithWindows()) {
        Settings::Instance().SetAutoStartWithWindows(true);
    }

    RefreshTasksList();
    return true;
}

void MainWindow::Show(int nCmdShow) {
    if (Settings::Instance().GetStartMinimized()) {
        ShowWindow(m_hWnd, SW_HIDE);
    } else {
        ShowWindow(m_hWnd, nCmdShow);
        UpdateWindow(m_hWnd);
    }
}

void MainWindow::UpdateDpiMetrics(UINT dpi) {
    m_dpi = dpi;
    if (m_hFont) DeleteObject(m_hFont);
    if (m_hBoldFont) DeleteObject(m_hBoldFont);

    int fontHeight = -MulDiv(9, m_dpi, 72);
    m_hFont = CreateFontW(fontHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    m_hBoldFont = CreateFontW(fontHeight, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

    for (HWND hBtn : m_buttons) {
        if (hBtn) SendMessage(hBtn, WM_SETFONT, (WPARAM)m_hFont, TRUE);
    }
}

// Drag-select: press on a row and drag to select the whole range.
namespace {
int g_dragAnchor = -1;

int ItemFromPoint(HWND hLv, int y) {
    int count = ListView_GetItemCount(hLv);
    if (count <= 0) return -1;
    LVHITTESTINFO ht = {};
    ht.pt = { 4, y };
    int item = ListView_HitTest(hLv, &ht);
    if (item >= 0) return item;
    // Above first / below last visible row: clamp to the ends.
    RECT rc = {};
    ListView_GetItemRect(hLv, 0, &rc, LVIR_BOUNDS);
    if (y < rc.top) return 0;
    return count - 1;
}

void SelectRange(HWND hLv, int a, int b) {
    if (a > b) std::swap(a, b);
    int count = ListView_GetItemCount(hLv);
    for (int i = 0; i < count; ++i) {
        UINT state = (i >= a && i <= b) ? LVIS_SELECTED : 0;
        ListView_SetItemState(hLv, i, state, LVIS_SELECTED);
    }
    ListView_SetItemState(hLv, b, LVIS_FOCUSED, LVIS_FOCUSED);
}

LRESULT CALLBACK ListViewDragProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
                                  UINT_PTR, DWORD_PTR) {
    switch (uMsg) {
    case WM_LBUTTONDOWN: {
        if (wParam & (MK_CONTROL | MK_SHIFT)) break; // keep native ctrl/shift selection
        int item = ItemFromPoint(hWnd, (int)(short)HIWORD(lParam));
        LVHITTESTINFO ht = {};
        ht.pt = { (int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam) };
        if (ListView_HitTest(hWnd, &ht) < 0) break; // empty area: native marquee
        g_dragAnchor = item;
        SelectRange(hWnd, item, item);
        SetFocus(hWnd);
        SetCapture(hWnd);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (g_dragAnchor >= 0 && (wParam & MK_LBUTTON)) {
            int item = ItemFromPoint(hWnd, (int)(short)HIWORD(lParam));
            if (item >= 0) SelectRange(hWnd, g_dragAnchor, item);
            return 0;
        }
        break;
    case WM_LBUTTONUP:
        if (g_dragAnchor >= 0) {
            g_dragAnchor = -1;
            ReleaseCapture();
            return 0;
        }
        break;
    case WM_CAPTURECHANGED:
        g_dragAnchor = -1;
        break;
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}
// Hover tracking for the owner-drawn command buttons.
LRESULT CALLBACK ButtonHoverProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam,
                                 UINT_PTR, DWORD_PTR) {
    if (uMsg == WM_MOUSEMOVE && !GetWindowLongPtrW(hWnd, GWLP_USERDATA)) {
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, 1);
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
        TrackMouseEvent(&tme);
        InvalidateRect(hWnd, NULL, FALSE);
    } else if (uMsg == WM_MOUSELEAVE) {
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, 0);
        InvalidateRect(hWnd, NULL, FALSE);
    }
    return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}
} // namespace

void MainWindow::InitControls() {
    HINSTANCE hInst = GetModuleHandle(NULL);

    // Command buttons: owner-drawn so the label sits centered (the native
    // toolbar reserved icon space above the text, pushing it to the bottom).
    struct BtnDef { int id; const WCHAR* label; };
    const BtnDef btnDefs[] = {
        { ID_TASK_NEW,            L"➕ 새 다운로드" },
        { ID_TASK_NEW_VIDEO,      L"🎬 비디오 다운로드" },
        { 0,                      nullptr },
        { ID_TASK_START,          L"▶ 시작 / 재시작" },
        { ID_TASK_PAUSE,          L"⏸ 중단" },
        { ID_TASK_DELETE,         L"🗑 삭제" },
        { ID_TASK_DELETE_ALL,     L"🧹 전체 삭제" },
        { 0,                      nullptr },
        { ID_TASK_OPEN_FOLDER,    L"📁 폴더 열기" },
        { ID_TASK_SETTINGS,       L"⚙ 설정" },
        { 0,                      nullptr },
        { ID_EXTENSION_INSTALL,   L"🧩 크롬 확장 설치" },
        { ID_CHECK_UPDATE,        L"🔄 업데이트" },
    };
    for (const auto& def : btnDefs) {
        if (!def.label) { m_buttons.push_back(NULL); continue; } // separator
        HWND hBtn = CreateWindowExW(
            0, L"BUTTON", def.label,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
            0, 0, 10, 10, m_hWnd, (HMENU)(INT_PTR)def.id, hInst, NULL);
        SendMessage(hBtn, WM_SETFONT, (WPARAM)m_hFont, TRUE);
        SetWindowSubclass(hBtn, ButtonHoverProc, 2, 0);
        m_buttons.push_back(hBtn);
    }

    // Create ListView (Clean single listview for all downloads)
    m_hListView = CreateWindowExW(
        0, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | WS_BORDER,
        0, 0, 0, 0,
        m_hWnd, (HMENU)200, hInst, NULL
    );
    ListView_SetExtendedListViewStyle(m_hListView, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    SetWindowSubclass(m_hListView, ListViewDragProc, 1, 0);
    SendMessage(m_hListView, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    // Setup Columns
    struct ColDef { const WCHAR* name; int width; };
    ColDef cols[] = {
        { L"파일명", 200 },
        { L"크기", 85 },
        { L"진행률", 80 },
        { L"속도", 90 },
        { L"남은 시간", 85 },
        { L"상태", 85 },
        { L"분할 수", 60 },
        { L"URL", 230 },
        { L"웹페이지", 200 },
        { L"추가 일시", 130 },
    };

    for (int i = 0; i < _countof(cols); ++i) {
        LVCOLUMNW lvc = { 0 };
        lvc.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
        lvc.pszText = (LPWSTR)cols[i].name;
        lvc.cx = MulDiv(cols[i].width, m_dpi, 96);
        lvc.iSubItem = i;
        ListView_InsertColumn(m_hListView, i, &lvc);
    }

    // Create SegmentBar
    m_hSegmentBar = SegmentBar::Create(m_hWnd, 0, 0, 100, 32, 300);

    // Create StatusBar
    m_hStatusBar = CreateWindowExW(
        0, STATUSCLASSNAMEW, NULL,
        WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 0, 0,
        m_hWnd, (HMENU)400, hInst, NULL
    );
    SendMessage(m_hStatusBar, WM_SETFONT, (WPARAM)m_hFont, TRUE);

    int parts[] = { 260, 440, 680, -1 };
    SendMessage(m_hStatusBar, SB_SETPARTS, 4, (LPARAM)parts);
}

void MainWindow::Relayout(int width, int height) {
    if (m_buttons.empty() || !m_hListView || !m_hSegmentBar || !m_hStatusBar) return;

    // Lay out command buttons left to right, wrapping to a second row
    // when the window is too narrow.
    const int pad = MulDiv(6, m_dpi, 96);
    const int gap = MulDiv(4, m_dpi, 96);
    const int btnH = MulDiv(30, m_dpi, 96);
    HDC hdc = GetDC(m_hWnd);
    HFONT oldFont = (HFONT)SelectObject(hdc, m_hFont);
    int x = pad, y = pad;
    for (HWND hBtn : m_buttons) {
        if (!hBtn) { x += MulDiv(10, m_dpi, 96); continue; } // separator
        WCHAR label[64] = { 0 };
        GetWindowTextW(hBtn, label, _countof(label));
        SIZE sz = { 0 };
        GetTextExtentPoint32W(hdc, label, (int)wcslen(label), &sz);
        int btnW = sz.cx + MulDiv(22, m_dpi, 96);
        if (x > pad && x + btnW > width - pad) { x = pad; y += btnH + gap; }
        SetWindowPos(hBtn, NULL, x, y, btnW, btnH, SWP_NOZORDER);
        x += btnW + gap;
    }
    SelectObject(hdc, oldFont);
    ReleaseDC(m_hWnd, hdc);
    int tbHeight = y + btnH + pad;
    m_buttonBarHeight = tbHeight;

    SendMessage(m_hStatusBar, WM_SIZE, 0, 0);
    RECT sbRect = { 0 };
    GetWindowRect(m_hStatusBar, &sbRect);
    int sbHeight = sbRect.bottom - sbRect.top;

    int segHeight = MulDiv(32, m_dpi, 96);
    int segY = height - sbHeight - segHeight;
    SetWindowPos(m_hSegmentBar, NULL, 0, segY, width, segHeight, SWP_NOZORDER);

    int lvHeight = segY - tbHeight;
    SetWindowPos(m_hListView, NULL, 0, tbHeight, width, lvHeight > 0 ? lvHeight : 0, SWP_NOZORDER);
}

void MainWindow::RefreshTasksList() {
    auto tasks = DownloadManager::Instance().GetAllTasks();

    int currentItemCount = ListView_GetItemCount(m_hListView);
    if (currentItemCount != (int)tasks.size()) {
        ListView_DeleteAllItems(m_hListView);

        for (int i = 0; i < (int)tasks.size(); ++i) {
            const auto& t = tasks[i];
            LVITEMW lvi = { 0 };
            lvi.mask = LVIF_TEXT | LVIF_PARAM;
            lvi.iItem = i;
            lvi.pszText = (LPWSTR)t->GetFilename().c_str();
            lvi.lParam = (LPARAM)t.get();
            ListView_InsertItem(m_hListView, &lvi);
        }
    }

    UpdateTasksRealtime();
}

void MainWindow::UpdateTasksRealtime() {
    auto tasks = DownloadManager::Instance().GetAllTasks();
    int itemCount = ListView_GetItemCount(m_hListView);

    int64_t totalSpeed = 0;
    int downloadingCount = 0;

    for (int i = 0; i < itemCount && i < (int)tasks.size(); ++i) {
        const auto& t = tasks[i];

        int64_t total = t->GetTotalBytes();
        int64_t down = t->GetDownloadedBytes();
        int64_t speed = t->GetCurrentSpeed();
        totalSpeed += speed;

        if (t->GetStatus() == TaskStatus::Downloading || t->GetStatus() == TaskStatus::Connecting) {
            downloadingCount++;
        }

        // If user is resizing or dragging window, skip heavy item text updating to prevent jitter!
        if (m_isDraggingOrSizing) continue;

        // Col 0: Filename
        ListView_SetItemText(m_hListView, i, 0, (LPWSTR)t->GetFilename().c_str());

        // Col 1: Size
        std::wstring sizeStr = FormatBytes(total);
        ListView_SetItemText(m_hListView, i, 1, (LPWSTR)sizeStr.c_str());

        // Col 2: Progress
        std::wstring progStr;
        if (total > 0) {
            double pct = (double)down / (double)total * 100.0;
            if (pct > 100.0) pct = 100.0;
            std::wstringstream ss;
            ss << std::fixed << std::setprecision(1) << pct << L"%";
            progStr = ss.str();
        } else if (down > 0) {
            progStr = FormatBytes(down);
        } else {
            progStr = L"0.0%";
        }
        ListView_SetItemText(m_hListView, i, 2, (LPWSTR)progStr.c_str());

        // Col 3: Speed
        std::wstring speedStr = (t->GetStatus() == TaskStatus::Downloading) ? FormatSpeed(speed) : L"-";
        ListView_SetItemText(m_hListView, i, 3, (LPWSTR)speedStr.c_str());

        // Col 4: ETA
        std::wstring etaStr = (t->GetStatus() == TaskStatus::Downloading) ? FormatEta(t->GetRemainingSeconds()) : L"-";
        ListView_SetItemText(m_hListView, i, 4, (LPWSTR)etaStr.c_str());

        // Col 5: Status
        ListView_SetItemText(m_hListView, i, 5, (LPWSTR)t->GetStatusString().c_str());

        // Col 6: Parts
        std::wstring partsStr = std::to_wstring(t->GetNumParts()) + L" 개";
        ListView_SetItemText(m_hListView, i, 6, (LPWSTR)partsStr.c_str());

        // Col 7: URL
        std::wstring dispUrl = t->GetDisplayUrl();
        ListView_SetItemText(m_hListView, i, 7, (LPWSTR)dispUrl.c_str());

        // Col 8: Webpage URL
        std::wstring dispPageUrl = t->GetDisplayPageUrl();
        ListView_SetItemText(m_hListView, i, 8, (LPWSTR)dispPageUrl.c_str());

        // Col 9: CreatedAt
        ListView_SetItemText(m_hListView, i, 9, (LPWSTR)t->GetCreatedAt().c_str());
    }

    // Update Status bar
    std::wstring part0 = L"작업: 총 " + std::to_wstring(tasks.size()) + L" 개 (" + std::to_wstring(downloadingCount) + L" 개 진행 중)";
    std::wstring part1 = L"전체 속도: " + FormatSpeed(totalSpeed);
    std::wstring part2 = L"크롬 브리지: 127.0.0.1:" + std::to_wstring(LocalServer::Instance().GetPort()) + L" (정상 작동)";

    SendMessageW(m_hStatusBar, SB_SETTEXTW, 0, (LPARAM)part0.c_str());
    SendMessageW(m_hStatusBar, SB_SETTEXTW, 1, (LPARAM)part1.c_str());
    SendMessageW(m_hStatusBar, SB_SETTEXTW, 2, (LPARAM)part2.c_str());
    if (m_exportingPartialCount.load() > 0) {
        SendMessageW(m_hStatusBar, SB_SETTEXTW, 3, (LPARAM)L"부분 영상 저장 중...");
    } else {
        SendMessageW(m_hStatusBar, SB_SETTEXTW, 3, (LPARAM)DpiBypassManager::Instance().GetStatusString().c_str());
    }

    if (!m_isDraggingOrSizing) {
        UpdateSegmentBar();
    }
}

void MainWindow::UpdateSegmentBar() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    auto tasks = DownloadManager::Instance().GetAllTasks();

    if (sel >= 0 && sel < (int)tasks.size()) {
        const auto& t = tasks[sel];
        SegmentBar::SetChunks(m_hSegmentBar, t->GetChunksProgress(), t->GetTotalBytes());
        return;
    }

    // If no row is selected, automatically show the active/downloading task!
    for (const auto& t : tasks) {
        if (t->GetStatus() == TaskStatus::Downloading || t->GetStatus() == TaskStatus::Connecting) {
            SegmentBar::SetChunks(m_hSegmentBar, t->GetChunksProgress(), t->GetTotalBytes());
            return;
        }
    }

    SegmentBar::Clear(m_hSegmentBar);
}

void MainWindow::InitTrayIcon() {
    m_nid.cbSize = sizeof(NOTIFYICONDATAW);
    m_nid.hWnd = m_hWnd;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAY_NOTIFY;
    m_nid.hIcon = LoadIconW(GetModuleHandle(NULL), MAKEINTRESOURCEW(IDI_APP_ICON));
    wcscpy_s(m_nid.szTip, _countof(m_nid.szTip), L"EasyDownload");

    Shell_NotifyIconW(NIM_ADD, &m_nid);
    m_trayActive = true;
}

void MainWindow::RemoveTrayIcon() {
    if (m_trayActive) {
        Shell_NotifyIconW(NIM_DELETE, &m_nid);
        m_trayActive = false;
    }
}

void MainWindow::ShowTrayNotification(const std::wstring& title, const std::wstring& message) {
    m_nid.uFlags |= NIF_INFO;
    m_nid.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
    wcscpy_s(m_nid.szInfoTitle, _countof(m_nid.szInfoTitle), title.c_str());
    wcscpy_s(m_nid.szInfo, _countof(m_nid.szInfo), message.c_str());
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void MainWindow::OnNewDownload() {
    std::wstring url, savePath;
    int parts = Settings::Instance().GetInitialParts();
    bool immediate = true;

    if (NewDownloadDialog::Show(m_hWnd, url, savePath, parts, immediate)) {
        // Filecrypt container: not a single file. Open it in the EMBEDDED
        // WebView2 browser inside this program (no external Chrome, no
        // extension): it reads the container, walks each /Link/ to its
        // filekeeper page, clicks "Free download", and feeds each download
        // back here sequentially. No download task is created here.
        // NOTE: filecrypt.cc blocks non-browser clients (Cloudflare 403 even
        // from the PC), so the program can never fetch the container itself;
        // WebView2 is a real Chromium, so Cloudflare lets it through.
        if (url.find(L"filecrypt.cc/Container/") != std::wstring::npos) {
            EmbeddedBrowser::Instance().StartContainer(m_hWnd, url);
            return;
        }

        auto task = DownloadManager::Instance().AddTask(url, savePath, L"", L"", parts, immediate);
        RefreshTasksList();
        if (task) {
            DownloadProgressDialog::Show(m_hWnd, task);
        }
    }
}

void MainWindow::OnNewVideoDownload(
    const std::wstring& initUrl,
    const std::wstring& initTitle,
    const std::wstring& referer,
    const std::wstring& cookies
) {
    std::wstring streamUrl, savePath;
    if (VideoDownloadDialog::Show(m_hWnd, streamUrl, savePath, initUrl, initTitle, referer, cookies)) {
        auto task = DownloadManager::Instance().AddTask(streamUrl, savePath, referer, cookies, 8, true);
        if (task) {
            if (streamUrl.find(L".m3u8") != std::wstring::npos) {
                task->SetIsHls(true);
            }
            RefreshTasksList();
            DownloadProgressDialog::Show(m_hWnd, task);
        }
    }
}

void MainWindow::OnImportEgpart() {
    WCHAR fileBuf[MAX_PATH] = { 0 };
    OPENFILENAMEW ofn = { sizeof(OPENFILENAMEW) };
    ofn.hwndOwner = m_hWnd;
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"EasyDownload Part 파일 (*.egpart)\0*.egpart\0모든 파일 (*.*)\0*.*\0";
    ofn.lpstrTitle = L"미완성 다운로드 복구 (.egpart 선택)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;

    if (GetOpenFileNameW(&ofn)) {
        std::wstring error;
        if (DownloadManager::Instance().ImportEgpartFile(fileBuf, error)) {
            RefreshTasksList();
            MessageBoxW(m_hWnd, L"미완성 다운로드 작업이 복구되었습니다.\n목록에서 '시작'을 누르면 이전 지점부터 이어받기가 진행됩니다.", L"다운로드 복구 완료", MB_OK | MB_ICONINFORMATION);
        } else {
            MessageBoxW(m_hWnd, (L"다운로드 복구 실패:\n" + error).c_str(), L"알림", MB_OK | MB_ICONWARNING);
        }
    }
}

namespace {
// Returns IDC_BTN_RESUME_CONTINUE, IDC_BTN_RESUME_FRESH, or IDCANCEL.
INT_PTR CALLBACK ResumeChoiceProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_INITDIALOG: {
        const WCHAR* msg = (const WCHAR*)lParam;
        if (msg) SetDlgItemTextW(hDlg, IDC_LBL_RESUME_MSG, msg);
        return TRUE;
    }
    case WM_COMMAND: {
        WORD id = LOWORD(wParam);
        if (id == IDC_BTN_RESUME_CONTINUE || id == IDC_BTN_RESUME_FRESH || id == IDCANCEL) {
            EndDialog(hDlg, id);
            return TRUE;
        }
        break;
    }
    case WM_CLOSE:
        EndDialog(hDlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}
} // namespace

void MainWindow::OnStartSelected() {
    auto tasks = DownloadManager::Instance().GetAllTasks();
    std::vector<std::wstring> taskIds;
    int item = -1;
    while ((item = ListView_GetNextItem(m_hListView, item, LVNI_SELECTED)) != -1) {
        if (item >= 0 && item < (int)tasks.size()) {
            taskIds.push_back(tasks[item]->GetId());
        }
    }
    std::wstring firstStartedId;
    for (const auto& id : taskIds) {
        auto task = DownloadManager::Instance().GetTask(id);
        if (!task) continue;
        TaskStatus st = task->GetStatus();
        if (st == TaskStatus::Downloading || st == TaskStatus::Connecting) continue;

        bool completedPresent = task->IsCompletedFilePresent();
        bool resumable = !completedPresent && task->HasResumeData();
        if (completedPresent || resumable) {
            std::wstring msg = task->GetFilename() + L"\n\n";
            if (completedPresent) {
                msg += L"이미 다운로드가 완료된 파일입니다.\n다시 받으려면 '처음부터 다시 받기'를 누르세요.";
            } else {
                int64_t down = task->GetDownloadedBytes();
                msg += L"이어받을 수 있는 데이터가 있습니다";
                if (down > 0) {
                    msg += L" (약 " + std::to_wstring(down / (1024 * 1024)) + L" MB 받음)";
                }
                msg += L".\n어떻게 할까요?";
            }
            INT_PTR choice = DialogBoxParamW(
                GetModuleHandle(NULL), MAKEINTRESOURCEW(IDD_RESUME_CHOICE), m_hWnd,
                ResumeChoiceProc, (LPARAM)msg.c_str());
            if (choice == IDCANCEL) continue;
            if (choice == IDC_BTN_RESUME_FRESH) {
                task->RestartFresh();
                if (firstStartedId.empty()) firstStartedId = id;
                continue;
            }
            if (completedPresent) continue; // 이어받기 = 완료 파일 유지
        }
        DownloadManager::Instance().StartTask(id);
        if (firstStartedId.empty()) firstStartedId = id;
    }
    taskIds.clear();
    if (!firstStartedId.empty()) taskIds.push_back(firstStartedId);
    // Show the download window on start/restart so progress (and the
    // 세부사항 log) is visible right away.
    if (!taskIds.empty()) {
        if (auto task = DownloadManager::Instance().GetTask(taskIds.front())) {
            DownloadProgressDialog::Show(m_hWnd, task);
        }
    }
}

void MainWindow::OnPauseSelected() {
    auto tasks = DownloadManager::Instance().GetAllTasks();
    std::vector<std::wstring> taskIds;
    int item = -1;
    while ((item = ListView_GetNextItem(m_hListView, item, LVNI_SELECTED)) != -1) {
        if (item >= 0 && item < (int)tasks.size()) {
            taskIds.push_back(tasks[item]->GetId());
        }
    }
    for (const auto& id : taskIds) {
        DownloadManager::Instance().PauseTask(id);
    }
}

void MainWindow::OnDeleteSelected() {
    auto tasks = DownloadManager::Instance().GetAllTasks();
    std::vector<std::wstring> taskIds;
    int item = -1;
    while ((item = ListView_GetNextItem(m_hListView, item, LVNI_SELECTED)) != -1) {
        if (item >= 0 && item < (int)tasks.size()) {
            taskIds.push_back(tasks[item]->GetId());
        }
    }
    if (taskIds.empty()) return;

    // Delete only from download list; do not delete physical files on disk
    for (const auto& id : taskIds) {
        DownloadManager::Instance().DeleteTask(id, false);
    }
    RefreshTasksList();
}

void MainWindow::OnDeleteAll() {
    auto tasks = DownloadManager::Instance().GetAllTasks();
    if (tasks.empty()) return;
    std::wstring msg = L"다운로드 목록의 작업 " + std::to_wstring(tasks.size()) +
        L"개를 전부 삭제할까요?\n(받아둔 파일은 지워지지 않습니다)";
    if (MessageBoxW(m_hWnd, msg.c_str(), L"전체 삭제", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    for (const auto& t : tasks) {
        DownloadManager::Instance().DeleteTask(t->GetId(), false);
    }
    RefreshTasksList();
}

void MainWindow::OnOpenSelectedFolder() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    if (sel >= 0) {
        auto tasks = DownloadManager::Instance().GetAllTasks();
        if (sel < (int)tasks.size()) {
            std::wstring path = tasks[sel]->GetSavePath();
            if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
                // Open the folder with the downloaded file selected.
                std::wstring param = L"/select,\"" + path + L"\"";
                ShellExecuteW(NULL, L"open", L"explorer.exe", param.c_str(), NULL, SW_SHOWNORMAL);
            } else {
                WCHAR dir[MAX_PATH] = { 0 };
                wcscpy_s(dir, path.c_str());
                PathRemoveFileSpecW(dir);
                ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
            }
        }
    }
}

void MainWindow::OnOpenSelectedFile() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    if (sel >= 0) {
        auto tasks = DownloadManager::Instance().GetAllTasks();
        if (sel < (int)tasks.size()) {
            std::wstring path = tasks[sel]->GetSavePath();
            ShellExecuteW(NULL, L"open", path.c_str(), NULL, NULL, SW_SHOWNORMAL);
        }
    }
}

void MainWindow::OnOpenSelectedBrowser() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    if (sel >= 0) {
        auto tasks = DownloadManager::Instance().GetAllTasks();
        if (sel < (int)tasks.size()) {
            auto task = tasks[sel];
            std::wstring openUrl = task->GetPageUrl();
            if (openUrl.empty()) openUrl = task->GetOriginalUrl();
            if (openUrl.empty()) openUrl = task->GetUrl();
            if (!openUrl.empty()) {
                ShellExecuteW(NULL, L"open", openUrl.c_str(), NULL, NULL, SW_SHOWNORMAL);
            }
        }
    }
}

void MainWindow::OnCopySelectedUrl() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    if (sel >= 0) {
        auto tasks = DownloadManager::Instance().GetAllTasks();
        if (sel < (int)tasks.size()) {
            CopyTextToClipboard(m_hWnd, tasks[sel]->GetUrl());
        }
    }
}

void MainWindow::OnCopySelectedPageUrl() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    if (sel >= 0) {
        auto tasks = DownloadManager::Instance().GetAllTasks();
        if (sel < (int)tasks.size()) {
            std::wstring pageUrl = tasks[sel]->GetPageUrl();
            if (pageUrl.empty()) pageUrl = tasks[sel]->GetOriginalUrl();
            if (pageUrl.empty()) pageUrl = tasks[sel]->GetUrl();
            CopyTextToClipboard(m_hWnd, pageUrl);
        }
    }
}

void MainWindow::OnExportPartialVideo() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    if (sel < 0) return;
    auto tasks = DownloadManager::Instance().GetAllTasks();
    if (sel >= (int)tasks.size()) return;

    auto task = tasks[sel];
    std::wstring savePath = task->GetSavePath();
    if (savePath.empty() || !PathFileExistsW(savePath.c_str())) {
        MessageBoxW(m_hWnd, L"디스크에 저장된 다운로드 파일이 아직 없습니다.", L"받은 부분만 영상 저장", MB_OK | MB_ICONINFORMATION);
        return;
    }

    int64_t prefixBytes = DownloadManager::Instance().GetContiguousDownloadedPrefix(task);
    if (prefixBytes <= 1024) {
        MessageBoxW(m_hWnd, L"0바이트부터 연속으로 수신된 앞부분 영상 데이터가 부족합니다.", L"받은 부분만 영상 저장", MB_OK | MB_ICONINFORMATION);
        return;
    }

    size_t dotPos = savePath.find_last_of(L".\\/");
    std::wstring baseNoExt = (dotPos != std::wstring::npos && savePath[dotPos] == L'.') ? savePath.substr(0, dotPos) : savePath;
    std::wstring outPath = DownloadManager::Instance().GenerateUniqueSavePath(baseNoExt + L"_partial.mp4");

    m_exportingPartialCount++;
    if (m_hStatusBar) {
        SendMessageW(m_hStatusBar, SB_SETTEXTW, 3, (LPARAM)L"부분 영상 저장 중...");
    }

    HWND hMain = m_hWnd;
    std::thread([this, hMain, savePath, prefixBytes, outPath]() {
        auto pRes = new ExportPartialResult();
        pRes->prefixBytes = prefixBytes;
        pRes->outPath = outPath;
        pRes->success = HlsDownloader::ExportPartialVideo(savePath, prefixBytes, outPath, pRes->errorMsg);
        m_exportingPartialCount--;
        PostMessageW(hMain, WM_EXPORT_PARTIAL_DONE, (WPARAM)pRes, 0);
    }).detach();
}

void MainWindow::OnShowSelectedInfo() {
    int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
    if (sel >= 0) {
        auto tasks = DownloadManager::Instance().GetAllTasks();
        if (sel < (int)tasks.size()) {
            auto task = tasks[sel];
            if (task->GetStatus() == TaskStatus::Completed) {
                DownloadInfoDialog::Show(m_hWnd, task);
            } else {
                DownloadProgressDialog::Show(m_hWnd, task);
            }
        }
    }
}

void MainWindow::OnSettings() {
    SettingsDialog::Show(m_hWnd);
    UpdateDpiBypassUi();
}

void MainWindow::OnInstallExtension() {
    // 1. Get absolute path of extension folder
    WCHAR exePath[MAX_PATH] = { 0 };
    GetModuleFileNameW(NULL, exePath, MAX_PATH);
    PathRemoveFileSpecW(exePath);

    // If running in build output or root
    std::wstring extDir = std::wstring(exePath) + L"\\extension";
    if (!PathFileExistsW(extDir.c_str())) {
        // Try parent directory
        WCHAR parentDir[MAX_PATH] = { 0 };
        wcscpy_s(parentDir, exePath);
        PathRemoveFileSpecW(parentDir);
        extDir = std::wstring(parentDir) + L"\\extension";
    }

    std::wstring msg = L"Chrome 확장 프로그램 연동 안내:\n\n"
                       L"1. Chrome 브라우저 주소창에 chrome://extensions 를 입력하여 이동합니다.\n"
                       L"2. 우측 상단의 '개발자 모드' 스위치를 켭니다.\n"
                       L"3. '압축해제된 확장 프로그램을 로드합니다' 버튼을 클릭합니다.\n"
                       L"4. 지금 열리는 확장 폴더를 선택하시면 즉시 등록됩니다!\n\n"
                       L"확인 버튼을 누르면 확장 폴더와 브라우저 설정 페이지가 열립니다.";

    if (MessageBoxW(m_hWnd, msg.c_str(), L"크롬 확장 프로그램 설치", MB_OKCANCEL | MB_ICONINFORMATION) == IDOK) {
        ShellExecuteW(NULL, L"open", extDir.c_str(), NULL, NULL, SW_SHOWNORMAL);
        ShellExecuteW(NULL, L"open", L"chrome://extensions", NULL, NULL, SW_SHOWNORMAL);
    }
}

void MainWindow::OnToggleDpiBypass() {
    DpiBypassManager::Instance().Toggle();
    UpdateDpiBypassUi();
}

void MainWindow::UpdateDpiBypassUi() {
    bool running = DpiBypassManager::Instance().IsRunning();
    HMENU hMenu = GetMenu(m_hWnd);
    if (hMenu) {
        CheckMenuItem(hMenu, ID_DPI_BYPASS_TOGGLE, MF_BYCOMMAND | (running ? MF_CHECKED : MF_UNCHECKED));
    }
    SendMessageW(m_hStatusBar, SB_SETTEXTW, 3, (LPARAM)DpiBypassManager::Instance().GetStatusString().c_str());
}

void MainWindow::OnToggleChromeDoh() {
    bool current = DpiBypassManager::IsChromeDohConfigured();
    bool next = !current;
    if (DpiBypassManager::SetChromeDohEnabled(next)) {
        HMENU hMenu = GetMenu(m_hWnd);
        if (hMenu) {
            CheckMenuItem(hMenu, ID_CHROME_DOH_TOGGLE, MF_BYCOMMAND | (next ? MF_CHECKED : MF_UNCHECKED));
        }

        if (next) {
            MessageBoxW(m_hWnd,
                L"Chrome 보안 DNS (Cloudflare 1.1.1.1 DoH)가 활성화되었습니다.\n\n"
                L"통신사 DNS 차단이 우회되어 웹사이트 접속 지연 및 새로고침 문제가 해결됩니다.\n\n"
                L"* Chrome 브라우저를 완전히 닫고 다시 실행하면 즉시 적용됩니다.",
                L"보안 DNS 적용 완료", MB_OK | MB_ICONINFORMATION);
        } else {
            MessageBoxW(m_hWnd,
                L"Chrome 보안 DNS 설정이 해제되어 기본값으로 복원되었습니다.\n\n"
                L"* Chrome 브라우저를 완전히 닫고 다시 실행하면 원래대로 복구됩니다.",
                L"보안 DNS 복원 완료", MB_OK | MB_ICONINFORMATION);
        }
    } else {
        MessageBoxW(m_hWnd, L"레지스트리 설정 변경에 실패했습니다. 관리자 권한을 확인해 주세요.", L"오류", MB_OK | MB_ICONERROR);
    }
}

LRESULT CALLBACK MainWindow::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    MainWindow* pThis = nullptr;
    if (uMsg == WM_CREATE) {
        auto cs = (CREATESTRUCT*)lParam;
        pThis = (MainWindow*)cs->lpCreateParams;
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)pThis);
    } else {
        pThis = (MainWindow*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    }

    if (pThis) {
        return pThis->HandleMessage(uMsg, wParam, lParam);
    }
    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

LRESULT MainWindow::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_SIZE: {
        int w = LOWORD(lParam);
        int h = HIWORD(lParam);
        Relayout(w, h);
        return 0;
    }
    case WM_ENTERSIZEMOVE: {
        m_isDraggingOrSizing = true;
        return 0;
    }
    case WM_EXITSIZEMOVE: {
        m_isDraggingOrSizing = false;
        UpdateTasksRealtime();
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto mmi = (MINMAXINFO*)lParam;
        mmi->ptMinTrackSize.x = MulDiv(640, m_dpi, 96);
        mmi->ptMinTrackSize.y = MulDiv(400, m_dpi, 96);
        return 0;
    }
    case WM_DPICHANGED: {
        UINT newDpi = HIWORD(wParam);
        RECT* prc = (RECT*)lParam;
        UpdateDpiMetrics(newDpi);
        SetWindowPos(m_hWnd, NULL, prc->left, prc->top, prc->right - prc->left, prc->bottom - prc->top,
            SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_DRAWITEM: {
        auto* dis = (DRAWITEMSTRUCT*)lParam;
        if (dis->CtlType != ODT_BUTTON) break;
        HDC hdc = dis->hDC;
        RECT rc = dis->rcItem;
        bool pressed = (dis->itemState & ODS_SELECTED) != 0;
        bool hover = GetWindowLongPtrW(dis->hwndItem, GWLP_USERDATA) != 0;
        bool danger = dis->CtlID == ID_TASK_DELETE || dis->CtlID == ID_TASK_DELETE_ALL;

        HBRUSH bgBrush = CreateSolidBrush(GetSysColor(COLOR_BTNFACE));
        FillRect(hdc, &rc, bgBrush);
        DeleteObject(bgBrush);

        COLORREF fill = pressed ? RGB(219, 234, 254) : hover ? RGB(229, 231, 235) : RGB(255, 255, 255);
        COLORREF border = pressed ? RGB(59, 130, 246) : RGB(209, 213, 219);
        HBRUSH fillBrush = CreateSolidBrush(fill);
        HPEN borderPen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ oldBrush = SelectObject(hdc, fillBrush);
        HGDIOBJ oldPen = SelectObject(hdc, borderPen);
        int radius = MulDiv(8, m_dpi, 96);
        RoundRect(hdc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(fillBrush);
        DeleteObject(borderPen);

        WCHAR label[64] = { 0 };
        GetWindowTextW(dis->hwndItem, label, _countof(label));
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, danger ? RGB(185, 28, 28) : RGB(17, 24, 39));
        HFONT oldFont = (HFONT)SelectObject(hdc, m_hFont);
        DrawTextW(hdc, label, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, oldFont);
        return TRUE;
    }
    case WM_TIMER: {
        if (wParam == ID_TIMER_UPDATE) {
            UpdateTasksRealtime();
        }
        return 0;
    }
    case WM_COMMAND: {
        WORD id = LOWORD(wParam);
        switch (id) {
        case ID_TASK_NEW: OnNewDownload(); break;
        case ID_TASK_NEW_VIDEO: OnNewVideoDownload(); break;
        case ID_TASK_IMPORT_EGPART: OnImportEgpart(); break;
        case ID_TASK_START: OnStartSelected(); break;
        case ID_TASK_PAUSE: OnPauseSelected(); break;
        case ID_TASK_DELETE: OnDeleteSelected(); break;
        case ID_TASK_DELETE_ALL: OnDeleteAll(); break;
        case ID_TASK_OPEN_FOLDER: OnOpenSelectedFolder(); break;
        case ID_TASK_OPEN_FILE: OnOpenSelectedFile(); break;
        case ID_TASK_OPEN_BROWSER: OnOpenSelectedBrowser(); break;
        case ID_TASK_COPY_URL: OnCopySelectedUrl(); break;
        case ID_TASK_COPY_PAGE_URL: OnCopySelectedPageUrl(); break;
        case ID_TASK_EXPORT_PARTIAL: OnExportPartialVideo(); break;
        case ID_TASK_SHOW_INFO: OnShowSelectedInfo(); break;
        case ID_TASK_SETTINGS: OnSettings(); break;
        case ID_EXTENSION_INSTALL: OnInstallExtension(); break;
        case ID_DPI_BYPASS_TOGGLE: OnToggleDpiBypass(); break;
        case ID_CHROME_DOH_TOGGLE: OnToggleChromeDoh(); break;
        case ID_APP_EXIT: DestroyWindow(m_hWnd); break;
        case ID_TRAY_SHOW:
            ShowWindow(m_hWnd, SW_RESTORE);
            SetForegroundWindow(m_hWnd);
            break;
        case ID_TRAY_EXIT:
            DestroyWindow(m_hWnd);
            break;
        case ID_CHECK_UPDATE:
            AiOpenUpdater::CheckAndUpdateAsync(m_hWnd, L"easydownload", L"EasyDownload", APP_VERSION_STR);
            break;
        case ID_ABOUT:
            MessageBoxW(m_hWnd, L"EasyDownload v" APP_VERSION_STR L"\n\n초고속 멀티스레드 분할 다운로드 가속기\n크롬 확장 연동 및 비디오/오디오 스트림 다운로더\nYouTube 동영상 및 MP3/M4A 음원 초고속 추출\nChrome 보안 DNS(DoH) & DPI 차단 우회 내장",
                L"EasyDownload 정보", MB_OK | MB_ICONINFORMATION);
            break;
        }
        return 0;
    }
    case WM_NOTIFY: {
        auto nm = (NMHDR*)lParam;
        if (nm->idFrom == 200) { // ListView
            if (nm->code == LVN_ITEMCHANGED) {
                auto pnmv = (NMLISTVIEW*)lParam;
                // Only trigger visual segment update when selection state genuinely changes!
                if ((pnmv->uChanged & LVIF_STATE) && (pnmv->uNewState & LVIS_SELECTED)) {
                    UpdateSegmentBar();
                }
            } else if (nm->code == LVN_KEYDOWN) {
                auto pnmk = (NMLVKEYDOWN*)lParam;
                if (pnmk->wVKey == VK_DELETE) {
                    OnDeleteSelected();
                    return TRUE;
                } else if (pnmk->wVKey == 'A' && (GetAsyncKeyState(VK_CONTROL) & 0x8000)) {
                    // Ctrl+A: 다운로드 리스트 전체 선택 (ListView는 기본적으로 Ctrl+A를 처리하지 않음)
                    int count = ListView_GetItemCount(m_hListView);
                    for (int i = 0; i < count; ++i) {
                        ListView_SetItemState(m_hListView, i, LVIS_SELECTED, LVIS_SELECTED);
                    }
                    return TRUE;
                }
            } else if (nm->code == NM_DBLCLK) {
                int sel = ListView_GetNextItem(m_hListView, -1, LVNI_SELECTED);
                if (sel >= 0) {
                    auto tasks = DownloadManager::Instance().GetAllTasks();
                    if (sel < (int)tasks.size()) {
                        auto task = tasks[sel];
                        if (task->GetStatus() == TaskStatus::Completed) {
                            OnOpenSelectedFile();
                        } else if (task->GetStatus() == TaskStatus::Error &&
                                   (task->GetErrorMessage().find(L"브라우저") != std::wstring::npos ||
                                    task->GetErrorMessage().find(L"인간 확인") != std::wstring::npos ||
                                    task->GetErrorMessage().find(L"Cloudflare") != std::wstring::npos)) {
                            OnOpenSelectedBrowser();
                        } else {
                            DownloadProgressDialog::Show(m_hWnd, task);
                        }
                    }
                }
            } else if (nm->code == NM_RCLICK) {
                POINT pt;
                GetCursorPos(&pt);
                POINT clientPt = pt;
                ScreenToClient(m_hListView, &clientPt);
                LVHITTESTINFO lvhti = { 0 };
                lvhti.pt = clientPt;
                int hit = ListView_HitTest(m_hListView, &lvhti);
                if (hit >= 0) {
                    int state = ListView_GetItemState(m_hListView, hit, LVIS_SELECTED);
                    if (!(state & LVIS_SELECTED)) {
                        ListView_SetItemState(m_hListView, hit, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                    }

                    HMENU hMenu = CreatePopupMenu();
                    auto tasksSnapshot = DownloadManager::Instance().GetAllTasks();
                    bool isDone = (hit < (int)tasksSnapshot.size() && tasksSnapshot[hit]->GetStatus() == TaskStatus::Completed);
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_START, L"시작 / 재시작(&S)");
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_PAUSE, L"다운로드 중단(&P)");
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_DELETE, L"삭제(&D)");
                    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_OPEN_FILE, L"열기(&O)");
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_OPEN_FOLDER, L"폴더 열기(&F)");
                    AppendMenuW(hMenu, MF_STRING | (isDone ? MF_GRAYED : 0), ID_TASK_EXPORT_PARTIAL, L"🎬 받은 부분만 영상 저장(&E)");
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_OPEN_BROWSER, L"🌐 브라우저에서 열기 (인간 확인 / 웹페이지 방문)(&W)");
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_COPY_URL, L"다운로드 주소 복사(&C)");
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_COPY_PAGE_URL, L"웹페이지 주소 복사(&G)");
                    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
                    AppendMenuW(hMenu, MF_STRING, ID_TASK_SHOW_INFO, L"다운로드 정보 / 진행 창(&I)...");

                    SetForegroundWindow(m_hWnd);
                    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, m_hWnd, NULL);
                    DestroyMenu(hMenu);
                }
            }
        }
        break;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetBkMode(hdc, TRANSPARENT);
        return (INT_PTR)GetSysColorBrush(COLOR_BTNFACE);
    }
    case WM_EXT_DOWNLOAD: {
        auto req = (DownloadRequest*)wParam;
        if (req) {
            ForceForegroundWindow(m_hWnd);

            std::wstring fname = HttpEngine::SanitizeFilename(req->filename, 50);
            bool isYouTube = (req->url.find(L"youtube.com/") != std::wstring::npos || req->url.find(L"youtu.be/") != std::wstring::npos);
            bool isHls = (req->url.find(L".m3u8") != std::wstring::npos) || req->isVideo || isYouTube ||
                         (req->url.find(L"play.javideo.net/v/") != std::wstring::npos);

            if (isYouTube) {
                if (fname.empty() || fname == L"download_file" || fname == L".mp4" || HttpEngine::IsGenericFilename(fname)) {
                    fname = L"youtube_video.mp4";
                }
                if (fname.rfind(L".mp4") == std::wstring::npos) {
                    fname += L".mp4";
                }
            } else if (isHls) {
                if (fname.empty() || fname == L"download_file" || fname == L".mp4" || HttpEngine::IsGenericFilename(fname)) {
                    std::wstring refTitle = HttpEngine::ExtractTitleFromRefererUrl(req->referer);
                    if (!refTitle.empty()) {
                        fname = HttpEngine::SanitizeFilename(refTitle, 50);
                    }
                }
                if (fname.empty()) {
                    fname = HttpEngine::ExtractFilenameFromUrl(req->url);
                }
                if (fname.length() >= 5 && _wcsicmp(fname.c_str() + fname.length() - 5, L".m3u8") == 0) {
                    fname = fname.substr(0, fname.length() - 5);
                }
                if (fname.rfind(L".mp4") == std::wstring::npos && fname.rfind(L".ts") == std::wstring::npos) {
                    fname += L".mp4";
                }
            } else {
                if (fname.empty() || fname == L"download_file" || HttpEngine::IsGenericFilename(fname)) {
                    fname = HttpEngine::ExtractFilenameFromUrl(req->url);
                }
                if (fname.empty()) {
                    fname = L"download.bin";
                }
            }

            std::wstring baseDir = Settings::Instance().GetTargetFolderForFilename(fname);
            WCHAR combined[MAX_PATH] = { 0 };
            PathCombineW(combined, baseDir.c_str(), fname.c_str());

            // Reuse any existing paused/error task matching this URL, PikPak (fileid+category),
            // or destination .egpart path so re-downloading refreshes the signed URL and resumes
            // only un-downloaded chunk ranges instead of creating a "(1)" duplicate.
            {
                std::wstring reqOrig = !req->originalUrl.empty() ? req->originalUrl : req->url;
                auto existing = DownloadManager::Instance().FindResumableTask(req->url, combined, reqOrig);
                if (!existing) {
                    // Legacy Cloudflare-blocked task fallback matching referer
                    auto tasks = DownloadManager::Instance().GetAllTasks();
                    for (auto& t : tasks) {
                        if (t->GetStatus() != TaskStatus::Error) continue;
                        if (t->GetErrorMessage().find(L"Cloudflare") == std::wstring::npos) continue;
                        std::wstring tOrig = t->GetOriginalUrl();
                        std::wstring tUrl = t->GetUrl();
                        if ((!tOrig.empty() && tOrig == req->referer) || (!tUrl.empty() && tUrl == req->referer)) {
                            existing = t;
                            break;
                        }
                    }
                }
                if (existing) {
                    std::wstring reqPage = !req->pageUrl.empty() ? req->pageUrl : req->referer;
                    ApplyNewSourceAndResumeTask(existing, req->url, req->originalUrl, reqPage, req->referer, req->cookies, req->userAgent);
                    RefreshTasksList();
                    DownloadProgressDialog::Show(m_hWnd, existing);
                    delete req;
                    return 0;
                }
            }

            // Filecrypt/container sequential chain: if this download belongs to a
            // group, it depends on the previous task in the same group so the
            // container downloads one file at a time (in arrival order).
            std::wstring dependsOnId;
            if (!req->group.empty()) {
                auto it = m_groupLastTaskId.find(req->group);
                if (it != m_groupLastTaskId.end()) {
                    dependsOnId = it->second;
                }
            }

            std::wstring reqPage = !req->pageUrl.empty() ? req->pageUrl : req->referer;
            auto task = DownloadManager::Instance().AddTask(
                req->url, combined, req->referer, req->cookies, 8, true, false,
                dependsOnId, req->userAgent, req->originalUrl, req->isAudioOnly, req->audioFormat,
                L"", L"", reqPage
            );
            if (task && !req->group.empty()) {
                m_groupLastTaskId[req->group] = task->GetId();
            }
            if (task && isYouTube) {
                task->SetIsYouTube(true);
            }
            RefreshTasksList();
            if (task) {
                DownloadProgressDialog::Show(m_hWnd, task);
            }
            delete req;
        }
        return 0;
    }
    case WM_EXT_VIDEO: {
        auto info = (VideoDetectedInfo*)wParam;
        if (info) {
            ForceForegroundWindow(m_hWnd);

            std::wstring fname = HttpEngine::SanitizeFilename(info->title, 50);
            // javideo.net: manifest URL has no .m3u8 and extension sends type "HLS"
            // (uppercase) - the old case-sensitive == L"hls" check missed it,
            // so the stream was treated as a regular file download and failed.
            std::wstring typeLower = info->type;
            for (auto& c : typeLower) c = (wchar_t)towlower(c);
            bool isHls = (typeLower == L"hls") ||
                         (info->videoUrl.find(L".m3u8") != std::wstring::npos) ||
                         (info->videoUrl.find(L"playlist.txt") != std::wstring::npos) ||
                         (info->videoUrl.find(L"index.txt") != std::wstring::npos) ||
                         (info->videoUrl.find(L"master.txt") != std::wstring::npos) ||
                         (info->videoUrl.find(L"play.javideo.net/v/") != std::wstring::npos);

            if (fname.empty() || fname == L"download_file" || fname == L".mp4" || HttpEngine::IsGenericFilename(fname)) {
                std::wstring pageOrRef = !info->pageUrl.empty() ? info->pageUrl : info->referer;
                std::wstring refTitle = HttpEngine::ExtractTitleFromRefererUrl(pageOrRef);
                if (!refTitle.empty()) {
                    fname = HttpEngine::SanitizeFilename(refTitle, 50);
                }
            }

            if (fname.empty()) {
                fname = HttpEngine::ExtractFilenameFromUrl(info->videoUrl);
            }
            if (fname.empty()) {
                fname = info->isAudioOnly ? L"audio_stream" : L"video_stream";
            }

            if (fname.length() >= 5 && _wcsicmp(fname.c_str() + fname.length() - 5, L".m3u8") == 0) {
                fname = fname.substr(0, fname.length() - 5);
            } else if (fname.length() >= 4 && _wcsicmp(fname.c_str() + fname.length() - 4, L".txt") == 0) {
                fname = fname.substr(0, fname.length() - 4);
            }

            if (info->isAudioOnly) {
                std::wstring targetExt = info->audioFormat.empty() ? L".mp3" : (L"." + info->audioFormat);
                // Strip existing video extensions if present
                size_t dotPos = fname.find_last_of(L'.');
                if (dotPos != std::wstring::npos) {
                    std::wstring existingExt = fname.substr(dotPos);
                    for (auto& c : existingExt) c = (wchar_t)towlower(c);
                    if (existingExt == L".mp4" || existingExt == L".ts" || existingExt == L".mkv" ||
                        existingExt == L".webm" || existingExt == L".m4v" || existingExt == L".flv") {
                        fname = fname.substr(0, dotPos);
                    }
                }
                if (fname.rfind(targetExt) == std::wstring::npos) {
                    fname += targetExt;
                }
            } else {
                if (fname.rfind(L".mp4") == std::wstring::npos && fname.rfind(L".ts") == std::wstring::npos &&
                    fname.rfind(L".mkv") == std::wstring::npos && fname.rfind(L".webm") == std::wstring::npos) {
                    fname += L".mp4";
                }
            }

            std::wstring baseDir = Settings::Instance().GetTargetFolderForFilename(fname);
            WCHAR combined[MAX_PATH] = { 0 };
            PathCombineW(combined, baseDir.c_str(), fname.c_str());

            bool isYouTube = (info->videoUrl.find(L"youtube.com/") != std::wstring::npos || info->videoUrl.find(L"youtu.be/") != std::wstring::npos);
            if (isYouTube) {
                info->videoUrl = HlsDownloader::CleanYouTubeUrl(info->videoUrl);
            }

            // If an interrupted/paused task already exists for the same file (e.g. PikPak rotating
            // signed URL with same fileid+category or matching .egpart file), update it with the
            // new URL/headers and resume ONLY the un-downloaded chunks.
            std::wstring vidPage = !info->pageUrl.empty() ? info->pageUrl : info->referer;
            if (!isYouTube) {
                if (auto existing = DownloadManager::Instance().FindResumableTask(info->videoUrl, combined, vidPage)) {
                    ApplyNewSourceAndResumeTask(existing, info->videoUrl, L"", vidPage, info->referer, info->cookies, L"",
                                                info->playlistContent, info->playlistBaseUrl, isHls);
                    RefreshTasksList();
                    DownloadProgressDialog::Show(m_hWnd, existing);
                    delete info;
                    return 0;
                }
            }

            auto task = DownloadManager::Instance().AddTask(
                info->videoUrl, combined, info->referer, info->cookies, 8, true, isHls,
                L"", L"", L"", info->isAudioOnly, info->audioFormat, info->playlistContent, info->playlistBaseUrl, vidPage
            );
            if (task) {
                if (isYouTube) {
                    task->SetIsYouTube(true);
                }
            }
            RefreshTasksList();
            if (task) {
                DownloadProgressDialog::Show(m_hWnd, task);
            }
            delete info;
        }
        return 0;
    }
    case WM_EXPORT_PARTIAL_DONE: {
        auto pRes = (ExportPartialResult*)wParam;
        UpdateDpiBypassUi();
        if (pRes) {
            if (pRes->success) {
                std::wstring msg = L"받은 앞부분(" + FormatBytes(pRes->prefixBytes) + L")만 재생 가능한 영상으로 저장했습니다!\n\n"
                                   L"저장 위치: " + pRes->outPath + L"\n\n지금 바로 영상을 재생하시겠습니까?";
                if (MessageBoxW(m_hWnd, msg.c_str(), L"부분 영상 저장 완료", MB_YESNO | MB_ICONINFORMATION) == IDYES) {
                    ShellExecuteW(NULL, L"open", pRes->outPath.c_str(), NULL, NULL, SW_SHOWNORMAL);
                }
            } else {
                MessageBoxW(m_hWnd, pRes->errorMsg.c_str(), L"부분 영상 저장 실패", MB_OK | MB_ICONWARNING);
            }
            delete pRes;
        }
        return 0;
    }
    case WM_TRAY_NOTIFY: {
        if (lParam == WM_LBUTTONDBLCLK) {
            ShowWindow(m_hWnd, SW_RESTORE);
            SetForegroundWindow(m_hWnd);
        } else if (lParam == WM_RBUTTONUP) {
            HMENU hMenu = LoadMenuW(GetModuleHandle(NULL), MAKEINTRESOURCEW(IDR_TRAY_MENU));
            if (hMenu) {
                HMENU hSub = GetSubMenu(hMenu, 0);
                bool running = DpiBypassManager::Instance().IsRunning();
                CheckMenuItem(hSub, ID_DPI_BYPASS_TOGGLE, MF_BYCOMMAND | (running ? MF_CHECKED : MF_UNCHECKED));
                bool dohOn = DpiBypassManager::IsChromeDohConfigured();
                CheckMenuItem(hSub, ID_CHROME_DOH_TOGGLE, MF_BYCOMMAND | (dohOn ? MF_CHECKED : MF_UNCHECKED));
                POINT pt;
                GetCursorPos(&pt);
                SetForegroundWindow(m_hWnd);
                TrackPopupMenu(hSub, TPM_RIGHTBUTTON, pt.x, pt.y, 0, m_hWnd, NULL);
                DestroyMenu(hMenu);
            }
        }
        return 0;
    }
    case WM_CLOSE: {
        ShowWindow(m_hWnd, SW_HIDE);
        return 0;
    }
    case WM_DESTROY: {
        KillTimer(m_hWnd, ID_TIMER_UPDATE);
        DpiBypassManager::Instance().Stop();
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(m_hWnd, uMsg, wParam, lParam);
}

} // namespace EasyDownload
