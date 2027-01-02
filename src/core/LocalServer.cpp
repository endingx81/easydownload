#include "LocalServer.h"
#include "HlsDownloader.h"
#include "DpiBypassManager.h"
#include "Settings.h"
#include <sstream>
#include <vector>
#include <iostream>
#include <fstream>
#include <map>
#include <mutex>

namespace EasyDownload {

static void DebugLogLocal(const std::string& tag, const std::string& msg) {
    WCHAR tmpPath[MAX_PATH] = { 0 };
    GetTempPathW(MAX_PATH, tmpPath);
    std::wstring logPath = std::wstring(tmpPath) + L"easydownload-debug.log";
    std::ofstream out(logPath, std::ios::app);
    if (!out) return;
    SYSTEMTIME st = { 0 };
    GetLocalTime(&st);
    out << "[" << st.wHour << ":" << st.wMinute << ":" << st.wSecond << "] "
        << tag << " " << msg << "\n";
    out.flush();
}

static std::wstring Utf8ToWide(const std::string& str) {
    if (str.empty()) return L"";
    int sizeNeeded = MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), NULL, 0);
    if (sizeNeeded <= 0) return L"";
    std::wstring result(sizeNeeded, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), &result[0], sizeNeeded);
    return result;
}

// Case-insensitive header lookup in a raw HTTP request string.
static std::string GetHeaderValue(const std::string& request, const std::string& name) {
    std::string lowerReq = request;
    std::string lowerName = name;
    for (char& ch : lowerReq) ch = (char)tolower((unsigned char)ch);
    for (char& ch : lowerName) ch = (char)tolower((unsigned char)ch);
    std::string key = lowerName + ":";
    size_t pos = lowerReq.find(key);
    if (pos == std::string::npos) return "";
    size_t valStart = pos + key.length();
    while (valStart < request.size() && (request[valStart] == ' ' || request[valStart] == '\t')) ++valStart;
    size_t valEnd = request.find("\r\n", valStart);
    if (valEnd == std::string::npos) valEnd = request.size();
    return request.substr(valStart, valEnd - valStart);
}

static std::wstring ExtractJsonString(const std::string& json, const std::string& key) {
    std::string needle = "\"" + key + "\"";
    size_t kPos = json.find(needle);
    if (kPos == std::string::npos) return L"";

    size_t colon = json.find(':', kPos + needle.length());
    if (colon == std::string::npos) return L"";

    size_t quoteStart = json.find('\"', colon + 1);
    if (quoteStart == std::string::npos) return L"";

    std::wstring result;
    std::string utf8Chunk;
    bool escaped = false;

    auto flushUtf8 = [&]() {
        if (!utf8Chunk.empty()) {
            result += Utf8ToWide(utf8Chunk);
            utf8Chunk.clear();
        }
    };

    for (size_t i = quoteStart + 1; i < json.length(); ++i) {
        char c = json[i];
        if (escaped) {
            if (c == 'n') { utf8Chunk += '\n'; }
            else if (c == 'r') { utf8Chunk += '\r'; }
            else if (c == 't') { utf8Chunk += '\t'; }
            else if (c == 'u' && i + 4 < json.length()) {
                flushUtf8();
                std::string hexStr = json.substr(i + 1, 4);
                try {
                    wchar_t codePoint = (wchar_t)std::stoul(hexStr, nullptr, 16);
                    result.push_back(codePoint);
                    i += 4;
                } catch (...) {
                    utf8Chunk += 'u';
                }
            } else {
                utf8Chunk += c;
            }
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '\"') {
            break;
        } else {
            utf8Chunk += c;
        }
    }
    flushUtf8();
    return result;
}

LocalServer& LocalServer::Instance() {
    static LocalServer s_instance;
    return s_instance;
}

LocalServer::LocalServer() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
}

LocalServer::~LocalServer() {
    Stop();
    WSACleanup();
}

