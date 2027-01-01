#pragma once

// clearMax v1.46 design standard (2027-01-01, user-confirmed):
// White background, body text #1F2937, secondary #6B7280, section titles
// small gray text. Square corners (radius 0), no button/card shadows,
// light borders only. Group boxes become white cards, primary buttons
// blue, normal buttons white with a light border, checkboxes blue.
// Tabs: no selected background, selected tab bold, "|" separators.
// List/input contents white; header/combo/scroll gray parts #F4F5F7,
// scroll thumb #D6DAE0. No light purple anywhere.
//
// Adapted from EasyZip v1.4.12 UiTheme.h (same clearMax v1.46 standard)
// for EasyDownload: danger (delete) buttons keep their red text, the
// measured edit-height fit of v1.8.62 is kept, and borderless read-only
// edits stay borderless.
//
// Existing structure, layout, click areas, input alignment and scroll
// behavior are unchanged: every control keeps its window, rect and ID,
// only painting changes. All custom painting is double-buffered (memory
// DC, one copy) and invalidates only the changed control, never exposing
// an erased intermediate frame.

#include <windows.h>
#include <stdlib.h>  // _countof
#include <commctrl.h>
#include <uxtheme.h>
#include <windowsx.h>
#include <dwmapi.h>

#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "dwmapi.lib")

namespace EasyDownload
{
namespace UiTheme
{
    inline constexpr COLORREF kBackground     = RGB(255, 255, 255);
    inline constexpr COLORREF kLightGray      = RGB(244, 245, 247); // #F4F5F7
    inline constexpr COLORREF kHoverGray      = RGB(249, 250, 251); // #F9FAFB
    inline constexpr COLORREF kPressGray      = RGB(243, 244, 246); // #F3F4F6
    inline constexpr COLORREF kSplitterGray   = RGB(233, 235, 239); // #E9EBEF
    inline constexpr COLORREF kBorder         = RGB(229, 231, 235); // #E5E7EB card border
    inline constexpr COLORREF kBorderStrong   = RGB(209, 213, 219); // #D1D5DB button/input border
    inline constexpr COLORREF kThumb          = RGB(214, 218, 224); // #D6DAE0 scroll thumb
    inline constexpr COLORREF kThumbPressed   = RGB(184, 191, 201);
    inline constexpr COLORREF kText           = RGB(31, 41, 55);    // #1F2937
    inline constexpr COLORREF kMutedText      = RGB(107, 114, 128); // #6B7280
    inline constexpr COLORREF kPrimary        = RGB(47, 111, 237);
    inline constexpr COLORREF kPrimaryHover   = RGB(47, 111, 237);
    inline constexpr COLORREF kPrimaryPress   = RGB(37, 99, 205);
    inline constexpr COLORREF kDanger        = RGB(185, 28, 28);
    inline constexpr COLORREF kDangerHover   = RGB(254, 242, 242);
    inline constexpr COLORREF kDangerPress   = RGB(254, 226, 226);
    inline constexpr COLORREF kDisabledFill   = RGB(255, 255, 255);
    inline constexpr COLORREF kDisabledText   = RGB(156, 163, 175);

    inline HBRUSH BrushFor(COLORREF color)
    {
        // One brush per color, created once and kept for the process
        // lifetime (a handful of GDI objects, same pattern as a class brush).
        struct Entry { COLORREF color; HBRUSH brush; };
        static Entry entries[16] = {};
        static int count = 0;
        for (int i = 0; i < count; ++i)
        {
            if (entries[i].color == color) return entries[i].brush;
        }
        HBRUSH brush = CreateSolidBrush(color);
        if (count < 16)
        {
            entries[count++] = { color, brush };
        }
        return brush;
    }

    inline HBRUSH WhiteBrush()     { return BrushFor(kBackground); }
    inline HBRUSH LightGrayBrush() { return BrushFor(kLightGray); }
    inline HBRUSH SplitterBrush()  { return BrushFor(kSplitterGray); }

    // Square window corners too (Windows 11 rounded corners off;
    // ignored on older Windows).
    inline void StyleWindowCorners(HWND hWnd)
    {
        if (!hWnd) return;
        DWORD corner = 1; // DWMWCP_DONOTROUND
        DwmSetWindowAttribute(hWnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/,
                              &corner, sizeof(corner));
    }

    inline BOOL EraseWhite(HWND hWnd, HDC hdc)
    {
        RECT rc;
        GetClientRect(hWnd, &rc);
        FillRect(hdc, &rc, WhiteBrush());
        return TRUE;
    }

    // ---- small painting helpers (all square, radius 0) ----

    inline void FillColor(HDC dc, const RECT& rc, COLORREF color)
    {
        FillRect(dc, &rc, BrushFor(color));
    }

    inline void FrameColor(HDC dc, const RECT& rc, COLORREF color)
    {
        FrameRect(dc, &rc, BrushFor(color));
    }

    inline void SquareRect(HDC dc, const RECT& rc, COLORREF fill, COLORREF border)
    {
        FillColor(dc, rc, fill);
        if (border != fill) FrameColor(dc, rc, border);
    }

    inline bool ClassIs(HWND hWnd, const wchar_t* name)
    {
        wchar_t cls[64] = {};
        return hWnd && GetClassNameW(hWnd, cls, _countof(cls)) &&
               lstrcmpiW(cls, name) == 0;
    }

    inline LONG_PTR ButtonType(HWND hWnd)
    {
        return GetWindowLongPtrW(hWnd, GWL_STYLE) & BS_TYPEMASK;
    }

    inline bool IsPushButton(HWND hWnd)
    {
        if (!ClassIs(hWnd, L"Button")) return false;
        LONG_PTR type = ButtonType(hWnd);
        return type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON ||
               type == BS_OWNERDRAW;
    }

    inline bool IsGroupBox(HWND hWnd)
    {
        return ClassIs(hWnd, L"Button") && ButtonType(hWnd) == BS_GROUPBOX;
    }

    inline bool IsCheckOrRadio(HWND hWnd)
    {
        if (!ClassIs(hWnd, L"Button")) return false;
        LONG_PTR type = ButtonType(hWnd);
        return type == BS_CHECKBOX || type == BS_AUTOCHECKBOX ||
               type == BS_3STATE || type == BS_AUTO3STATE ||
               type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
    }

    inline bool IsRadio(HWND hWnd)
    {
        LONG_PTR type = ButtonType(hWnd);
        return type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
    }

    // Strip single '&' accelerator markers for owner-drawn labels
    // ("&&" stays a literal '&'). DrawText would otherwise underline.
    inline void StripAccelerators(wchar_t* text)
    {
        wchar_t* read = text;
        wchar_t* write = text;
        while (*read)
        {
            if (*read == L'&' && *(read + 1) == L'&')
            {
                *write++ = L'&';
                read += 2;
            }
            else if (*read == L'&' && *(read + 1) != L'\0')
            {
                read++; // drop the marker, keep the letter
            }
            else
            {
                *write++ = *read++;
            }
        }
        *write = L'\0';
    }

    inline HGDIOBJ SelectControlFont(HDC dc, HWND hWnd)
    {
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
        return font ? SelectObject(dc, font) : NULL;
    }

