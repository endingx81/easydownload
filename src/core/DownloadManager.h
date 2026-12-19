#pragma once
#include "DownloadTask.h"
#include <memory>
#include <vector>
#include <mutex>

namespace EasyDownload {

class DownloadManager {
public:
    static DownloadManager& Instance();

    void Initialize();
    void Shutdown();

    std::shared_ptr<DownloadTask> AddTask(
        const std::wstring& url,
        const std::wstring& savePath = L"",
        const std::wstring& referer = L"",
        const std::wstring& cookies = L"",
        int parts = 0,
        bool startImmediately = true,
        bool isHls = false,
        const std::wstring& dependsOnId = L"",
        const std::wstring& userAgent = L"",
        const std::wstring& originalUrl = L"",
        bool isAudioOnly = false,
        const std::wstring& audioFormat = L"mp3",
        const std::wstring& playlistContent = L"",
        const std::wstring& playlistBaseUrl = L"",
        const std::wstring& pageUrl = L""
    );

    bool StartTask(const std::wstring& id);
    bool PauseTask(const std::wstring& id);
    bool ResumeTask(const std::wstring& id);
    bool DeleteTask(const std::wstring& id, bool deleteFileOnDisk = false);

    std::shared_ptr<DownloadTask> GetTask(const std::wstring& id);
    std::vector<std::shared_ptr<DownloadTask>> GetAllTasks();

    void CheckQueue();

    void SetOnTasksUpdated(std::function<void()> cb) { m_onTasksUpdated = cb; }

    void SaveTasks();
    void LoadTasks();

    std::shared_ptr<DownloadTask> FindResumableTask(
        const std::wstring& url,
        const std::wstring& savePath = L"",
        const std::wstring& originalUrl = L""
    );

    std::wstring GenerateUniqueSavePath(const std::wstring& targetPath, int64_t expectedTotalBytes = -1) const;
    bool IsSavePathInUse(const std::wstring& path) const;
    int64_t GetContiguousDownloadedPrefix(const std::shared_ptr<DownloadTask>& task) const;
    bool ImportEgpartFile(const std::wstring& egpartPath, std::wstring& outError);

private:
    DownloadManager() = default;
    ~DownloadManager() = default;

    std::vector<std::shared_ptr<DownloadTask>> m_tasks;
    std::mutex m_mutex;
    std::function<void()> m_onTasksUpdated;

    std::wstring GetTasksFilePath() const;
};

} // namespace EasyDownload
