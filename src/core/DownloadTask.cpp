#include "DownloadTask.h"
#include "HttpEngine.h"
#include "HlsDownloader.h"
#include "SextbExtractor.h"
#include "Av01Extractor.h"
#include "Jav123Extractor.h"
#include "LinkExtractor.h"
#include "Settings.h"
#include <shlobj.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <winioctl.h>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <algorithm>

namespace EasyDownload {

// Diagnostic log: same file as HttpEngine/LinkExtractor (%TEMP%\easydownload-debug.log).
// Logs the CAUSE (Cloudflare block, HTTP status, resolve outcome), not just the request URL.
static void DebugLogTask(const std::wstring& tag, const std::wstring& url) {
    WCHAR tmpPath[MAX_PATH] = { 0 };
    GetTempPathW(MAX_PATH, tmpPath);
    std::wstring logPath = std::wstring(tmpPath) + L"easydownload-debug.log";
    std::wofstream out(logPath, std::ios::app);
    if (!out) return;
    SYSTEMTIME st = { 0 };
    GetLocalTime(&st);
    out << L"[" << st.wHour << L":" << st.wMinute << L":" << st.wSecond << L"] "
        << tag << L" url=" << url << L"\n";
    out.flush();
}

static bool IsBinaryArchiveFile(const std::wstring& filename) {
    if (filename.length() < 4) return false;
    std::wstring lower = filename;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    const wchar_t* exts[] = {
        L".zip", L".rar", L".7z", L".tar", L".gz", L".iso", L".bin", L".exe",
        L".nup", L".nsp", L".xci", L".pkg", L".mp4", L".mkv", L".avi", L".mov",
        L".001", L".002", L".003", L".004", L".005", L".006", L".007", L".008", L".009", L".010",
        L".011", L".012", L".013", L".014", L".015"
    };
    for (const auto* ext : exts) {
        if (lower.length() >= wcslen(ext) &&
            lower.compare(lower.length() - wcslen(ext), wcslen(ext), ext) == 0) {
            return true;
        }
    }
    return false;
}

static std::wstring GenerateGuid() {
    GUID guid;
    CoCreateGuid(&guid);
    WCHAR guidBuf[64] = { 0 };
    StringFromGUID2(guid, guidBuf, 64);
    return guidBuf;
}

static std::wstring GetCurrentTimeString() {
    time_t now = time(nullptr);
    tm localTm;
    localtime_s(&localTm, &now);
    std::wstringstream ss;
    ss << std::put_time(&localTm, L"%Y-%m-%d %H:%M:%S");
    return ss.str();
}

DownloadTask::DownloadTask(
    const std::wstring& url,
    const std::wstring& savePath,
    const std::wstring& referer,
    const std::wstring& cookies,
    int numParts,
    const std::wstring& userAgent
) : m_url(url),
    m_originalUrl(url),
    m_savePath(savePath),
    m_referer(referer),
    m_cookies(cookies),
    m_numParts(numParts > 0 ? (numParts > 12 ? 12 : numParts) : 8),
    m_userAgent(userAgent)
{
    m_id = GenerateGuid();
    m_createdAt = GetCurrentTimeString();

    for (int i = 0; i < 32; ++i) {
        m_chunkDynamicEnds[i].store(-1);
        m_chunkBytesReceivedInWindow[i].store(0);
    }

    WCHAR fname[MAX_PATH] = { 0 };
    wcscpy_s(fname, m_savePath.c_str());
    PathStripPathW(fname);
    m_filename = fname;

    if (m_filename.empty() || PathIsDirectoryW(m_savePath.c_str())) {
        m_filename = HttpEngine::ExtractFilenameFromUrl(m_url);
        if (PathIsDirectoryW(m_savePath.c_str())) {
            WCHAR combined[MAX_PATH] = { 0 };
            PathCombineW(combined, m_savePath.c_str(), m_filename.c_str());
            m_savePath = combined;
        }
    }

    m_isHls = (m_url.find(L".m3u8") != std::wstring::npos) ||
              (m_url.find(L"playlist.txt") != std::wstring::npos) ||
              ((m_url.find(L"index") != std::wstring::npos) && (m_url.find(L".txt") != std::wstring::npos)) ||
              (m_url.find(L"master.txt") != std::wstring::npos) ||
              (m_url.find(L"embed_server") != std::wstring::npos &&
               m_url.find(L"pl=") != std::wstring::npos);
    if (m_isHls) {
        // Enforce .mp4 extension for HLS downloads (never save as .m3u8 or .txt playlist file!)
        if (m_filename.length() >= 5 && _wcsicmp(m_filename.c_str() + m_filename.length() - 5, L".m3u8") == 0) {
            m_filename = m_filename.substr(0, m_filename.length() - 5) + L".mp4";
        } else if (m_filename.length() >= 4 && _wcsicmp(m_filename.c_str() + m_filename.length() - 4, L".txt") == 0) {
            m_filename = m_filename.substr(0, m_filename.length() - 4) + L".mp4";
        }
        if (m_savePath.length() >= 5 && _wcsicmp(m_savePath.c_str() + m_savePath.length() - 5, L".m3u8") == 0) {
            m_savePath = m_savePath.substr(0, m_savePath.length() - 5) + L".mp4";
        } else if (m_savePath.length() >= 4 && _wcsicmp(m_savePath.c_str() + m_savePath.length() - 4, L".txt") == 0) {
            m_savePath = m_savePath.substr(0, m_savePath.length() - 4) + L".mp4";
        }

        std::lock_guard<std::mutex> lock(m_chunkMutex);
        m_chunks.clear();
        for (int i = 0; i < 8; ++i) {
            ChunkProgress cp;
            cp.index = i;
            cp.startByte = i * 1000;
            cp.endByte = (i + 1) * 1000 - 1;
            cp.downloadedBytes = 0;
            cp.completed = false;
            m_chunks.push_back(cp);
        }
    }
}

DownloadTask::~DownloadTask() {
    Cancel();
    // 자기 스레드를 join하면 std::system_error -> terminate -> 크래시.
    // (WaitForExit()와 같은 가드.)
    if (m_mainThread.joinable() && std::this_thread::get_id() != m_mainThread.get_id()) {
        m_mainThread.join();
    }
}

void DownloadTask::AddLog(const std::wstring& line) {
    SYSTEMTIME st = { 0 };
    GetLocalTime(&st);
    WCHAR ts[32] = { 0 };
    swprintf_s(ts, L"[%02d:%02d:%02d] ", st.wHour, st.wMinute, st.wSecond);
    {
        std::lock_guard<std::mutex> lock(m_logMutex);
        m_logLines.push_back(std::wstring(ts) + line);
        while (m_logLines.size() > 1000) m_logLines.pop_front();
    }
    m_logVersion.fetch_add(1);
}

std::wstring DownloadTask::GetLogText() const {
    std::lock_guard<std::mutex> lock(m_logMutex);
    std::wstring out;
    for (const auto& l : m_logLines) {
        out += l;
        out += L"\r\n";
    }
    return out;
}

void DownloadTask::Start() {
    // 같은 작업에 Start()가 동시에 들어오면 m_mainThread를 두 번 만들어
    // joinable 스레드 소멸 -> std::terminate() -> 크래시(0xc0000409).
    // 삭제 시 수십 개의 정리 스레드가 CheckQueue()를 동시에 부르는 경로에서 발생.
    std::lock_guard<std::mutex> lock(m_startMutex);
    if ((m_status == TaskStatus::Downloading || m_status == TaskStatus::Connecting) &&
        (m_workerRunning.load() || m_pendingRestart.load())) return;
    // Stale active status with no worker behind it (worker exited without
    // settling the status): fall through and actually start, otherwise a
    // resume request is silently ignored and nothing downloads.

    // A completed task whose file is still on disk must not download
    // again (the segment cache is gone after merge, so it would fetch
    // everything from scratch and overwrite the finished file).
    if (m_status == TaskStatus::Completed) {
        WIN32_FILE_ATTRIBUTE_DATA fad = { 0 };
        if (GetFileAttributesExW(m_savePath.c_str(), GetFileExInfoStandard, &fad) &&
            !(fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            int64_t fileSize = ((int64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            if (fileSize > 0) {
                m_totalBytes = fileSize;
                m_downloadedBytes = fileSize;
                AddLog(L"이미 완료된 파일이라 다시 받지 않음: " + m_savePath);
                if (m_onStatusChanged) m_onStatusChanged(this);
                return;
            }
        }
    }

    m_speedTracker.Reset();
    m_currentSpeed = 0;
    m_status = TaskStatus::Connecting;
    AddLog(L"접속 시도: " + m_url);
    if (!m_pageUrl.empty()) AddLog(L"웹페이지: " + m_pageUrl);
    AddLog(L"저장 위치: " + m_savePath);
    if (m_onStatusChanged) m_onStatusChanged(this);

    if (m_workerRunning.load()) {
        // Previous worker is still winding down (e.g. paused during URL
        // extraction, which only watches the abort flag). Joining it here
        // froze the UI when Start was pressed repeatedly. Abort it and let
        // the worker thread itself restart once it exits.
        m_pendingRestart = true;
        m_abortFlag = true;
        m_pauseFlag = false;
        AddLog(L"이전 작업 정리 후 재시작 예약");
        return;
    }
    m_abortFlag = false;
    m_pauseFlag = false;
    if (m_mainThread.joinable()) {
        m_mainThread.join(); // already finished; returns immediately
    }
    m_workerRunning = true;
    m_mainThread = std::thread(&DownloadTask::WorkerLoop, this);
}

void DownloadTask::Pause() {
    if (m_status != TaskStatus::Downloading && m_status != TaskStatus::Connecting) return;
    m_pendingRestart = false;
    AddLog(L"사용자 중단");
    m_pauseFlag = true;
    m_status = TaskStatus::Paused;
    m_speedTracker.Reset();
    m_currentSpeed = 0;
    SaveResumeState();
    if (m_onStatusChanged) m_onStatusChanged(this);
}

bool DownloadTask::HasResumeData() const {
    if (m_downloadedBytes.load() > 0 && m_status != TaskStatus::Completed) return true;
    std::wstring cacheDir = m_savePath + L".hls_parts";
    WIN32_FIND_DATAW wfd;
    HANDLE hFind = FindFirstFileW((cacheDir + L"\\seg_*.tmp").c_str(), &wfd);
    if (hFind != INVALID_HANDLE_VALUE) {
        FindClose(hFind);
        return true;
    }
    WIN32_FILE_ATTRIBUTE_DATA fad = { 0 };
    if (GetFileAttributesExW((m_savePath + L".egpart").c_str(), GetFileExInfoStandard, &fad) &&
        !(fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        int64_t sz = ((int64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
        if (sz > 0) return true;
    }
    return false;
}

bool DownloadTask::IsCompletedFilePresent() const {
    if (m_status != TaskStatus::Completed) return false;
    WIN32_FILE_ATTRIBUTE_DATA fad = { 0 };
    if (!GetFileAttributesExW(m_savePath.c_str(), GetFileExInfoStandard, &fad)) return false;
    if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return false;
    int64_t sz = ((int64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
    return sz > 0;
}

void DownloadTask::RestartFresh() {
    if (m_status == TaskStatus::Downloading || m_status == TaskStatus::Connecting) return;
    // Remove HLS segment cache
    std::wstring cacheDir = m_savePath + L".hls_parts";
    WIN32_FIND_DATAW wfd;
    HANDLE hFind = FindFirstFileW((cacheDir + L"\\*.*").c_str(), &wfd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            if (!(wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                DeleteFileW((cacheDir + L"\\" + wfd.cFileName).c_str());
            }
        } while (FindNextFileW(hFind, &wfd));
        FindClose(hFind);
        RemoveDirectoryW(cacheDir.c_str());
    }
    DeleteFileW((m_savePath + L".egpart").c_str());
    CleanResumeState();
    {
        std::lock_guard<std::mutex> lock(m_chunkMutex);
        m_chunks.clear();
    }
    m_downloadedBytes = 0;
    m_totalBytes = -1;
    m_status = TaskStatus::Paused;
    AddLog(L"처음부터 다시 받기 선택: 받은 데이터 삭제 후 재시작");
    Start();
}

void DownloadTask::Resume() {
    // Queued/Waiting included: a fresh download request matching this task
    // must start it now, not leave it waiting for the queue checker.
    if (m_status == TaskStatus::Paused || m_status == TaskStatus::Error ||
        m_status == TaskStatus::Queued || m_status == TaskStatus::Waiting) {
        Start();
    }
}

void DownloadTask::Cancel() {
    m_pendingRestart = false;
    m_abortFlag = true;
    m_pauseFlag = false;
    m_status = TaskStatus::Paused;
    m_speedTracker.Reset();
    m_currentSpeed = 0;
    SaveResumeState();
    if (m_onStatusChanged) m_onStatusChanged(this);
}

void DownloadTask::WaitForExit() {
    if (m_mainThread.joinable() && std::this_thread::get_id() != m_mainThread.get_id()) {
        m_mainThread.join();
    }
}

int DownloadTask::GetNumParts() const {
    if (!m_chunks.empty()) return (int)m_chunks.size();
    return m_numParts;
}

std::wstring DownloadTask::GetStatusString() const {
    switch (m_status) {
    case TaskStatus::Queued: return L"대기 중";
    case TaskStatus::Waiting: {
        // "대기 중 (카운트다운 45초 남음)" / "대기 중 (쿨다운 1분 5초 남음)"
        int rem = m_waitRemainingSec.load();
        std::wstring kindStr = (m_waitKind.load() == WaitKind::Cooldown) ? L"쿨다운" : L"카운트다운";
        std::wstring timeStr;
        if (rem >= 60) {
            int m = rem / 60, sec = rem % 60;
            timeStr = std::to_wstring(m) + L"분";
            if (sec > 0) timeStr += L" " + std::to_wstring(sec) + L"초";
        } else {
            timeStr = std::to_wstring(rem) + L"초";
        }
        return L"대기 중 (" + kindStr + L" " + timeStr + L" 남음)";
    }
    case TaskStatus::Connecting: return L"연결 중...";
    case TaskStatus::Downloading: return L"다운로드 중";
    case TaskStatus::Paused: return L"중단됨";
    case TaskStatus::Completed: return L"완료됨";
    case TaskStatus::Error: return L"오류";
    default: return L"알 수 없음";
    }
}

int64_t DownloadTask::GetRemainingSeconds() const {
    int64_t speed = GetCurrentSpeed();
    if (speed <= 0 || m_totalBytes <= 0) return -1;
    int64_t remainingBytes = m_totalBytes - m_downloadedBytes.load();
    if (remainingBytes <= 0) return 0;
    return remainingBytes / speed;
}

std::vector<ChunkProgress> DownloadTask::GetChunksProgress() {
    std::lock_guard<std::mutex> lock(m_chunkMutex);
    return m_chunks;
}

void DownloadTask::SaveResumeState() {
    // 리스트에서 삭제되는 중이면 이어받기 상태 파일을 만들지 않는다.
    // (DeleteTask가 Cancel()을 부르는데 Cancel()이 SaveResumeState()를 호출해서
    //  삭제만 해도 .egpart 파일이 새로 생기던 문제. 다운로드 중 생성된 것은 별개.)
    if (m_suppressResumeSave.load()) return;
    std::wstring partFile = m_savePath + L".egpart";
    std::ofstream out(partFile, std::ios::binary | std::ios::trunc);
    if (!out) return;

    auto w2s = [](const std::wstring& w) {
        if (w.empty()) return std::string("-");
        int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
        std::string s(sz, 0);
        WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], sz, NULL, NULL);
        return s;
    };

    out << "EGPART_V2\n";
    {
        std::lock_guard<std::mutex> lk(m_metaMutex);
        out << "URL: " << w2s(m_url) << "\n";
        out << "ORIG_URL: " << w2s(m_originalUrl) << "\n";
        out << "PAGE_URL: " << w2s(m_pageUrl) << "\n";
        out << "REFERER: " << w2s(m_referer) << "\n";
        out << "USER_AGENT: " << w2s(m_userAgent) << "\n";
    }
    out << "TOTAL_BYTES: " << m_totalBytes << "\n";

    std::lock_guard<std::mutex> lock(m_chunkMutex);
    out << "CHUNKS: " << m_chunks.size() << "\n";
    for (const auto& cp : m_chunks) {
        out << cp.index << " " << cp.startByte << " " << cp.endByte << " "
            << cp.downloadedBytes << " " << (cp.completed ? 1 : 0) << "\n";
    }
}

bool DownloadTask::LoadResumeState() {
    std::wstring partFile = m_savePath + L".egpart";
    std::ifstream in(partFile, std::ios::binary);
    if (!in) return false;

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
    if (!std::getline(in, firstLine)) return false;
    trim(firstLine);

    int64_t totalBytes = 0;
    size_t chunkCount = 0;

    if (firstLine == "EGPART_V2") {
        std::string line;
        while (std::getline(in, line)) {
            trim(line);
            if (line.rfind("URL: ", 0) == 0) {
                std::wstring u = s2w(line.substr(5));
                std::lock_guard<std::mutex> lk(m_metaMutex);
                if (m_url.empty() && !u.empty()) m_url = u;
            } else if (line.rfind("ORIG_URL: ", 0) == 0) {
                std::wstring ou = s2w(line.substr(10));
                std::lock_guard<std::mutex> lk(m_metaMutex);
                if (m_originalUrl.empty() && !ou.empty()) m_originalUrl = ou;
            } else if (line.rfind("PAGE_URL: ", 0) == 0) {
                std::wstring pu = s2w(line.substr(10));
                std::lock_guard<std::mutex> lk(m_metaMutex);
                if (m_pageUrl.empty() && !pu.empty()) m_pageUrl = pu;
            } else if (line.rfind("REFERER: ", 0) == 0) {
                std::wstring r = s2w(line.substr(9));
                std::lock_guard<std::mutex> lk(m_metaMutex);
                if (m_referer.empty() && !r.empty()) m_referer = r;
            } else if (line.rfind("USER_AGENT: ", 0) == 0) {
                std::wstring ua = s2w(line.substr(12));
                std::lock_guard<std::mutex> lk(m_metaMutex);
                if (m_userAgent.empty() && !ua.empty()) m_userAgent = ua;
            } else if (line.rfind("TOTAL_BYTES: ", 0) == 0) {
                try { totalBytes = std::stoll(line.substr(13)); } catch (...) {}
            } else if (line.rfind("CHUNKS: ", 0) == 0) {
                try { chunkCount = std::stoull(line.substr(8)); } catch (...) {}
                break;
            }
        }
    } else {
        // Legacy v1 parser: first line is totalBytes
        try {
            totalBytes = std::stoll(firstLine);
            in >> chunkCount;
        } catch (...) {
            return false;
        }
    }

    if (chunkCount == 0) return false;
    if (m_totalBytes > 0 && totalBytes > 0 && m_totalBytes != totalBytes) {
        return false;
    }
    if (m_totalBytes <= 0 && totalBytes > 0) {
        m_totalBytes = totalBytes;
    }

    std::vector<ChunkProgress> loaded;
    int64_t totalDown = 0;
    for (size_t i = 0; i < chunkCount; ++i) {
        ChunkProgress cp;
        int compVal = 0;
        if (!(in >> cp.index >> cp.startByte >> cp.endByte >> cp.downloadedBytes >> compVal)) {
            return false;
        }
        cp.completed = (compVal != 0);
        totalDown += cp.downloadedBytes;
        loaded.push_back(cp);
    }

    std::lock_guard<std::mutex> lock(m_chunkMutex);
    m_chunks = loaded;
    m_downloadedBytes = totalDown;
    return true;
}

void DownloadTask::CleanResumeState() {
    std::wstring partFile = m_savePath + L".egpart";
    DeleteFileW(partFile.c_str());
}

void DownloadTask::SetLoadedState(TaskStatus status) {
    m_status = status;

    // Completed tasks persist no byte counts in tasks.dat, so without
    // this they reload showing 0% and look unfinished. Use the file on
    // disk as the source of truth.
    if (status == TaskStatus::Completed) {
        WIN32_FILE_ATTRIBUTE_DATA fad = { 0 };
        if (GetFileAttributesExW(m_savePath.c_str(), GetFileExInfoStandard, &fad) &&
            !(fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            int64_t fileSize = ((int64_t)fad.nFileSizeHigh << 32) | fad.nFileSizeLow;
            if (fileSize > 0) {
                m_totalBytes = fileSize;
                m_downloadedBytes = fileSize;
            }
        }
        return;
    }

    // Check if this is an HLS download with existing segments in cacheDir
    std::wstring cacheDir = m_savePath + L".hls_parts";
    if (PathFileExistsW(cacheDir.c_str())) {
        m_isHls = true;
        WIN32_FIND_DATAW wfd;
        std::wstring searchPattern = cacheDir + L"\\*.*";
        HANDLE hFind = FindFirstFileW(searchPattern.c_str(), &wfd);
        if (hFind != INVALID_HANDLE_VALUE) {
            int64_t totalBytesInCache = 0;
            do {
                if (!(wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    totalBytesInCache += ((int64_t)wfd.nFileSizeHigh << 32) | wfd.nFileSizeLow;
                }
            } while (FindNextFileW(hFind, &wfd));
            FindClose(hFind);
            if (totalBytesInCache > 0) {
                m_downloadedBytes = totalBytesInCache;
            }
        }
    } else {
        // Check regular egpart resume state
        LoadResumeState();
    }
}

void DownloadTask::WorkerThreadFunc(HANDLE hTargetFile) {
    m_activeWorkers++;

    while (!m_abortFlag && !m_pauseFlag) {
        RangeItem taskRange = { -1, 0, -1 };
        bool hasRange = false;

        {
            std::lock_guard<std::mutex> lock(m_rangeMutex);
            if (!m_rangeQueue.empty()) {
                taskRange = m_rangeQueue.front();
                m_rangeQueue.pop_front();
                hasRange = true;
            }
        }

        if (!hasRange) {
            break;
        }

        int64_t currentOffset = taskRange.startByte;
        int retryCount = 0;
        const int maxRetries = 5;

        while ((taskRange.endByte < 0 || currentOffset <= taskRange.endByte) && !m_abortFlag && !m_pauseFlag) {
            const std::atomic<int64_t>* pDynEnd = (taskRange.chunkIndex >= 0 && taskRange.chunkIndex < 32)
                ? &m_chunkDynamicEnds[taskRange.chunkIndex]
                : nullptr;

            int64_t attemptBytes = 0;
            bool ok = HttpEngine::DownloadRange(
                m_url,
                m_referer,
                m_cookies,
                currentOffset,
                taskRange.endByte,
                hTargetFile,
                m_abortFlag,
                m_pauseFlag,
                [this, taskRange, &currentOffset, &attemptBytes](int64_t bytesRead) {
                    attemptBytes += bytesRead;
                    currentOffset += bytesRead;
                    m_downloadedBytes += bytesRead;
                    if (taskRange.chunkIndex >= 0 && taskRange.chunkIndex < 32) {
                        m_chunkBytesReceivedInWindow[taskRange.chunkIndex] += bytesRead;
                    }
                    {
                        std::lock_guard<std::mutex> lock(m_chunkMutex);
                        if (taskRange.chunkIndex >= 0 && taskRange.chunkIndex < (int)m_chunks.size()) {
                            m_chunks[taskRange.chunkIndex].downloadedBytes += bytesRead;
                            int64_t chunkEnd = m_chunks[taskRange.chunkIndex].endByte;
                            if (chunkEnd >= 0 && m_chunks[taskRange.chunkIndex].startByte + m_chunks[taskRange.chunkIndex].downloadedBytes > chunkEnd) {
                                m_chunks[taskRange.chunkIndex].completed = true;
                            }
                        }
                    }
                },
                &m_fileWriteMutex,
                pDynEnd,
                &m_serverLimitHit,
                m_userAgent
            );

            if (ok || (taskRange.endByte >= 0 && currentOffset > taskRange.endByte)) {
                // Range or single stream finished
                std::lock_guard<std::mutex> lock(m_chunkMutex);
                if (taskRange.chunkIndex >= 0 && taskRange.chunkIndex < (int)m_chunks.size()) {
                    m_chunks[taskRange.chunkIndex].completed = true;
                    if (taskRange.endByte < 0) {
                        m_chunks[taskRange.chunkIndex].endByte = currentOffset > 0 ? (currentOffset - 1) : 0;
                    }
                }
                break;
            }

            if (m_abortFlag || m_pauseFlag) break;

            // Reset retry counter whenever the connection delivered bytes before dropping;
            // long transfers (e.g. multi-GB CDN files) naturally experience periodic TCP drops.
            if (attemptBytes > 0) {
                retryCount = 0;
            } else {
                retryCount++;
            }
            if (retryCount >= maxRetries) {
                // Push unfinished range back into queue so another surviving worker can take it over
                if (taskRange.endByte < 0 || currentOffset <= taskRange.endByte) {
                    std::lock_guard<std::mutex> lock(m_rangeMutex);
                    RangeItem unfinished = { taskRange.chunkIndex, currentOffset, taskRange.endByte };
                    m_rangeQueue.push_back(unfinished);
                }
                break;
            }

            // Backoff sleep (longer cooldown when CDN returned 403/429/503)
            int delayMs = m_serverLimitHit.load() ? (1500 * retryCount) : (500 * retryCount);
            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
        }
    }

    m_activeWorkers--;
}

void DownloadTask::WorkerLoop() {
    for (;;) {
        WorkerLoopOnce();
        // Decide under m_startMutex so a Start() racing this exit either
        // sees m_workerRunning=false (and spawns a new thread) or has its
        // pending restart picked up here; never lost in between.
        {
            std::lock_guard<std::mutex> lock(m_startMutex);
            if (!m_pendingRestart.exchange(false)) {
                m_workerRunning = false;
                break;
            }
            m_abortFlag = false;
            m_pauseFlag = false;
            m_status = TaskStatus::Connecting;
        }
        AddLog(L"재시작 실행");
        if (m_onStatusChanged) m_onStatusChanged(this);
    }
}

void DownloadTask::WorkerLoopOnce() {
    bool isYouTube = m_isYouTube ||
        (m_url.find(L"youtube.com/watch") != std::wstring::npos) ||
        (m_url.find(L"youtu.be/") != std::wstring::npos) ||
        (m_url.find(L"youtube.com/shorts/") != std::wstring::npos);
    // javideo.net: the vid-snap edge 403s WinHTTP/curl (TLS fingerprinting)
    // even with browser headers; route through yt-dlp with Chrome
    // impersonation instead of the native HLS downloader.
    // With a browser-fetched manifest (playlistContent) the native HLS
    // downloader can parse it directly, so skip the yt-dlp route.
    bool isJavideo = (m_url.find(L"play.javideo.net/v/") != std::wstring::npos) &&
                     m_playlistContent.empty();

    if (isYouTube || isJavideo) {
        m_isYouTube = true;
        m_url = HlsDownloader::CleanYouTubeUrl(m_url);
        m_status = TaskStatus::Downloading;
        if (m_onStatusChanged) m_onStatusChanged(this);

        // 1. Fetch real video title with yt-dlp if available
        std::wstring realTitle = HlsDownloader::GetVideoTitleWithYtDlp(m_url, m_cookies);
        if (!realTitle.empty()) {
            std::lock_guard<std::mutex> lk(m_metaMutex);
            std::wstring ext = m_isAudioOnly ? (m_audioFormat.empty() ? L".mp3" : (L"." + m_audioFormat)) : L".mp4";
            m_filename = realTitle + ext;
            WCHAR dir[MAX_PATH] = { 0 };
            wcscpy_s(dir, m_savePath.c_str());
            PathRemoveFileSpecW(dir);
            m_savePath = std::wstring(dir) + L"\\" + m_filename;
        }

        WCHAR dir[MAX_PATH] = { 0 };
        wcscpy_s(dir, m_savePath.c_str());
        PathRemoveFileSpecW(dir);
        SHCreateDirectoryExW(NULL, dir, NULL);

        // Initialize visual segment chunks
        {
            std::lock_guard<std::mutex> lock(m_chunkMutex);
            m_chunks.clear();
            for (int i = 0; i < 8; ++i) {
                ChunkProgress cp;
                cp.index = i;
                cp.startByte = i * 1000;
                cp.endByte = (i + 1) * 1000 - 1;
                cp.downloadedBytes = 0;
                cp.completed = false;
                m_chunks.push_back(cp);
            }
        }

        m_activeWorkers = 1;
        m_totalBytes = -1;
        m_downloadedBytes = 0;
        m_currentSpeed = 0;

        std::wstring ytError;
        bool ok = HlsDownloader::DownloadWithYtDlp(
            m_url,
            m_savePath,
            m_abortFlag,
            m_referer,
            [this](int percent, int64_t downBytes, int64_t totalBytes, int64_t speedBytes) {
                if (percent < 0) percent = 0;
                if (percent > 100) percent = 100;

                if (totalBytes > 0) {
                    m_totalBytes = totalBytes;
                    m_downloadedBytes = downBytes;
                } else if (downBytes > 0) {
                    m_downloadedBytes = downBytes;
                }

                if (speedBytes > 0) {
                    m_speedTracker.SetDirectSpeed(speedBytes);
                    m_currentSpeed = m_speedTracker.GetSpeed();
                }

                int activeBlocks = (percent * 8) / 100;
                {
                    std::lock_guard<std::mutex> lock(m_chunkMutex);
                    for (int i = 0; i < (int)m_chunks.size(); ++i) {
                        if (i < activeBlocks) {
                            m_chunks[i].downloadedBytes = 1000;
                            m_chunks[i].completed = true;
                        } else if (i == activeBlocks) {
                            int rem = (percent * 8) % 100;
                            m_chunks[i].downloadedBytes = rem * 10;
                            m_chunks[i].completed = false;
                        } else {
                            m_chunks[i].downloadedBytes = 0;
                            m_chunks[i].completed = false;
                        }
                    }
                }
                if (m_onStatusChanged) m_onStatusChanged(this);
            },
            m_cookies,
            &ytError,
            m_isAudioOnly,
            m_audioFormat
        );

        m_activeWorkers = 0;

        if (ok) {
            m_status = TaskStatus::Completed;
            m_speedTracker.Reset();
            m_currentSpeed = 0;
            auto now = std::chrono::system_clock::now();
            auto in_time_t = std::chrono::system_clock::to_time_t(now);
            struct tm timeinfo;
            localtime_s(&timeinfo, &in_time_t);
            WCHAR timeBuf[64] = { 0 };
            wcsftime(timeBuf, 64, L"%Y-%m-%d %H:%M:%S", &timeinfo);
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_completedAt = timeBuf;
            }

            WIN32_FILE_ATTRIBUTE_DATA fad = { 0 };
            if (GetFileAttributesExW(m_savePath.c_str(), GetFileExInfoStandard, &fad)) {
                LARGE_INTEGER li;
                li.LowPart = fad.nFileSizeLow;
                li.HighPart = fad.nFileSizeHigh;
                m_totalBytes = li.QuadPart;
                m_downloadedBytes = li.QuadPart;
            } else {
                m_totalBytes = 100;
                m_downloadedBytes = 100;
            }

            {
                std::lock_guard<std::mutex> lock(m_chunkMutex);
                for (auto& cp : m_chunks) {
                    cp.completed = true;
                    cp.downloadedBytes = (cp.endByte - cp.startByte) + 1;
                }
            }
        } else {
            if (!m_abortFlag && !m_pauseFlag) {
                m_status = TaskStatus::Error;
                std::lock_guard<std::mutex> lk(m_metaMutex);
                if (!ytError.empty()) {
                    m_errorMessage = ytError;
                } else {
                    m_errorMessage = L"YouTube 다운로드 실패 (yt-dlp 실행 오류 또는 차단)";
                }
            } else {
                m_status = TaskStatus::Paused;
                m_speedTracker.Reset();
                m_currentSpeed = 0;
            }
        }

        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    // sextb stream URLs rotate host/token and expire, so on every start/resume
    // re-extract a fresh stream URL from the page instead of reusing the dead
    // one saved in the task. The page URL is kept in m_pageUrl (extension
    // downloads) or m_originalUrl; m_url itself is the page only for pasted links.
    // Remember the variant the user picked (index-f2 = 720p etc.) before
    // re-extraction replaces m_url with a fresh master playlist.
    std::wstring preferredVariant;
    for (const std::wstring* src : { &m_url, &m_originalUrl }) {
        size_t vp = src->find(L"index-f");
        if (vp != std::wstring::npos) {
            size_t ve = vp + 7;
            while (ve < src->size() && iswdigit((*src)[ve])) ve++;
            preferredVariant = src->substr(vp, ve - vp);
            break;
        }
    }
    std::wstring sextbSource;
    // Prefer the exact embed URL the user picked (javhd server choice
    // lives in m_originalUrl after m_url becomes a playlist); the page
    // URL would re-extract the default server instead.
    if (SextbExtractor::IsSupported(m_url)) sextbSource = m_url;
    else if (SextbExtractor::IsSupported(m_originalUrl)) sextbSource = m_originalUrl;
    else if (SextbExtractor::IsSupported(m_pageUrl)) sextbSource = m_pageUrl;
    if (!sextbSource.empty()) {
        AddLog(L"웹페이지에서 다운로드 주소 다시 추출 중: " + sextbSource);
        m_status = TaskStatus::Downloading;
        if (m_onStatusChanged) m_onStatusChanged(this);

        std::wstring realStreamUrl;
        std::wstring realTitle;
        std::wstring realReferer;
        if (SextbExtractor::ExtractStream(sextbSource, realStreamUrl, realTitle, realReferer, m_abortFlag)) {
            DebugLogTask(L"sextb-reextract-ok", realStreamUrl);
            AddLog(L"새 다운로드 주소 추출 성공: " + realStreamUrl);
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_url = realStreamUrl;
                m_referer = realReferer;
                m_playlistContent.clear();
                m_playlistBaseUrl.clear();
                // Never rename on resume: the segment cache (.hls_parts) is keyed
                // by savePath, so a new title would orphan downloaded segments.
                DWORD cacheAttr = GetFileAttributesW((m_savePath + L".hls_parts").c_str());
                bool hasCache = cacheAttr != INVALID_FILE_ATTRIBUTES &&
                                (cacheAttr & FILE_ATTRIBUTE_DIRECTORY);
                if (!realTitle.empty() && !hasCache) {
                    m_filename = realTitle + L".mp4";
                    WCHAR dir[MAX_PATH] = { 0 };
                    wcscpy_s(dir, m_savePath.c_str());
                    PathRemoveFileSpecW(dir);
                    m_savePath = std::wstring(dir) + L"\\" + m_filename;
                }
            }
            m_isHls = (realStreamUrl.find(L".m3u8") != std::wstring::npos) ||
                      (realStreamUrl.find(L"pl=") != std::wstring::npos) ||
                      (realStreamUrl.find(L"universal-stream-hls") != std::wstring::npos) ||
                      (sextbSource.find(L"sextb.net/") != std::wstring::npos);
            if (m_onStatusChanged) m_onStatusChanged(this);
        } else if (m_url.find(L".m3u8") != std::wstring::npos ||
                   m_url.find(L".txt") != std::wstring::npos ||
                   (m_url.find(L"embed_server") != std::wstring::npos &&
                    m_url.find(L"pl=") != std::wstring::npos)) {
            // Re-extraction failed but we still hold a stream URL; try it as-is
            // rather than failing a resume that might have worked.
            DebugLogTask(L"sextb-reextract-fail-keep-old", m_url);
            AddLog(L"주소 재추출 실패, 기존 주소로 시도: " + m_url);
            m_isHls = true;
        } else {
            m_status = TaskStatus::Error;
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_errorMessage = L"동영상 스트림 추출 실패";
            }
            if (m_onStatusChanged) m_onStatusChanged(this);
            return;
        }
    }

    // av01/123av page URLs may likewise live in m_pageUrl on extension tasks.
    std::wstring testUrl = !m_originalUrl.empty() ? m_originalUrl : m_url;
    if (!Av01Extractor::IsSupported(testUrl) && !Jav123Extractor::IsSupported(testUrl) &&
        (Av01Extractor::IsSupported(m_pageUrl) || Jav123Extractor::IsSupported(m_pageUrl))) {
        testUrl = m_pageUrl;
    }
    bool isAv01 = Av01Extractor::IsSupported(testUrl);
    if (isAv01) {
        m_status = TaskStatus::Downloading;
        if (m_onStatusChanged) m_onStatusChanged(this);

        std::wstring realStreamUrl;
        std::wstring realTitle;
        std::wstring realReferer;
        if (Av01Extractor::ExtractStream(testUrl, realStreamUrl, realTitle, realReferer, m_abortFlag)) {
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_url = realStreamUrl;
                m_referer = realReferer;
                if (!realTitle.empty() && m_filename.empty()) {
                    m_filename = realTitle + L".mp4";
                    WCHAR dir[MAX_PATH] = { 0 };
                    wcscpy_s(dir, m_savePath.c_str());
                    PathRemoveFileSpecW(dir);
                    m_savePath = std::wstring(dir) + L"\\" + m_filename;
                }
            }
            m_isHls = true;
            if (m_onStatusChanged) m_onStatusChanged(this);
        } else {
            m_status = TaskStatus::Error;
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_errorMessage = L"av01.media 동영상 스트림 추출 실패";
            }
            if (m_onStatusChanged) m_onStatusChanged(this);
            return;
        }
    }

    if (Jav123Extractor::IsSupported(testUrl)) {
        m_status = TaskStatus::Downloading;
        if (m_onStatusChanged) m_onStatusChanged(this);

        std::wstring realStreamUrl;
        std::wstring realTitle;
        std::wstring realReferer;
        if (Jav123Extractor::ExtractStream(testUrl, realStreamUrl, realTitle, realReferer, m_abortFlag)) {
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_url = realStreamUrl;
                m_referer = realReferer;
                bool needsRename = m_filename.empty() || m_filename == L"download.bin" ||
                                   HttpEngine::IsGenericFilename(m_filename) ||
                                   m_filename.find(L'.') == std::wstring::npos;
                if (!realTitle.empty() && needsRename) {
                    m_filename = realTitle + L".mp4";
                    WCHAR dir[MAX_PATH] = { 0 };
                    wcscpy_s(dir, m_savePath.c_str());
                    PathRemoveFileSpecW(dir);
                    m_savePath = std::wstring(dir) + L"\\" + m_filename;
                } else if (m_savePath.length() < 4 || _wcsicmp(m_savePath.c_str() + m_savePath.length() - 4, L".mp4") != 0) {
                    m_filename += L".mp4";
                    m_savePath += L".mp4";
                }
            }
            m_isHls = true;
            if (m_onStatusChanged) m_onStatusChanged(this);
        } else {
            m_status = TaskStatus::Error;
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_errorMessage = L"123av.com 동영상 스트림 추출 실패";
            }
            if (m_onStatusChanged) m_onStatusChanged(this);
            return;
        }
    }

    bool isHls = m_isHls ||
        (m_url.find(L"play.javideo.net/v/") != std::wstring::npos) ||
        (m_url.find(L".m3u8") != std::wstring::npos) ||
        (m_url.find(L"playlist.txt") != std::wstring::npos) ||
        ((m_url.find(L"index") != std::wstring::npos) && (m_url.find(L".txt") != std::wstring::npos)) ||
        (m_url.find(L"master.txt") != std::wstring::npos) ||
        (m_url.find(L"embed_server") != std::wstring::npos &&
         m_url.find(L"pl=") != std::wstring::npos);
    if (isHls) {
        WCHAR dir[MAX_PATH] = { 0 };
        wcscpy_s(dir, m_savePath.c_str());
        PathRemoveFileSpecW(dir);
        SHCreateDirectoryExW(NULL, dir, NULL);

        m_status = TaskStatus::Downloading;
        if (m_onStatusChanged) m_onStatusChanged(this);

        m_speedTracker.Reset();

        // Initialize visual segment chunks
        {
            std::lock_guard<std::mutex> lock(m_chunkMutex);
            m_chunks.clear();
            for (int i = 0; i < 8; ++i) {
                ChunkProgress cp;
                cp.index = i;
                cp.startByte = i * 1000;
                cp.endByte = (i + 1) * 1000 - 1;
                cp.downloadedBytes = 0;
                cp.completed = false;
                m_chunks.push_back(cp);
            }
        }

        m_activeWorkers = 8;
        HlsDownloader::TokenRefreshCallback tokenRefresher = nullptr;
        if (Av01Extractor::IsSupported(testUrl)) {
            std::wstring videoId = Av01Extractor::ExtractVideoId(testUrl);
            if (!videoId.empty()) {
                tokenRefresher = [this, videoId](std::wstring& outNewToken) -> bool {
                    return Av01Extractor::FetchFreshAccessToken(videoId, outNewToken, m_abortFlag);
                };
            }
        }

        // Segments resolve against the fetched media playlist's final
        // (edge) URL, not against the /v/{token} URL.
        std::wstring hlsBaseUrl = m_playlistBaseUrl.empty() ? m_url : m_playlistBaseUrl;
        bool useBridge = !m_playlistContent.empty() && m_url.find(L"play.javideo.net/v/") != std::wstring::npos;
        if (useBridge) {
            m_activeWorkers = 1;
        }
        AddLog(L"HLS 다운로드 시작 (연결 " + std::to_wstring(useBridge ? 1 : 8) + L"개): " + hlsBaseUrl);
        auto lastProgressLog = std::chrono::steady_clock::now();
        int lastLoggedSegs = -1;
        bool ok = HlsDownloader::DownloadHlsStream(
            hlsBaseUrl,
            m_savePath,
            m_referer,
            m_cookies,
            useBridge ? 1 : 8,
            m_abortFlag,
            m_pauseFlag,
            [this, useBridge, &lastProgressLog, &lastLoggedSegs](int workerIdx, int workerCompleted, int workerTotal, int completedSegs, int totalSegs, int64_t bytesRead) {
                m_downloadedBytes = bytesRead;
                m_currentSpeed = m_speedTracker.Update(bytesRead);
                auto nowLog = std::chrono::steady_clock::now();
                if (completedSegs != lastLoggedSegs &&
                    std::chrono::duration_cast<std::chrono::seconds>(nowLog - lastProgressLog).count() >= 3) {
                    lastProgressLog = nowLog;
                    lastLoggedSegs = completedSegs;
                    AddLog(L"다운로드 중: 세그먼트 " + std::to_wstring(completedSegs) + L"/" +
                           std::to_wstring(totalSegs) + L", " +
                           std::to_wstring(bytesRead / (1024 * 1024)) + L" MB, 속도 " +
                           std::to_wstring(m_currentSpeed.load() / 1024) + L" KB/s");
                }

                if (totalSegs > 0) {
                    int64_t avg = bytesRead / (completedSegs > 0 ? completedSegs : 1);
                    m_totalBytes = avg * totalSegs;
                }

                // Update visual segment chunks in parallel (or proportionally in sequential bridge mode)
                {
                    std::lock_guard<std::mutex> lock(m_chunkMutex);
                    if (useBridge && totalSegs > 0 && !m_chunks.empty()) {
                        int nChunks = (int)m_chunks.size();
                        double overall = (double)completedSegs / (double)totalSegs;
                        if (overall > 1.0) overall = 1.0;
                        int filledBlocks = (int)(overall * nChunks);
                        double remFrac = (overall * nChunks) - filledBlocks;
                        for (int i = 0; i < nChunks; ++i) {
                            int64_t chunkTotal = (m_chunks[i].endByte - m_chunks[i].startByte) + 1;
                            if (i < filledBlocks || completedSegs >= totalSegs) {
                                m_chunks[i].downloadedBytes = chunkTotal;
                                m_chunks[i].completed = true;
                            } else if (i == filledBlocks) {
                                m_chunks[i].downloadedBytes = (int64_t)(remFrac * chunkTotal);
                                m_chunks[i].completed = false;
                            } else {
                                m_chunks[i].downloadedBytes = 0;
                                m_chunks[i].completed = false;
                            }
                        }
                    } else if (workerIdx >= 0 && workerIdx < (int)m_chunks.size()) {
                        int64_t chunkTotal = (m_chunks[workerIdx].endByte - m_chunks[workerIdx].startByte) + 1;
                        if (workerTotal > 0) {
                            double prog = (double)workerCompleted / (double)workerTotal;
                            if (prog > 1.0) prog = 1.0;
                            m_chunks[workerIdx].downloadedBytes = (int64_t)(prog * chunkTotal);
                            if (workerCompleted >= workerTotal) {
                                m_chunks[workerIdx].completed = true;
                                m_chunks[workerIdx].downloadedBytes = chunkTotal;
                            }
                        }
                    }
                }
            },
            tokenRefresher,
            m_playlistContent.empty() ? nullptr : &m_playlistContent,
            // javideo: the edge 403s any non-browser segment fetch, so
            // segments arrive from the browser extension via the bridge.
            useBridge
                ? HlsDownloader::SegmentProviderCallback(
                    [this](int segIdx, const std::wstring&, std::string& outData, std::atomic<bool>& abort) {
                        return HlsSegmentBridge::Instance().WaitForSegment(m_url, segIdx, outData, 90000, abort, &m_pauseFlag);
                    })
                : HlsDownloader::SegmentProviderCallback(),
            [this](const std::wstring& line) { AddLog(line); },
            preferredVariant
        );
        if (useBridge) {
            HlsSegmentBridge::Instance().ClearVideo(m_url);
        }
        m_activeWorkers = 0;
        m_speedTracker.Reset();
        m_currentSpeed = 0;

        if (ok) {
            m_status = TaskStatus::Completed;
            m_currentSpeed = 0;
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_completedAt = GetCurrentTimeString();
                if (m_savePath.length() >= 5 && _wcsicmp(m_savePath.c_str() + m_savePath.length() - 5, L".m3u8") == 0) {
                    m_savePath = m_savePath.substr(0, m_savePath.length() - 5) + L".mp4";
                    m_filename = HttpEngine::ExtractFilenameFromUrl(m_savePath);
                }
            }
            m_totalBytes = m_downloadedBytes.load();
            {
                std::lock_guard<std::mutex> lock(m_chunkMutex);
                for (auto& cp : m_chunks) {
                    cp.completed = true;
                    cp.downloadedBytes = (cp.endByte - cp.startByte) + 1;
                }
            }
        } else {
            if (!m_abortFlag && !m_pauseFlag) {
                m_status = TaskStatus::Error;
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_errorMessage = L"HLS 스트림 다운로드 실패 (세그먼트 수신 차단 또는 재생 목록 오류)";
            } else {
                m_status = TaskStatus::Paused;
                m_currentSpeed = 0;
            }
        }

        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    // JIT (Just-In-Time) Dynamic Link Resolution before connecting
    std::wstring orig = GetOriginalUrl();
    if (!orig.empty()) {
        bool isAlreadyDirect =
            (!m_userAgent.empty() && !m_cookies.empty()) ||
            (m_url.find(L"download.megaup.net") != std::wstring::npos) ||
            (m_url.find(L"1fichier.com/c") != std::wstring::npos) ||
            (m_url.find(L".1fichier.com") != std::wstring::npos && m_url.find(L"1fichier.com/?") == std::wstring::npos);

        bool shouldResolve = false;
        if (!isAlreadyDirect && (
            orig.find(L"nswvault.com") != std::wstring::npos ||
            orig.find(L"send.now") != std::wstring::npos ||
            orig.find(L"send.cm") != std::wstring::npos ||
            orig.find(L"1fichier.com") != std::wstring::npos ||
            orig.find(L"megaup.net") != std::wstring::npos)) {
            // If current URL is intermediate landing page, resolve fresh direct link right now
            if (m_url == orig ||
                m_url.find(L"nswvault.com") != std::wstring::npos ||
                m_url.find(L"1fichier.com/?") != std::wstring::npos ||
                m_url.find(L"send.now/") != std::wstring::npos ||
                m_url.find(L"megaup.net/") != std::wstring::npos) {
                shouldResolve = true;
            }
        }

        if (shouldResolve) {
            ExtractedLink fresh;
            fresh.originalUrl = orig;
            fresh.filename = m_filename;
            auto onWait = [this](int remainingSec, const std::wstring& kind) {
                SetWaitProgress(remainingSec, kind == L"쿨다운" ? WaitKind::Cooldown : WaitKind::Countdown);
            };
            bool resolved = LinkExtractor::ResolveLink(fresh, m_abortFlag, onWait);
            ClearWait();
            if (resolved) {
                if (!fresh.directUrl.empty()) {
                    std::lock_guard<std::mutex> lk(m_metaMutex);
                    m_url = fresh.directUrl;
                    if (!fresh.filename.empty() && HttpEngine::IsGenericFilename(m_filename)) {
                        m_filename = fresh.filename;
                        // ALSO update m_savePath: the file is created from m_savePath
                        // (CreateFileW in the head callback). Changing m_filename
                        // alone leaves the file as download.bin.
                        WCHAR dir[MAX_PATH] = { 0 };
                        wcscpy_s(dir, m_savePath.c_str());
                        PathRemoveFileSpecW(dir);
                        m_savePath = std::wstring(dir) + L"\\" + m_filename;
                    }
                }
            }
        }
    }

    bool isSingleStream = HttpEngine::IsSingleConnectionHost(m_url, orig) ||
                          HttpEngine::IsSingleConnectionHost(m_url, m_referer) ||
                          (m_numParts == 1);

    if (isSingleStream) {
        m_status = TaskStatus::Downloading;
        if (m_onStatusChanged) m_onStatusChanged(this);

        // Check if we have an existing resume state
        bool hasResume = LoadResumeState();

        // 1Fichier free tier does NOT support Range! Never send startByte > 0 to 1fichier to prevent 410/416 burnout!
        bool is1Fichier = (m_url.find(L"1fichier.com") != std::wstring::npos || orig.find(L"1fichier.com") != std::wstring::npos);
        int64_t resumeStartByte = (hasResume && !is1Fichier) ? m_downloadedBytes.load() : 0;
        if (is1Fichier) {
            m_downloadedBytes = 0;
        }

        m_speedTracker.Reset();
        m_speedTracker.Update(m_downloadedBytes.load());

        {
            std::lock_guard<std::mutex> lock(m_chunkMutex);
            m_chunks.clear();
            ChunkProgress cp;
            cp.index = 0;
            cp.startByte = m_downloadedBytes.load();
            cp.endByte = m_totalBytes > 0 ? (m_totalBytes - 1) : -1;
            cp.downloadedBytes = m_downloadedBytes.load();
            cp.completed = false;
            m_chunks.push_back(cp);
        }

        m_activeWorkers = 1;
        HttpHeadInfo info;
        HANDLE hTargetFile = INVALID_HANDLE_VALUE;

        std::wstring effectiveRef = m_referer;
        if (effectiveRef.empty() && !orig.empty() && orig != m_url) {
            effectiveRef = orig;
        }

        bool ok = HttpEngine::DownloadDirectStream(
            m_url,
            effectiveRef,
            m_cookies,
            m_userAgent,
            resumeStartByte,
            m_abortFlag,
            m_pauseFlag,
            [this](int64_t bytesRead) {
                m_downloadedBytes += bytesRead;
                m_currentSpeed = m_speedTracker.Update(m_downloadedBytes.load());
                {
                    std::lock_guard<std::mutex> lock(m_chunkMutex);
                    if (!m_chunks.empty()) {
                        m_chunks[0].downloadedBytes = m_downloadedBytes.load();
                        if (m_totalBytes > 0 && m_downloadedBytes.load() >= m_totalBytes) {
                            m_chunks[0].completed = true;
                        }
                    }
                }
            },
            info,
            [this, &hTargetFile](const HttpHeadInfo& headInfo) -> HANDLE {
                // Check HTML error / Cloudflare challenge page
                std::wstring contentTypeLower = headInfo.contentType;
                std::transform(contentTypeLower.begin(), contentTypeLower.end(), contentTypeLower.begin(), ::tolower);
                bool isHtml = (contentTypeLower.find(L"text/html") != std::wstring::npos);
                bool isBinary = IsBinaryArchiveFile(m_filename) || IsBinaryArchiveFile(m_savePath) || IsBinaryArchiveFile(m_originalUrl);

                if (isHtml && isBinary && headInfo.contentLength < 10 * 1024 * 1024) {
                    std::lock_guard<std::mutex> lk(m_metaMutex);
                    m_errorMessage = L"웹페이지 또는 인간 확인(Cloudflare) 차단 페이지 감지 (더블클릭하여 브라우저에서 인증 필요)";

                    DebugLogTask(L"Cloudflare-BLOCKED single-stream", m_url);
                    // Human-help: open the blocked page in the browser so the user can
                    // complete the check, then send it back via the Chrome extension (cookies).
                    {
                        // Open the originating page, not the file URL: some servers
                        // serve an HTML fallback at the file path, and clicking a
                        // relative download link there accumulates path segments
                        // (/downloads/downloads/.../file) on every retry.
                        std::wstring humanHelpUrl = !m_pageUrl.empty() ? m_pageUrl : (!m_referer.empty() ? m_referer : m_url);
                        HINSTANCE hInst = ShellExecuteW(NULL, L"open", humanHelpUrl.c_str(), NULL, NULL, SW_SHOWNORMAL);
                        if ((INT_PTR)hInst <= 32) {
                            DebugLogTask(L"Cloudflare-BLOCKED browser-open-FAILED", m_url);
                        }
                    }
                    return INVALID_HANDLE_VALUE;
                }

                {
                    std::lock_guard<std::mutex> lk(m_metaMutex);
                    if (!headInfo.finalUrl.empty()) {
                        m_url = headInfo.finalUrl;
                    }
                    if (!headInfo.filename.empty() && (HttpEngine::IsGenericFilename(m_filename) || m_filename == L"download.bin")) {
                        m_filename = headInfo.filename;
                        WCHAR dir[MAX_PATH] = { 0 };
                        wcscpy_s(dir, m_savePath.c_str());
                        PathRemoveFileSpecW(dir);
                        m_savePath = std::wstring(dir) + L"\\" + m_filename;
                    }
                }

                if (headInfo.contentLength > 0) {
                    m_totalBytes = headInfo.contentLength;
                    std::lock_guard<std::mutex> lock(m_chunkMutex);
                    if (!m_chunks.empty()) {
                        m_chunks[0].endByte = m_totalBytes - 1;
                    }
                }

                WCHAR dir[MAX_PATH] = { 0 };
                wcscpy_s(dir, m_savePath.c_str());
                PathRemoveFileSpecW(dir);
                SHCreateDirectoryExW(NULL, dir, NULL);

                hTargetFile = CreateFileW(
                    m_savePath.c_str(),
                    GENERIC_READ | GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                    NULL,
                    OPEN_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL,
                    NULL
                );

                if (hTargetFile != INVALID_HANDLE_VALUE && m_totalBytes > 0) {
                    DWORD dwBytesReturned = 0;
                    DeviceIoControl(hTargetFile, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &dwBytesReturned, NULL);
                    LARGE_INTEGER li;
                    li.QuadPart = m_totalBytes;
                    SetFilePointerEx(hTargetFile, li, NULL, FILE_BEGIN);
                    SetEndOfFile(hTargetFile);

                    // If server didn't return 206 Partial Content, Range was ignored and server sends from 0
                    if (headInfo.statusCode != 206) {
                        m_downloadedBytes = 0;
                    }

                    li.QuadPart = m_downloadedBytes.load();
                    SetFilePointerEx(hTargetFile, li, NULL, FILE_BEGIN);
                }

                if (m_onStatusChanged) m_onStatusChanged(this);
                return hTargetFile;
            }
        );

        if (hTargetFile != INVALID_HANDLE_VALUE) {
            CloseHandle(hTargetFile);
            hTargetFile = INVALID_HANDLE_VALUE;
        }

        m_activeWorkers = 0;
        m_speedTracker.Reset();
        m_currentSpeed = 0;

        if (ok) {
            m_status = TaskStatus::Completed;
            {
                std::lock_guard<std::mutex> lk(m_metaMutex);
                m_completedAt = GetCurrentTimeString();
            }
            if (m_totalBytes <= 0) {
                m_totalBytes = m_downloadedBytes.load();
            }
            {
                std::lock_guard<std::mutex> lock(m_chunkMutex);
                if (!m_chunks.empty()) {
                    m_chunks[0].completed = true;
                    m_chunks[0].downloadedBytes = m_downloadedBytes.load();
                }
            }
            CleanResumeState();
        } else {
            if (m_abortFlag || m_pauseFlag) {
                m_status = TaskStatus::Paused;
                SaveResumeState();
            } else {
                m_status = TaskStatus::Error;
                std::lock_guard<std::mutex> lk(m_metaMutex);
                if (m_errorMessage.empty()) {
                    if (info.statusCode == 403) {
                        m_errorMessage = L"접근 거부(403 Forbidden) - 인간 확인(Cloudflare Turnstile) 또는 1회성 토큰 만료";
                    } else if (info.statusCode == 410) {
                        m_errorMessage = L"1회성 다운로드 토큰 만료(410 Gone) - 이미 사용된 직링크이거나 쿨다운 대기 필요";
                    } else if (info.statusCode > 0) {
                        m_errorMessage = L"HTTP 오류 코드: " + std::to_wstring(info.statusCode);
                    } else {
                        m_errorMessage = L"서버에 연결할 수 없거나 전송이 중단되었습니다.";
                    }
                }
            }
        }

        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    HttpHeadInfo info;
    bool queryOk = false;
    // Probe can hang/fail transiently on redirecting hosts (streamtape
    // get_video -> tapecontent); retry a few times before giving up.
    for (int attempt = 0; attempt < 3 && !m_abortFlag && !m_pauseFlag; ++attempt) {
        if (attempt > 0) {
            AddLog(L"서버 응답 없음, 다시 시도 중 (" + std::to_wstring(attempt + 1) + L"/3)");
            std::this_thread::sleep_for(std::chrono::seconds(2));
        }
        queryOk = HttpEngine::QueryUrlInfo(m_url, m_referer, m_cookies, info, m_userAgent);
        if (queryOk) break;
    }

    // If query failed or returned 401/403/404/410, try dynamic re-resolution once in case direct URL expired (TTL)
    if (!queryOk || info.statusCode >= 400) {
        if (!orig.empty() && orig != m_url) {
            ExtractedLink retryLink;
            retryLink.originalUrl = orig;
            retryLink.filename = m_filename;
            auto onWaitRetry = [this](int remainingSec, const std::wstring& kind) {
                SetWaitProgress(remainingSec, kind == L"쿨다운" ? WaitKind::Cooldown : WaitKind::Countdown);
            };
            bool retryResolved = LinkExtractor::ResolveLink(retryLink, m_abortFlag, onWaitRetry);
            ClearWait();
            if (retryResolved && !retryLink.directUrl.empty()) {
                {
                    std::lock_guard<std::mutex> lk(m_metaMutex);
                    m_url = retryLink.directUrl;
                }
                queryOk = HttpEngine::QueryUrlInfo(m_url, m_referer, m_cookies, info, m_userAgent);
            }
        }
    }

    if (!queryOk) {
        m_status = TaskStatus::Error;
        {
            std::lock_guard<std::mutex> lk(m_metaMutex);
            m_errorMessage = L"서버에 연결할 수 없거나 잘못된 URL입니다.";
        }
        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    if (info.statusCode >= 400) {
        m_status = TaskStatus::Error;
        {
            std::lock_guard<std::mutex> lk(m_metaMutex);
            if (info.statusCode == 403 && (m_url.find(L"megaup.net") != std::wstring::npos || orig.find(L"megaup.net") != std::wstring::npos)) {
                m_errorMessage = L"인간 확인(Cloudflare Turnstile) 차단 페이지 감지 (더블클릭하여 브라우저에서 인증 필요)";
            } else if (info.statusCode == 404 && (m_url.find(L"two_factor_authentication") != std::wstring::npos || m_url.find(L"recovery_download") != std::wstring::npos)) {
                m_errorMessage = L"브라우저 전용 폼/인증 페이지 감지 (웹 브라우저에서 직접 다운로드 필요)";
            } else {
                m_errorMessage = L"HTTP 오류 코드: " + std::to_wstring(info.statusCode);
            }
        }
        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    // HTML Landing Page Guard:
    // If the expected target file is a binary archive/media (.zip, .rar, .001, .002, .nup, etc.),
    // but the server returned 'text/html' with small size (< 10MB), do NOT save a fake HTML file!
    std::wstring contentTypeLower = info.contentType;
    std::transform(contentTypeLower.begin(), contentTypeLower.end(), contentTypeLower.begin(), ::tolower);
    bool isHtml = (contentTypeLower.find(L"text/html") != std::wstring::npos);
    bool isBinary = IsBinaryArchiveFile(m_filename) || IsBinaryArchiveFile(m_savePath) || IsBinaryArchiveFile(orig);

    if (isHtml && isBinary && info.contentLength < 10 * 1024 * 1024) {
        m_status = TaskStatus::Error;
        {
            std::lock_guard<std::mutex> lk(m_metaMutex);
            m_errorMessage = L"웹페이지 또는 인간 확인(Cloudflare) 차단 페이지 감지 (더블클릭하여 브라우저에서 인증 필요)";
        }

        DebugLogTask(L"Cloudflare-BLOCKED multi-part", m_url);
        // Human-help: open the blocked page in the browser so the user can complete the check.
        {
            // Open the originating page, not the file URL: some servers
                        // serve an HTML fallback at the file path, and clicking a
                        // relative download link there accumulates path segments
                        // (/downloads/downloads/.../file) on every retry.
                        std::wstring humanHelpUrl = !m_pageUrl.empty() ? m_pageUrl : (!m_referer.empty() ? m_referer : m_url);
                        HINSTANCE hInst = ShellExecuteW(NULL, L"open", humanHelpUrl.c_str(), NULL, NULL, SW_SHOWNORMAL);
            if ((INT_PTR)hInst <= 32) {
                DebugLogTask(L"Cloudflare-BLOCKED browser-open-FAILED", m_url);
            }
        }
        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    {
        std::lock_guard<std::mutex> lk(m_metaMutex);
        if (!info.finalUrl.empty()) {
            m_url = info.finalUrl;
        }

        if (!info.filename.empty() && (HttpEngine::IsGenericFilename(m_filename) || m_filename == L"download.bin")) {
            m_filename = info.filename;
            WCHAR dir[MAX_PATH] = { 0 };
            wcscpy_s(dir, m_savePath.c_str());
            PathRemoveFileSpecW(dir);
            m_savePath = std::wstring(dir) + L"\\" + m_filename;
        }
    }

    m_totalBytes = info.contentLength;

    WCHAR dir[MAX_PATH] = { 0 };
    wcscpy_s(dir, m_savePath.c_str());
    PathRemoveFileSpecW(dir);
    SHCreateDirectoryExW(NULL, dir, NULL);

    bool useRange = info.acceptRanges && (m_totalBytes > 1024 * 512) && (m_numParts > 1);

    HANDLE hTargetFile = CreateFileW(
        m_savePath.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hTargetFile == INVALID_HANDLE_VALUE) {
        m_status = TaskStatus::Error;
        m_errorMessage = L"대상 파일을 생성할 수 없습니다. 쓰기 권한을 확인하세요.";
        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    if (m_totalBytes > 0) {
        // Mark as sparse file so Windows doesn't synchronously zero-fill gigabytes of disk clusters (instant 0ms allocation!)
        DWORD dwBytesReturned = 0;
        DeviceIoControl(
            hTargetFile,
            FSCTL_SET_SPARSE,
            NULL,
            0,
            NULL,
            0,
            &dwBytesReturned,
            NULL
        );

        LARGE_INTEGER li;
        li.QuadPart = m_totalBytes;
        SetFilePointerEx(hTargetFile, li, NULL, FILE_BEGIN);
        SetEndOfFile(hTargetFile);
    }

    {
        std::lock_guard<std::mutex> rLock(m_rangeMutex);
        m_rangeQueue.clear();
    }

    std::wstring checkUrl = GetUrl();
    std::wstring checkOrigUrl = GetOriginalUrl();
    bool isSingleHost = HttpEngine::IsSingleConnectionHost(checkUrl, checkOrigUrl);
    std::wstring checkUrlLower = checkUrl;
    std::transform(checkUrlLower.begin(), checkUrlLower.end(), checkUrlLower.begin(), ::towlower);
    bool isPikPakCdn = (checkUrlLower.find(L".mypikpak.com/download") != std::wstring::npos);
    m_serverLimitHit.store(false);

    if (useRange) {
        auto& settings = Settings::Instance();
        bool adaptive = isSingleHost ? false : settings.GetAdaptiveSpeedSplitting();
        int initialParts = settings.GetInitialParts();
        int maxParts = settings.GetMaxParts();
        if (isPikPakCdn) {
            // PikPak CDN aggressively throttles or drops >4 concurrent range streams
            if (initialParts > 4) initialParts = 4;
            if (maxParts > 4) maxParts = 4;
        }

        bool hasResume = LoadResumeState();
        if (!hasResume) {
            std::lock_guard<std::mutex> lock(m_chunkMutex);
            m_chunks.clear();
            int actualParts = isSingleHost ? 1 : (adaptive ? initialParts : m_numParts);
            if (actualParts > maxParts) actualParts = maxParts;
            if (actualParts > 12) actualParts = 12;
            if (actualParts < 1) actualParts = 1;
            int64_t chunkSize = m_totalBytes / actualParts;

            for (int i = 0; i < actualParts; ++i) {
                ChunkProgress cp;
                cp.index = i;
                cp.startByte = i * chunkSize;
                cp.endByte = (i == actualParts - 1) ? (m_totalBytes - 1) : ((i + 1) * chunkSize - 1);
                cp.downloadedBytes = 0;
                cp.completed = false;
                m_chunks.push_back(cp);

                if (i < 32) {
                    m_chunkDynamicEnds[i].store(cp.endByte);
                    m_chunkBytesReceivedInWindow[i].store(0);
                }

                RangeItem item = { i, cp.startByte, cp.endByte };
                m_rangeQueue.push_back(item);
            }
            m_downloadedBytes = 0;
        } else {
            {
                std::lock_guard<std::mutex> lock(m_chunkMutex);
                int desiredUnfinished = std::min(maxParts, isPikPakCdn ? 4 : 8);
                auto countUnfinished = [&]() {
                    int cnt = 0;
                    for (const auto& c : m_chunks) {
                        if (!c.completed && (c.startByte + c.downloadedBytes) <= c.endByte) cnt++;
                    }
                    return cnt;
                };

                // Re-split large remaining unfinished gaps if fewer chunks remain than desired workers
                while (countUnfinished() < desiredUnfinished && m_chunks.size() < 32) {
                    int largestIdx = -1;
                    int64_t maxRem = 0;
                    for (size_t i = 0; i < m_chunks.size(); ++i) {
                        if (m_chunks[i].completed) continue;
                        int64_t curHead = m_chunks[i].startByte + m_chunks[i].downloadedBytes;
                        int64_t rem = (m_chunks[i].endByte - curHead) + 1;
                        if (rem > maxRem && rem >= (4 * 1024 * 1024)) {
                            maxRem = rem;
                            largestIdx = (int)i;
                        }
                    }
                    if (largestIdx < 0) break;

                    int64_t curHead = m_chunks[largestIdx].startByte + m_chunks[largestIdx].downloadedBytes;
                    int64_t oldEnd = m_chunks[largestIdx].endByte;
                    int64_t splitPoint = curHead + ((oldEnd - curHead) / 2);
                    if (splitPoint <= curHead || splitPoint > oldEnd) break;

                    m_chunks[largestIdx].endByte = splitPoint - 1;
                    ChunkProgress extra;
                    extra.index = (int)m_chunks.size();
                    extra.startByte = splitPoint;
                    extra.endByte = oldEnd;
                    extra.downloadedBytes = 0;
                    extra.completed = false;
                    m_chunks.push_back(extra);
                }

                std::lock_guard<std::mutex> rLock(m_rangeMutex);
                for (auto& cp : m_chunks) {
                    if (cp.index < 32) {
                        m_chunkDynamicEnds[cp.index].store(cp.endByte);
                        m_chunkBytesReceivedInWindow[cp.index].store(0);
                    }
                    if (!cp.completed) {
                        int64_t start = cp.startByte + cp.downloadedBytes;
                        if (start <= cp.endByte) {
                            RangeItem item = { cp.index, start, cp.endByte };
                            m_rangeQueue.push_back(item);
                        } else {
                            cp.completed = true;
                        }
                    }
                }
                // Prioritize earliest un-downloaded byte ranges first across workers
                std::sort(m_rangeQueue.begin(), m_rangeQueue.end(), [](const RangeItem& a, const RangeItem& b) {
                    return a.startByte < b.startByte;
                });
            }
            SaveResumeState();
        }
    } else {
        std::lock_guard<std::mutex> lock(m_chunkMutex);
        m_chunks.clear();
        ChunkProgress cp;
        cp.index = 0;
        cp.startByte = 0;
        cp.endByte = m_totalBytes > 0 ? (m_totalBytes - 1) : -1;
        cp.downloadedBytes = 0;
        cp.completed = false;
        m_chunks.push_back(cp);

        m_chunkDynamicEnds[0].store(cp.endByte);
        m_chunkBytesReceivedInWindow[0].store(0);

        RangeItem item = { 0, 0, (info.acceptRanges ? cp.endByte : -1) };
        m_rangeQueue.push_back(item);
    }

    m_status = TaskStatus::Downloading;
    if (m_onStatusChanged) m_onStatusChanged(this);

    m_speedTracker.Reset();
    m_speedTracker.Update(m_downloadedBytes.load());

    m_workerThreads.clear();

    int threadCount = (int)m_rangeQueue.size();
    if (threadCount > 12) threadCount = 12;
    if (threadCount < 1) threadCount = 1;

    for (int i = 0; i < threadCount; ++i) {
        m_workerThreads.emplace_back(&DownloadTask::WorkerThreadFunc, this, hTargetFile);
    }

    auto& settings = Settings::Instance();
    bool adaptive = isSingleHost ? false : settings.GetAdaptiveSpeedSplitting();
    int maxParts = settings.GetMaxParts();
    if (isPikPakCdn && maxParts > 4) maxParts = 4;
    int speedTier = settings.GetInternetSpeedTier();

    int64_t saturationThreshold = INT64_MAX;
    if (speedTier == 1) saturationThreshold = 11000000LL;        // 100 Mbps (~11 MB/s)
    else if (speedTier == 2) saturationThreshold = 55000000LL;   // 500 Mbps (~55 MB/s)
    else if (speedTier == 3) saturationThreshold = 110000000LL;  // 1 Gbps (~110 MB/s)
    else if (speedTier == 4) saturationThreshold = 260000000LL;  // 2.5 Gbps+ (~260 MB/s)

    int adaptiveCheckTicks = 0;
    int64_t prevSpeed = 0;
    int stagnantSeconds = 0;
    int cooldownSeconds = 3; // Initial 3s warm-up for initial connections to ramp up

    int lastAddedChunkIdx = -1;
    bool awaitingEval = false;
    int evalCountdown = 0;
    int64_t speedBeforeAdd = 0;
    bool splitHalted = false; // Set to true if server limits connections or new connection is dead

    // Monitoring loop
    while (!m_abortFlag && !m_pauseFlag) {
        std::this_thread::sleep_for(std::chrono::milliseconds(250));

        m_currentSpeed = m_speedTracker.Update(m_downloadedBytes.load());

        // Smart Adaptive Acceleration: Ramp up connections to maximize final speed,
        // but verify that each newly added connection is actually receiving data before adding more!
        if (adaptive && useRange && !m_abortFlag && !m_pauseFlag && !splitHalted) {
            adaptiveCheckTicks++;
            if (adaptiveCheckTicks >= 4) { // every ~1000ms
                adaptiveCheckTicks = 0;
                int64_t currentSpeed = m_currentSpeed.load();

                // 1. Did server reject connections with 429/403/503?
                if (m_serverLimitHit.load()) {
                    splitHalted = true;
                }
                // 2. Bandwidth saturation threshold reached?
                else if (currentSpeed >= saturationThreshold) {
                    stagnantSeconds = 0;
                    prevSpeed = currentSpeed;
                }
                // 3. Evaluation of previously added connection
                else if (awaitingEval) {
                    evalCountdown--;
                    if (evalCountdown <= 0) {
                        awaitingEval = false;
                        cooldownSeconds = 2; // short stabilization cooldown

                        int64_t newChunkBytes = 0;
                        if (lastAddedChunkIdx >= 0 && lastAddedChunkIdx < 32) {
                            newChunkBytes = m_chunkBytesReceivedInWindow[lastAddedChunkIdx].load();
                        }

                        // Check if server rejected or new worker received 0 bytes
                        if (newChunkBytes == 0 || m_serverLimitHit.load()) {
                            // The server refused or failed this extra connection!
                            // Immediately halt further connection attempts!
                            splitHalted = true;
                        }
                        // Check if total speed dropped drastically (> 20% drop from before adding)
                        else if (speedBeforeAdd > 0 && currentSpeed < (int64_t)(speedBeforeAdd * 0.8)) {
                            splitHalted = true;
                        }
                        else {
                            // New connection is successfully downloading bytes (even at 10KB/s)!
                            // Allow further scaling!
                            prevSpeed = currentSpeed;
                            stagnantSeconds = 0;
                        }
                    }
                }
                // 4. Cooldown
                else if (cooldownSeconds > 0) {
                    cooldownSeconds--;
                    prevSpeed = currentSpeed;
                }
                // 5. Check if accelerating or stagnant
                else {
                    bool isAccelerating = false;
                    if (prevSpeed > 0) {
                        int64_t gain = currentSpeed - prevSpeed;
                        if (gain > (int64_t)(prevSpeed * 0.05)) {
                            isAccelerating = true;
                        }
                    }

                    if (isAccelerating) {
                        stagnantSeconds = 0;
                        prevSpeed = currentSpeed;
                    } else {
                        stagnantSeconds++;
                        prevSpeed = currentSpeed;

                        if (stagnantSeconds >= 2 && (int)m_chunks.size() < maxParts && !splitHalted) {
                            bool workersHealthy = (m_activeWorkers.load() > 0);

                            std::lock_guard<std::mutex> lock(m_chunkMutex);
                            int largestIdx = -1;
                            int64_t maxRemaining = 0;

                            for (size_t i = 0; i < m_chunks.size(); ++i) {
                                if (!m_chunks[i].completed) {
                                    int64_t curHead = m_chunks[i].startByte + m_chunks[i].downloadedBytes;
                                    int64_t rem = m_chunks[i].endByte - curHead;
                                    if (rem > maxRemaining && rem >= (6 * 1024 * 1024)) {
                                        maxRemaining = rem;
                                        largestIdx = (int)i;
                                    }
                                }
                            }

                            if (workersHealthy && largestIdx >= 0 && (int)m_chunks.size() < maxParts) {
                                int64_t curHead = m_chunks[largestIdx].startByte + m_chunks[largestIdx].downloadedBytes;
                                int64_t oldEnd = m_chunks[largestIdx].endByte;
                                int64_t half = (oldEnd - curHead) / 2;
                                int64_t splitPoint = curHead + half;

                                m_chunks[largestIdx].endByte = splitPoint - 1;
                                if (largestIdx < 32) {
                                    m_chunkDynamicEnds[largestIdx].store(splitPoint - 1);
                                }

                                int newIdx = (int)m_chunks.size();
                                ChunkProgress newCp;
                                newCp.index = newIdx;
                                newCp.startByte = splitPoint;
                                newCp.endByte = oldEnd;
                                newCp.downloadedBytes = 0;
                                newCp.completed = false;
                                m_chunks.push_back(newCp);

                                if (newIdx < 32) {
                                    m_chunkDynamicEnds[newIdx].store(oldEnd);
                                    m_chunkBytesReceivedInWindow[newIdx].store(0);
                                }

                                {
                                    std::lock_guard<std::mutex> rLock(m_rangeMutex);
                                    RangeItem item = { newCp.index, newCp.startByte, newCp.endByte };
                                    m_rangeQueue.push_back(item);
                                }

                                m_workerThreads.emplace_back(&DownloadTask::WorkerThreadFunc, this, hTargetFile);

                                lastAddedChunkIdx = newIdx;
                                speedBeforeAdd = currentSpeed;
                                awaitingEval = true;
                                evalCountdown = 4; // 4 seconds probation window
                                stagnantSeconds = 0;
                                prevSpeed = currentSpeed;

                                if (m_onStatusChanged) m_onStatusChanged(this);
                            }
                        }
                    }
                }
            }
        }

        SaveResumeState();

        if (m_activeWorkers.load() == 0) {
            break;
        }
    }

    for (auto& t : m_workerThreads) {
        if (t.joinable()) t.join();
    }
    m_workerThreads.clear();

    CloseHandle(hTargetFile);
    m_speedTracker.Reset();
    m_currentSpeed = 0;

    if (m_abortFlag || m_pauseFlag) {
        SaveResumeState();
        m_status = TaskStatus::Paused;
        if (m_onStatusChanged) m_onStatusChanged(this);
        return;
    }

    // Verify all chunks
    bool allDone = true;
    {
        std::lock_guard<std::mutex> lock(m_chunkMutex);
        for (const auto& cp : m_chunks) {
            if (!cp.completed) {
                allDone = false;
                break;
            }
        }
    }

    if (allDone || (m_totalBytes > 0 && m_downloadedBytes.load() >= m_totalBytes)) {
        m_status = TaskStatus::Completed;
        {
            std::lock_guard<std::mutex> lk(m_metaMutex);
            m_completedAt = GetCurrentTimeString();
        }
        CleanResumeState();
        if (m_totalBytes <= 0) {
            m_totalBytes = m_downloadedBytes.load();
        }
        {
            std::lock_guard<std::mutex> lock(m_chunkMutex);
            for (auto& cp : m_chunks) {
                cp.completed = true;
                if (cp.endByte >= cp.startByte) {
                    cp.downloadedBytes = (cp.endByte - cp.startByte) + 1;
                } else {
                    cp.downloadedBytes = m_downloadedBytes.load();
                    cp.endByte = cp.downloadedBytes > 0 ? (cp.downloadedBytes - 1) : 0;
                }
            }
        }
    } else {
        m_status = TaskStatus::Error;
        {
            std::lock_guard<std::mutex> lk(m_metaMutex);
            m_errorMessage = L"일부 세그먼트 다운로드가 중단되었습니다. 재개하여 계속할 수 있습니다.";
        }
        SaveResumeState();
    }

    if (m_onStatusChanged) m_onStatusChanged(this);
}

std::wstring DownloadTask::GetDisplayUrl() const {
    std::wstring displayTarget;
    {
        std::lock_guard<std::mutex> lock(m_metaMutex);
        if (!m_originalUrl.empty()) {
            displayTarget = m_originalUrl;
        } else {
            displayTarget = m_url;
        }
    }
    return HttpEngine::FormatDisplayUrl(displayTarget);
}

std::wstring DownloadTask::GetDisplayPageUrl() const {
    std::wstring page = GetPageUrl();
    if (page.empty()) return L"-";
    return HttpEngine::FormatDisplayUrl(page);
}

} // namespace EasyDownload