    inline void DrawLabel(HDC dc, HWND hWnd, const wchar_t* text, RECT rc,
                          UINT format, COLORREF color)
    {
        HGDIOBJ oldFont = SelectControlFont(dc, hWnd);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, color);
        DrawTextW(dc, text, -1, &rc, format | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (oldFont) SelectObject(dc, oldFont);
    }

    // Double-buffered client paint: compose the whole client area in a
    // memory DC, copy only the invalidated part once.
    template <typename DrawFn>
    inline void PaintClient(HWND hWnd, DrawFn&& draw)
    {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hWnd, &ps);
        RECT rc;
        GetClientRect(hWnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w > 0 && h > 0)
        {
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
            HGDIOBJ oldBmp = SelectObject(mem, bmp);
            draw(mem, rc);
            BitBlt(dc, ps.rcPaint.left, ps.rcPaint.top,
                   ps.rcPaint.right - ps.rcPaint.left,
                   ps.rcPaint.bottom - ps.rcPaint.top,
                   mem, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
            SelectObject(mem, oldBmp);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(hWnd, &ps);
    }

    inline bool SubclassOnce(HWND hWnd, SUBCLASSPROC proc, UINT_PTR id)
    {
        DWORD_PTR ref = 0;
        if (GetWindowSubclass(hWnd, proc, id, &ref)) return false;
        return SetWindowSubclass(hWnd, proc, id, 0) != FALSE;
    }

    // ---- owner-drawn push buttons ----

    inline const wchar_t* PrimaryProp() { return L"EasyDownloadUiPrimary"; }
    inline const wchar_t* HoverProp()   { return L"EasyDownloadUiHover"; }
    inline const wchar_t* DangerProp()  { return L"EasyDownloadUiDanger"; }

    inline LRESULT CALLBACK ButtonSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                               LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        switch (msg)
        {
        case BM_SETSTYLE:
            // The dialog manager flips BS_DEFPUSHBUTTON as focus moves;
            // keep the button owner-drawn (primary stays the fixed
            // primary button chosen at apply time).
            wParam = static_cast<WPARAM>(
                (static_cast<LONG_PTR>(wParam) & ~BS_TYPEMASK) | BS_OWNERDRAW);
            break;
        case WM_MOUSEMOVE:
            if (!GetPropW(hWnd, HoverProp()))
            {
                SetPropW(hWnd, HoverProp(), reinterpret_cast<HANDLE>(1));
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hWnd, NULL, FALSE);
            }
            break;
        case WM_MOUSELEAVE:
            RemovePropW(hWnd, HoverProp());
            InvalidateRect(hWnd, NULL, FALSE);
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        {
            LRESULT r = DefSubclassProc(hWnd, msg, wParam, lParam);
            InvalidateRect(hWnd, NULL, FALSE);
            return r;
        }
        case WM_NCDESTROY:
            RemovePropW(hWnd, PrimaryProp());
            RemovePropW(hWnd, HoverProp());
            RemovePropW(hWnd, DangerProp());
            RemoveWindowSubclass(hWnd, ButtonSubclassProc, 101);
            break;
        }
        return DefSubclassProc(hWnd, msg, wParam, lParam);
    }

    // Convert a native push button to owner-drawn in place. The control
    // keeps its ID, position, size, tab stop and click behavior.
    // parentBg is kept for call-site compatibility with the v1.8.62
    // theme; square corners need no parent-background fill anymore.
    inline void StyleButton(HWND hButton, bool primary,
                            bool parentBg = false, bool danger = false)
    {
        (void)parentBg;
        if (!hButton) return;
        LONG_PTR style = GetWindowLongPtrW(hButton, GWL_STYLE);
        style = (style & ~BS_TYPEMASK) | BS_OWNERDRAW;
        SetWindowLongPtrW(hButton, GWL_STYLE, style);
        if (primary)
            SetPropW(hButton, PrimaryProp(), reinterpret_cast<HANDLE>(1));
        else
            RemovePropW(hButton, PrimaryProp());
        if (danger)
            SetPropW(hButton, DangerProp(), reinterpret_cast<HANDLE>(1));
        else
            RemovePropW(hButton, DangerProp());
        SubclassOnce(hButton, ButtonSubclassProc, 101);
        InvalidateRect(hButton, NULL, FALSE);
    }

    // WM_DRAWITEM handler. Returns TRUE when the item was a themed button.
    inline BOOL HandleDrawItem(LPARAM lParam)
    {
        DRAWITEMSTRUCT* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (!dis || dis->CtlType != ODT_BUTTON) return FALSE;
        HWND hButton = dis->hwndItem;
        if (!hButton) return FALSE;
        if (ButtonType(hButton) != BS_OWNERDRAW) return FALSE;

        const bool primary = GetPropW(hButton, PrimaryProp()) != NULL;
        const bool danger = GetPropW(hButton, DangerProp()) != NULL;
        const bool hover = GetPropW(hButton, HoverProp()) != NULL;
        const bool pressed = (dis->itemState & ODS_SELECTED) != 0;
        const bool disabled = (dis->itemState & (ODS_DISABLED | ODS_GRAYED)) != 0;
        const bool focused = (dis->itemState & ODS_FOCUS) != 0 &&
                             (dis->itemState & ODS_NOFOCUSRECT) == 0;

        RECT rc = dis->rcItem;
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w <= 0 || h <= 0) return TRUE;

        HDC mem = CreateCompatibleDC(dis->hDC);
        HBITMAP bmp = CreateCompatibleBitmap(dis->hDC, w, h);
        HGDIOBJ oldBmp = SelectObject(mem, bmp);

        RECT rcMem = { 0, 0, w, h };
        FillColor(mem, rcMem, kBackground);

        // White square button + light border, no shadow (v1.46).
        // Only the primary button is blue.
        RECT btn = rcMem;
        InflateRect(&btn, -1, -2);
        COLORREF fill, border, textColor;
        if (disabled)
        {
            fill = kDisabledFill;
            border = kBorder;
            textColor = kDisabledText;
        }
        else if (primary)
        {
            fill = pressed ? kPrimaryPress : kPrimary;
            border = fill;
            textColor = kBackground;
        }
        else if (danger)
        {
            fill = pressed ? kDangerPress : (hover ? kDangerHover : kBackground);
            border = (hover || pressed) ? kDanger : kBorderStrong;
            textColor = kDanger;
        }
        else
        {
            fill = pressed ? kPressGray : (hover ? kHoverGray : kBackground);
            border = focused ? kPrimary : kBorderStrong;
            textColor = kText;
        }
        SquareRect(mem, btn, fill, border);
        if (focused && !disabled && primary)
        {
            RECT focus = btn;
            InflateRect(&focus, 1, 1);
            FrameColor(mem, focus, kPrimary);
        }

