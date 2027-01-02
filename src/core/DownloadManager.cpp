#include "DownloadManager.h"
#include "Settings.h"
#include "HttpEngine.h"
#include "SextbExtractor.h"
#include "Av01Extractor.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cwctype>

namespace EasyDownload {

struct PikPakIdentity {
    std::wstring fileId;
    std::wstring gcid;
    std::wstring category;
    int64_t fileBytes{ -1 };
};

static std::wstring ExtractQueryParam(const std::wstring& url, const std::wstring& key) {
    if (url.empty() || key.empty()) return L"";
    size_t qPos = url.find(L'?');
    if (qPos == std::wstring::npos) return L"";
    std::wstring query = url.substr(qPos + 1);
    size_t start = 0;
    while (start < query.size()) {
        size_t amp = query.find(L'&', start);
        std::wstring pair = (amp == std::wstring::npos) ? query.substr(start) : query.substr(start, amp - start);
        size_t eq = pair.find(L'=');
        if (eq != std::wstring::npos) {
            std::wstring k = pair.substr(0, eq);
            if (_wcsicmp(k.c_str(), key.c_str()) == 0) {
                return pair.substr(eq + 1);
            }
        }
        if (amp == std::wstring::npos) break;
        start = amp + 1;
    }
    return L"";
}

static PikPakIdentity ExtractPikPakIdentity(const std::wstring& url) {
    PikPakIdentity id;
    if (url.empty()) return id;
    std::wstring lower = url;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::towlower);
    if (lower.find(L".mypikpak.com/download") == std::wstring::npos) return id;

    id.fileId = ExtractQueryParam(url, L"fileid");
    id.gcid = ExtractQueryParam(url, L"g");
    id.category = ExtractQueryParam(url, L"category");
    std::transform(id.category.begin(), id.category.end(), id.category.begin(), ::towlower);
    std::wstring fStr = ExtractQueryParam(url, L"f");
    if (!fStr.empty()) {
        try { id.fileBytes = std::stoll(fStr); } catch (...) { id.fileBytes = -1; }
    }
    return id;
}

static int64_t ReadEgpartTotalBytes(const std::wstring& partFile) {
    std::ifstream in(partFile, std::ios::binary);
    if (!in) return -1;
    std::string line;
    if (!std::getline(in, line)) return -1;
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
    if (line == "EGPART_V2") {
        while (std::getline(in, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
            if (line.rfind("TOTAL_BYTES: ", 0) == 0) {
                try { return std::stoll(line.substr(13)); } catch (...) { return -1; }
            }
            if (line.rfind("CHUNKS: ", 0) == 0) break;
        }
        return -1;
    }
    try { return std::stoll(line); } catch (...) { return -1; }
}

DownloadManager& DownloadManager::Instance() {
    static DownloadManager s_instance;
    return s_instance;
}

std::wstring DownloadManager::GetTasksFilePath() const {
    WCHAR appData[MAX_PATH] = { 0 };
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
        std::wstring dir = appData;
        dir += L"\\EasyDownload";
        SHCreateDirectoryExW(NULL, dir.c_str(), NULL);
        return dir + L"\\tasks.dat";
    }
    return L"tasks.dat";
}

void DownloadManager::Initialize() {
    LoadTasks();
}

void DownloadManager::Shutdown() {
    SaveTasks();
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& task : m_tasks) {
        if (task->GetStatus() == TaskStatus::Downloading || task->GetStatus() == TaskStatus::Connecting) {
            task->Pause();
        }
    }
}

