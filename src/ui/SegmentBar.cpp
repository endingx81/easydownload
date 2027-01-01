#include "SegmentBar.h"
#include "UiTheme.h"
#include <string>
#include <chrono>
#include <cstdio>

namespace EasyDownload {

static const WCHAR* SEGMENTBAR_CLASS = L"EasySegmentBarClass";

struct SegmentBarData {
    std::vector<ChunkProgress> chunks;
    int64_t totalBytes{ 0 };
    // Per-chunk speed/active tracking, sampled from downloadedBytes deltas.
    std::vector<int64_t> prevBytes;
    std::vector<double> speedBps;
    std::vector<std::chrono::steady_clock::time_point> lastActive;
    std::chrono::steady_clock::time_point prevSample{};
};

bool SegmentBar::Register() {
    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = SEGMENTBAR_CLASS;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = UiTheme::WhiteBrush();
    wc.style = CS_HREDRAW | CS_VREDRAW;

    return RegisterClassExW(&wc) != 0;
}

HWND SegmentBar::Create(HWND hParent, int x, int y, int width, int height, UINT id) {
    Register();
    return CreateWindowExW(
        0, // no sunken edge: square light border is painted (v1.46)
        SEGMENTBAR_CLASS,
        L"",
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN,
        x, y, width, height,
        hParent,
        (HMENU)(UINT_PTR)id,
        GetModuleHandle(NULL),
        NULL
    );
}

void SegmentBar::SetChunks(HWND hWnd, const std::vector<ChunkProgress>& chunks, int64_t totalBytes) {
    auto data = (SegmentBarData*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    if (!data) {
        data = new SegmentBarData();
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)data);
    }
    auto now = std::chrono::steady_clock::now();
    if (data->prevBytes.size() != chunks.size()) {
        data->prevBytes.assign(chunks.size(), 0);
        data->speedBps.assign(chunks.size(), 0.0);
        data->lastActive.assign(chunks.size(), now - std::chrono::seconds(10));
        for (size_t i = 0; i < chunks.size(); ++i) data->prevBytes[i] = chunks[i].downloadedBytes;
        data->prevSample = now;
    } else {
        double dt = std::chrono::duration<double>(now - data->prevSample).count();
        if (dt >= 0.5) {
            for (size_t i = 0; i < chunks.size(); ++i) {
                int64_t delta = chunks[i].downloadedBytes - data->prevBytes[i];
                if (delta > 0) {
                    double inst = (double)delta / dt;
                    data->speedBps[i] = data->speedBps[i] > 0
                        ? data->speedBps[i] * 0.5 + inst * 0.5
                        : inst;
                    data->lastActive[i] = now;
                } else if (std::chrono::duration<double>(now - data->lastActive[i]).count() > 2.0) {
                    data->speedBps[i] = 0.0;
                }
                data->prevBytes[i] = chunks[i].downloadedBytes;
            }
            data->prevSample = now;
        }
    }
    data->chunks = chunks;
    data->totalBytes = totalBytes;
    InvalidateRect(hWnd, NULL, FALSE);
}

void SegmentBar::Clear(HWND hWnd) {
    auto data = (SegmentBarData*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    if (data) {
        data->chunks.clear();
        data->totalBytes = 0;
        InvalidateRect(hWnd, NULL, FALSE);
    }
}

LRESULT CALLBACK SegmentBar::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_CREATE: {
        auto data = new SegmentBarData();
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)data);
        return 0;
    }
    case WM_DESTROY: {
        auto data = (SegmentBarData*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
        if (data) {
            delete data;
            SetWindowLongPtrW(hWnd, GWLP_USERDATA, 0);
        }
        return 0;
    }
    case WM_ERASEBKGND:
        return 1; // Double-buffering handled in WM_PAINT
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hWnd, &ps);
        Paint(hWnd, hdc);
        EndPaint(hWnd, &ps);
        return 0;
    }
    }
    return DefWindowProcW(hWnd, uMsg, wParam, lParam);
}