        wchar_t text[256] = {};
        GetWindowTextW(hButton, text, _countof(text));
        StripAccelerators(text);
        RECT textRc = btn;
        if (pressed && !disabled) OffsetRect(&textRc, 0, 1);
        HGDIOBJ oldFont = SelectControlFont(mem, hButton);
        SetBkMode(mem, TRANSPARENT);
        SetTextColor(mem, textColor);
        DrawTextW(mem, text, -1, &textRc,
                  DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (oldFont) SelectObject(mem, oldFont);

        BitBlt(dis->hDC, rc.left, rc.top, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
        return TRUE;
    }

    // ---- tab control: no background, bold selected, "|" separators ----

    inline const wchar_t* HotTabProp() { return L"EasyDownloadUiHotTab"; }

    inline int TabStripBottom(HWND hWnd)
    {
        RECT item;
        if (TabCtrl_GetItemCount(hWnd) > 0 &&
            TabCtrl_GetItemRect(hWnd, 0, &item))
            return item.bottom + 2;
        RECT rc;
        GetClientRect(hWnd, &rc);
        return rc.top + 24;
    }

    inline void InvalidateTabStrip(HWND hWnd)
    {
        RECT rc;
        GetClientRect(hWnd, &rc);
        rc.bottom = TabStripBottom(hWnd);
        InvalidateRect(hWnd, &rc, FALSE);
    }

    inline void PaintTabStrip(HWND hWnd, HDC dc, const RECT& rc)
    {
        RECT strip = rc;
        strip.bottom = TabStripBottom(hWnd);
        FillColor(dc, strip, kBackground);
        int count = TabCtrl_GetItemCount(hWnd);
        int sel = TabCtrl_GetCurSel(hWnd);
        int hot = static_cast<int>(reinterpret_cast<INT_PTR>(GetPropW(hWnd, HotTabProp()))) - 1;
        for (int i = 0; i < count; ++i)
        {
            RECT item;
            if (!TabCtrl_GetItemRect(hWnd, i, &item)) continue;
            wchar_t text[128] = {};
            TCITEMW tie = {};
            tie.mask = TCIF_TEXT;
            tie.pszText = text;
            tie.cchTextMax = _countof(text);
            TabCtrl_GetItem(hWnd, i, &tie);
            // Bold text is wider than the native item: draw centered in
            // a widened rect without ellipsis so nothing is clipped.
            RECT textRc = item;
            InflateRect(&textRc, 8, 0);
            if (i == sel)
            {
                HFONT font = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
                LOGFONTW lf = {};
                HFONT bold = NULL;
                if (font && GetObjectW(font, sizeof(lf), &lf))
                {
                    lf.lfWeight = FW_SEMIBOLD;
                    bold = CreateFontIndirectW(&lf);
                }
                HGDIOBJ oldFont = bold ? SelectObject(dc, bold)
                                       : SelectControlFont(dc, hWnd);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, kText);
                DrawTextW(dc, text, -1, &textRc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
                if (oldFont) SelectObject(dc, oldFont);
                if (bold) DeleteObject(bold);
            }
            else
            {
                HGDIOBJ oldFont = SelectControlFont(dc, hWnd);
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, i == hot ? kText : kMutedText);
                DrawTextW(dc, text, -1, &textRc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP);
                if (oldFont) SelectObject(dc, oldFont);
            }
            if (i + 1 < count)
            {
                RECT sep = { item.right, item.top + 6,
                             item.right + 1, item.bottom - 6 };
                FillColor(dc, sep, kBorderStrong);
            }
        }
    }