std::shared_ptr<DownloadTask> DownloadManager::AddTask(
    const std::wstring& url,
    const std::wstring& savePath,
    const std::wstring& referer,
    const std::wstring& cookies,
    int parts,
    bool startImmediately,
    bool isHls,
    const std::wstring& dependsOnId,
    const std::wstring& userAgent,
    const std::wstring& originalUrl,
    bool isAudioOnly,
    const std::wstring& audioFormat,
    const std::wstring& playlistContent,
    const std::wstring& playlistBaseUrl,
    const std::wstring& pageUrl
) {
    if (url.empty()) return nullptr;

    int actualParts = parts > 0 ? parts : Settings::Instance().GetInitialParts();
    if (HttpEngine::IsSingleConnectionHost(url, referer)) {
        actualParts = 1;
    }
    std::wstring actualPath = savePath;
    bool isHlsResolved = isHls ||
                         SextbExtractor::IsSupported(url) ||
                         Av01Extractor::IsSupported(url) ||
                         (url.find(L".m3u8") != std::wstring::npos) ||
                         (url.find(L"playlist.txt") != std::wstring::npos) ||
                         ((url.find(L"index") != std::wstring::npos) && (url.find(L".txt") != std::wstring::npos)) ||
                         (url.find(L"master.txt") != std::wstring::npos);

    std::wstring audioExt = audioFormat.empty() ? L".mp3" : (L"." + audioFormat);

    if (actualPath.empty()) {
        std::wstring fname = HttpEngine::ExtractFilenameFromUrl(url);
        if (HttpEngine::IsGenericFilename(fname) && !referer.empty()) {
            std::wstring refTitle = HttpEngine::ExtractTitleFromRefererUrl(referer);
            if (!refTitle.empty()) fname = refTitle + (isAudioOnly ? audioExt : (isHlsResolved ? L".mp4" : L""));
        }
        if (isAudioOnly) {
            size_t dotPos = fname.find_last_of(L'.');
            if (dotPos != std::wstring::npos) fname = fname.substr(0, dotPos);
            fname += audioExt;
        } else if (isHlsResolved) {
            if (fname.length() >= 5 && _wcsicmp(fname.c_str() + fname.length() - 5, L".m3u8") == 0) {
                fname = fname.substr(0, fname.length() - 5) + L".mp4";
            } else if (fname.length() >= 4 && _wcsicmp(fname.c_str() + fname.length() - 4, L".txt") == 0) {
                fname = fname.substr(0, fname.length() - 4) + L".mp4";
            } else if (fname.find(L'.') == std::wstring::npos) {
                fname += L".mp4";
            }
        }
        std::wstring baseDir = Settings::Instance().GetTargetFolderForFilename(fname);
        WCHAR combined[MAX_PATH] = { 0 };
        PathCombineW(combined, baseDir.c_str(), fname.c_str());
        actualPath = combined;
    } else if (PathIsDirectoryW(actualPath.c_str())) {
        std::wstring fname = HttpEngine::ExtractFilenameFromUrl(url);
        if (HttpEngine::IsGenericFilename(fname) && !referer.empty()) {
            std::wstring refTitle = HttpEngine::ExtractTitleFromRefererUrl(referer);
            if (!refTitle.empty()) fname = refTitle + (isAudioOnly ? audioExt : (isHlsResolved ? L".mp4" : L""));
        }
        if (isAudioOnly) {
            size_t dotPos = fname.find_last_of(L'.');
            if (dotPos != std::wstring::npos) fname = fname.substr(0, dotPos);
            fname += audioExt;
        } else if (isHlsResolved) {
            if (fname.length() >= 5 && _wcsicmp(fname.c_str() + fname.length() - 5, L".m3u8") == 0) {
                fname = fname.substr(0, fname.length() - 5) + L".mp4";
            } else if (fname.length() >= 4 && _wcsicmp(fname.c_str() + fname.length() - 4, L".txt") == 0) {
                fname = fname.substr(0, fname.length() - 4) + L".mp4";
            } else if (fname.find(L'.') == std::wstring::npos) {
                fname += L".mp4";
            }
        }
        WCHAR combined[MAX_PATH] = { 0 };
        PathCombineW(combined, actualPath.c_str(), fname.c_str());
        actualPath = combined;
    }

    if (isAudioOnly) {
        size_t dotPos = actualPath.find_last_of(L".\\/");
        if (dotPos != std::wstring::npos && actualPath[dotPos] == L'.') {
            std::wstring curExt = actualPath.substr(dotPos);
            for (auto& c : curExt) c = (wchar_t)towlower(c);
            if (curExt == L".m3u8" || curExt == L".txt" || curExt == L".mp4" || curExt == L".ts" || curExt == L".mkv") {
                actualPath = actualPath.substr(0, dotPos) + audioExt;
            }
        } else {
            actualPath += audioExt;
        }
    } else if (isHlsResolved) {
        if (actualPath.length() >= 5 && _wcsicmp(actualPath.c_str() + actualPath.length() - 5, L".m3u8") == 0) {
            actualPath = actualPath.substr(0, actualPath.length() - 5) + L".mp4";
        } else if (actualPath.length() >= 4 && _wcsicmp(actualPath.c_str() + actualPath.length() - 4, L".txt") == 0) {
            actualPath = actualPath.substr(0, actualPath.length() - 4) + L".mp4";
        }
    }

    // Automatically ensure filename uniqueness: filename (1).ext, (2).ext, etc.
    int64_t expectedBytes = ExtractPikPakIdentity(url).fileBytes;
    actualPath = GenerateUniqueSavePath(actualPath, expectedBytes);

    auto task = std::make_shared<DownloadTask>(url, actualPath, referer, cookies, actualParts, userAgent);
    if (!originalUrl.empty()) {
        task->SetOriginalUrl(originalUrl);
    }
    if (!pageUrl.empty()) {
        task->SetPageUrl(pageUrl);
    }
    if (!dependsOnId.empty()) {
        task->SetDependsOnId(dependsOnId);
    }
    if (isHlsResolved) {
        task->SetIsHls(true);
    }
    if (isAudioOnly) {
        task->SetIsAudioOnly(true);
        task->SetAudioFormat(audioFormat.empty() ? L"mp3" : audioFormat);
    }
    if (!playlistContent.empty()) {
        task->SetPlaylistContent(playlistContent);
    }
    if (!playlistBaseUrl.empty()) {
        task->SetPlaylistBaseUrl(playlistBaseUrl);
    }
    task->SetOnStatusChanged([this](DownloadTask*) {
        CheckQueue();
        if (m_onTasksUpdated) m_onTasksUpdated();
    });

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_tasks.push_back(task);
    }

    if (startImmediately) {
        if (!dependsOnId.empty()) {
            auto dep = GetTask(dependsOnId);
            if (!dep || dep->GetStatus() == TaskStatus::Completed) {
                task->Start();
            }
        } else {
            task->Start();
        }
    }

    SaveTasks();
    if (m_onTasksUpdated) m_onTasksUpdated();
    return task;
}

