#include "Jav123Extractor.h"
#include "HttpEngine.h"
#include <algorithm>
#include <cctype>
#include <string>
#include <windows.h>

namespace EasyDownload {

static std::wstring Utf8ToWide123(const std::string& str) {
    if (str.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), NULL, 0);
    if (size <= 0) return L"";
    std::wstring out(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), &out[0], size);
    return out;
}

static std::string ReplaceAllStr(std::string s, const std::string& from, const std::string& to) {
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.length(), to);
        pos += to.length();
    }
    return s;
}

static std::string ExtractJsonField(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t kPos = json.find(needle);
    if (kPos == std::string::npos) return "";
    size_t colon = json.find(':', kPos + needle.length());
    if (colon == std::string::npos) return "";
    size_t qStart = json.find('\"', colon + 1);
    if (qStart == std::string::npos) return "";

    std::string out;
    bool esc = false;
    for (size_t i = qStart + 1; i < json.length(); ++i) {
        char c = json[i];
        if (esc) {
            if (c == '/') out.push_back('/');
            else if (c == '\\') out.push_back('\\');
            else if (c == '\"') out.push_back('\"');
            else if (c == 'n') out.push_back('\n');
            else if (c == 'r') out.push_back('\r');
            else if (c == 't') out.push_back('\t');
            else out.push_back(c);
            esc = false;
        } else if (c == '\\') {
            esc = true;
        } else if (c == '\"') {
            break;
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool Jav123Extractor::IsSupported(const std::wstring& url) {
    if (url.empty()) return false;
    std::wstring lower = url;
    for (auto& ch : lower) ch = (wchar_t)towlower(ch);
    bool is123av = (lower.find(L"123av.com/") != std::wstring::npos ||
                    lower.find(L"123av.me/") != std::wstring::npos ||
                    lower.find(L"123av.ws/") != std::wstring::npos);
    return is123av && (lower.find(L"/v/") != std::wstring::npos);
}

bool Jav123Extractor::ExtractStream(
    const std::wstring& pageUrl,
    std::wstring& outStreamUrl,
    std::wstring& outTitle,
    std::wstring& outReferer,
    std::atomic<bool>& abortFlag
) {
    outStreamUrl.clear();
    outTitle.clear();
    outReferer.clear();

    std::string html;
    if (!HttpEngine::DownloadBuffer(pageUrl, pageUrl, L"", html, abortFlag) || html.empty()) {
        return false;
    }
    if (abortFlag) return false;

    // 1. Extract and clean title from <title>...</title>
    size_t tStart = html.find("<title>");
    size_t tEnd = (tStart != std::string::npos) ? html.find("</title>", tStart + 7) : std::string::npos;
    if (tStart != std::string::npos && tEnd != std::string::npos && tEnd > tStart + 7) {
        std::wstring rawTitle = Utf8ToWide123(html.substr(tStart + 7, tEnd - (tStart + 7)));
        // Strip trailing " — 123AV" or " - 123AV"
        size_t pos123 = rawTitle.rfind(L"123AV");
        if (pos123 != std::wstring::npos && pos123 + 5 >= rawTitle.length() - 2) {
            size_t cut = pos123;
            while (cut > 0 && (rawTitle[cut - 1] == L' ' || rawTitle[cut - 1] == L'-' ||
                               rawTitle[cut - 1] == L'|' || rawTitle[cut - 1] == L'\u2014' ||
                               rawTitle[cut - 1] == L'\u2013')) {
                --cut;
            }
            rawTitle = rawTitle.substr(0, cut);
        }
        outTitle = HttpEngine::SanitizeFilename(rawTitle, 80);
    }

    // 2. Locate embed URL inside x-data="player(JSON.parse('...'))"
    // e.g. \u0022url\u0022:\u0022https:\/\/sadie-shop.site\/e\/J2DMXRN2?poster=...\u0022
    std::string embedUrl;
    size_t playerPos = html.find("x-data=\"player(");
    if (playerPos == std::string::npos) {
        playerPos = html.find("JSON.parse('");
    }
    if (playerPos != std::string::npos) {
        size_t sliceEnd = (std::min)(html.length(), playerPos + 8192);
        std::string snippet = html.substr(playerPos, sliceEnd - playerPos);
        snippet = ReplaceAllStr(snippet, "\\u0022", "\"");
        snippet = ReplaceAllStr(snippet, "\\u0026", "&");
        snippet = ReplaceAllStr(snippet, "\\\\/", "/");
        snippet = ReplaceAllStr(snippet, "\\/", "/");

        size_t urlPos = snippet.find("\"url\":\"https://");
        if (urlPos == std::string::npos) {
            urlPos = snippet.find("\"url\":\"http://");
        }
        if (urlPos != std::string::npos) {
            size_t valStart = urlPos + 7;
            size_t valEnd = snippet.find('\"', valStart);
            if (valEnd != std::string::npos && valEnd > valStart) {
                embedUrl = snippet.substr(valStart, valEnd - valStart);
            }
        }
    }

    if (embedUrl.empty()) {
        return false;
    }

    // 3. Parse embed origin, /e/<hashId>, and query string to call /stream?id=<hashId>[&query]
    size_t schemeEnd = embedUrl.find("://");
    if (schemeEnd == std::string::npos) return false;
    size_t pathStart = embedUrl.find('/', schemeEnd + 3);
    if (pathStart == std::string::npos) return false;

    std::string embedOrigin = embedUrl.substr(0, pathStart);
    size_t qPos = embedUrl.find('?', pathStart);
    std::string embedPath = (qPos != std::string::npos)
        ? embedUrl.substr(pathStart, qPos - pathStart)
        : embedUrl.substr(pathStart);
    std::string embedQuery = (qPos != std::string::npos) ? embedUrl.substr(qPos + 1) : "";

    size_t ePos = embedPath.find("/e/");
    if (ePos == std::string::npos) return false;
    std::string hashId = embedPath.substr(ePos + 3);
    size_t nextSlash = hashId.find('/');
    if (nextSlash != std::string::npos) {
        hashId = hashId.substr(0, nextSlash);
    }
    if (hashId.empty()) return false;

    std::string streamApiUrl = embedOrigin + "/stream?id=" + hashId;
    if (!embedQuery.empty()) {
        streamApiUrl += "&" + embedQuery;
    }

    std::wstring embedUrlW = Utf8ToWide123(embedUrl);
    std::wstring streamApiUrlW = Utf8ToWide123(streamApiUrl);
    std::string streamJson;
    if (!HttpEngine::DownloadBuffer(streamApiUrlW, embedUrlW, L"", streamJson, abortFlag) || streamJson.empty()) {
        return false;
    }

    std::string m3u8Url = ExtractJsonField(streamJson, "stream");
    if (m3u8Url.empty()) {
        return false;
    }

    outStreamUrl = Utf8ToWide123(m3u8Url);
    outReferer = Utf8ToWide123(embedOrigin + "/");
    return true;
}

} // namespace EasyDownload