bool LocalServer::Start(int port) {
    if (m_running) return true;

    m_port = port;
    m_listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_listenSock == INVALID_SOCKET) return false;

    // Set SO_REUSEADDR
    int opt = 1;
    setsockopt(m_listenSock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    sockaddr_in addr = { 0 };
    addr.sin_family = AF_INET;
    addr.sin_port = htons((u_short)m_port);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    if (bind(m_listenSock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        closesocket(m_listenSock);
        m_listenSock = INVALID_SOCKET;
        return false;
    }

    if (listen(m_listenSock, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(m_listenSock);
        m_listenSock = INVALID_SOCKET;
        return false;
    }

    m_running = true;
    m_serverThread = std::thread(&LocalServer::ServerLoop, this);
    return true;
}

void LocalServer::Stop() {
    if (!m_running) return;
    m_running = false;

    if (m_listenSock != INVALID_SOCKET) {
        closesocket(m_listenSock);
        m_listenSock = INVALID_SOCKET;
    }

    if (m_serverThread.joinable()) {
        m_serverThread.join();
    }
}

void LocalServer::ServerLoop() {
    while (m_running) {
        sockaddr_in clientAddr = { 0 };
        int clientLen = sizeof(clientAddr);
        SOCKET clientSock = accept(m_listenSock, (sockaddr*)&clientAddr, &clientLen);

        if (clientSock == INVALID_SOCKET) {
            if (!m_running) break;
            continue;
        }

        std::thread([this, clientSock]() {
            HandleClient(clientSock);
        }).detach();
    }
}

void LocalServer::HandleClient(SOCKET clientSock) {
    DWORD timeout = 3000;
    setsockopt(clientSock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout));

    std::string request;
    char chunk[4096];
    size_t bodyPos = std::string::npos;
    size_t contentLength = 0;
    bool headerParsed = false;

    while (true) {
        int bytes = recv(clientSock, chunk, sizeof(chunk), 0);
        if (bytes <= 0) break;
        request.append(chunk, bytes);

        if (!headerParsed) {
            bodyPos = request.find("\r\n\r\n");
            if (bodyPos != std::string::npos) {
                headerParsed = true;
                // Parse Content-Length
                std::string lowerReq = request;
                for (auto& c : lowerReq) c = (char)tolower((unsigned char)c);
                size_t clPos = lowerReq.find("content-length:");
                if (clPos != std::string::npos && clPos < bodyPos) {
                    size_t numStart = lowerReq.find_first_not_of(" \t", clPos + 15);
                    size_t numEnd = lowerReq.find("\r\n", numStart);
                    if (numStart != std::string::npos && numEnd != std::string::npos) {
                        try {
                            contentLength = std::stoul(lowerReq.substr(numStart, numEnd - numStart));
                        } catch (...) {}
                    }
                }
            }
        }

        if (headerParsed) {
            size_t currentBodyLen = request.length() - (bodyPos + 4);
            if (currentBodyLen >= contentLength) {
                break; // Full body received!
            }
        }
    }

    if (!request.empty()) {
        std::string line;
        std::istringstream stream(request);
        std::getline(stream, line);

        // CORS preflight or response header
        std::string corsHeaders =
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Private-Network: true\r\n"
            "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
            "Access-Control-Allow-Headers: Content-Type, Authorization, X-Video-Url, X-Segment-Index\r\n";

        if (line.rfind("OPTIONS", 0) == 0) {
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders + "Content-Length: 0\r\n\r\n";
            send(clientSock, res.data(), (int)res.size(), 0);
        } else if (line.find("POST /exit") != std::string::npos) {
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders + "Content-Length: 0\r\n\r\n";
            send(clientSock, res.data(), (int)res.size(), 0);
            closesocket(clientSock);
            std::thread([]() {
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                ExitProcess(0);
            }).detach();
            return;
        } else if (line.find("GET /ping") != std::string::npos || line.find("GET /status") != std::string::npos) {
            bool dpiRunning = DpiBypassManager::Instance().IsRunning();
            int dpiMode = Settings::Instance().GetDpiBypassMode();
            std::string json = "{\"status\":\"ok\",\"app\":\"EasyDownload\",\"version\":\"1.8.31\",\"dpi_running\":" +
                               std::string(dpiRunning ? "true" : "false") +
                               ",\"dpi_mode\":" + std::to_string(dpiMode) +
                               ",\"doh_configured\":" + std::string(DpiBypassManager::IsChromeDohConfigured() ? "true" : "false") + "}";
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders +
                              "Content-Type: application/json\r\n"
                              "Content-Length: " + std::to_string(json.length()) + "\r\n\r\n" + json;
            send(clientSock, res.data(), (int)res.size(), 0);
        } else if (line.find("POST /download") != std::string::npos) {
            bodyPos = request.find("\r\n\r\n");
            std::string body = (bodyPos != std::string::npos) ? (contentLength > 0 ? request.substr(bodyPos + 4, contentLength) : request.substr(bodyPos + 4)) : "";

            DownloadRequest req;
            req.url = ExtractJsonString(body, "url");
            req.originalUrl = ExtractJsonString(body, "originalUrl");
            if (req.originalUrl.empty()) req.originalUrl = req.url;
            req.pageUrl = ExtractJsonString(body, "pageUrl");
            req.filename = ExtractJsonString(body, "filename");
            req.referer = ExtractJsonString(body, "referer");
            req.cookies = ExtractJsonString(body, "cookies");
            req.userAgent = ExtractJsonString(body, "userAgent");
            req.isVideo = (body.find("\"isVideo\":true") != std::string::npos);
            req.isAudioOnly = (body.find("\"isAudioOnly\":true") != std::string::npos ||
                               body.find("\"isAudioOnly\":\"true\"") != std::string::npos);
            req.audioFormat = ExtractJsonString(body, "audioFormat");
            req.group = ExtractJsonString(body, "group");

            if (!req.url.empty() && m_onDownloadRequest) {
                m_onDownloadRequest(req);
            }

            std::string json = "{\"status\":\"ok\",\"message\":\"Download queued\"}";
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders +
                              "Content-Type: application/json\r\n"
                              "Content-Length: " + std::to_string(json.length()) + "\r\n\r\n" + json;
            send(clientSock, res.data(), (int)res.size(), 0);
        } else if (line.find("POST /video") != std::string::npos) {
            bodyPos = request.find("\r\n\r\n");
            std::string body = (bodyPos != std::string::npos) ? (contentLength > 0 ? request.substr(bodyPos + 4, contentLength) : request.substr(bodyPos + 4)) : "";

            VideoDetectedInfo info;
            info.pageUrl = ExtractJsonString(body, "pageUrl");
            info.videoUrl = ExtractJsonString(body, "videoUrl");
            info.title = ExtractJsonString(body, "title");
            info.type = ExtractJsonString(body, "type");
            info.referer = ExtractJsonString(body, "referer");
            if (info.referer.empty()) info.referer = info.pageUrl;
            info.cookies = ExtractJsonString(body, "cookies");
            info.isAudioOnly = (body.find("\"isAudioOnly\":true") != std::string::npos ||
                                body.find("\"isAudioOnly\":\"true\"") != std::string::npos);
            info.audioFormat = ExtractJsonString(body, "audioFormat");
            info.playlistContent = ExtractJsonString(body, "playlistContent");
            info.playlistBaseUrl = ExtractJsonString(body, "playlistBaseUrl");
            if (info.audioFormat.empty()) {
                info.audioFormat = L"mp3";
            }

            if (!info.videoUrl.empty() && m_onVideoDetected) {
                m_onVideoDetected(info);
            }

            std::string json = "{\"status\":\"ok\",\"message\":\"Video stream detected\"}";
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders +
                              "Content-Type: application/json\r\n"
                              "Content-Length: " + std::to_string(json.length()) + "\r\n\r\n" + json;
            send(clientSock, res.data(), (int)res.size(), 0);
        } else if (line.find("POST /hls-wanted") != std::string::npos) {
            // Extension asks where to start sending segments so a resume
            // skips the already-cached prefix instead of re-sending it.
            bodyPos = request.find("\r\n\r\n");
            std::string body = (bodyPos != std::string::npos) ? (contentLength > 0 ? request.substr(bodyPos + 4, contentLength) : request.substr(bodyPos + 4)) : "";
            std::wstring videoUrlW = ExtractJsonString(body, "videoUrl");
            int wanted = videoUrlW.empty() ? -1 : HlsSegmentBridge::Instance().GetWantedIndex(videoUrlW);
            std::string json = "{\"status\":\"ok\",\"wanted\":" + std::to_string(wanted) + "}";
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders +
                              "Content-Type: application/json\r\n"
                              "Content-Length: " + std::to_string(json.length()) + "\r\n\r\n" + json;
            send(clientSock, res.data(), (int)res.size(), 0);
        } else if (line.find("POST /hls-segment") != std::string::npos) {
            // One HLS segment, fetched by the browser extension (the
            // edge 403s any non-browser fetch). Binary body; the video
            // URL and segment index arrive in headers.
            bodyPos = request.find("\r\n\r\n");
            std::string body = (bodyPos != std::string::npos) ? (contentLength > 0 ? request.substr(bodyPos + 4, contentLength) : request.substr(bodyPos + 4)) : "";
            std::string videoUrlA = GetHeaderValue(request, "X-Video-Url");
            std::string idxA = GetHeaderValue(request, "X-Segment-Index");
            int segIndex = -1;
            try { segIndex = std::stoi(idxA); } catch (...) {}
            if (!videoUrlA.empty() && segIndex >= 0 && !body.empty()) {
                // Periodic receive count so a stalled bridge is diagnosable
                // from the log (previously only idx<3 was logged).
                static std::mutex segCountMutex;
                static std::map<std::string, int> segCounts;
                int recvCount = 0;
                {
                    std::lock_guard<std::mutex> lk(segCountMutex);
                    recvCount = ++segCounts[videoUrlA];
                }
                if (segIndex < 3 || recvCount % 100 == 0) {
                    DebugLogLocal("HLS-SEGMENT", "idx=" + std::to_string(segIndex) +
                                  " bytes=" + std::to_string(body.size()) +
                                  " recv=" + std::to_string(recvCount));
                }
                std::wstring videoUrlW(videoUrlA.begin(), videoUrlA.end());
                if (!HlsSegmentBridge::Instance().DepositSegment(videoUrlW, segIndex, body)) {
                    // Buffer full and no consumer drained it: tell the
                    // extension to retry instead of dropping the segment.
                    DebugLogLocal("HLS-SEGMENT-FULL", "idx=" + std::to_string(segIndex) +
                                  " recv=" + std::to_string(recvCount));
                    std::string res503 = "HTTP/1.1 503 Service Unavailable\r\n" + corsHeaders +
                                         "Content-Length: 0\r\n\r\n";
                    send(clientSock, res503.data(), (int)res503.size(), 0);
                    closesocket(clientSock);
                    return;
                }
            } else {
                DebugLogLocal("HLS-SEGMENT-BAD", "idx=" + idxA + " bytes=" + std::to_string(body.size()));
            }
            std::string json = "{\"status\":\"ok\"}";
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders +
                              "Content-Type: application/json\r\n"
                              "Content-Length: " + std::to_string(json.length()) + "\r\n\r\n" + json;
            send(clientSock, res.data(), (int)res.size(), 0);
        } else if (line.find("POST /bridge-log") != std::string::npos) {
            bodyPos = request.find("\r\n\r\n");
            std::string body = (bodyPos != std::string::npos) ? (contentLength > 0 ? request.substr(bodyPos + 4, contentLength) : request.substr(bodyPos + 4)) : "";
            DebugLogLocal("BRIDGE", body);
            std::string json = "{\"status\":\"ok\"}";
            std::string res = "HTTP/1.1 200 OK\r\n" + corsHeaders +
                              "Content-Type: application/json\r\n"
                              "Content-Length: " + std::to_string(json.length()) + "\r\n\r\n" + json;
            send(clientSock, res.data(), (int)res.size(), 0);
        } else {
            std::string res = "HTTP/1.1 404 Not Found\r\n" + corsHeaders + "Content-Length: 0\r\n\r\n";
            send(clientSock, res.data(), (int)res.size(), 0);
        }
    }

    closesocket(clientSock);
}

} // namespace EasyDownload
