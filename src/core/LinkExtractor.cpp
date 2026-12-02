#include "LinkExtractor.h"
#include "HttpEngine.h"
#include <regex>
#include <sstream>
#include <fstream>
#include <winhttp.h>
#include <thread>
#include <chrono>

namespace EasyDownload {

// [DEBUG] Resolve 진입 로그 (임시)
static void DebugLogLink(const std::wstring& tag, const std::wstring& url) {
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


static const WCHAR* DEFAULT_USER_AGENT = L"Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";

static std::wstring UnescapeHtmlEntities(const std::wstring& str) {
    std::wstring s = str;
    auto replaceAll = [&](const std::wstring& from, const std::wstring& to) {
        size_t pos = 0;
        while ((pos = s.find(from, pos)) != std::wstring::npos) {
            s.replace(pos, from.length(), to);
            pos += to.length();
        }
    };
    replaceAll(L"&#038;", L"&");
    replaceAll(L"&amp;", L"&");
    replaceAll(L"&#38;", L"&");
    replaceAll(L"&quot;", L"\"");
    replaceAll(L"&#39;", L"'");
    replaceAll(L"&apos;", L"'");
    replaceAll(L"&lt;", L"<");
    replaceAll(L"&gt;", L">");
    replaceAll(L"&nbsp;", L" ");
    return s;
}

std::wstring LinkExtractor::ConvertHtmlToMarkdown(const std::string& htmlUtf8) {
    if (htmlUtf8.empty()) return L"";

    size_t sIdx = 0;
    size_t eIdx = htmlUtf8.size();
    size_t sfPos = htmlUtf8.find("StartFragment:");
    if (sfPos != std::string::npos) {
        sIdx = (size_t)atoi(htmlUtf8.c_str() + sfPos + 14);
    }
    size_t efPos = htmlUtf8.find("EndFragment:");
    if (efPos != std::string::npos) {
        eIdx = (size_t)atoi(htmlUtf8.c_str() + efPos + 12);
    }

    std::string fragment;
    if (sIdx < htmlUtf8.size() && eIdx <= htmlUtf8.size() && sIdx < eIdx) {
        fragment = htmlUtf8.substr(sIdx, eIdx - sIdx);
    } else {
        fragment = htmlUtf8;
    }

    int wideLen = MultiByteToWideChar(CP_UTF8, 0, fragment.data(), (int)fragment.size(), NULL, 0);
    if (wideLen <= 0) return L"";
    std::wstring wText(wideLen, 0);
    MultiByteToWideChar(CP_UTF8, 0, fragment.data(), (int)fragment.size(), &wText[0], wideLen);

    return ConvertHtmlToMarkdown(wText);
}

std::wstring LinkExtractor::ConvertHtmlToMarkdown(const std::wstring& wText) {
    if (wText.empty()) return L"";

    // 1. Replace <a ... href="...">...</a> with [text](url)
    std::wregex aRegex(L"<a\\s+[^>]*?href=[\"']([^\"']+)[\"'][^>]*?>(.*?)<\\/a>", std::regex_constants::icase);
    std::wstring withLinks;
    auto it = std::wsregex_iterator(wText.begin(), wText.end(), aRegex);
    auto end = std::wsregex_iterator();
    size_t lastPos = 0;
    for (; it != end; ++it) {
        std::wsmatch m = *it;
        withLinks.append(wText, lastPos, m.position(0) - lastPos);
        std::wstring href = UnescapeHtmlEntities(m[1].str());
        std::wstring inner = m[2].str();

        // Strip any inner nested tags
        std::wregex tagRegex(L"<[^>]+>");
        inner = std::regex_replace(inner, tagRegex, L"");
        inner = UnescapeHtmlEntities(inner);

        // Trim inner
        size_t first = inner.find_first_not_of(L" \t\r\n");
        size_t last = inner.find_last_not_of(L" \t\r\n");
        if (first != std::wstring::npos && last != std::wstring::npos) {
            inner = inner.substr(first, last - first + 1);
        }
        withLinks += L"[" + inner + L"](" + href + L")";
        lastPos = m.position(0) + m.length(0);
    }
    withLinks.append(wText, lastPos, wText.size() - lastPos);

    // 2. Replace <br>, </p>, </div>, </tr>, </li> with \r\n
    std::wregex brRegex(L"<(?:br|/p|/div|/tr|/li)[^>]*>", std::regex_constants::icase);
    withLinks = std::regex_replace(withLinks, brRegex, L"\r\n");

    // 3. Strip remaining HTML tags
    std::wregex tagRegex(L"<[^>]+>");
    withLinks = std::regex_replace(withLinks, tagRegex, L"");

    // 4. Unescape all remaining entities
    withLinks = UnescapeHtmlEntities(withLinks);

    // 5. Clean up excessive newlines
    std::wregex emptyLinesRegex(L"(\r?\n\\s*){2,}");
    withLinks = std::regex_replace(withLinks, emptyLinesRegex, L"\r\n");

    return withLinks;
}

std::wstring LinkExtractor::GetSmartClipboardText() {
    if (!OpenClipboard(NULL)) {
        return L"";
    }

    std::wstring result;
    static UINT uFormatHtml = RegisterClipboardFormatW(L"HTML Format");

    if (uFormatHtml != 0 && IsClipboardFormatAvailable(uFormatHtml)) {
        HANDLE hData = GetClipboardData(uFormatHtml);
        if (hData) {
            const char* pData = (const char*)GlobalLock(hData);
            if (pData) {
                size_t len = strlen(pData);
                std::string htmlStr(pData, len);
                GlobalUnlock(hData);

                std::wstring md = ConvertHtmlToMarkdown(htmlStr);
                if (md.find(L"](") != std::wstring::npos) {
                    result = md;
                }
            }
        }
    }

    if (result.empty() && IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
        if (hData) {
            const WCHAR* pText = (const WCHAR*)GlobalLock(hData);
            if (pText) {
                result = pText;
                GlobalUnlock(hData);
            }
        }
    }

    CloseClipboard();
    return result;
}

std::vector<ExtractedLink> LinkExtractor::ParseRawText(const std::wstring& rawText, const std::wstring& hostFilter) {
    std::vector<ExtractedLink> results;
    if (rawText.empty()) return results;

    std::wstring textToScan = rawText;
    if (textToScan.find(L"<a ") != std::wstring::npos || textToScan.find(L"<A ") != std::wstring::npos) {
        textToScan = ConvertHtmlToMarkdown(textToScan);
    }

    // Split text into host blocks if labeled like "Send: ... 1Fichier: ... Megaup: ..."
    // Common host prefixes
    struct HostSection {
        size_t pos;
        std::wstring name;
    };
    std::vector<HostSection> sections;

    auto findSections = [&](const std::wstring& prefix, const std::wstring& canonicalName) {
        size_t pos = 0;
        while ((pos = textToScan.find(prefix, pos)) != std::wstring::npos) {
            sections.push_back({ pos, canonicalName });
            pos += prefix.length();
        }
    };

    findSections(L"Send:", L"Send.now");
    findSections(L"Send.now:", L"Send.now");
    findSections(L"Sendcm:", L"Send.now");
    findSections(L"1Fichier:", L"1Fichier");
    findSections(L"1fichier:", L"1Fichier");
    findSections(L"Megaup:", L"Megaup");
    findSections(L"megaup:", L"Megaup");
    findSections(L"Gofile:", L"Gofile");
    findSections(L"PixelDrain:", L"PixelDrain");

    std::sort(sections.begin(), sections.end(), [](const HostSection& a, const HostSection& b) {
        return a.pos < b.pos;
    });

    auto getHostAtPos = [&](size_t pos) -> std::wstring {
        if (sections.empty()) return L"";
        std::wstring current = L"";
        for (const auto& sec : sections) {
            if (sec.pos <= pos) {
                current = sec.name;
            } else {
                break;
            }
        }
        return current;
    };

    // 1. Try Markdown links: [Label](URL) (Size)
    // Example: [Part.1](https://nswvault.com/.../1) (6 GB)
    std::wregex mdRegex(L"\\[([^\\]]+)\\]\\((https?://[^\\)\\s]+)\\)(?:\\s*\\(([0-9.]+\\s*[GMK]B)\\))?");
    auto mdBegin = std::wsregex_iterator(textToScan.begin(), textToScan.end(), mdRegex);
    auto mdEnd = std::wsregex_iterator();

    int partCounter = 1;
    for (auto it = mdBegin; it != mdEnd; ++it) {
        std::wsmatch match = *it;
        size_t matchPos = (size_t)match.position(0);
        std::wstring label = match[1].str();
        std::wstring url = UnescapeHtmlEntities(match[2].str());
        std::wstring size = match.size() > 3 && match[3].matched ? match[3].str() : L"";

        std::wstring host = getHostAtPos(matchPos);
        if (host.empty()) {
            if (url.find(L"send.now") != std::wstring::npos || url.find(L"send.cm") != std::wstring::npos) host = L"Send.now";
            else if (url.find(L"1fichier.com") != std::wstring::npos) host = L"1Fichier";
            else if (url.find(L"megaup.net") != std::wstring::npos) host = L"Megaup";
            else host = L"Direct";
        }

        // Extract part number from label (e.g. Part.1, Part 1, #1)
        int partIdx = partCounter++;
        std::wregex partNumRegex(L"(?:Part|part|[#])\\s*\\.?\\s*(\\d+)");
        std::wsmatch partMatch;
        if (std::regex_search(label, partMatch, partNumRegex)) {
            try {
                partIdx = std::stoi(partMatch[1].str());
            } catch (...) {}
        }

        ExtractedLink item;
        item.partIndex = partIdx;
        item.label = label;
        item.hostName = host;
        item.originalUrl = url;
        item.sizeStr = size;
        item.status = LinkStatus::Parsed;
        item.statusMessage = L"분석 대기";

        results.push_back(item);
    }

    // 2. If no markdown links were found, parse raw bare URLs line by line
    if (results.empty()) {
        std::wregex urlRegex(L"(https?://[^\\s<>'\"\\)]+)");
        auto urlBegin = std::wsregex_iterator(textToScan.begin(), textToScan.end(), urlRegex);
        auto urlEnd = std::wsregex_iterator();

        int counter = 1;
        for (auto it = urlBegin; it != urlEnd; ++it) {
            std::wsmatch match = *it;
            size_t matchPos = (size_t)match.position(0);
            std::wstring url = UnescapeHtmlEntities(match[1].str());

            std::wstring host = getHostAtPos(matchPos);
            if (host.empty()) {
                if (url.find(L"send.now") != std::wstring::npos || url.find(L"send.cm") != std::wstring::npos) host = L"Send.now";
                else if (url.find(L"1fichier.com") != std::wstring::npos) host = L"1Fichier";
                else if (url.find(L"megaup.net") != std::wstring::npos) host = L"Megaup";
                else host = L"Direct";
            }

            ExtractedLink item;
            item.partIndex = counter;
            item.label = L"Part " + std::to_wstring(counter);
            item.hostName = host;
            item.originalUrl = url;
            item.status = LinkStatus::Parsed;
            item.statusMessage = L"분석 대기";

            results.push_back(item);
            counter++;
        }
    }

    // Apply host filter if specified
    if (!hostFilter.empty() && hostFilter != L"All" && hostFilter != L"모든 호스트") {
        std::vector<ExtractedLink> filtered;
        for (const auto& item : results) {
            if (_wcsicmp(item.hostName.c_str(), hostFilter.c_str()) == 0 ||
                item.hostName.find(hostFilter) != std::wstring::npos) {
                filtered.push_back(item);
            }
        }
        if (!filtered.empty()) {
            return filtered;
        }
    }

    return results;
}

bool LinkExtractor::ResolveNswvault(
    const std::wstring& nswUrl,
    std::wstring& outTargetUrl,
    std::wstring& outSize,
    std::atomic<bool>& abortFlag
) {
    std::string html;
    if (!HttpEngine::DownloadBuffer(nswUrl, L"https://nswvault.com/", L"", html, abortFlag)) {
        return false;
    }

    // Extract <a id="dl-link" ... href="([^"]+)"
    std::regex linkRegex(R"(id=["']dl-link["'][^>]*href=["']([^"']+)["'])");
    std::smatch m;
    if (std::regex_search(html, m, linkRegex)) {
        std::string rawUrl = m[1].str();
        int sz = MultiByteToWideChar(CP_UTF8, 0, rawUrl.data(), (int)rawUrl.size(), NULL, 0);
        if (sz > 0) {
            std::wstring wUrl(sz, 0);
            MultiByteToWideChar(CP_UTF8, 0, rawUrl.data(), (int)rawUrl.size(), &wUrl[0], sz);
            outTargetUrl = UnescapeHtmlEntities(wUrl);
        }
    } else {
        // Fallback: check href=["']([^"']+)["'][^>]*id=["']dl-link["']
        std::regex altRegex(R"(href=["']([^"']+)["'][^>]*id=["']dl-link["'])");
        if (std::regex_search(html, m, altRegex)) {
            std::string rawUrl = m[1].str();
            int sz = MultiByteToWideChar(CP_UTF8, 0, rawUrl.data(), (int)rawUrl.size(), NULL, 0);
            if (sz > 0) {
                std::wstring wUrl(sz, 0);
                MultiByteToWideChar(CP_UTF8, 0, rawUrl.data(), (int)rawUrl.size(), &wUrl[0], sz);
                outTargetUrl = UnescapeHtmlEntities(wUrl);
            }
        }
    }

    // Extract size: e.g. <span class="rounded-full bg-brand-surface border border-brand-line px-2.5 py-1 text-xs font-semibold text-brand-text">\s*6 GB\s*</span>
    std::regex sizeRegex(R"(<span[^>]*class="[^"]*rounded-full[^"]*"[^>]*>\s*([0-9.]+\s*[GMK]B)\s*</span>)");
    if (std::regex_search(html, m, sizeRegex)) {
        std::string rawSize = m[1].str();
        int sz = MultiByteToWideChar(CP_UTF8, 0, rawSize.data(), (int)rawSize.size(), NULL, 0);
        if (sz > 0) {
            outSize.assign(sz, 0);
            MultiByteToWideChar(CP_UTF8, 0, rawSize.data(), (int)rawSize.size(), &outSize[0], sz);
        }
    }

    return !outTargetUrl.empty();
}

