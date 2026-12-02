#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace EasyDownload {

struct CategoryRule {
    std::wstring id;            // e.g. "video", "music", "archive", "document", "program"
    std::wstring displayName;   // e.g. L"동영상", L"음악", L"압축파일", L"문서", L"프로그램"
    std::wstring extensions;    // e.g. L"mp4, mkv, avi, mov, webm, flv, ts, m4v, wmv"
    std::wstring folderPath;    // Custom designated folder (empty = use default download dir)
};

class Settings {
public:
    static Settings& Instance();

    void Load();
    void Save();

    std::wstring GetDefaultDownloadDir() const { return m_downloadDir; }
    void SetDefaultDownloadDir(const std::wstring& dir) { m_downloadDir = dir; }

    int GetInitialParts() const { return m_initialParts; }
    void SetInitialParts(int parts) { m_initialParts = parts; }

    int GetMaxParts() const { return m_maxParts; }
    void SetMaxParts(int parts) { m_maxParts = parts; }

    bool GetAdaptiveSpeedSplitting() const { return m_adaptiveSpeedSplitting; }
    void SetAdaptiveSpeedSplitting(bool enable) { m_adaptiveSpeedSplitting = enable; }

    int GetMaxConcurrentTasks() const { return m_maxConcurrentTasks; }
    void SetMaxConcurrentTasks(int maxTasks) { m_maxConcurrentTasks = maxTasks; }

    bool GetAutoStartWithWindows() const { return m_autoStartWithWindows; }
    void SetAutoStartWithWindows(bool enable);

    bool GetStartMinimized() const { return m_startMinimized; }
    void SetStartMinimized(bool val) { m_startMinimized = val; }

    bool GetAutoCloseDownloadWindow() const { return m_autoCloseDownloadWindow; }
    void SetAutoCloseDownloadWindow(bool val) { m_autoCloseDownloadWindow = val; }

    int GetBridgePort() const { return m_bridgePort; }
    void SetBridgePort(int port) { m_bridgePort = port; }

    bool GetDpiBypassEnabled() const { return m_dpiBypassEnabled; }
    void SetDpiBypassEnabled(bool enable) { m_dpiBypassEnabled = enable; }

    int GetDpiBypassMode() const { return m_dpiBypassMode; }
    void SetDpiBypassMode(int mode) { m_dpiBypassMode = mode; }

    int GetInternetSpeedTier() const { return m_internetSpeedTier; }
    void SetInternetSpeedTier(int tier) { m_internetSpeedTier = tier; }

    const std::vector<CategoryRule>& GetCategoryRules() const { return m_categories; }
    void SetCategoryRules(const std::vector<CategoryRule>& rules) { m_categories = rules; }

    std::wstring GetTargetFolderForFilename(const std::wstring& filename) const;

    std::wstring GetConfigFilePath() const;
    std::wstring GetDefaultChromeDownloadDir() const;

private:
    Settings();
    ~Settings() = default;

    void InitDefaultCategories();

    std::wstring m_downloadDir;
    int m_initialParts{ 8 };
    int m_maxParts{ 12 };
    bool m_adaptiveSpeedSplitting{ true };
    int m_maxConcurrentTasks{ 3 };
    bool m_autoStartWithWindows{ true };
    // 시스템(작업 스케줄러 + 레지스트리)에 실제로 적용된 자동 시작 상태.
    // SetAutoStartWithWindows()가 schtasks를 매번 다시 실행하지 않게 한다.
    bool m_autoStartSystemState{ true };
    bool m_startMinimized{ false };
    bool m_autoCloseDownloadWindow{ false };
    int m_bridgePort{ 18989 };
    bool m_dpiBypassEnabled{ true };
    int m_dpiBypassMode{ 0 };
    int m_internetSpeedTier{ 0 };

    std::vector<CategoryRule> m_categories;
};

} // namespace EasyDownload