bool DownloadManager::StartTask(const std::wstring& id) {
    auto task = GetTask(id);
    if (!task) return false;
    task->Start();
    SaveTasks();
    if (m_onTasksUpdated) m_onTasksUpdated();
    return true;
}

bool DownloadManager::PauseTask(const std::wstring& id) {
    auto task = GetTask(id);
    if (!task) return false;
    task->Pause();
    SaveTasks();
    if (m_onTasksUpdated) m_onTasksUpdated();
    return true;
}

bool DownloadManager::ResumeTask(const std::wstring& id) {
    auto task = GetTask(id);
    if (!task) return false;
    task->Resume();
    SaveTasks();
    if (m_onTasksUpdated) m_onTasksUpdated();
    return true;
}

bool DownloadManager::DeleteTask(const std::wstring& id, bool deleteFileOnDisk) {
    std::shared_ptr<DownloadTask> target;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto it = m_tasks.begin(); it != m_tasks.end(); ++it) {
            if ((*it)->GetId() == id) {
                target = *it;
                m_tasks.erase(it);
                break;
            }
        }
    }

    if (target) {
        SaveTasks();
        if (m_onTasksUpdated) m_onTasksUpdated();

        // Perform cancellation, thread wait, and file deletion asynchronously in a detached background thread!
        // The UI thread returns in 0ms without ANY freeze!
        std::thread([target, deleteFileOnDisk]() {
            // 리스트 삭제만으로 .egpart 파일이 새로 생기지 않게 한다.
            // (Cancel()이 SaveResumeState()를 호출하기 때문.)
            target->SuppressResumeSave();
            target->Cancel();
            target->WaitForExit();
            if (deleteFileOnDisk) {
                DeleteFileW(target->GetSavePath().c_str());
                std::wstring partFile = target->GetSavePath() + L".egpart";
                DeleteFileW(partFile.c_str());
            }
        }).detach();

        return true;
    }
    return false;
}

std::shared_ptr<DownloadTask> DownloadManager::GetTask(const std::wstring& id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto& task : m_tasks) {
        if (task->GetId() == id) {
            return task;
        }
    }
    return nullptr;
}

std::vector<std::shared_ptr<DownloadTask>> DownloadManager::GetAllTasks() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_tasks;
}