bool LinkExtractor::ResolveSendNow(
    const std::wstring& sendUrl,
    std::wstring& outDirectUrl,
    std::wstring& outFilename,
    int64_t& outFileSize,
    std::atomic<bool>& abortFlag
) {
    std::string html;
    if (!HttpEngine::DownloadBuffer(sendUrl, L"https://nswvault.com/", L"", html, abortFlag)) {
        return false;
    }

    // 1. Extract form fields: rand, id
    std::regex randRegex(R"(name=["']rand["']\s+value=["']([^"']+)["'])");
    std::regex idRegex(R"(name=["']id["']\s+value=["']([^"']+)["'])");
    std::smatch mRand, mId;

    std::string randVal, idVal;
    if (std::regex_search(html, mRand, randRegex)) {
        randVal = mRand[1].str();
    }
    if (std::regex_search(html, mId, idRegex)) {
        idVal = mId[1].str();
    }

    if (idVal.empty()) {
        // Extract id from sendUrl path
        size_t slash = sendUrl.find_last_of(L'/');
        if (slash != std::wstring::npos) {
            std::wstring idW = sendUrl.substr(slash + 1);
            int sz = WideCharToMultiByte(CP_UTF8, 0, idW.data(), (int)idW.size(), NULL, 0, NULL, NULL);
            if (sz > 0) {
                idVal.assign(sz, 0);
                WideCharToMultiByte(CP_UTF8, 0, idW.data(), (int)idW.size(), &idVal[0], sz, NULL, NULL);
            }
        }
    }

    if (randVal.empty() || idVal.empty()) {
        return false;
    }

    // Extract filename from HTML: e.g. <title>([^-<]+) or Fire Emblem[^\n<]+
    std::regex fnameRegex(R"((Fire[^<"\r\n]+?\.(?:zip|rar|7z|nup|nsp|xci)\.\d{3}))", std::regex_constants::icase);
    std::smatch mName;
    if (std::regex_search(html, mName, fnameRegex)) {
        std::string rawName = mName[1].str();
        int sz = MultiByteToWideChar(CP_UTF8, 0, rawName.data(), (int)rawName.size(), NULL, 0);
        if (sz > 0) {
            outFilename.assign(sz, 0);
            MultiByteToWideChar(CP_UTF8, 0, rawName.data(), (int)rawName.size(), &outFilename[0], sz);
            outFilename = HttpEngine::SanitizeFilename(outFilename);
        }
    }

    // 2. Send POST with WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW to capture 302 Location
    URL_COMPONENTS urlComp = { 0 };
    urlComp.dwStructSize = sizeof(urlComp);
    urlComp.dwHostNameLength = (DWORD)-1;
    urlComp.dwUrlPathLength = (DWORD)-1;
    urlComp.dwExtraInfoLength = (DWORD)-1;

    if (!WinHttpCrackUrl(sendUrl.c_str(), (DWORD)sendUrl.length(), 0, &urlComp)) {
        return false;
    }

    std::wstring host(urlComp.lpszHostName, urlComp.dwHostNameLength);
    std::wstring path = (urlComp.lpszUrlPath && urlComp.dwUrlPathLength > 0)
        ? std::wstring(urlComp.lpszUrlPath, urlComp.dwUrlPathLength)
        : L"/";

    HINTERNET hSession = WinHttpOpen(
        DEFAULT_USER_AGENT,
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0
    );
    if (!hSession) return false;
    WinHttpSetTimeouts(hSession, 8000, 10000, 10000, 20000);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), urlComp.nPort, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        return false;
    }

    DWORD flags = (urlComp.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hRequest = WinHttpOpenRequest(
        hConnect,
        L"POST",
        path.c_str(),
        NULL,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        flags
    );

    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        return false;
    }

    // Explicitly disallow automatic redirects so we capture the 302 Found direct file Location
    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));

    if (flags & WINHTTP_FLAG_SECURE) {
        DWORD secFlags = SECURITY_FLAG_IGNORE_UNKNOWN_CA |
                         SECURITY_FLAG_IGNORE_CERT_DATE_INVALID |
                         SECURITY_FLAG_IGNORE_CERT_CN_INVALID |
                         SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE;
        WinHttpSetOption(hRequest, WINHTTP_OPTION_SECURITY_FLAGS, &secFlags, sizeof(secFlags));
    }

    std::wstring headers = L"Content-Type: application/x-www-form-urlencoded\r\nReferer: " + sendUrl + L"\r\n";
    std::string postData = "op=download2&id=" + idVal + "&rand=" + randVal + "&referer=https%3A%2F%2Fnswvault.com%2F&method_free=";

    BOOL bSend = WinHttpSendRequest(
        hRequest,
        headers.c_str(),
        (DWORD)headers.length(),
        (LPVOID)postData.data(),
        (DWORD)postData.size(),
        (DWORD)postData.size(),
        0
    );

    bool ok = false;
    if (bSend && WinHttpReceiveResponse(hRequest, NULL)) {
        DWORD statusCode = 0;
        DWORD dwSize = sizeof(statusCode);
        WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &dwSize, WINHTTP_NO_HEADER_INDEX);

        if (statusCode == 302 || statusCode == 301 || statusCode == 303 || statusCode == 200) {
            DWORD locSize = 0;
            WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, NULL, &locSize, WINHTTP_NO_HEADER_INDEX);
            if (GetLastError() == ERROR_INSUFFICIENT_BUFFER && locSize > 0) {
                std::wstring location(locSize / sizeof(WCHAR), 0);
                if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, &location[0], &locSize, WINHTTP_NO_HEADER_INDEX)) {
                    while (!location.empty() && location.back() == L'\0') location.pop_back();
                    outDirectUrl = location;
                    ok = true;
                }
            }
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    if (ok && !outDirectUrl.empty()) {
        if (outFilename.empty()) {
            outFilename = HttpEngine::ExtractFilenameFromUrl(outDirectUrl);
        }
        return true;
    }

    return false;
}

