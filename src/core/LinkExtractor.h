#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <atomic>
#include <functional>

namespace EasyDownload {

enum class LinkStatus {
    Parsed,                  // URL parsed from text
    Resolving,               // Resolving intermediate / host links
    Resolved,                // Direct link resolved and ready
    NeedsHumanVerification,  // Requires human click (Cloudflare/Captcha in browser)
    Failed                   // Resolution failed
};

struct ExtractedLink {
    int partIndex{ 0 };
    std::wstring label;       // e.g. "Part.1 (6 GB)"
    std::wstring hostName;    // "Send.now", "1Fichier", "Megaup", "Direct"
    std::wstring originalUrl; // e.g. "https://nswvault.com/.../download/1"
    std::wstring directUrl;   // e.g. "https://d8815.datatransfer.to/.../Fire Emblem...zip.001"
    std::wstring filename;    // e.g. "Fire Emblem- Fortune's Weave...zip.001"
    std::wstring sizeStr;     // e.g. "6 GB", "3.08 GB"
    int64_t fileSize{ 0 };
    LinkStatus status{ LinkStatus::Parsed };
    std::wstring statusMessage{ L"대기 중" };
};

class LinkExtractor {
public:
    // Parse bulk text (markdown links, raw URLs, host sections, HTML anchors)
    static std::vector<ExtractedLink> ParseRawText(const std::wstring& rawText, const std::wstring& hostFilter = L"");

    // Resolve intermediate redirects (e.g. nswvault -> send.now -> direct datatransfer.to URL)
    // onWait (optional): called once per second while waiting out a host countdown
    // or cooldown, with (remainingSeconds, kindLabel). Lets the task show the
    // remaining wait time in its status instead of looking stuck.
    static bool ResolveLink(ExtractedLink& link, std::atomic<bool>& abortFlag,
        std::function<void(int, const std::wstring&)> onWait = nullptr);

    // Convert HTML (clipboard fragment or raw markup) into Markdown formatted links [label](url)
    static std::wstring ConvertHtmlToMarkdown(const std::string& htmlUtf8);
    static std::wstring ConvertHtmlToMarkdown(const std::wstring& wHtml);

    // Retrieve text from clipboard, automatically converting HTML format with hyperlinks if available
    static std::wstring GetSmartClipboardText();

private:
    static bool ResolveNswvault(const std::wstring& nswUrl, std::wstring& outTargetUrl, std::wstring& outSize, std::atomic<bool>& abortFlag);
    static bool ResolveSendNow(const std::wstring& sendUrl, std::wstring& outDirectUrl, std::wstring& outFilename, int64_t& outFileSize, std::atomic<bool>& abortFlag);
    static bool Resolve1Fichier(const std::wstring& fUrl, std::wstring& outDirectUrl, std::wstring& outFilename, int64_t& outFileSize, std::atomic<bool>& abortFlag,
        std::function<void(int, const std::wstring&)> onWait = nullptr);
    static bool ResolveMegaup(const std::wstring& megaUrl, std::wstring& outDirectUrl, std::wstring& outFilename, int64_t& outFileSize, bool& outNeedsHuman, std::atomic<bool>& abortFlag);
};

} // namespace EasyDownload