void DownloadManager::CheckQueue() {
    int maxTasks = Settings::Instance().GetMaxConcurrentTasks();
    int activeCount = 0;
    std::vector<std::shared_ptr<DownloadTask>> queued;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& t : m_tasks) {
            if (t->GetStatus() == TaskStatus::Downloading || t->GetStatus() == TaskStatus::Connecting) {
                activeCount++;
            } else if (t->GetStatus() == TaskStatus::Queued) {
                queued.push_back(t);
            }
        }
    }

    for (auto& qTask : queued) {
        if (activeCount >= maxTasks) break;

        // Sequential download support: wait until dependent task completes
        std::wstring depId = qTask->GetDependsOnId();
        if (!depId.empty()) {
            auto dep = GetTask(depId);
            if (dep && dep->GetStatus() != TaskStatus::Completed) {
                continue; // Wait until dep task finishes!
            }
        }

        qTask->Start();
        activeCount++;
    }
}

void DownloadManager::SaveTasks() {
    std::wstring path = GetTasksFilePath();
    std::vector<std::shared_ptr<DownloadTask>> snapshot;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        snapshot = m_tasks;
    }

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return;

    auto w2s = [](const std::wstring& w) {
        if (w.empty()) return std::string("-");
        int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
        std::string s(sz, 0);
        WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], sz, NULL, NULL);
        return s;
    };

    out << "TASKS_V2\n";
    out << snapshot.size() << "\n";
    for (const auto& t : snapshot) {
        out << w2s(t->GetUrl()) << "\n";
        out << w2s(t->GetRawOriginalUrl()) << "\n";
        out << w2s(t->GetRawPageUrl()) << "\n";
        out << w2s(t->GetSavePath()) << "\n";
        out << t->GetNumParts() << "\n";
        out << (int)t->GetStatus() << "\n";
    }
}

void DownloadManager::LoadTasks() {
    std::wstring path = GetTasksFilePath();
    std::ifstream in(path, std::ios::binary);
    if (!in) return;

    auto trim = [](std::string& s) {
        while (!s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    };

    std::string firstLine;
    if (!std::getline(in, firstLine)) return;
    trim(firstLine);
    if (firstLine.empty()) return;

    bool isV2 = (firstLine == "TASKS_V2");
    std::string countLine = firstLine;
    if (isV2) {
        if (!std::getline(in, countLine)) return;
        trim(countLine);
    }

    size_t count = 0;
    try {
        count = std::stoull(countLine);
    } catch (...) {
        return;
    }

    auto s2w = [](const std::string& s) {
        if (s == "-" || s.empty()) return std::wstring(L"");
        int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
        std::wstring w(sz, 0);
        MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], sz);
        return w;
    };

    std::lock_guard<std::mutex> lock(m_mutex);
    m_tasks.clear();

    for (size_t i = 0; i < count; ++i) {
        std::string urlStr, origStr, pageStr, pathStr, partsStr, statusStr;
        if (isV2) {
            if (!std::getline(in, urlStr)) break;
            if (!std::getline(in, origStr)) break;
            if (!std::getline(in, pageStr)) break;
            if (!std::getline(in, pathStr)) break;
            if (!std::getline(in, partsStr)) break;
            if (!std::getline(in, statusStr)) break;
        } else {
            if (!std::getline(in, urlStr)) break;
            if (!std::getline(in, pathStr)) break;
            if (!std::getline(in, partsStr)) break;
            if (!std::getline(in, statusStr)) break;
        }

        trim(urlStr);
        trim(origStr);
        trim(pageStr);
        trim(pathStr);
        trim(partsStr);
        trim(statusStr);

        int parts = 8;
        int statusInt = 2; // default Paused
        try { parts = std::stoi(partsStr); } catch (...) {}
        try { statusInt = std::stoi(statusStr); } catch (...) {}

        std::wstring url = s2w(urlStr);
        std::wstring origUrl = s2w(origStr);
        std::wstring pageUrl = s2w(pageStr);
        std::wstring savePath = s2w(pathStr);
        if (!url.empty()) {
            auto task = std::make_shared<DownloadTask>(url, savePath, L"", L"", parts);
            if (!origUrl.empty()) task->SetOriginalUrl(origUrl);
            if (!pageUrl.empty()) task->SetPageUrl(pageUrl);
            TaskStatus st = (TaskStatus)statusInt;
            if (st == TaskStatus::Downloading || st == TaskStatus::Connecting) {
                st = TaskStatus::Paused;
            }
            task->SetLoadedState(st);
            // isHls is not persisted in tasks.dat; re-derive it so a loaded
            // javideo/HLS task restarts on the HLS path, not as a plain file.
            if (url.find(L"play.javideo.net/v/") != std::wstring::npos ||
                url.find(L".m3u8") != std::wstring::npos ||
                url.find(L"master.txt") != std::wstring::npos ||
                url.find(L"index.txt") != std::wstring::npos ||
                url.find(L"playlist.txt") != std::wstring::npos) {
                task->SetIsHls(true);
            }

            task->SetOnStatusChanged([this](DownloadTask*) {
                CheckQueue();
                if (m_onTasksUpdated) m_onTasksUpdated();
            });
            m_tasks.push_back(task);
        }
    }
}