    inline LRESULT CALLBACK TabSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                            LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT)
        {
            // Paint only the strip: the page area below belongs to the
            // dialog's sibling controls, never paint over them.
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            RECT strip = rc;
            strip.bottom = TabStripBottom(hWnd);
            RECT clip;
            if (IntersectRect(&clip, &ps.rcPaint, &strip))
            {
                int w = rc.right - rc.left;
                int h = strip.bottom - rc.top;
                if (w > 0 && h > 0)
                {
                    HDC mem = CreateCompatibleDC(dc);
                    HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
                    HGDIOBJ oldBmp = SelectObject(mem, bmp);
                    PaintTabStrip(hWnd, mem, rc);
                    BitBlt(dc, clip.left, clip.top,
                           clip.right - clip.left, clip.bottom - clip.top,
                           mem, clip.left, clip.top, SRCCOPY);
                    SelectObject(mem, oldBmp);
                    DeleteObject(bmp);
                    DeleteDC(mem);
                }
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        if (msg == WM_MOUSEMOVE || msg == WM_MOUSELEAVE)
        {
            int hot = -1;
            if (msg == WM_MOUSEMOVE)
            {
                TCHITTESTINFO ht = {};
                ht.pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                hot = TabCtrl_HitTest(hWnd, &ht);
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
                TrackMouseEvent(&tme);
            }
            int old = static_cast<int>(reinterpret_cast<INT_PTR>(GetPropW(hWnd, HotTabProp()))) - 1;
            if (old != hot)
            {
                SetPropW(hWnd, HotTabProp(),
                         reinterpret_cast<HANDLE>(static_cast<INT_PTR>(hot + 1)));
                InvalidateTabStrip(hWnd);
            }
        }
        if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ||
            msg == WM_LBUTTONDBLCLK || msg == WM_KEYDOWN ||
            msg == TCM_SETCURSEL || msg == WM_SETFOCUS ||
            msg == WM_KILLFOCUS)
        {
            LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
            // The control's own invalidation can miss the widened bold
            // text at the edges; repaint the whole strip right away so
            // no clipped glyph is ever shown after a click.
            InvalidateTabStrip(hWnd);
            return result;
        }
        if (msg == WM_NCDESTROY)
        {
            RemovePropW(hWnd, HotTabProp());
            RemoveWindowSubclass(hWnd, TabSubclassProc, 102);
        }
        return DefSubclassProc(hWnd, msg, wParam, lParam);
    }

    // ---- list header: #F4F5F7 row, small gray text ----

    inline void PaintHeader(HWND hWnd, HDC dc, const RECT& rc)
    {
        FillColor(dc, rc, kLightGray);
        int count = Header_GetItemCount(hWnd);
        for (int i = 0; i < count; ++i)
        {
            RECT item;
            if (!Header_GetItemRect(hWnd, i, &item)) continue;
            wchar_t text[128] = {};
            HDITEMW hdi = {};
            hdi.mask = HDI_TEXT | HDI_FORMAT;
            hdi.pszText = text;
            hdi.cchTextMax = _countof(text);
            Header_GetItem(hWnd, i, &hdi);
            RECT textRc = item;
            textRc.left += 6;
            textRc.right -= 4;
            UINT format = DT_LEFT | DT_VCENTER;
            if (hdi.fmt & HDF_CENTER) format = DT_CENTER | DT_VCENTER;
            else if (hdi.fmt & HDF_RIGHT) format = DT_RIGHT | DT_VCENTER;
            bool sorted = (hdi.fmt & (HDF_SORTUP | HDF_SORTDOWN)) != 0;
            if (sorted) textRc.right -= 14;
            DrawLabel(dc, hWnd, text, textRc, format, kMutedText);
            if (sorted)
            {
                int cx = item.right - 10;
                int cy = (item.top + item.bottom) / 2;
                POINT pts[3];
                if (hdi.fmt & HDF_SORTUP)
                {
                    pts[0] = { cx - 4, cy + 2 }; pts[1] = { cx + 4, cy + 2 };
                    pts[2] = { cx, cy - 3 };
                }
                else
                {
                    pts[0] = { cx - 4, cy - 2 }; pts[1] = { cx + 4, cy - 2 };
                    pts[2] = { cx, cy + 3 };
                }
                HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(dc, BrushFor(kMutedText)));
                HPEN pen = CreatePen(PS_SOLID, 1, kMutedText);
                HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
                Polygon(dc, pts, 3);
                SelectObject(dc, oldBrush);
                SelectObject(dc, oldPen);
                DeleteObject(pen);
            }
            RECT sep = { item.right - 1, item.top + 5, item.right, item.bottom - 5 };
            FillColor(dc, sep, kBorder);
        }
        RECT bottom = { rc.left, rc.bottom - 1, rc.right, rc.bottom };
        FillColor(dc, bottom, kBorder);
    }

    inline LRESULT CALLBACK HeaderSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                               LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT)
        {
            PaintClient(hWnd, [hWnd](HDC dc, const RECT& rc) { PaintHeader(hWnd, dc, rc); });
            return 0;
        }
        if (msg == WM_NCDESTROY)
            RemoveWindowSubclass(hWnd, HeaderSubclassProc, 103);
        return DefSubclassProc(hWnd, msg, wParam, lParam);
    }

    // ---- combo box (closed): white square input, gray chevron area ----

    inline void PaintCombo(HWND hWnd, HDC dc, const RECT& rc)
    {
        FillColor(dc, rc, kBackground);
        bool enabled = IsWindowEnabled(hWnd) != FALSE;
        bool open = SendMessageW(hWnd, CB_GETDROPPEDSTATE, 0, 0) != 0;
        bool focused = GetFocus() == hWnd;
        COLORREF fill = enabled ? kBackground : kLightGray;
        COLORREF border = (focused || open) ? kPrimary : kBorderStrong;
        RECT box = rc;
        InflateRect(&box, -1, -1);
        SquareRect(dc, box, fill, border);

        int btnW = GetSystemMetrics(SM_CXVSCROLL);
        RECT btn = { box.right - btnW, box.top + 1, box.right - 1, box.bottom - 1 };
        FillColor(dc, btn, enabled ? kLightGray : kLightGray);
        RECT sep = { btn.left, box.top + 1, btn.left + 1, box.bottom - 1 };
        FillColor(dc, sep, kBorder);

        wchar_t text[512] = {};
        int sel = static_cast<int>(SendMessageW(hWnd, CB_GETCURSEL, 0, 0));
        if (sel >= 0)
        {
            int len = static_cast<int>(SendMessageW(hWnd, CB_GETLBTEXTLEN, sel, 0));
            if (len > 0 && len < _countof(text))
                SendMessageW(hWnd, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(text));
        }
        if (!text[0]) GetWindowTextW(hWnd, text, _countof(text));
        RECT textRc = { rc.left + 8, rc.top, btn.left - 2, rc.bottom };
        DrawLabel(dc, hWnd, text, textRc, DT_LEFT | DT_VCENTER,
                  enabled ? kText : kDisabledText);

        int cx = btn.left + btnW / 2;
        int cy = (rc.top + rc.bottom) / 2;
        HPEN pen = CreatePen(PS_SOLID, 2, enabled ? kMutedText : kDisabledText);
        HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
        POINT pts[3] = { { cx - 4, cy - 2 }, { cx, cy + 2 }, { cx + 4, cy - 2 } };
        Polyline(dc, pts, 3);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
    }

    inline LRESULT CALLBACK ComboSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                              LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT)
        {
            PaintClient(hWnd, [hWnd](HDC dc, const RECT& rc) { PaintCombo(hWnd, dc, rc); });
            return 0;
        }
        if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hWnd, ComboSubclassProc, 104);
            return DefSubclassProc(hWnd, msg, wParam, lParam);
        }
        LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
        switch (msg)
        {
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_ENABLE:
        case WM_SETTEXT:
        case CB_SETCURSEL:
        case CB_SHOWDROPDOWN:
            InvalidateRect(hWnd, NULL, FALSE);
            break;
        default:
            break;
        }
        return result;
    }

    // ---- group box: white card + small gray section title ----

    // Card rect inside a group box (title strip above it). The
    // controls inside the card are siblings of the group box and sit
    // below it in z-order (dialog template order), so the group box
    // must never fill the card interior: an opaque fill there covers
    // the sibling controls whenever the group box repaints after
    // them (measured on the real settings dialog, v1.8.63 capture:
    // note text vanished after a tab switch). Paint only the title
    // strip and the card border, like PaintTabStrip paints only the
    // tab strip. The interior is already dialog white.
    inline RECT GroupBoxCardRect(HWND hWnd, const RECT& rc, int* titleHOut)
    {
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
        LOGFONTW lf = {};
        int titleH = 16;
        if (font && GetObjectW(font, sizeof(lf), &lf))
            titleH = (lf.lfHeight < 0 ? -lf.lfHeight : lf.lfHeight) + 3;
        if (titleHOut) *titleHOut = titleH;
        RECT card = { rc.left + 1, rc.top + titleH + 2, rc.right - 2, rc.bottom - 3 };
        return card;
    }

    inline void PaintGroupBox(HWND hWnd, HDC dc, const RECT& rc)
    {
        int titleH = 16;
        RECT card = GroupBoxCardRect(hWnd, rc, &titleH);
        RECT strip = { rc.left, rc.top, rc.right, card.top };
        FillColor(dc, strip, kBackground);
        if (card.bottom > card.top + 8)
            FrameColor(dc, card, kBorder);
        wchar_t text[256] = {};
        GetWindowTextW(hWnd, text, _countof(text));
        StripAccelerators(text);
        if (text[0])
        {
            HFONT font = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
            LOGFONTW lf = {};
            HFONT smallFont = NULL;
            if (font && GetObjectW(font, sizeof(lf), &lf))
            {
                lf.lfHeight = static_cast<LONG>(lf.lfHeight * 0.92);
                smallFont = CreateFontIndirectW(&lf);
            }
            HGDIOBJ oldFont = smallFont ? SelectObject(dc, smallFont)
                                        : SelectControlFont(dc, hWnd);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, IsWindowEnabled(hWnd) ? kMutedText : kDisabledText);
            RECT textRc = { rc.left + 4, rc.top, rc.right - 4, rc.top + titleH };
            DrawTextW(dc, text, -1, &textRc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            if (oldFont) SelectObject(dc, oldFont);
            if (smallFont) DeleteObject(smallFont);
        }
    }

    inline LRESULT CALLBACK GroupBoxSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                                 LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT)
        {
            // Double-buffered, but the card interior is excluded from
            // the copy so sibling controls inside are never covered.
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            int w = rc.right - rc.left;
            int h = rc.bottom - rc.top;
            if (w > 0 && h > 0)
            {
                HDC mem = CreateCompatibleDC(dc);
                HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
                HGDIOBJ oldBmp = SelectObject(mem, bmp);
                FillColor(mem, rc, kBackground);
                PaintGroupBox(hWnd, mem, rc);
                RECT card = GroupBoxCardRect(hWnd, rc, NULL);
                ExcludeClipRect(dc, card.left + 1, card.top + 1,
                                card.right - 1, card.bottom - 1);
                BitBlt(dc, ps.rcPaint.left, ps.rcPaint.top,
                       ps.rcPaint.right - ps.rcPaint.left,
                       ps.rcPaint.bottom - ps.rcPaint.top,
                       mem, ps.rcPaint.left, ps.rcPaint.top, SRCCOPY);
                SelectObject(mem, oldBmp);
                DeleteObject(bmp);
                DeleteDC(mem);
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        if (msg == WM_NCDESTROY)
            RemoveWindowSubclass(hWnd, GroupBoxSubclassProc, 105);
        return DefSubclassProc(hWnd, msg, wParam, lParam);
    }

    // ---- progress bar: square #F4F5F7 track, blue fill ----

    inline void PaintProgress(HWND hWnd, HDC dc, const RECT& rc)
    {
        FillColor(dc, rc, kBackground);
        RECT track = rc;
        InflateRect(&track, -1, -2);
        SquareRect(dc, track, kLightGray, kBorder);
        PBRANGE range = {};
        SendMessageW(hWnd, PBM_GETRANGE, 0, reinterpret_cast<LPARAM>(&range));
        int pos = static_cast<int>(SendMessageW(hWnd, PBM_GETPOS, 0, 0));
        int span = range.iHigh - range.iLow;
        if (span > 0 && pos > range.iLow)
        {
            int innerW = track.right - track.left - 2;
            int fillW = innerW * (pos - range.iLow) / span;
            if (fillW > 0)
            {
                RECT fill = { track.left + 1, track.top + 1,
                              track.left + 1 + fillW, track.bottom - 1 };
                COLORREF color = IsWindowEnabled(hWnd) ? kPrimary : kThumb;
                FillColor(dc, fill, color);
            }
        }
    }

    inline LRESULT CALLBACK ProgressSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                                 LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
        if (style & PBS_MARQUEE)
            return DefSubclassProc(hWnd, msg, wParam, lParam);
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT)
        {
            PaintClient(hWnd, [hWnd](HDC dc, const RECT& rc) { PaintProgress(hWnd, dc, rc); });
            return 0;
        }
        if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hWnd, ProgressSubclassProc, 106);
            return DefSubclassProc(hWnd, msg, wParam, lParam);
        }
        LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
        if (msg == PBM_SETPOS || msg == PBM_SETRANGE || msg == PBM_SETRANGE32 ||
            msg == WM_ENABLE)
            InvalidateRect(hWnd, NULL, FALSE);
        return result;
    }

    // ---- scroll bars: #F4F5F7 track, #D6DAE0 square thumb ----
    // Standard controls ignore color changes, so the non-client area is
    // painted directly. Thumb geometry comes from GetScrollBarInfo, so
    // painting always matches the real scroll position.

    inline void DrawScrollArrow(HDC dc, const RECT& rc, int dir, bool enabled)
    {
        int cx = (rc.left + rc.right) / 2;
        int cy = (rc.top + rc.bottom) / 2;
        POINT pts[3];
        if (dir == 0)      { pts[0] = { cx - 4, cy + 2 }; pts[1] = { cx + 4, cy + 2 }; pts[2] = { cx, cy - 3 }; }
        else if (dir == 1) { pts[0] = { cx - 4, cy - 2 }; pts[1] = { cx + 4, cy - 2 }; pts[2] = { cx, cy + 3 }; }
        else if (dir == 2) { pts[0] = { cx + 2, cy - 4 }; pts[1] = { cx + 2, cy + 4 }; pts[2] = { cx - 3, cy }; }
        else               { pts[0] = { cx - 2, cy - 4 }; pts[1] = { cx - 2, cy + 4 }; pts[2] = { cx + 3, cy }; }
        COLORREF color = enabled ? kDisabledText : kBorder;
        HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(dc, BrushFor(color)));
        HPEN pen = CreatePen(PS_SOLID, 1, color);
        HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
        Polygon(dc, pts, 3);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
    }

    inline void PaintScrollBar(HDC dc, const RECT& bar,
                               const SCROLLBARINFO& sbi, bool vertical)
    {
        FillColor(dc, bar, kLightGray);
        int arrow = sbi.dxyLineButton;
        if (arrow <= 0)
            arrow = vertical ? GetSystemMetrics(SM_CYVSCROLL)
                             : GetSystemMetrics(SM_CXHSCROLL);
        RECT first = bar, last = bar;
        if (vertical)
        {
            first.bottom = first.top + arrow;
            last.top = last.bottom - arrow;
        }
        else
        {
            first.right = first.left + arrow;
            last.left = last.right - arrow;
        }
        DrawScrollArrow(dc, first, vertical ? 0 : 2,
                        !(sbi.rgstate[1] & STATE_SYSTEM_UNAVAILABLE));
        DrawScrollArrow(dc, last, vertical ? 1 : 3,
                        !(sbi.rgstate[5] & STATE_SYSTEM_UNAVAILABLE));
        if (sbi.xyThumbBottom > sbi.xyThumbTop)
        {
            RECT thumb = bar;
            if (vertical)
            {
                thumb.top = bar.top + sbi.xyThumbTop;
                thumb.bottom = bar.top + sbi.xyThumbBottom;
                thumb.left += 2;
                thumb.right -= 2;
            }
            else
            {
                thumb.left = bar.left + sbi.xyThumbTop;
                thumb.right = bar.left + sbi.xyThumbBottom;
                thumb.top += 2;
                thumb.bottom -= 2;
            }
            COLORREF color = (sbi.rgstate[3] & STATE_SYSTEM_PRESSED)
                                 ? kThumbPressed : kThumb;
            FillColor(dc, thumb, color);
        }
    }

    inline void PaintNonClient(HWND hWnd)
    {
        RECT wr;
        if (!GetWindowRect(hWnd, &wr)) return;
        int w = wr.right - wr.left;
        int h = wr.bottom - wr.top;
        if (w <= 0 || h <= 0) return;
        RECT cr;
        GetClientRect(hWnd, &cr);
        POINT clientOrigin = { 0, 0 };
        ClientToScreen(hWnd, &clientOrigin);
        RECT clientInWindow = { clientOrigin.x - wr.left,
                                clientOrigin.y - wr.top,
                                clientOrigin.x - wr.left + (cr.right - cr.left),
                                clientOrigin.y - wr.top + (cr.bottom - cr.top) };

        HDC dc = GetWindowDC(hWnd);
        HDC mem = CreateCompatibleDC(dc);
        HBITMAP bmp = CreateCompatibleBitmap(dc, w, h);
        HGDIOBJ oldBmp = SelectObject(mem, bmp);
        RECT whole = { 0, 0, w, h };
        FillColor(mem, whole, kBackground);
        FrameColor(mem, whole, kBorder);

        SCROLLBARINFO vInfo = {};
        vInfo.cbSize = sizeof(vInfo);
        bool hasV = GetScrollBarInfo(hWnd, OBJID_VSCROLL, &vInfo) &&
                    !(vInfo.rgstate[0] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN));
        SCROLLBARINFO hInfo = {};
        hInfo.cbSize = sizeof(hInfo);
        bool hasH = GetScrollBarInfo(hWnd, OBJID_HSCROLL, &hInfo) &&
                    !(hInfo.rgstate[0] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN));
        if (hasV)
        {
            RECT bar = { vInfo.rcScrollBar.left - wr.left,
                         vInfo.rcScrollBar.top - wr.top,
                         vInfo.rcScrollBar.right - wr.left,
                         vInfo.rcScrollBar.bottom - wr.top };
            PaintScrollBar(mem, bar, vInfo, true);
        }
        if (hasH)
        {
            RECT bar = { hInfo.rcScrollBar.left - wr.left,
                         hInfo.rcScrollBar.top - wr.top,
                         hInfo.rcScrollBar.right - wr.left,
                         hInfo.rcScrollBar.bottom - wr.top };
            PaintScrollBar(mem, bar, hInfo, false);
        }
        if (hasV && hasH)
        {
            RECT corner = { vInfo.rcScrollBar.left - wr.left,
                            hInfo.rcScrollBar.top - wr.top,
                            vInfo.rcScrollBar.right - wr.left,
                            vInfo.rcScrollBar.bottom - wr.top };
            FillColor(mem, corner, kLightGray);
        }
        // Never touch the client area.
        ExcludeClipRect(dc, clientInWindow.left, clientInWindow.top,
                        clientInWindow.right, clientInWindow.bottom);
        BitBlt(dc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
        ReleaseDC(hWnd, dc);
    }

    inline LRESULT CALLBACK ScrollSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                               LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_NCPAINT)
        {
            PaintNonClient(hWnd);
            return 0;
        }
        if (msg == WM_NCACTIVATE)
        {
            PaintNonClient(hWnd);
            return TRUE;
        }
        if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hWnd, ScrollSubclassProc, 107);
            return DefSubclassProc(hWnd, msg, wParam, lParam);
        }
        LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
        if (msg == WM_VSCROLL || msg == WM_HSCROLL || msg == WM_MOUSEWHEEL ||
            msg == WM_MOUSEHWHEEL || msg == WM_KEYDOWN || msg == WM_SIZE)
        {
            // Thumb moved without an NC paint: repaint the frame once,
            // double-buffered, so no trail is left behind.
            PaintNonClient(hWnd);
        }
        return result;
    }

    // ---- checkbox / radio: blue fill + white check, square ----

    inline void PaintCheck(HWND hWnd, HDC dc, const RECT& rc)
    {
        FillColor(dc, rc, kBackground);
        bool enabled = IsWindowEnabled(hWnd) != FALSE;
        LRESULT state = SendMessageW(hWnd, BM_GETCHECK, 0, 0);
        int h = rc.bottom - rc.top;
        int box = h - 2;
        if (box > 17) box = 17;
        if (box < 12) box = 12;
        int top = rc.top + (h - box) / 2;
        RECT boxRc = { rc.left + 1, top, rc.left + 1 + box, top + box };
        if (IsRadio(hWnd))
        {
            COLORREF border = state == BST_CHECKED ? kPrimary : kBorderStrong;
            if (!enabled) border = kBorder;
            SquareRect(dc, boxRc, kBackground, border);
            if (state == BST_CHECKED)
            {
                RECT dot = boxRc;
                InflateRect(&dot, -box / 4, -box / 4);
                FillColor(dc, dot, enabled ? kPrimary : kDisabledText);
            }
        }
        else if (state == BST_CHECKED || state == BST_INDETERMINATE)
        {
            COLORREF fill = enabled ? kPrimary : kDisabledText;
            FillColor(dc, boxRc, fill);
            // Check mark: Windows glyph (Segoe MDL2 Assets
            // CheckMark U+E73E), not a hand-drawn polyline.
            HFONT glyphFont = CreateFontW(-box, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                                          CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                          DEFAULT_PITCH | FF_DONTCARE,
                                          L"Segoe MDL2 Assets");
            if (glyphFont)
            {
                HGDIOBJ oldFont = SelectObject(dc, glyphFont);
                int oldBk = SetBkMode(dc, TRANSPARENT);
                COLORREF oldColor = SetTextColor(dc, kBackground);
                const wchar_t* glyph = state == BST_CHECKED ? L"\uE73E" : L"\uE73C";
                RECT glyphRc = boxRc;
                DrawTextW(dc, glyph, 1, &glyphRc,
                          DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
                SetTextColor(dc, oldColor);
                SetBkMode(dc, oldBk);
                SelectObject(dc, oldFont);
                DeleteObject(glyphFont);
            }
        }
        else
        {
            SquareRect(dc, boxRc, kBackground,
                       enabled ? kBorderStrong : kBorder);
        }
        wchar_t text[256] = {};
        GetWindowTextW(hWnd, text, _countof(text));
        StripAccelerators(text);
        RECT textRc = { boxRc.right + 5, rc.top, rc.right, rc.bottom };
        DrawLabel(dc, hWnd, text, textRc, DT_LEFT | DT_VCENTER,
                  enabled ? kText : kDisabledText);
        if (GetFocus() == hWnd && enabled)
        {
            RECT focus = { rc.left, rc.top + 1, rc.right - 1, rc.bottom - 1 };
            FrameColor(dc, focus, kPrimary);
        }
    }

    inline LRESULT CALLBACK CheckSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                              LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT)
        {
            PaintClient(hWnd, [hWnd](HDC dc, const RECT& rc) { PaintCheck(hWnd, dc, rc); });
            return 0;
        }
        if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hWnd, CheckSubclassProc, 108);
            return DefSubclassProc(hWnd, msg, wParam, lParam);
        }
        LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
        switch (msg)
        {
        case BM_SETCHECK:
        case WM_LBUTTONUP:
        case WM_KEYUP:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_ENABLE:
        case WM_SETTEXT:
            InvalidateRect(hWnd, NULL, FALSE);
            break;
        default:
            break;
        }
        return result;
    }

    // ---- edit: square light border drawn over the native paint ----

    inline void DrawEditBorder(HWND hWnd)
    {
        RECT rc;
        GetClientRect(hWnd, &rc);
        HDC dc = GetDC(hWnd);
        bool focused = GetFocus() == hWnd;
        bool enabled = IsWindowEnabled(hWnd) != FALSE;
        FrameColor(dc, rc, !enabled ? kBorder
                                    : (focused ? kPrimary : kBorderStrong));
        ReleaseDC(hWnd, dc);
    }

    inline LRESULT CALLBACK EditSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                             LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_NCPAINT) return 0;
        if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hWnd, EditSubclassProc, 109);
            return DefSubclassProc(hWnd, msg, wParam, lParam);
        }
        LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
        if (msg == WM_PAINT || msg == WM_SETFOCUS || msg == WM_KILLFOCUS ||
            msg == WM_ENABLE)
            DrawEditBorder(hWnd);
        return result;
    }


    // ---- status bar: #F4F5F7, light separators (themed bar ignores
    // SB_SETBKCOLOR, so paint it directly; text/parts stay native) ----

    inline void PaintStatus(HWND hWnd, HDC dc, const RECT& rc)
    {
        FillColor(dc, rc, kLightGray);
        RECT top = { rc.left, rc.top, rc.right, rc.top + 1 };
        FillColor(dc, top, kBorder);
        int count = static_cast<int>(SendMessageW(hWnd, SB_GETPARTS, 0, 0));
        for (int i = 0; i < count; ++i)
        {
            RECT part;
            if (!SendMessageW(hWnd, SB_GETRECT, i,
                              reinterpret_cast<LPARAM>(&part)))
                continue;
            int len = LOWORD(SendMessageW(hWnd, SB_GETTEXTLENGTH, i, 0));
            if (len > 0)
            {
                wchar_t text[512] = {};
                if (len < _countof(text))
                {
                    SendMessageW(hWnd, SB_GETTEXT, i,
                                 reinterpret_cast<LPARAM>(text));
                    RECT textRc = { part.left + 6, rc.top, part.right - 4, rc.bottom };
                    DrawLabel(dc, hWnd, text, textRc, DT_LEFT | DT_VCENTER, kText);
                }
            }
            if (i + 1 < count)
            {
                RECT sep = { part.right - 1, rc.top + 4,
                             part.right, rc.bottom - 4 };
                FillColor(dc, sep, kBorderStrong);
            }
        }
        if (GetWindowLongPtrW(hWnd, GWL_STYLE) & SBARS_SIZEGRIP)
        {
            HPEN pen = CreatePen(PS_SOLID, 1, kBorderStrong);
            HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
            for (int i = 0; i < 3; ++i)
            {
                int d = 4 + i * 4;
                MoveToEx(dc, rc.right - d, rc.bottom - 2, NULL);
                LineTo(dc, rc.right - 2, rc.bottom - d);
            }
            SelectObject(dc, oldPen);
            DeleteObject(pen);
        }
    }

    inline LRESULT CALLBACK StatusSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                               LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_ERASEBKGND) return 1;
        if (msg == WM_PAINT)
        {
            PaintClient(hWnd, [hWnd](HDC dc, const RECT& rc) { PaintStatus(hWnd, dc, rc); });
            return 0;
        }
        if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hWnd, StatusSubclassProc, 111);
            return DefSubclassProc(hWnd, msg, wParam, lParam);
        }
        LRESULT result = DefSubclassProc(hWnd, msg, wParam, lParam);
        if (msg == SB_SETTEXT || msg == SB_SETPARTS || msg == WM_SIZE ||
            msg == WM_SETTEXT)
            InvalidateRect(hWnd, NULL, FALSE);
        return result;
    }

    // Apply the v1.46 painting to one control (dispatch by class).
    // Safe to call repeatedly: subclasses are installed once only.
    // In particular the combo dropdown list must be styled once only --
    // restyling on every WM_CTLCOLORLISTBOX invalidates during paint
    // and the dropdown flickers badly on hover.
    inline void StyleControl(HWND hWnd)
    {
        if (!hWnd) return;
        if (ClassIs(hWnd, L"SysTabControl32"))
        {
            if (SubclassOnce(hWnd, TabSubclassProc, 102))
                InvalidateTabStrip(hWnd);
        }
        else if (ClassIs(hWnd, L"SysListView32"))
        {
            ListView_SetBkColor(hWnd, kBackground);
            ListView_SetTextBkColor(hWnd, kBackground);
            ListView_SetTextColor(hWnd, kText);
            SetWindowTheme(hWnd, L"Explorer", NULL);
            if (HWND header = ListView_GetHeader(hWnd)) StyleControl(header);
            if (SubclassOnce(hWnd, ScrollSubclassProc, 107))
                RedrawWindow(hWnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
        }
        else if (ClassIs(hWnd, L"SysHeader32"))
        {
            if (SubclassOnce(hWnd, HeaderSubclassProc, 103))
                InvalidateRect(hWnd, NULL, FALSE);
        }
        else if (ClassIs(hWnd, L"SysTreeView32"))
        {
            TreeView_SetBkColor(hWnd, kBackground);
            TreeView_SetTextColor(hWnd, kText);
            TreeView_SetLineColor(hWnd, kBorder);
            SetWindowTheme(hWnd, L"Explorer", NULL);
            if (SubclassOnce(hWnd, ScrollSubclassProc, 107))
                RedrawWindow(hWnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
        }
        else if (ClassIs(hWnd, L"ListBox") || ClassIs(hWnd, L"ComboLBox"))
        {
            if (!SubclassOnce(hWnd, ScrollSubclassProc, 107)) return;
            SetWindowTheme(hWnd, L"Explorer", NULL);
            InvalidateRect(hWnd, NULL, FALSE);
            RedrawWindow(hWnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
        }
        else if (ClassIs(hWnd, L"ComboBox"))
        {
            if (SubclassOnce(hWnd, ComboSubclassProc, 104))
                InvalidateRect(hWnd, NULL, FALSE);
            // Dropdown item height: the native height (15px at the
            // dialog font) clips Korean fallback glyphs in the list
            // (measured on the real settings dialog, v1.8.63 capture:
            // rows overlapped/cut). Grow list items to the font line
            // height plus padding; the closed field height is kept.
            HDC dc = GetDC(hWnd);
            if (dc)
            {
                HGDIOBJ oldFont = SelectControlFont(dc, hWnd);
                TEXTMETRICW tm = {};
                if (GetTextMetricsW(dc, &tm))
                {
                    int want = tm.tmHeight + tm.tmExternalLeading + 6;
                    LRESULT cur = SendMessageW(hWnd, CB_GETITEMHEIGHT, 0, 0);
                    if (cur != CB_ERR && cur < want)
                        SendMessageW(hWnd, CB_SETITEMHEIGHT, 0,
                                     static_cast<LPARAM>(want));
                }
                if (oldFont) SelectObject(dc, oldFont);
                ReleaseDC(hWnd, dc);
            }
        }
        else if (ClassIs(hWnd, L"msctls_statusbar32"))
        {
            if (SubclassOnce(hWnd, StatusSubclassProc, 111))
                InvalidateRect(hWnd, NULL, FALSE);
        }
        else if (ClassIs(hWnd, L"msctls_progress32"))
        {
            if (SubclassOnce(hWnd, ProgressSubclassProc, 106))
                InvalidateRect(hWnd, NULL, FALSE);
        }
        else if (IsGroupBox(hWnd))
        {
            if (SubclassOnce(hWnd, GroupBoxSubclassProc, 105))
                InvalidateRect(hWnd, NULL, FALSE);
        }
        else if (IsCheckOrRadio(hWnd))
        {
            if (SubclassOnce(hWnd, CheckSubclassProc, 108))
                InvalidateRect(hWnd, NULL, FALSE);
        }
        else if (ClassIs(hWnd, L"Edit"))
        {
            LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
            LONG_PTR exStyle = GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
            // Deliberately borderless read-only edits (download info
            // filename) stay borderless: no frame, no margins.
            if (!(style & WS_BORDER) && !(exStyle & WS_EX_CLIENTEDGE) &&
                !(style & (WS_VSCROLL | WS_HSCROLL)))
                return;
            if (style & (WS_VSCROLL | WS_HSCROLL))
            {
                if (SubclassOnce(hWnd, ScrollSubclassProc, 107))
                    RedrawWindow(hWnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
            }
            else if (SubclassOnce(hWnd, EditSubclassProc, 109))
            {
                // Drop the sunken native border, draw a square light
                // border instead. Rect and click area do not change.
                SetWindowLongPtrW(hWnd, GWL_STYLE, style & ~WS_BORDER);
                LONG_PTR ex = GetWindowLongPtrW(hWnd, GWL_EXSTYLE);
                if (ex & WS_EX_CLIENTEDGE)
                    SetWindowLongPtrW(hWnd, GWL_EXSTYLE, ex & ~WS_EX_CLIENTEDGE);
                SendMessageW(hWnd, EM_SETMARGINS,
                             EC_LEFTMARGIN | EC_RIGHTMARGIN,
                             MAKELPARAM(8, 8));
                SetWindowPos(hWnd, NULL, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                 SWP_FRAMECHANGED);
                InvalidateRect(hWnd, NULL, FALSE);
            }
        }
    }

    inline BOOL CALLBACK StyleDialogChildProc(HWND hChild, LPARAM lParam)
    {
        int primaryId = static_cast<int>(lParam);
        StyleControl(hChild);
        if (IsPushButton(hChild))
            StyleButton(hChild, GetDlgCtrlID(hChild) == primaryId);
        return TRUE;
    }

    // Apply the v1.46 theme to a dialog: every control is restyled in
    // place (primaryId gets the blue fill). The dialog's default button
    // (Enter key) is preserved explicitly because BS_DEFPUSHBUTTON is
    // replaced by BS_OWNERDRAW.
    inline void ApplyDialogTheme(HWND hDlg, int primaryId)
    {
        StyleWindowCorners(hDlg);
        EnumChildWindows(hDlg, StyleDialogChildProc,
                         static_cast<LPARAM>(primaryId));
        if (primaryId != 0)
            SendMessageW(hDlg, DM_SETDEFID, static_cast<WPARAM>(primaryId), 0);
    }

    // WM_CTLCOLOR* handler shared by the dialogs and the main window.
    // Returns the brush to use, or NULL if the message is not handled.
    // Opaque white everywhere: transparent statics overprint their old
    // text, and themed controls would show gray parent rectangles.
    inline INT_PTR HandleCtlColor(UINT msg, WPARAM wParam, LPARAM lParam = 0)
    {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        HWND ctrl = reinterpret_cast<HWND>(lParam);
        switch (msg)
        {
        case WM_CTLCOLORDLG:
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, kText);
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        case WM_CTLCOLORSTATIC:
        {
            // Read-only edits arrive here too; short "label:" statics
            // become small gray section-style text.
            bool labelColon = false;
            if (ctrl && !ClassIs(ctrl, L"Edit"))
            {
                wchar_t text[128] = {};
                int len = GetWindowTextW(ctrl, text, _countof(text));
                labelColon = len > 0 && len <= 12 &&
                             (text[len - 1] == L':' || text[len - 1] == 0xFF1A);
            }
            bool enabled = !ctrl || IsWindowEnabled(ctrl) != FALSE;
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, !enabled ? kDisabledText
                                       : (labelColon ? kMutedText : kText));
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        }
        case WM_CTLCOLORBTN:
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, kText);
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        case WM_CTLCOLOREDIT:
        {
            bool enabled = !ctrl || IsWindowEnabled(ctrl) != FALSE;
            COLORREF bg = enabled ? kBackground : kLightGray;
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, bg);
            SetTextColor(hdc, enabled ? kText : kDisabledText);
            return reinterpret_cast<INT_PTR>(BrushFor(bg));
        }
        case WM_CTLCOLORLISTBOX:
            // Combo dropdown list: white contents. Style its scroll bar
            // once only (see StyleControl) or hover flickers.
            if (ctrl && ClassIs(ctrl, L"ComboLBox"))
                StyleControl(ctrl);
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, kText);
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        case WM_CTLCOLORSCROLLBAR:
            SetBkColor(hdc, kLightGray);
            return reinterpret_cast<INT_PTR>(LightGrayBrush());
        default:
            return 0;
        }
    }

    // ---- edit text vertical centering ----

    inline int EditLineHeight(HWND hEdit)
    {
        HDC hdc = GetDC(hEdit);
        HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hEdit, WM_GETFONT, 0, 0));
        HFONT hOld = hFont ? static_cast<HFONT>(SelectObject(hdc, hFont)) : NULL;
        TEXTMETRICW tm = {};
        GetTextMetricsW(hdc, &tm);
        if (hOld) SelectObject(hdc, hOld);
        ReleaseDC(hEdit, hdc);
        return tm.tmHeight;
    }

    // Single-line edits ignore the top of EM_SETRECT, so for dialog edits
    // (including password fields, which cannot be multiline) the box
    // height is fitted to the font and the box is re-centered on its
    // original center line. Width, left edge and label alignment stay.
    inline void FitEditHeightToFont(HWND hEdit)
    {
        if (!hEdit) return;
        HWND hParent = GetParent(hEdit);
        RECT rc;
        GetWindowRect(hEdit, &rc);
        POINT tl = { rc.left, rc.top };
        ScreenToClient(hParent, &tl);
        int width = rc.right - rc.left;
        int oldHeight = rc.bottom - rc.top;
        int lineHeight = EditLineHeight(hEdit);
        UINT dpi = GetDpiForWindow(hEdit);
        // Measured on the real EasyDownload dialogs (v1.8.62): with
        // 6px padding the glyph center sat ~2px above the box center,
        // so fit close to the line height.
        int padding = MulDiv(2, static_cast<int>(dpi), 96);
        if (padding < 2) padding = 2;
        int newHeight = lineHeight + padding;
        if (newHeight >= oldHeight) return;
        int newTop = tl.y + (oldHeight - newHeight) / 2;
        MoveWindow(hEdit, tl.x, newTop, width, newHeight, TRUE);
    }

    // For a multiline edit (the read-only address bar, created with
    // ES_MULTILINE), center the single line of text with EM_SETRECT and
    // keep it centered across resizes. The control rect and click area
    // do not change.
    inline void CenterMultilineEditText(HWND hEdit)
    {
        if (!hEdit) return;
        RECT rcClient;
        GetClientRect(hEdit, &rcClient);
        int lineHeight = EditLineHeight(hEdit);
        int top = (rcClient.bottom - lineHeight) / 2;
        if (top < 0) top = 0;
        DWORD margins = static_cast<DWORD>(SendMessageW(hEdit, EM_GETMARGINS, 0, 0));
        int leftMargin = LOWORD(margins);
        int rightMargin = HIWORD(margins);
        RECT rcFmt = { leftMargin, top,
                       rcClient.right - rightMargin, top + lineHeight };
        SendMessageW(hEdit, EM_SETRECT, 0, reinterpret_cast<LPARAM>(&rcFmt));
    }

    inline LRESULT CALLBACK CenteredEditSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                                     LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        if (msg == WM_ERASEBKGND)
        {
            // A multiline edit only paints inside its formatting rect;
            // the strips above/below it keep whatever was there before
            // (splitter/list trails after layout moves). Fill the whole
            // client area with the final white background ourselves.
            return EraseWhite(hWnd, reinterpret_cast<HDC>(wParam));
        }
        LRESULT r = DefSubclassProc(hWnd, msg, wParam, lParam);
        if (msg == WM_SIZE || msg == WM_SETFONT || msg == WM_WINDOWPOSCHANGED)
        {
            CenterMultilineEditText(hWnd);
        }
        else if (msg == WM_NCDESTROY)
        {
            RemoveWindowSubclass(hWnd, CenteredEditSubclassProc, 110);
        }
        return r;
    }

    inline void MakeEditTextCentered(HWND hEdit)
    {
        if (!hEdit) return;
        SubclassOnce(hEdit, CenteredEditSubclassProc, 110);
        CenterMultilineEditText(hEdit);
    }

    // ---- compatibility wrappers (v1.8.62 call sites) ----

    inline void StyleListHeader(HWND hListView)
    {
        StyleControl(hListView);
    }

    inline void StyleComboBox(HWND hCombo)
    {
        StyleControl(hCombo);
    }

    inline INT_PTR HandleEditComboCtlColor(UINT msg, WPARAM wParam, LPARAM lParam)
    {
        return HandleCtlColor(msg, wParam, lParam);
    }
}
}
