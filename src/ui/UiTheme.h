#pragma once

// clearMax v1.39 style design refresh (2027-01-01):
// Keep the existing UI structure, layout, click areas and rendering
// protections exactly as they are. Only colors change: white background,
// blue primary buttons, and dark areas (status bar / segment bar) become
// light gray. Custom drawing is double-buffered and invalidates only the
// changed control, never exposing an erased intermediate frame.
// Adapted from EasyZip v1.4.11 UiTheme.h for EasyDownload's structure.

#include <windows.h>
#include <stdlib.h>  // _countof
#include <commctrl.h>
#include <uxtheme.h>

#pragma comment(lib, "uxtheme.lib")

namespace EasyDownload
{
namespace UiTheme
{
    inline constexpr COLORREF kBackground    = RGB(255, 255, 255);
    inline constexpr COLORREF kLightGray     = RGB(243, 244, 246);
    inline constexpr COLORREF kSplitterGray  = RGB(229, 231, 235);
    inline constexpr COLORREF kBorder        = RGB(209, 213, 219);
    inline constexpr COLORREF kText          = RGB(31, 41, 55);
    inline constexpr COLORREF kMutedText     = RGB(107, 114, 128);
    inline constexpr COLORREF kPrimary       = RGB(37, 99, 235);
    inline constexpr COLORREF kPrimaryHover  = RGB(29, 78, 216);
    inline constexpr COLORREF kPrimaryPress  = RGB(30, 64, 175);
    inline constexpr COLORREF kSecondaryHover = RGB(239, 246, 255);
    inline constexpr COLORREF kSecondaryPress = RGB(219, 234, 254);
    inline constexpr COLORREF kDanger        = RGB(185, 28, 28);
    inline constexpr COLORREF kDangerHover   = RGB(254, 242, 242);
    inline constexpr COLORREF kDangerPress   = RGB(254, 226, 226);
    inline constexpr COLORREF kDisabledFill  = RGB(243, 244, 246);
    inline constexpr COLORREF kDisabledText  = RGB(156, 163, 175);

    inline HBRUSH BrushFor(COLORREF color)
    {
        // One brush per color, created once and kept for the process
        // lifetime (a handful of GDI objects, same pattern as a class brush).
        struct Entry { COLORREF color; HBRUSH brush; };
        static Entry entries[8] = {};
        static int count = 0;
        for (int i = 0; i < count; ++i)
        {
            if (entries[i].color == color) return entries[i].brush;
        }
        HBRUSH brush = CreateSolidBrush(color);
        if (count < 8)
        {
            entries[count++] = { color, brush };
        }
        return brush;
    }

    inline HBRUSH WhiteBrush()     { return BrushFor(kBackground); }
    inline HBRUSH LightGrayBrush() { return BrushFor(kLightGray); }

    // WM_ERASEBKGND for a white window/dialog. The fill color matches
    // the final background, so no intermediate frame is ever visible.
    inline BOOL EraseWhite(HWND hWnd, HDC hdc)
    {
        RECT rc;
        GetClientRect(hWnd, &rc);
        FillRect(hdc, &rc, WhiteBrush());
        return TRUE;
    }