bool LinkExtractor::Resolve1Fichier(
    const std::wstring& fUrl,
    std::wstring& outDirectUrl,
    std::wstring& outFilename,
    int64_t& outFileSize,
    std::atomic<bool>& abortFlag,
    std::function<void(int, const std::wstring&)> onWait
) {
    DebugLogLink(L"Resolve1Fichier", fUrl);
    // 직링(a-XX.1fichier.com/c...)이 이미 들어온 경우: 1회용 토큰이라 사전 조회(GET/POST)를 하면 안 된다.
    // 여기서 GET 한 번이면 토큰이 타서 실제 다운로드가 410 Gone으로 실패한다.
    // 직링을 그대로 반환하고, 파일명/크기는 다운로드 때 응답 헤더(Content-Disposition/Content-Length)에서 가져온다.
    if (fUrl.find(L"1fichier.com/c") != std::wstring::npos) {
        outDirectUrl = fUrl;
        outFilename = HttpEngine::ExtractFilenameFromUrl(fUrl);
        outFileSize = 0;
        return true;
    }

    // 1. Initial GET to retrieve page, filename, filesize, and establish session.
    // Capture the response cookies: 1fichier ties its free-download countdown to
    // the session cookie, so the POST must send the same cookies back.
    std::wstring pageCookies;
    std::string html;
    if (!HttpEngine::DownloadBuffer(fUrl, L"https://nswvault.com/", L"", html, abortFlag, L"", nullptr, &pageCookies)) {
        DebugLogLink(L"Resolve1Fichier GET-FAILED", fUrl);
        return false;
    }

    // Log if the fetched file page is a Cloudflare challenge (bot block).
    // Without this the log only shows the request URL and the cause stays invisible.
    if (html.find("Cloudflare") != std::string::npos ||
        html.find("cf-challenge") != std::string::npos ||
        html.find("turnstile") != std::string::npos ||
        html.find("Attention Required") != std::string::npos) {
        DebugLogLink(L"Resolve1Fichier CLOUDFLARE-BLOCKED", fUrl);
    }

    // Extract filename from <span class="tier-name">([^<]+)</span>
    std::regex nameRegex(R"(<span[^>]*class=["']tier-name["'][^>]*>([^<]+)</span>)", std::regex_constants::icase);
    std::smatch mName;
    if (std::regex_search(html, mName, nameRegex)) {
        std::string rawName = mName[1].str();
        int sz = MultiByteToWideChar(CP_UTF8, 0, rawName.data(), (int)rawName.size(), NULL, 0);
        if (sz > 0) {
            outFilename.assign(sz, 0);
            MultiByteToWideChar(CP_UTF8, 0, rawName.data(), (int)rawName.size(), &outFilename[0], sz);
            outFilename = HttpEngine::SanitizeFilename(outFilename);
        }
    }

    // Fallback: filename from <title> (1fichier file pages put the filename in the
    // title, e.g. "myfile.zip - 1fichier.com"). tier-name has stopped matching the
    // current page HTML, so without this the file saves as download.bin.
    if (outFilename.empty()) {
        std::regex titleRegex(R"(<title>\s*([^<]+?)\s*(?:-\s*1fichier\.com)?\s*</title>)", std::regex_constants::icase);
        std::smatch mTitle;
        if (std::regex_search(html, mTitle, titleRegex)) {
            std::string rawTitle = mTitle[1].str();
            // Skip the generic homepage title (no file on that page).
            if (rawTitle.find("Cloud Storage") == std::string::npos &&
                rawTitle.find("1fichier.com") == std::string::npos) {
                int sz = MultiByteToWideChar(CP_UTF8, 0, rawTitle.data(), (int)rawTitle.size(), NULL, 0);
                if (sz > 0) {
                    outFilename.assign(sz, 0);
                    MultiByteToWideChar(CP_UTF8, 0, rawTitle.data(), (int)rawTitle.size(), &outFilename[0], sz);
                    outFilename = HttpEngine::SanitizeFilename(outFilename);
                }
            }
        }
    }

    // Log the extracted filename (empty = extraction failed; the file will fall back
    // to download.bin). This makes the cause visible in easydownload-debug.log.
    if (!outFilename.empty()) {
        DebugLogLink(L"Resolve1Fichier FILENAME", outFilename);
    } else {
        DebugLogLink(L"Resolve1Fichier FILENAME-EMPTY", fUrl);
    }

    // Extract size from <span class="tier-feat">([^<]+)</span>
    std::regex sizeRegex(R"(<span[^>]*class=["']tier-feat["'][^>]*>([0-9.]+)\s*([GMK]?B)</span>)", std::regex_constants::icase);
    std::smatch mSize;
    if (std::regex_search(html, mSize, sizeRegex)) {
        try {
            double val = std::stod(mSize[1].str());
            std::string unit = mSize[2].str();
            for (auto& c : unit) c = (char)toupper(c);
            if (unit.find("GB") != std::string::npos) {
                outFileSize = (int64_t)(val * 1024.0 * 1024.0 * 1024.0);
            } else if (unit.find("MB") != std::string::npos) {
                outFileSize = (int64_t)(val * 1024.0 * 1024.0);
            } else if (unit.find("KB") != std::string::npos) {
                outFileSize = (int64_t)(val * 1024.0);
            } else {
                outFileSize = (int64_t)val;
            }
        } catch (...) {}
    }

    // 1fichier free tier shows a countdown (var ct = 60;) before the "Free download"
    // button becomes active. POSTing before the countdown ends returns a page with
    // no direct link (FAILED-no-direct-link). Wait it out like a browser would.
    {
        std::regex ctRegex(R"(var\s+ct\s*=\s*([0-9]+)\s*;)", std::regex_constants::icase);
        std::smatch mCt;
        if (std::regex_search(html, mCt, ctRegex)) {
            try {
                int waitSec = std::stoi(mCt[1].str());
                if (waitSec > 0 && waitSec <= 300) {
                    DebugLogLink(L"Resolve1Fichier WAIT-TIMER", std::to_wstring(waitSec) + L"s");
                    for (int i = 0; i < waitSec; ++i) {
                        if (abortFlag.load()) return false;
                        if (onWait) onWait(waitSec - i, L"카운트다운");
                        std::this_thread::sleep_for(std::chrono::seconds(1));
                    }
                }
            } catch (...) {}
        }
    }

    // 2. Send POST with submit=Free download to trigger direct link generation.
    // Use HttpEngine::PostBuffer with the GET session cookies: the countdown is tied
    // to that session, so a cookie-less POST starts a fresh session whose countdown
    // never elapsed (FAILED-no-direct-link even after waiting).
    // 1fichier free tier also imposes a cooldown ("wait N minutes") between free
    // downloads from the same IP. When the POST returns that, WAIT it out here and
    // re-POST instead of giving up and opening the browser for a manual click.
    std::regex directRegex(R"((https?://[a-z]-[0-9]+\.1fichier\.com/[a-zA-Z0-9_-]+))", std::regex_constants::icase);
    std::regex waitRegex(R"(wait\s+([0-9]+)\s*minutes)", std::regex_constants::icase);
    std::string postData = "submit=Free+download&dl_no_ssl=on";
    for (int attempt = 0; attempt < 3; ++attempt) {
        std::string postHtml;
        if (!HttpEngine::PostBuffer(fUrl, fUrl, pageCookies, postData, L"application/x-www-form-urlencoded", postHtml, abortFlag)) {
            DebugLogLink(L"Resolve1Fichier POST-FAILED", fUrl);
            return false;
        }

        // Search for direct download link: e.g. https://a-XX.1fichier.com/cXXXXX
        std::smatch mDirect;
        if (std::regex_search(postHtml, mDirect, directRegex)) {
            std::string rawLink = mDirect[1].str();
            int sz = MultiByteToWideChar(CP_UTF8, 0, rawLink.data(), (int)rawLink.size(), NULL, 0);
            if (sz > 0) {
                outDirectUrl.assign(sz, 0);
                MultiByteToWideChar(CP_UTF8, 0, rawLink.data(), (int)rawLink.size(), &outDirectUrl[0], sz);

                // CRITICAL: Do NOT query outDirectUrl with QueryUrlInfo!
                // 1fichier free-tier direct links are strict one-time access tokens.
                // Any prior HEAD/GET probe burns the token immediately, resulting in 410 Gone on actual download!
                DebugLogLink(L"Resolve1Fichier DIRECT-LINK-FOUND", outDirectUrl);
                return true;
            }
        }

        // Cooldown: "wait N minutes" between free downloads. Sleep it out
        // (abort-aware, capped at 10 min per wait) and re-POST.
        std::smatch mWait;
        if (std::regex_search(postHtml, mWait, waitRegex) || std::regex_search(html, mWait, waitRegex)) {
            int waitMin = 0;
            try { waitMin = std::stoi(mWait[1].str()); } catch (...) {}
            if (waitMin <= 0) waitMin = 1;
            if (waitMin > 10) waitMin = 10;
            DebugLogLink(L"Resolve1Fichier WAIT-COOLDOWN", std::to_wstring(waitMin) + L"min, retrying");
            int totalWaitSec = waitMin * 60;
            for (int i = 0; i < totalWaitSec; ++i) {
                if (abortFlag.load()) return false;
                if (onWait) onWait(totalWaitSec - i, L"쿨다운");
                std::this_thread::sleep_for(std::chrono::seconds(1));
            }
            continue;
        }

        break;
    }

    DebugLogLink(L"Resolve1Fichier FAILED-no-direct-link", fUrl);
    return false;
}