void SegmentBar::Paint(HWND hWnd, HDC hdc) {
    RECT rc;
    GetClientRect(hWnd, &rc);
    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;
    if (width <= 0 || height <= 0) return;

    // Double buffer
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, width, height);
    HBITMAP oldBmp = (HBITMAP)SelectObject(memDC, memBmp);

    // White background (clearMax v1.46; structure/painting unchanged)
    HBRUSH bgBrush = CreateSolidBrush(UiTheme::kBackground);
    FillRect(memDC, &rc, bgBrush);
    DeleteObject(bgBrush);

    // Border
    HPEN borderPen = CreatePen(PS_SOLID, 1, UiTheme::kBorder);
    HPEN oldPen = (HPEN)SelectObject(memDC, borderPen);
    SelectObject(memDC, GetStockObject(NULL_BRUSH));
    Rectangle(memDC, 0, 0, width, height);
    SelectObject(memDC, oldPen);
    DeleteObject(borderPen);

    auto data = (SegmentBarData*)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    if (!data || data->chunks.empty()) {
        // Draw hint text
        SetBkMode(memDC, TRANSPARENT);
        SetTextColor(memDC, UiTheme::kMutedText);
        HFONT hFont = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        HFONT oldFont = (HFONT)SelectObject(memDC, hFont);

        RECT textRc = rc;
        const WCHAR* hint = L"다운로드 중인 작업의 실시간 멀티 청크 분할 현황이 여기에 표시됩니다.";
        DrawTextW(memDC, hint, -1, &textRc,
            DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        SelectObject(memDC, oldFont);
        DeleteObject(hFont);
    } else {
        int innerX = 2;
        int innerY = 2;
        int innerW = width - 4;
        int innerH = height - 4;

        HBRUSH emptyBrush = CreateSolidBrush(UiTheme::kLightGray); // #F4F5F7 empty chunk
        HBRUSH activeBrush = CreateSolidBrush(UiTheme::kPrimary);
        HBRUSH doneBrush = CreateSolidBrush(RGB(16, 185, 129));     // Vibrant Emerald Green
        HPEN dividerPen = CreatePen(PS_SOLID, 1, UiTheme::kBackground);

        HFONT hNumFont = CreateFontW(-10, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        HFONT oldFont = (HFONT)SelectObject(memDC, hNumFont);
        SetBkMode(memDC, TRANSPARENT);

        size_t n = data->chunks.size();

        // Calculate total chunk span across all chunks
        int64_t totalSpan = 0;
        for (size_t i = 0; i < n; ++i) {
            int64_t sz = (data->chunks[i].endByte - data->chunks[i].startByte) + 1;
            totalSpan += (sz > 0 ? sz : 1000);
        }
        if (totalSpan <= 0) totalSpan = 1;

        int currentX = innerX;
        for (size_t i = 0; i < n; ++i) {
            const auto& cp = data->chunks[i];
            int64_t chunkTotal = (cp.endByte - cp.startByte) + 1;
            if (chunkTotal <= 0) chunkTotal = 1000;

            int chunkW = (int)((double)chunkTotal / (double)totalSpan * innerW);
            if (i == n - 1) {
                chunkW = (innerX + innerW) - currentX; // exact fit to right border
            }
            if (chunkW < 2) chunkW = 2;

            RECT chunkRc = { currentX, innerY, currentX + chunkW, innerY + innerH };
            FillRect(memDC, &chunkRc, emptyBrush);

            double progRatio = (double)cp.downloadedBytes / (double)chunkTotal;
            if (progRatio > 1.0) progRatio = 1.0;

            if (cp.completed || progRatio >= 0.999) {
                FillRect(memDC, &chunkRc, doneBrush);
            } else if (cp.downloadedBytes > 0) {
                int fillW = (int)(progRatio * chunkW);
                if (fillW > 0) {
                    RECT fillRc = { currentX, innerY, currentX + fillW, innerY + innerH };
                    FillRect(memDC, &fillRc, activeBrush);
                }
            }

            // Draw divider between chunks
            if (i > 0) {
                HPEN oldP = (HPEN)SelectObject(memDC, dividerPen);
                MoveToEx(memDC, currentX, innerY, NULL);
                LineTo(memDC, currentX, innerY + innerH);
                SelectObject(memDC, oldP);
            }

            // Chunk label: index + live speed / state
            if (chunkW >= 18) {
                bool done = cp.completed || progRatio >= 0.999;
                double speed = (i < data->speedBps.size()) ? data->speedBps[i] : 0.0;
                bool active = !done && speed > 0;
                // Label is drawn twice below, clipped at the fill
                // edge: white on the filled part, muted on the light
                // empty part, so a half-filled chunk stays readable.
                std::wstring line1 = std::to_wstring(i + 1);
                std::wstring line2;
                if (done) {
                    line2 = L"완료";
                } else if (active) {
                    WCHAR buf[32] = { 0 };
                    if (speed >= 1024.0 * 1024.0) {
                        swprintf_s(buf, L"%.1f MB/s", speed / (1024.0 * 1024.0));
                    } else if (speed >= 1024.0) {
                        swprintf_s(buf, L"%.0f KB/s", speed / 1024.0);
                    } else {
                        swprintf_s(buf, L"%.0f B/s", speed);
                    }
                    line2 = buf;
                } else {
                    line2 = L"대기";
                }
                int halfH = innerH / 2;
                RECT numRc = { currentX, innerY, currentX + chunkW, innerY + halfH };
                RECT spdRc = { currentX, innerY + halfH, currentX + chunkW, innerY + innerH };
                int fillW = done ? chunkW : (int)(progRatio * chunkW);
                if (fillW < 0) fillW = 0;
                if (fillW > chunkW) fillW = chunkW;
                // Filled part: white text, clipped to the fill.
                if (fillW > 0) {
                    int saved = SaveDC(memDC);
                    IntersectClipRect(memDC, currentX, innerY, currentX + fillW, innerY + innerH);
                    SetTextColor(memDC, RGB(255, 255, 255));
                    DrawTextW(memDC, line1.c_str(), -1, &numRc,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    DrawTextW(memDC, line2.c_str(), -1, &spdRc,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    RestoreDC(memDC, saved);
                }
                // Empty part: muted text, clipped to the remainder.
                if (fillW < chunkW) {
                    int saved = SaveDC(memDC);
                    IntersectClipRect(memDC, currentX + fillW, innerY, currentX + chunkW, innerY + innerH);
                    SetTextColor(memDC, UiTheme::kMutedText);
                    DrawTextW(memDC, line1.c_str(), -1, &numRc,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    DrawTextW(memDC, line2.c_str(), -1, &spdRc,
                              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    RestoreDC(memDC, saved);
                }
            }

            currentX += chunkW;
        }

        SelectObject(memDC, oldFont);
        DeleteObject(hNumFont);
        DeleteObject(emptyBrush);
        DeleteObject(activeBrush);
        DeleteObject(doneBrush);
        DeleteObject(dividerPen);
    }

    BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);
}

} // namespace EasyDownload
