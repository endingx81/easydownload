#pragma once
#include <string>
#include <atomic>

namespace EasyDownload {

class Jav123Extractor {
public:
    // Checks if the given URL is a 123av video page (e.g. https://123av.com/ko/v/...)
    static bool IsSupported(const std::wstring& url);

    // Resolves the HLS master/media stream URL (.m3u8), sanitized title, and required embed Referer
    static bool ExtractStream(
        const std::wstring& pageUrl,
        std::wstring& outStreamUrl,
        std::wstring& outTitle,
        std::wstring& outReferer,
        std::atomic<bool>& abortFlag
    );
};

} // namespace EasyDownload