bool LinkExtractor::ResolveMegaup(
    const std::wstring& megaUrl,
    std::wstring& outDirectUrl,
    std::wstring& outFilename,
    int64_t& outFileSize,
    bool& outNeedsHuman,
    std::atomic<bool>& abortFlag
) {
    outDirectUrl = megaUrl;
    outNeedsHuman = true;

    // Extract filename from URL path if available
    outFilename = HttpEngine::ExtractFilenameFromUrl(megaUrl);
    if (outFilename.empty()) {
        size_t slash = megaUrl.find_last_of(L'/');
        if (slash != std::wstring::npos) {
            outFilename = megaUrl.substr(slash + 1);
        }
    }

    // Try downloading the landing page to parse friendly title/filesize
    std::string html;
    if (HttpEngine::DownloadBuffer(megaUrl, L"https://nswvault.com/", L"", html, abortFlag)) {
        std::regex titleRegex(R"(<title>Download\s+(.*?)\s+-\s+MegaUp</title>)", std::regex_constants::icase);
        std::smatch mTitle;
        if (std::regex_search(html, mTitle, titleRegex)) {
            std::string rawName = mTitle[1].str();
            int sz = MultiByteToWideChar(CP_UTF8, 0, rawName.data(), (int)rawName.size(), NULL, 0);
            if (sz > 0) {
                std::wstring wName(sz, 0);
                MultiByteToWideChar(CP_UTF8, 0, rawName.data(), (int)rawName.size(), &wName[0], sz);
                outFilename = HttpEngine::SanitizeFilename(wName);
            }
        }
    }

    return true;
}

