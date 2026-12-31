#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <shlwapi.h>
#include "core/Settings.h"
#include "core/DownloadManager.h"
#include "core/LocalServer.h"
#include "core/DpiBypassManager.h"
#include "core/SextbExtractor.h"
#include "ui/MainWindow.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

static LONG WINAPI ApplicationCrashHandler(EXCEPTION_POINTERS* pExceptionPointers) {
    WCHAR msg[256];
    swprintf_s(msg, L"EasyDownload 오류 감지 (코드: 0x%08X). 프로세스를 안전하게 종료합니다.",
        pExceptionPointers->ExceptionRecord ? pExceptionPointers->ExceptionRecord->ExceptionCode : 0);
    OutputDebugStringW(msg);
    return EXCEPTION_EXECUTE_HANDLER;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    // easyinstall --register/--unregister defense (v1.8.60): the
    // installer opt-in is OFF for EasyDownload, so install/uninstall
    // never calls this. If an old installer calls it anyway, exit
    // silently with no window -- before the single-instance check,
    // so it cannot foreground the already-running window either.
    // Exact single-argument match only (a file path containing
    // "--register" must not trigger this).
    {
        int regArgc = 0;
        LPWSTR* regArgv = CommandLineToArgvW(GetCommandLineW(), &regArgc);
        bool silentSwitch = regArgc == 2 && regArgv && regArgv[1] &&
            (_wcsicmp(regArgv[1], L"--register") == 0 ||
             _wcsicmp(regArgv[1], L"--unregister") == 0);
        if (regArgv) LocalFree(regArgv);
        if (silentSwitch) return 0;
    }

    SetUnhandledExceptionFilter(ApplicationCrashHandler);

    // 0. Ensure application directory is searched for DLLs (e.g. WinDivert.dll)
    WCHAR exeDir[MAX_PATH] = { 0 };
    GetModuleFileNameW(NULL, exeDir, MAX_PATH);
    PathRemoveFileSpecW(exeDir);
    SetDllDirectoryW(exeDir);

    // 1. Single Instance Check
    HANDLE hMutex = CreateMutexW(NULL, FALSE, L"Local\\EasyDownload_SingleInstance_Mutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND hExisting = FindWindowW(L"EasyDownloadMainClass", NULL);
        if (hExisting) {
            ShowWindow(hExisting, SW_RESTORE);
            SetForegroundWindow(hExisting);
        }
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    // 2. High-DPI Per-Monitor V2 setup (Fallback if manifest isn't caught)
    typedef BOOL(WINAPI* PFN_SetProcessDpiAwarenessContext)(DPI_AWARENESS_CONTEXT);
    auto pSetContext = (PFN_SetProcessDpiAwarenessContext)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext");
    if (pSetContext) {
        pSetContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    }

    // 3. COM & Common Controls
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    INITCOMMONCONTROLSEX icex = { sizeof(INITCOMMONCONTROLSEX) };
    icex.dwICC = ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS | ICC_UPDOWN_CLASS | ICC_COOL_CLASSES;
    InitCommonControlsEx(&icex);

    // 4. Initialize Core Modules
    EasyDownload::Settings::Instance().Load();
    EasyDownload::DownloadManager::Instance().Initialize();

    int port = EasyDownload::Settings::Instance().GetBridgePort();
    EasyDownload::LocalServer::Instance().Start(port);

    // 5. Create UI
    auto& mainWin = EasyDownload::MainWindow::Instance();
    if (!mainWin.Create()) {
        MessageBoxW(NULL, L"EasyDownload 메인 창을 생성할 수 없습니다.", L"오류", MB_OK | MB_ICONERROR);
        return 1;
    }

    // 6. Handle CLI arguments
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(lpCmdLine, &argc);
    bool startMinimized = EasyDownload::Settings::Instance().GetStartMinimized();

    if (argv && argc > 0) {
        for (int i = 0; i < argc; ++i) {
            if (_wcsicmp(argv[i], L"--minimized") == 0) {
                startMinimized = true;
            } else if (wcsstr(argv[i], L"http://") || wcsstr(argv[i], L"https://")) {
                EasyDownload::DownloadManager::Instance().AddTask(argv[i]);
            }
        }
        LocalFree(argv);
    }

    mainWin.Show(startMinimized ? SW_HIDE : nCmdShow);

    // 7. Message Loop
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    // 8. Cleanup
    EasyDownload::DpiBypassManager::Instance().Stop();
    EasyDownload::LocalServer::Instance().Stop();
    EasyDownload::DownloadManager::Instance().Shutdown();
    CoUninitialize();

    if (hMutex) {
        CloseHandle(hMutex);
    }
    return (int)msg.wParam;
}
