#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include <atomic>
#include <map>
#include <mutex>
#include <condition_variable>

namespace EasyDownload {

struct StreamQuality {
    std::wstring url;
    std::wstring resolution;
    int bandwidth{ 0 };
    int64_t estimatedBytes{ 0 };
    std::wstring codecs;
};

struct HlsPlaylistInfo {
    bool isMaster{ false };
    std::vector<StreamQuality> qualities;
    std::wstring initSegmentUrl; // Fragmented MP4 / CMAF initialization segment URL (#EXT-X-MAP)
    std::wstring audioPlaylistUrl; // Separate audio rendition (#EXT-X-MEDIA TYPE=AUDIO), javideo
    std::vector<std::wstring> segmentUrls;
    double totalDuration{ 0.0 };
};

// Bridge for segments fetched by the browser extension. The edge 403s
// every non-browser segment fetch (curl, yt-dlp impersonation,
// WinHTTP all confirmed 403), so the content script fetches each
// segment (same fetch context as hls.js) and POSTs the bytes to the
// app's LocalServer (/hls-segment). The HLS downloader waits here.
class HlsSegmentBridge {
public:
    static HlsSegmentBridge& Instance();
    // False when the buffer stays full past the wait limit (no consumer);
    // the caller must answer non-2xx so the extension retries instead of
    // the segment being silently dropped or memory growing unbounded.
    bool DepositSegment(const std::wstring& videoUrl, int index, std::string data);
    // Wait up to timeoutMs for the segment. False on timeout/abort/pause.
    bool WaitForSegment(const std::wstring& videoUrl, int index, std::string& outData, int timeoutMs, std::atomic<bool>& abortFlag, const std::atomic<bool>* pauseFlag = nullptr);
    void ClearVideo(const std::wstring& videoUrl);
    // Index the consumer is currently waiting for, or -1 if none.
    // The extension queries this to skip already-cached segments.
    int GetWantedIndex(const std::wstring& videoUrl);
private:
    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::map<std::pair<std::wstring, int>, std::string> m_segments;
    std::map<std::wstring, int> m_wanted;
    int64_t m_bufferedBytes{ 0 };
    // Backpressure cap: extension fetch (4 workers) can outrun the single
    // bridge consumer; without a cap a 1715-segment video buffers GBs.
    static constexpr int64_t kMaxBufferedBytes = 192LL * 1024 * 1024;
};

class HlsDownloader {
public:
    static bool ParsePlaylist(
        const std::wstring& playlistUrl,
        const std::wstring& referer,
        const std::wstring& cookies,
        HlsPlaylistInfo& outInfo,
        std::atomic<bool>& abortFlag
    );

    // Parse an already-fetched playlist text (browser-fetched). The app
    // uses this for javideo, whose edge 403s any non-browser manifest fetch.
    static bool ParsePlaylistContent(
        const std::wstring& playlistUrl,
        const std::wstring& content,
        const std::wstring& referer,
        const std::wstring& cookies,
        HlsPlaylistInfo& outInfo,
        std::atomic<bool>& abortFlag
    );

    typedef std::function<void(int workerIdx, int workerCompleted, int workerTotal, int completedSegments, int totalSegments, int64_t bytesRead)> HlsProgressCallback;
    typedef std::function<void(const std::wstring& line)> HlsLogCallback;
    typedef std::function<bool(std::wstring& outNewToken)> TokenRefreshCallback;

    // Provides one segment's bytes. Called instead of DownloadBuffer
    // when the browser must fetch the segment (javideo edge 403s
    // non-browser clients). May block waiting for the extension to
    // deliver the segment. Returns false on timeout/abort.
    typedef std::function<bool(int segmentIndex, const std::wstring& segmentUrl, std::string& outData, std::atomic<bool>& abortFlag)> SegmentProviderCallback;

    static bool DownloadHlsStream(
        const std::wstring& playlistUrl,
        const std::wstring& targetFilePath,
        const std::wstring& referer,
        const std::wstring& cookies,
        int maxWorkers,
        std::atomic<bool>& abortFlag,
        std::atomic<bool>& pauseFlag,
        HlsProgressCallback progressCallback,
        TokenRefreshCallback tokenRefresher = nullptr,
        const std::wstring* preFetchedContent = nullptr,
        SegmentProviderCallback segmentProvider = nullptr,
        HlsLogCallback logCallback = nullptr,
        const std::wstring& preferredVariant = L""
    );

    // Same as DownloadHlsStream but the manifest text is already available
    // (fetched by the browser extension); the manifest URL is only used
    // as the base for resolving relative segment URLs.
    static bool DownloadHlsStreamFromContent(
        const std::wstring& playlistUrl,
        const std::wstring& playlistContent,
        const std::wstring& targetFilePath,
        const std::wstring& referer,
        const std::wstring& cookies,
        int maxWorkers,
        std::atomic<bool>& abortFlag,
        std::atomic<bool>& pauseFlag,
        HlsProgressCallback progressCallback,
        TokenRefreshCallback tokenRefresher = nullptr,
        SegmentProviderCallback segmentProvider = nullptr,
        HlsLogCallback logCallback = nullptr
    );

    static bool IsYtDlpAvailable(std::wstring& outPath);
    static std::wstring FindFfmpegLocation();
    static bool ExportPartialVideo(
        const std::wstring& srcPath,
        int64_t prefixBytes,
        const std::wstring& outPath,
        std::wstring& outError
    );
    static void UpdateYtDlpInBackground();
    static std::wstring CleanYouTubeUrl(const std::wstring& url);
    static std::wstring GetVideoTitleWithYtDlp(
        const std::wstring& videoPageUrl,
        const std::wstring& cookies = L""
    );

    typedef std::function<void(int percent, int64_t downloadedBytes, int64_t totalBytes, int64_t speedBytesPerSec)> YtDlpProgressCallback;

    static bool DownloadWithYtDlp(
        const std::wstring& videoPageUrl,
        const std::wstring& targetFilePath,
        std::atomic<bool>& abortFlag,
        const std::wstring& referer,
        YtDlpProgressCallback progressCallback,
        const std::wstring& cookies = L"",
        std::wstring* pOutError = nullptr,
        bool isAudioOnly = false,
        const std::wstring& audioFormat = L"mp3"
    );

private:
    static std::wstring ResolveUrl(const std::wstring& baseUrl, const std::wstring& relativeUrl);
};

} // namespace EasyDownload