    // WM_CTLCOLOR* handler shared by the dialogs and the main window.
    // Returns the brush to use, or NULL if the message is not handled.
    // SettingsDialog does not use this: it keeps its tab-page theme
    // texture with transparent statics (see SettingsDialog.cpp).
    inline INT_PTR HandleCtlColor(UINT msg, WPARAM wParam)
    {
        HDC hdc = reinterpret_cast<HDC>(wParam);
        switch (msg)
        {
        case WM_CTLCOLORDLG:
            // Opaque white: themed checkboxes draw their background from
            // the parent dialog brush, so a transparent/null brush here
            // left COLOR_BTNFACE gray rectangles behind them.
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, kText);
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        case WM_CTLCOLORSTATIC:
            // Opaque white: transparent statics do not erase their old
            // text, so frequently updated labels (progress status/speed,
            // updated every 100ms) overprinted themselves.
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, kText);
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        case WM_CTLCOLORBTN:
            // Checkboxes/group boxes: opaque white to match the dialog.
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, kText);
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, kBackground);
            SetTextColor(hdc, kText);
            return reinterpret_cast<INT_PTR>(WhiteBrush());
        default:
            return 0;
        }
    }

    // ---- Owner-drawn push buttons (same window, same rect, same clicks) ----

    inline const wchar_t* PrimaryProp()  { return L"EasyDownloadUiPrimary"; }
    inline const wchar_t* DangerProp()   { return L"EasyDownloadUiDanger"; }
    inline const wchar_t* HoverProp()    { return L"EasyDownloadUiHover"; }
    inline const wchar_t* ParentBgProp() { return L"EasyDownloadUiParentBg"; }

    inline LRESULT CALLBACK ButtonSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                               LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        switch (msg)
        {
        case WM_MOUSEMOVE:
        {
            if (!GetPropW(hWnd, HoverProp()))
            {
                SetPropW(hWnd, HoverProp(), reinterpret_cast<HANDLE>(1));
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hWnd, NULL, FALSE);
            }
            break;
        }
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
            RemovePropW(hWnd, DangerProp());
            RemovePropW(hWnd, HoverProp());
            RemovePropW(hWnd, ParentBgProp());
            RemoveWindowSubclass(hWnd, ButtonSubclassProc, 1);
            break;
        }
        return DefSubclassProc(hWnd, msg, wParam, lParam);
    }

    // Convert a native push button to owner-drawn in place. The control
    // keeps its ID, position, size, tab stop and click behavior; only the
    // painting changes.
    inline void StyleButton(HWND hButton, bool primary, bool parentBg = false,
                            bool danger = false)
    {
        if (!hButton) return;
        LONG_PTR style = GetWindowLongPtrW(hButton, GWL_STYLE);
        style = (style & ~BS_TYPEMASK) | BS_OWNERDRAW;
        SetWindowLongPtrW(hButton, GWL_STYLE, style);
        SetPropW(hButton, PrimaryProp(), reinterpret_cast<HANDLE>(static_cast<INT_PTR>(primary ? 1 : 0)));
        SetPropW(hButton, DangerProp(), reinterpret_cast<HANDLE>(static_cast<INT_PTR>(danger ? 1 : 0)));
        SetPropW(hButton, ParentBgProp(), reinterpret_cast<HANDLE>(static_cast<INT_PTR>(parentBg ? 1 : 0)));
        SetWindowSubclass(hButton, ButtonSubclassProc, 1, 0);
        InvalidateRect(hButton, NULL, FALSE);
    }

    struct StyleDialogButtonsCtx { int primaryId; RECT tabRect; bool hasTab; };

    inline BOOL CALLBACK StyleDialogButtonsProc(HWND hChild, LPARAM lParam)
    {
        StyleDialogButtonsCtx* ctx = reinterpret_cast<StyleDialogButtonsCtx*>(lParam);
        int primaryId = ctx->primaryId;
        wchar_t cls[32] = { 0 };
        GetClassNameW(hChild, cls, _countof(cls));
        if (lstrcmpiW(cls, L"Button") == 0)
        {
            LONG_PTR style = GetWindowLongPtrW(hChild, GWL_STYLE);
            LONG_PTR type = style & BS_TYPEMASK;
            if (!ctx->hasTab &&
                (type == BS_CHECKBOX || type == BS_AUTOCHECKBOX ||
                 type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON ||
                 type == BS_3STATE || type == BS_AUTO3STATE))
            {
                // Themed checkboxes paint a COLOR_BTNFACE parent
                // background rectangle, which shows as a gray patch on
                // the white dialog. Without the theme they use the
                // WM_CTLCOLORBTN white brush. (Settings keeps the theme:
                // its tab-page texture matches the checkbox background.)
                SetWindowTheme(hChild, L"", L"");
                InvalidateRect(hChild, NULL, TRUE);
            }
            if (type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON)
            {
                bool parentBg = false;
                if (ctx->hasTab)
                {
                    RECT rcBtn;
                    GetWindowRect(hChild, &rcBtn);
                    POINT center = { (rcBtn.left + rcBtn.right) / 2,
                                     (rcBtn.top + rcBtn.bottom) / 2 };
                    parentBg = PtInRect(&ctx->tabRect, center) != FALSE;
                }
                StyleButton(hChild, GetDlgCtrlID(hChild) == primaryId, parentBg);
            }
        }
        return TRUE;
    }

    // Apply the white theme to a dialog: restyle every push button
    // (primaryId gets the blue fill). The dialog's default button
    // (Enter key) is preserved explicitly because BS_DEFPUSHBUTTON is
    // replaced by BS_OWNERDRAW; callers pass the original default ID.
    inline void ApplyDialogTheme(HWND hDlg, int primaryId)
    {
        StyleDialogButtonsCtx ctx = { primaryId, { 0, 0, 0, 0 }, false };
        // Find a tab control (Settings) so buttons on its page can draw
        // the page background at their rounded corners.
        for (HWND hChild = GetWindow(hDlg, GW_CHILD); hChild;
             hChild = GetWindow(hChild, GW_HWNDNEXT))
        {
            wchar_t cls[32] = { 0 };
            GetClassNameW(hChild, cls, _countof(cls));
            if (lstrcmpiW(cls, L"SysTabControl32") == 0)
            {
                GetWindowRect(hChild, &ctx.tabRect);
                ctx.hasTab = true;
                break;
            }
        }
        EnumChildWindows(hDlg, StyleDialogButtonsProc,
                         reinterpret_cast<LPARAM>(&ctx));
        if (primaryId != 0)
        {
            SendMessageW(hDlg, DM_SETDEFID, static_cast<WPARAM>(primaryId), 0);
        }
    }

    // WM_DRAWITEM handler. Returns TRUE when the item was a themed button.
    // Painting is double-buffered: the whole button is composed in a
    // memory DC and copied once, so no erased/partial frame is shown.
    // The rounded corners show the final parent background (white, or
    // the Settings tab page), never a gray square patch.
    inline BOOL HandleDrawItem(LPARAM lParam)
    {
        DRAWITEMSTRUCT* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (!dis || dis->CtlType != ODT_BUTTON) return FALSE;
        HWND hButton = dis->hwndItem;
        if (!hButton) return FALSE;
        LONG_PTR style = GetWindowLongPtrW(hButton, GWL_STYLE);
        if ((style & BS_TYPEMASK) != BS_OWNERDRAW) return FALSE;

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

        HDC hdcMem = CreateCompatibleDC(dis->hDC);
        HBITMAP hBmp = CreateCompatibleBitmap(dis->hDC, w, h);
        HBITMAP hOldBmp = static_cast<HBITMAP>(SelectObject(hdcMem, hBmp));

        RECT rcMem = { 0, 0, w, h };
        FillRect(hdcMem, &rcMem, WhiteBrush());
        if (GetPropW(hButton, ParentBgProp()) != NULL)
        {
            DrawThemeParentBackground(hButton, hdcMem, &rcMem);
        }

        COLORREF fill, border, textColor;
        if (disabled)
        {
            fill = kDisabledFill;
            border = kBorder;
            textColor = kDisabledText;
        }
        else if (primary)
        {
            fill = pressed ? kPrimaryPress : (hover ? kPrimaryHover : kPrimary);
            border = fill;
            textColor = RGB(255, 255, 255);
        }
        else if (danger)
        {
            fill = pressed ? kDangerPress : (hover ? kDangerHover : kBackground);
            border = (hover || pressed) ? kDanger : kBorder;
            textColor = kDanger;
        }
        else
        {
            fill = pressed ? kSecondaryPress : (hover ? kSecondaryHover : kBackground);
            border = (hover || pressed) ? kPrimary : kBorder;
            textColor = kText;
        }

        UINT dpi = GetDpiForWindow(hButton);
        int radius = MulDiv(6, static_cast<int>(dpi), 96);
        if (radius < 2) radius = 2;

        HBRUSH hFill = CreateSolidBrush(fill);
        HPEN hPen = CreatePen(PS_SOLID, 1, border);
        HBRUSH hOldBrush = static_cast<HBRUSH>(SelectObject(hdcMem, hFill));
        HPEN hOldPen = static_cast<HPEN>(SelectObject(hdcMem, hPen));
        RoundRect(hdcMem, 0, 0, w, h, radius * 2, radius * 2);
        SelectObject(hdcMem, hOldBrush);
        SelectObject(hdcMem, hOldPen);
        DeleteObject(hFill);
        DeleteObject(hPen);

        wchar_t text[256] = { 0 };
        GetWindowTextW(hButton, text, _countof(text));
        HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hButton, WM_GETFONT, 0, 0));
        HFONT hOldFont = hFont ? static_cast<HFONT>(SelectObject(hdcMem, hFont)) : NULL;
        SetBkMode(hdcMem, TRANSPARENT);
        SetTextColor(hdcMem, textColor);
        UINT dtFlags = DT_CENTER | DT_VCENTER | DT_SINGLELINE;
        if (dis->itemState & ODS_NOACCEL) dtFlags |= DT_HIDEPREFIX;
        DrawTextW(hdcMem, text, -1, &rcMem, dtFlags);
        if (hOldFont) SelectObject(hdcMem, hOldFont);

        if (focused && !disabled)
        {
            RECT rcFocus = rcMem;
            int inset = MulDiv(3, static_cast<int>(dpi), 96);
            if (inset < 2) inset = 2;
            InflateRect(&rcFocus, -inset, -inset);
            DrawFocusRect(hdcMem, &rcFocus);
        }

        BitBlt(dis->hDC, rc.left, rc.top, w, h, hdcMem, 0, 0, SRCCOPY);
        SelectObject(hdcMem, hOldBmp);
        DeleteObject(hBmp);
        DeleteDC(hdcMem);
        return TRUE;
    }

    // ---- Edit text vertical centering ----

    inline int EditLineHeight(HWND hEdit)
    {
        HDC hdc = GetDC(hEdit);
        HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hEdit, WM_GETFONT, 0, 0));
        HFONT hOld = hFont ? static_cast<HFONT>(SelectObject(hdc, hFont)) : NULL;
        TEXTMETRICW tm = { 0 };
        GetTextMetricsW(hdc, &tm);
        if (hOld) SelectObject(hdc, hOld);
        ReleaseDC(hEdit, hdc);
        return tm.tmHeight;
    }

    // Single-line edits ignore the top of EM_SETRECT, so the box height
    // is fitted to the font and the box is re-centered on its original
    // center line. Width, left edge and label alignment stay; the text
    // then sits vertically centered in the box.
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
        // Measured on the real dialogs: with 6px padding the glyph
        // center sat ~2px above the box center (the edit draws text
        // at a fixed top offset), so fit the box close to the line
        // height and let the re-centering place the text centrally.
        int padding = MulDiv(2, static_cast<int>(dpi), 96);
        if (padding < 2) padding = 2;
        int newHeight = lineHeight + padding;
        if (newHeight >= oldHeight) return;
        int newTop = tl.y + (oldHeight - newHeight) / 2;
        MoveWindow(hEdit, tl.x, newTop, width, newHeight, TRUE);
    }
    // ---- ListView header row: light gray (themed header is white) ----
    // The themed header sends NM_CUSTOMDRAW prepaint but ignores the
    // item stage (measured: header stayed #FFFFFF), so the header is
    // subclassed and painted double-buffered here: light-gray fill,
    // column text, hairline dividers. All mouse messages go to
    // DefSubclassProc, so column click/resize/drag, widths and the
    // list itself are untouched; only painting changes.
    inline const wchar_t* HeaderHotProp()     { return L"EasyDownloadUiHeaderHot"; }
    inline const wchar_t* HeaderPressedProp() { return L"EasyDownloadUiHeaderPressed"; }

    inline int HeaderItemFromPoint(HWND hHeader, LPARAM lParam)
    {
        HDHITTESTINFO ht = { 0 };
        ht.pt.x = static_cast<short>(LOWORD(lParam));
        ht.pt.y = static_cast<short>(HIWORD(lParam));
        return static_cast<int>(SendMessageW(hHeader, HDM_HITTEST, 0,
                                             reinterpret_cast<LPARAM>(&ht)));
    }

    inline void PaintListHeader(HWND hHeader, HDC hdc)
    {
        RECT rc;
        GetClientRect(hHeader, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w <= 0 || h <= 0) return;
        HDC mem = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP oldBmp = static_cast<HBITMAP>(SelectObject(mem, bmp));
        FillRect(mem, &rc, LightGrayBrush());
        HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hHeader, WM_GETFONT, 0, 0));
        HFONT hOldFont = hFont ? static_cast<HFONT>(SelectObject(mem, hFont)) : NULL;
        SetBkMode(mem, TRANSPARENT);
        SetTextColor(mem, kText);
        UINT dpi = GetDpiForWindow(hHeader);
        int hot = static_cast<int>(reinterpret_cast<INT_PTR>(GetPropW(hHeader, HeaderHotProp()))) - 1;
        int pressed = static_cast<int>(reinterpret_cast<INT_PTR>(GetPropW(hHeader, HeaderPressedProp()))) - 1;
        int count = Header_GetItemCount(hHeader);
        HPEN pen = CreatePen(PS_SOLID, 1, kBorder);
        HPEN oldPen = static_cast<HPEN>(SelectObject(mem, pen));
        for (int i = 0; i < count; ++i)
        {
            RECT ir;
            if (!Header_GetItemRect(hHeader, i, &ir)) continue;
            if (i == pressed || i == hot)
            {
                FillRect(mem, &ir, BrushFor(kSplitterGray));
            }
            MoveToEx(mem, ir.right - 1, ir.top, NULL);
            LineTo(mem, ir.right - 1, ir.bottom);
            wchar_t text[128] = { 0 };
            HDITEMW item = { 0 };
            item.mask = HDI_TEXT | HDI_FORMAT;
            item.pszText = text;
            item.cchTextMax = _countof(text);
            Header_GetItem(hHeader, i, &item);
            RECT tr = ir;
            tr.left += MulDiv(6, static_cast<int>(dpi), 96);
            tr.right -= MulDiv(4, static_cast<int>(dpi), 96);
            UINT flags = DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
            if (item.fmt & HDF_CENTER) flags |= DT_CENTER;
            else if (item.fmt & HDF_RIGHT) flags |= DT_RIGHT;
            else flags |= DT_LEFT;
            DrawTextW(mem, text, -1, &tr, flags);
        }
        MoveToEx(mem, rc.left, rc.bottom - 1, NULL);
        LineTo(mem, rc.right, rc.bottom - 1);
        SelectObject(mem, oldPen);
        DeleteObject(pen);
        if (hOldFont) SelectObject(mem, hOldFont);
        BitBlt(hdc, rc.left, rc.top, w, h, mem, 0, 0, SRCCOPY);
        SelectObject(mem, oldBmp);
        DeleteObject(bmp);
        DeleteDC(mem);
    }

    inline LRESULT CALLBACK HeaderSubclassProc(HWND hWnd, UINT msg, WPARAM wParam,
                                               LPARAM lParam, UINT_PTR, DWORD_PTR)
    {
        switch (msg)
        {
        case WM_ERASEBKGND:
            return 1; // painted double-buffered in WM_PAINT
        case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            PaintListHeader(hWnd, hdc);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
        {
            int item = HeaderItemFromPoint(hWnd, lParam);
            int hot = static_cast<int>(reinterpret_cast<INT_PTR>(GetPropW(hWnd, HeaderHotProp()))) - 1;
            if (item != hot)
            {
                SetPropW(hWnd, HeaderHotProp(),
                         reinterpret_cast<HANDLE>(static_cast<INT_PTR>(item + 1)));
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hWnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hWnd, NULL, FALSE);
            }
            break;
        }
        case WM_MOUSELEAVE:
            RemovePropW(hWnd, HeaderHotProp());
            RemovePropW(hWnd, HeaderPressedProp());
            InvalidateRect(hWnd, NULL, FALSE);
            break;
        case WM_LBUTTONDOWN:
            SetPropW(hWnd, HeaderPressedProp(),
                     reinterpret_cast<HANDLE>(static_cast<INT_PTR>(HeaderItemFromPoint(hWnd, lParam) + 1)));
            InvalidateRect(hWnd, NULL, FALSE);
            break;
        case WM_LBUTTONUP:
            RemovePropW(hWnd, HeaderPressedProp());
            InvalidateRect(hWnd, NULL, FALSE);
            break;
        case WM_NCDESTROY:
            RemovePropW(hWnd, HeaderHotProp());
            RemovePropW(hWnd, HeaderPressedProp());
            RemoveWindowSubclass(hWnd, HeaderSubclassProc, 3);
            break;
        }
        return DefSubclassProc(hWnd, msg, wParam, lParam);
    }

    inline void StyleListHeader(HWND hListView)
    {
        if (!hListView) return;
        HWND hHeader = ListView_GetHeader(hListView);
        if (!hHeader) return;
        SetWindowSubclass(hHeader, HeaderSubclassProc, 3, 0);
        InvalidateRect(hHeader, NULL, FALSE);
    }

    // ---- Combo boxes: light gray closed field + dropdown ----
    // The themed combo ignores WM_CTLCOLOR* for its closed field
    // (measured #FDFDFD). With the theme off for just the combo, the
    // classic combo uses the WM_CTLCOLOREDIT brush for the field,
    // WM_CTLCOLORLISTBOX for the dropdown list, and paints its button
    // #F0F0F0. Selection, keyboard and dropdown behavior are unchanged.
    inline void StyleComboBox(HWND hCombo)
    {
        if (!hCombo) return;
        SetWindowTheme(hCombo, L"", L"");
        InvalidateRect(hCombo, NULL, TRUE);
    }

    // WM_CTLCOLOREDIT / WM_CTLCOLORLISTBOX for a dialog that has both
    // edits (white) and combos (light gray). Returns 0 if not handled.
    inline INT_PTR HandleEditComboCtlColor(UINT msg, WPARAM wParam, LPARAM lParam)
    {
        if (msg != WM_CTLCOLOREDIT && msg != WM_CTLCOLORLISTBOX) return 0;
        wchar_t cls[32] = { 0 };
        GetClassNameW(reinterpret_cast<HWND>(lParam), cls, _countof(cls));
        HDC hdc = reinterpret_cast<HDC>(wParam);
        SetBkMode(hdc, OPAQUE);
        SetTextColor(hdc, kText);
        if (lstrcmpiW(cls, L"ComboBox") == 0 || lstrcmpiW(cls, L"ComboLBox") == 0)
        {
            SetBkColor(hdc, kLightGray);
            return reinterpret_cast<INT_PTR>(LightGrayBrush());
        }
        SetBkColor(hdc, kBackground);
        return reinterpret_cast<INT_PTR>(WhiteBrush());
    }
}
}