bool LinkExtractor::ResolveLink(ExtractedLink& link, std::atomic<bool>& abortFlag,
    std::function<void(int, const std::wstring&)> onWait) {
    DebugLogLink(L"ResolveLink", link.originalUrl);
    link.status = LinkStatus::Resolving;
    link.statusMessage = L"분석 중...";

    std::wstring targetUrl = link.originalUrl;

    // Step 1: Resolve nswvault redirect if applicable
    if (targetUrl.find(L"nswvault.com") != std::wstring::npos && targetUrl.find(L"/download/") != std::wstring::npos) {
        std::wstring intermediateUrl;
        std::wstring sizeFromPage;
        if (ResolveNswvault(targetUrl, intermediateUrl, sizeFromPage, abortFlag)) {
            targetUrl = intermediateUrl;
            if (link.sizeStr.empty() && !sizeFromPage.empty()) {
                link.sizeStr = sizeFromPage;
            }
        } else {
            link.status = LinkStatus::Failed;
            link.statusMessage = L"nswvault 다운로드 링크 추출 실패";
            return false;
        }
    }

    // Determine host from targetUrl
    if (targetUrl.find(L"send.now") != std::wstring::npos || targetUrl.find(L"send.cm") != std::wstring::npos) {
        link.hostName = L"Send.now";
    } else if (targetUrl.find(L"1fichier.com") != std::wstring::npos) {
        link.hostName = L"1Fichier";
    } else if (targetUrl.find(L"megaup.net") != std::wstring::npos) {
        link.hostName = L"Megaup";
    }

    // Step 2: Host-specific Resolution
    if (link.hostName == L"Send.now") {
        std::wstring directUrl;
        std::wstring filename;
        int64_t fileSize = 0;
        if (ResolveSendNow(targetUrl, directUrl, filename, fileSize, abortFlag)) {
            link.directUrl = directUrl;
            if (!filename.empty()) link.filename = filename;
            if (fileSize > 0) link.fileSize = fileSize;
            link.status = LinkStatus::Resolved;
            link.statusMessage = L"직링크 준비 완료 (초고속 CDN)";
            return true;
        } else {
            link.directUrl = targetUrl;
            link.filename = HttpEngine::ExtractFilenameFromUrl(targetUrl);
            link.status = LinkStatus::Resolved;
            link.statusMessage = L"Send.now 링크 준비 완료";
            return true;
        }
    } else if (link.hostName == L"1Fichier") {
        std::wstring directUrl;
        std::wstring filename;
        int64_t fileSize = 0;
        if (Resolve1Fichier(targetUrl, directUrl, filename, fileSize, abortFlag, onWait)) {
            link.directUrl = directUrl;
            if (!filename.empty()) link.filename = filename;
            if (fileSize > 0) link.fileSize = fileSize;
            link.status = LinkStatus::Resolved;
            link.statusMessage = L"직링크 준비 완료 (1Fichier 초고속)";
            return true;
        } else {
            if (directUrl.rfind(L"WAIT:", 0) == 0) {
                std::wstring mins = directUrl.substr(5);
                link.directUrl = targetUrl;
                if (!filename.empty()) link.filename = filename;
                else link.filename = HttpEngine::ExtractFilenameFromUrl(targetUrl);
                link.status = LinkStatus::Failed;
                link.statusMessage = L"1Fichier 무료 다운로드 쿨다운: " + mins + L"분 대기 필요 (IP 변경 또는 대기)";
                return false;
            }
            link.directUrl = targetUrl;
            if (!filename.empty()) link.filename = filename;
            else link.filename = HttpEngine::ExtractFilenameFromUrl(targetUrl);
            link.status = LinkStatus::Failed;
            link.statusMessage = L"1Fichier 직링크 발급 실패 (대기 시간 또는 링크 만료)";
            return false;
        }
    } else if (link.hostName == L"Megaup") {
        std::wstring directUrl;
        std::wstring filename;
        int64_t fileSize = 0;
        bool needsHuman = false;
        ResolveMegaup(targetUrl, directUrl, filename, fileSize, needsHuman, abortFlag);
        link.directUrl = directUrl;
        if (!filename.empty()) link.filename = filename;
        if (needsHuman) {
            link.status = LinkStatus::NeedsHumanVerification;
            link.statusMessage = L"⚠️ 인간 확인 필요 (더블클릭하여 브라우저 열기)";
        } else {
            link.status = LinkStatus::Resolved;
            link.statusMessage = L"Megaup 링크 준비 완료";
        }
        return true;
    }

    // Step 3: For other direct hosts
    link.directUrl = targetUrl;
    link.filename = HttpEngine::ExtractFilenameFromUrl(targetUrl);
    link.status = LinkStatus::Resolved;
    link.statusMessage = L"추출 완료";
    return true;
}

} // namespace EasyDownload