bool DownloadManager::IsSavePathInUse(const std::wstring& path) const {
    for (const auto& t : m_tasks) {
        if (_wcsicmp(t->GetSavePath().c_str(), path.c_str()) == 0) {
            return true;
        }
    }
    return false;
}

// Strip a trailing " (N)" duplicate suffix so "file (1).mp4" matches "file.mp4".
static std::wstring NormalizeSavePathForMatch(const std::wstring& path) {
    size_t dot = path.find_last_of(L'.');
    size_t slash = path.find_last_of(L"\\/");
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash)) return path;
    if (dot < 4 || path[dot - 1] != L')') return path;
    size_t open = path.rfind(L" (", dot);
    if (open == std::wstring::npos) return path;
    for (size_t i = open + 2; i + 1 < dot; ++i) {
        if (!iswdigit(path[i])) return path;
    }
    return path.substr(0, open) + path.substr(dot);
}

static bool HasResumeProgressOnDisk(const std::wstring& savePath) {
    if (savePath.empty()) return false;
    if (PathFileExistsW((savePath + L".egpart").c_str())) return true;
    // HLS downloads keep segments in "<file>.hls_parts" instead of .egpart.
    DWORD attr = GetFileAttributesW((savePath + L".hls_parts").c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::shared_ptr<DownloadTask> DownloadManager::FindResumableTask(
    const std::wstring& url,
    const std::wstring& savePath,
    const std::wstring& originalUrl
) {
    std::lock_guard<std::mutex> lock(m_mutex);
    PikPakIdentity newPp = ExtractPikPakIdentity(url);
    std::wstring reqOrig = !originalUrl.empty() ? originalUrl : url;

    std::shared_ptr<DownloadTask> pathMatch;
    std::shared_ptr<DownloadTask> urlMatch;

    for (auto it = m_tasks.rbegin(); it != m_tasks.rend(); ++it) {
        const auto& t = *it;
        TaskStatus st = t->GetStatus();
        if (st != TaskStatus::Paused && st != TaskStatus::Error) continue;

        int64_t tTotal = t->GetTotalBytes();
        std::wstring tUrl = t->GetUrl();
        std::wstring tOrig = t->GetOriginalUrl();
        std::wstring tSave = t->GetSavePath();

        // 1. PikPak stable identity match:
        //    - (fileid + category) matches same share/drive file across rotating tokens.
        //    - (g/gcid + category) ALSO matches when the user saves a shared file into
        //      My PikPak Drive (which issues a brand-new fileid, while keeping the exact
        //      same content hash `g=` and size `f=`).
        if (!newPp.fileId.empty() || !newPp.gcid.empty()) {
            PikPakIdentity tPp = ExtractPikPakIdentity(tUrl);
            if (tPp.fileId.empty() && tPp.gcid.empty() && !tOrig.empty()) {
                tPp = ExtractPikPakIdentity(tOrig);
            }
            bool sameFileId = (!newPp.fileId.empty() && !tPp.fileId.empty() &&
                               _wcsicmp(tPp.fileId.c_str(), newPp.fileId.c_str()) == 0);
            bool sameGcid = (!newPp.gcid.empty() && !tPp.gcid.empty() &&
                             _wcsicmp(tPp.gcid.c_str(), newPp.gcid.c_str()) == 0);
            if ((sameFileId || sameGcid) &&
                _wcsicmp(tPp.category.c_str(), newPp.category.c_str()) == 0) {
                if (newPp.fileBytes <= 0 || tTotal <= 0 || tTotal == newPp.fileBytes) {
                    return t;
                }
            }
        }

        // 2. Same destination path (ignoring a " (N)" duplicate suffix) with
        //    existing partial progress on disk (.egpart or HLS segment cache).
        //    A normalized-only match additionally requires the same page URL,
        //    so a different video that happens to share a title is not resumed.
        if (!savePath.empty() && !tSave.empty()) {
            bool exactPath = _wcsicmp(tSave.c_str(), savePath.c_str()) == 0;
            bool normPath = _wcsicmp(NormalizeSavePathForMatch(tSave).c_str(),
                                     NormalizeSavePathForMatch(savePath).c_str()) == 0;
            std::wstring tPage = t->GetPageUrl();
            bool samePage = !tPage.empty() && !reqOrig.empty() && tPage == reqOrig;
            if ((exactPath || (normPath && samePage)) &&
                (HasResumeProgressOnDisk(tSave) || t->GetDownloadedBytes() > 0)) {
                if (newPp.fileBytes <= 0 || tTotal <= 0 || tTotal == newPp.fileBytes) {
                    if (!pathMatch) pathMatch = t;
                }
            }
        }

        // 3. Exact URL / original URL match (e.g. Cloudflare / direct retry)
        if ((!tOrig.empty() && (tOrig == reqOrig || tOrig == url)) ||
            (!tUrl.empty() && (tUrl == reqOrig || tUrl == url))) {
            if (!urlMatch) urlMatch = t;
        }

        // 3b. Same page + same file name (basename) in a different folder:
        //     the extension request recomputes the target folder, which may
        //     differ from where the paused task was saved; without this the
        //     request misses the paused task and segments have no consumer.
        if (!urlMatch && !savePath.empty() && !tSave.empty()) {
            std::wstring tPage = t->GetPageUrl();
            auto baseName = [](const std::wstring& p) {
                size_t slash = p.find_last_of(L"\\/");
                return slash == std::wstring::npos ? p : p.substr(slash + 1);
            };
            if (!tPage.empty() && !reqOrig.empty() && tPage == reqOrig &&
                _wcsicmp(NormalizeSavePathForMatch(baseName(tSave)).c_str(),
                         NormalizeSavePathForMatch(baseName(savePath)).c_str()) == 0) {
                urlMatch = t;
            }
        }

        // 4. Same page + same file name: HLS stream URLs rotate host/token on
        //    every visit (sextb etc.), so URL matching alone never resumes;
        //    the page URL plus the (quality-bearing) file name identifies it.
        if (!urlMatch && !savePath.empty() && !tSave.empty()) {
            std::wstring tPage = t->GetPageUrl();
            if (!tPage.empty() && !reqOrig.empty() && tPage == reqOrig &&
                _wcsicmp(NormalizeSavePathForMatch(tSave).c_str(),
                         NormalizeSavePathForMatch(savePath).c_str()) == 0 &&
                (HasResumeProgressOnDisk(tSave) || t->GetDownloadedBytes() > 0)) {
                urlMatch = t;
            }
        }
    }

    return pathMatch ? pathMatch : urlMatch;
}

std::wstring DownloadManager::GenerateUniqueSavePath(const std::wstring& targetPath, int64_t expectedTotalBytes) const {
    if (targetPath.empty()) return targetPath;

    if (!PathFileExistsW(targetPath.c_str()) && !IsSavePathInUse(targetPath)) {
        return targetPath;
    }

    // If an incomplete download (.egpart) exists on disk and no active task is currently using targetPath,
    // reuse the targetPath without appending (1) when total byte size is compatible!
    std::wstring partFile = targetPath + L".egpart";
    if (HasResumeProgressOnDisk(targetPath) && !IsSavePathInUse(targetPath)) {
        int64_t partTotal = ReadEgpartTotalBytes(partFile);
        if (expectedTotalBytes <= 0 || partTotal <= 0 || partTotal == expectedTotalBytes) {
            return targetPath;
        }
    }

    WCHAR dir[MAX_PATH] = { 0 };
    wcscpy_s(dir, targetPath.c_str());
    PathRemoveFileSpecW(dir);

    WCHAR file[MAX_PATH] = { 0 };
    wcscpy_s(file, targetPath.c_str());
    PathStripPathW(file);

    std::wstring filename = file;
    size_t dot = filename.find_last_of(L'.');
    std::wstring nameWithoutExt = (dot != std::wstring::npos) ? filename.substr(0, dot) : filename;
    std::wstring ext = (dot != std::wstring::npos) ? filename.substr(dot) : L"";

    int counter = 1;
    while (counter < 10000) {
        std::wstring candidateName = nameWithoutExt + L" (" + std::to_wstring(counter) + L")" + ext;
        WCHAR combined[MAX_PATH] = { 0 };
        PathCombineW(combined, dir, candidateName.c_str());
        std::wstring candidatePath = combined;

        if (!PathFileExistsW(candidatePath.c_str()) && !IsSavePathInUse(candidatePath)) {
            return candidatePath;
        }
        counter++;
    }

    return targetPath;
}

int64_t DownloadManager::GetContiguousDownloadedPrefix(const std::shared_ptr<DownloadTask>& task) const {
    if (!task) return 0;

    std::wstring savePath = task->GetSavePath();
    std::vector<ChunkProgress> chunks = task->GetChunksProgress();

    // If task hasn't loaded chunks into memory yet (e.g. after restart before Resume), read .egpart directly
    if (chunks.empty() && !savePath.empty()) {
        std::wstring partFile = savePath + L".egpart";
        std::ifstream in(partFile, std::ios::binary);
        if (in) {
            std::string firstLine;
            if (std::getline(in, firstLine)) {
                while (!firstLine.empty() && (firstLine.back() == '\r' || firstLine.back() == '\n' || firstLine.back() == ' ')) firstLine.pop_back();
                size_t chunkCount = 0;
                if (firstLine == "EGPART_V2") {
                    std::string line;
                    while (std::getline(in, line)) {
                        while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.pop_back();
                        if (line.rfind("CHUNKS: ", 0) == 0) {
                            try { chunkCount = std::stoull(line.substr(8)); } catch (...) {}
                            break;
                        }
                    }
                } else {
                    try {
                        int64_t legacyTotal = std::stoll(firstLine);
                        (void)legacyTotal;
                        in >> chunkCount;
                    } catch (...) {}
                }
                for (size_t i = 0; i < chunkCount; ++i) {
                    ChunkProgress cp;
                    int compVal = 0;
                    if (!(in >> cp.index >> cp.startByte >> cp.endByte >> cp.downloadedBytes >> compVal)) break;
                    cp.completed = (compVal != 0);
                    chunks.push_back(cp);
                }
            }
        }
    }

    if (!chunks.empty()) {
        std::vector<std::pair<int64_t, int64_t>> intervals;
        for (const auto& cp : chunks) {
            if (cp.downloadedBytes <= 0) continue;
            int64_t endExclusive = cp.startByte + cp.downloadedBytes;
            if (cp.endByte >= cp.startByte && endExclusive > cp.endByte + 1) {
                endExclusive = cp.endByte + 1;
            }
            intervals.push_back({ cp.startByte, endExclusive });
        }
        std::sort(intervals.begin(), intervals.end(), [](const auto& a, const auto& b) {
            if (a.first != b.first) return a.first < b.first;
            return a.second > b.second;
        });

        int64_t prefixEnd = 0;
        for (const auto& iv : intervals) {
            if (iv.first <= prefixEnd && iv.second > prefixEnd) {
                prefixEnd = iv.second;
            } else if (iv.first > prefixEnd) {
                break;
            }
        }
        return prefixEnd;
    }

    // Single-stream fallback (no chunk list)
    int64_t down = task->GetDownloadedBytes();
    if (down > 0) return down;

    if (!savePath.empty()) {
        WIN32_FILE_ATTRIBUTE_DATA fad = { 0 };
        if (GetFileAttributesExW(savePath.c_str(), GetFileExInfoStandard, &fad)) {
            LARGE_INTEGER li;
            li.LowPart = fad.nFileSizeLow;
            li.HighPart = fad.nFileSizeHigh;
            return li.QuadPart;
        }
    }
    return 0;
}

bool DownloadManager::ImportEgpartFile(const std::wstring& egpartPath, std::wstring& outError) {
    if (egpartPath.empty() || !PathFileExistsW(egpartPath.c_str())) {
        outError = L"선택한 .egpart 파일이 존재하지 않습니다.";
        return false;
    }

    if (egpartPath.length() < 7 || _wcsicmp(egpartPath.c_str() + egpartPath.length() - 7, L".egpart") != 0) {
        outError = L"올바른 .egpart 확장자 파일이 아닙니다.";
        return false;
    }

    std::wstring targetFilePath = egpartPath.substr(0, egpartPath.length() - 7);
    if (!PathFileExistsW(targetFilePath.c_str())) {
        outError = L"미완성 대상 데이터 파일(" + targetFilePath + L")이 존재하지 않습니다.";
        return false;
    }

    if (IsSavePathInUse(targetFilePath)) {
        outError = L"해당 파일은 이미 다운로드 목록에 등록되어 있습니다.";
        return false;
    }

    std::ifstream in(egpartPath, std::ios::binary);
    if (!in) {
        outError = L".egpart 파일을 읽을 수 없습니다.";
        return false;
    }

    auto s2w = [](const std::string& s) {
        if (s == "-" || s.empty()) return std::wstring(L"");
        int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), NULL, 0);
        std::wstring w(sz, 0);
        MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], sz);
        return w;
    };

    auto trim = [](std::string& s) {
        while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    };

    std::string firstLine;
    if (!std::getline(in, firstLine)) {
        outError = L".egpart 파일 내용이 비어 있습니다.";
        return false;
    }
    trim(firstLine);

    std::wstring url, origUrl, pageUrl, referer, userAgent;
    int64_t totalBytes = 0;
    size_t chunkCount = 0;

    if (firstLine == "EGPART_V2") {
        std::string line;
        while (std::getline(in, line)) {
            trim(line);
            if (line.rfind("URL: ", 0) == 0) {
                url = s2w(line.substr(5));
            } else if (line.rfind("ORIG_URL: ", 0) == 0) {
                origUrl = s2w(line.substr(10));
            } else if (line.rfind("PAGE_URL: ", 0) == 0) {
                pageUrl = s2w(line.substr(10));
            } else if (line.rfind("REFERER: ", 0) == 0) {
                referer = s2w(line.substr(9));
            } else if (line.rfind("USER_AGENT: ", 0) == 0) {
                userAgent = s2w(line.substr(12));
            } else if (line.rfind("TOTAL_BYTES: ", 0) == 0) {
                try { totalBytes = std::stoll(line.substr(13)); } catch (...) {}
            } else if (line.rfind("CHUNKS: ", 0) == 0) {
                try { chunkCount = std::stoull(line.substr(8)); } catch (...) {}
                break;
            }
        }
    } else {
        // Legacy v1 format
        try {
            totalBytes = std::stoll(firstLine);
            in >> chunkCount;
        } catch (...) {
            outError = L"유효하지 않은 .egpart 파일 형식입니다.";
            return false;
        }
    }

    std::wstring downloadUrl = !origUrl.empty() ? origUrl : url;
    if (downloadUrl.empty()) {
        outError = L".egpart 파일에 다운로드 URL 출처가 저장되어 있지 않습니다 (구버전 파일).\n'새 다운로드'에 URL을 입력하시면 기존 .egpart 파일에 이어받기가 자동 연결됩니다.";
        return false;
    }

    int parts = (chunkCount > 0 && chunkCount <= 12) ? (int)chunkCount : 8;
    auto task = std::make_shared<DownloadTask>(downloadUrl, targetFilePath, referer, L"", parts, userAgent);
    if (!origUrl.empty()) task->SetOriginalUrl(origUrl);
    if (!pageUrl.empty()) task->SetPageUrl(pageUrl);
    if (!url.empty()) task->SetUrl(url);

    task->SetLoadedState(TaskStatus::Paused);

    task->SetOnStatusChanged([this](DownloadTask*) {
        CheckQueue();
        if (m_onTasksUpdated) m_onTasksUpdated();
    });

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_tasks.push_back(task);
    }

    SaveTasks();
    if (m_onTasksUpdated) m_onTasksUpdated();
    return true;
}

} // namespace EasyDownload
