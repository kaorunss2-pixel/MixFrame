#include "GuiDarkMode.h"

#include <dwmapi.h>
#include <uxtheme.h>
#include <algorithm>
#include <cwchar>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "Dwmapi.lib")
#pragma comment(lib, "Uxtheme.lib")
#pragma comment(lib, "Gdi32.lib")
#pragma comment(lib, "Comctl32.lib")

namespace MixFrame
{
    namespace Gui
    {
        namespace
        {
            enum class PreferredAppMode
            {
                Default = 0,
                AllowDark = 1,
                ForceDark = 2,
                ForceLight = 3,
                Max = 4
            };

            using fnSetPreferredAppMode = PreferredAppMode(WINAPI*)(PreferredAppMode appMode);
            using fnFlushMenuThemes = void(WINAPI*)();

            bool g_UxThemeApiResolved = false;
            fnSetPreferredAppMode g_SetPreferredAppMode = nullptr;
            fnFlushMenuThemes g_FlushMenuThemes = nullptr;

            void ResolveUxThemeDarkApi()
            {
                if (g_UxThemeApiResolved)
                    return;

                g_UxThemeApiResolved = true;
                HMODULE hUxTheme = GetModuleHandleW(L"uxtheme.dll");
                if (hUxTheme == nullptr)
                {
                    hUxTheme = LoadLibraryW(L"uxtheme.dll");
                }

                if (hUxTheme != nullptr)
                {
                    g_SetPreferredAppMode = reinterpret_cast<fnSetPreferredAppMode>(
                        GetProcAddress(hUxTheme, MAKEINTRESOURCEA(135))
                        );
                    g_FlushMenuThemes = reinterpret_cast<fnFlushMenuThemes>(
                        GetProcAddress(hUxTheme, MAKEINTRESOURCEA(136))
                        );
                }
            }

            void ApplyImmersionAndMenuTheme(bool enabled)
            {
                ResolveUxThemeDarkApi();
                if (g_SetPreferredAppMode != nullptr)
                {
                    g_SetPreferredAppMode(
                        enabled ? PreferredAppMode::ForceDark : PreferredAppMode::Default
                    );
                }
                if (g_FlushMenuThemes != nullptr)
                {
                    g_FlushMenuThemes();
                }
            }

            void ApplyDwmDarkTitleBar(HWND hwnd, bool enabled)
            {
                if (hwnd == nullptr || !IsWindow(hwnd))
                    return;

                const BOOL useDark = enabled ? TRUE : FALSE;
                if (FAILED(DwmSetWindowAttribute(hwnd, 20, &useDark, sizeof(useDark))))
                {
                    DwmSetWindowAttribute(hwnd, 19, &useDark, sizeof(useDark));
                }
            }

            std::wstring GetWindowClassNameUpper(HWND hwnd)
            {
                wchar_t buf[128]{};
                const int len = GetClassNameW(hwnd, buf, 127);
                if (len <= 0)
                    return std::wstring();

                std::wstring result(buf, static_cast<size_t>(len));
                for (size_t i = 0; i < result.size(); ++i)
                {
                    result[i] = static_cast<wchar_t>(towupper(result[i]));
                }
                return result;
            }

            std::wstring GetControlTextSafe(HWND hwnd)
            {
                if (hwnd == nullptr || !IsWindow(hwnd))
                    return std::wstring();

                const int len = GetWindowTextLengthW(hwnd);
                if (len <= 0)
                    return std::wstring();

                std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
                const int copied = GetWindowTextW(hwnd, &buf[0], len + 1);
                if (copied <= 0)
                    return std::wstring();

                buf.resize(static_cast<size_t>(copied));
                return buf;
            }

            struct GdiResources
            {
                HBRUSH windowBgBrush = nullptr;
                HBRUSH controlBgBrush = nullptr;
                HBRUSH controlHoverBrush = nullptr;
                HBRUSH accentBrush = nullptr;
                HPEN borderPen = nullptr;
                HPEN accentPen = nullptr;

                explicit GdiResources(const DarkPalette& palette)
                {
                    windowBgBrush = CreateSolidBrush(palette.windowBg);
                    controlBgBrush = CreateSolidBrush(palette.controlBg);
                    controlHoverBrush = CreateSolidBrush(palette.controlHoverBg);
                    accentBrush = CreateSolidBrush(palette.accent);
                    borderPen = CreatePen(PS_SOLID, 1, palette.border);
                    accentPen = CreatePen(PS_SOLID, 1, palette.accent);
                }

                ~GdiResources()
                {
                    if (windowBgBrush) { DeleteObject(windowBgBrush); windowBgBrush = nullptr; }
                    if (controlBgBrush) { DeleteObject(controlBgBrush); controlBgBrush = nullptr; }
                    if (controlHoverBrush) { DeleteObject(controlHoverBrush); controlHoverBrush = nullptr; }
                    if (accentBrush) { DeleteObject(accentBrush); accentBrush = nullptr; }
                    if (borderPen) { DeleteObject(borderPen); borderPen = nullptr; }
                    if (accentPen) { DeleteObject(accentPen); accentPen = nullptr; }
                }

                GdiResources(const GdiResources&) = delete;
                GdiResources& operator=(const GdiResources&) = delete;
            };

            struct DarkThemeState
            {
                bool enabled = true;
                DarkPalette palette{};
                std::shared_ptr<GdiResources> gdi{};
            };

            std::mutex g_DarkMutex{};
            constexpr UINT_PTR kSubclassId = 0x4D46444D;
            std::unordered_map<HWND, DarkThemeState> g_WindowStates{};
            std::unordered_map<HWND, DarkThemeState> g_ControlStates{};

            // Not needed anymore: controls use WS_CLIPSIBLINGS (z-order hack removed)
            inline void RaiseVisibleSiblingControlsAboveTab(HWND) {}

            void PaintDoubleBuffered(
                HWND hwnd,
                HDC targetDc,
                const RECT& rc,
                const DarkThemeState& st,
                const std::wstring& cls
            )
            {
                if (!st.gdi)
                    return;

                const int w = rc.right - rc.left;
                const int h = rc.bottom - rc.top;
                if (w <= 0 || h <= 0)
                    return;

                HDC memDc = CreateCompatibleDC(targetDc);
                HBITMAP memBmp = CreateCompatibleBitmap(targetDc, w, h);
                HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

                HFONT font = reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
                HGDIOBJ oldFont = (font != nullptr) ? SelectObject(memDc, font) : nullptr;

                const bool enabled = (IsWindowEnabled(hwnd) != FALSE);
                POINT pt{};
                GetCursorPos(&pt);
                ScreenToClient(hwnd, &pt);
                const bool hovered = enabled && (PtInRect(&rc, pt) != FALSE);

                if (cls == L"BUTTON")
                {
                    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
                    const DWORD btnType = static_cast<DWORD>(style & 0x0F);
                    const std::wstring text = GetControlTextSafe(hwnd);

                    if (btnType == BS_AUTOCHECKBOX || btnType == BS_CHECKBOX || btnType == BS_3STATE || btnType == BS_AUTO3STATE)
                    {
                        FillRect(memDc, &rc, st.gdi->windowBgBrush);

                        const int boxSize = 15;
                        RECT boxRc{
                            1,
                            (h - boxSize) / 2,
                            1 + boxSize,
                            (h - boxSize) / 2 + boxSize
                        };

                        FillRect(memDc, &boxRc, hovered ? st.gdi->controlHoverBrush : st.gdi->controlBgBrush);

                        HGDIOBJ oldPen = SelectObject(memDc, st.gdi->borderPen);
                        HGDIOBJ oldBrush = SelectObject(memDc, GetStockObject(NULL_BRUSH));
                        Rectangle(memDc, boxRc.left, boxRc.top, boxRc.right, boxRc.bottom);

                        const LRESULT chkState = SendMessageW(hwnd, BM_GETCHECK, 0, 0);
                        if (chkState == BST_CHECKED)
                        {
                            HPEN pen = CreatePen(PS_SOLID, 2, st.palette.accent);
                            HGDIOBJ pOld = SelectObject(memDc, pen);
                            MoveToEx(memDc, boxRc.left + 3, boxRc.top + 8, nullptr);
                            LineTo(memDc, boxRc.left + 6, boxRc.bottom - 4);
                            LineTo(memDc, boxRc.right - 3, boxRc.top + 4);
                            SelectObject(memDc, pOld);
                            DeleteObject(pen);
                        }
                        else if (chkState == BST_INDETERMINATE)
                        {
                            RECT indRc{ boxRc.left + 3, boxRc.top + 6, boxRc.right - 3, boxRc.bottom - 6 };
                            FillRect(memDc, &indRc, st.gdi->accentBrush);
                        }

                        SelectObject(memDc, oldPen);
                        SelectObject(memDc, oldBrush);

                        RECT textRc{ boxRc.right + 7, 0, w, h };
                        SetBkMode(memDc, TRANSPARENT);
                        SetTextColor(memDc, enabled ? st.palette.text : st.palette.mutedText);
                        DrawTextW(memDc, text.c_str(), -1, &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                    }
                    else if (btnType == BS_AUTORADIOBUTTON || btnType == BS_RADIOBUTTON)
                    {
                        FillRect(memDc, &rc, st.gdi->windowBgBrush);

                        const int rSize = 15;
                        RECT cRc{
                            1,
                            (h - rSize) / 2,
                            1 + rSize,
                            (h - rSize) / 2 + rSize
                        };

                        HGDIOBJ oldPen = SelectObject(memDc, st.gdi->borderPen);
                        HGDIOBJ oldBrush = SelectObject(memDc, hovered ? st.gdi->controlHoverBrush : st.gdi->controlBgBrush);
                        Ellipse(memDc, cRc.left, cRc.top, cRc.right, cRc.bottom);

                        if (SendMessageW(hwnd, BM_GETCHECK, 0, 0) == BST_CHECKED)
                        {
                            HGDIOBJ dOld = SelectObject(memDc, st.gdi->accentBrush);
                            Ellipse(memDc, cRc.left + 4, cRc.top + 4, cRc.right - 4, cRc.bottom - 4);
                            SelectObject(memDc, dOld);
                        }

                        SelectObject(memDc, oldPen);
                        SelectObject(memDc, oldBrush);

                        RECT textRc{ cRc.right + 7, 0, w, h };
                        SetBkMode(memDc, TRANSPARENT);
                        SetTextColor(memDc, enabled ? st.palette.text : st.palette.mutedText);
                        DrawTextW(memDc, text.c_str(), -1, &textRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                    }
                    else if (btnType == BS_GROUPBOX)
                    {
                        FillRect(memDc, &rc, st.gdi->windowBgBrush);

                        RECT boxRc{ 0, 7, w, h };
                        HGDIOBJ oldPen = SelectObject(memDc, st.gdi->borderPen);
                        HGDIOBJ oldBrush = SelectObject(memDc, GetStockObject(NULL_BRUSH));
                        Rectangle(memDc, boxRc.left, boxRc.top, boxRc.right, boxRc.bottom);
                        SelectObject(memDc, oldPen);
                        SelectObject(memDc, oldBrush);

                        if (!text.empty())
                        {
                            RECT lblRc{ 10, 0, w - 10, 18 };
                            FillRect(memDc, &lblRc, st.gdi->windowBgBrush);
                            SetBkMode(memDc, TRANSPARENT);
                            SetTextColor(memDc, st.palette.mutedText);
                            DrawTextW(memDc, text.c_str(), -1, &lblRc, DT_LEFT | DT_SINGLELINE);
                        }
                    }
                    else
                    {
                        FillRect(memDc, &rc, hovered ? st.gdi->controlHoverBrush : st.gdi->controlBgBrush);

                        HGDIOBJ oldPen = SelectObject(memDc, st.gdi->borderPen);
                        HGDIOBJ oldBrush = SelectObject(memDc, GetStockObject(NULL_BRUSH));
                        Rectangle(memDc, 0, 0, w, h);
                        SelectObject(memDc, oldPen);
                        SelectObject(memDc, oldBrush);

                        SetBkMode(memDc, TRANSPARENT);
                        SetTextColor(memDc, enabled ? st.palette.text : st.palette.mutedText);
                        DrawTextW(memDc, text.c_str(), -1, const_cast<RECT*>(&rc), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                    }
                }
                else if (cls == L"SYSTABCONTROL32")
                {
                    FillRect(memDc, &rc, st.gdi->windowBgBrush);

                    const int tabCount = static_cast<int>(SendMessageW(hwnd, TCM_GETITEMCOUNT, 0, 0));
                    const int selIdx = static_cast<int>(SendMessageW(hwnd, TCM_GETCURSEL, 0, 0));

                    RECT bodyRc = rc;
                    if (tabCount > 0)
                    {
                        RECT firstRc{};
                        if (SendMessageW(hwnd, TCM_GETITEMRECT, 0, reinterpret_cast<LPARAM>(&firstRc)) != FALSE)
                        {
                            bodyRc.top = firstRc.bottom;
                        }
                    }

                    HGDIOBJ oldPen = SelectObject(memDc, st.gdi->borderPen);
                    HGDIOBJ oldBrush = SelectObject(memDc, GetStockObject(NULL_BRUSH));
                    Rectangle(memDc, bodyRc.left, bodyRc.top, bodyRc.right, bodyRc.bottom);

                    for (int i = 0; i < tabCount; ++i)
                    {
                        RECT itemRc{};
                        if (SendMessageW(hwnd, TCM_GETITEMRECT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&itemRc)) == FALSE)
                            continue;

                        const bool isSel = (i == selIdx);
                        FillRect(memDc, &itemRc, isSel ? st.gdi->controlHoverBrush : st.gdi->controlBgBrush);
                        Rectangle(memDc, itemRc.left, itemRc.top, itemRc.right, itemRc.bottom);

                        if (isSel)
                        {
                            HPEN pOld = static_cast<HPEN>(SelectObject(memDc, st.gdi->accentPen));
                            MoveToEx(memDc, itemRc.left + 1, itemRc.top + 1, nullptr);
                            LineTo(memDc, itemRc.right - 1, itemRc.top + 1);
                            SelectObject(memDc, pOld);
                        }

                        wchar_t buf[128]{};
                        TCITEMW item{};
                        item.mask = TCIF_TEXT;
                        item.pszText = buf;
                        item.cchTextMax = 127;
                        SendMessageW(hwnd, TCM_GETITEMW, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(&item));

                        SetBkMode(memDc, TRANSPARENT);
                        SetTextColor(memDc, isSel ? st.palette.text : st.palette.mutedText);
                        RECT tRc = itemRc;
                        tRc.left += 8;
                        tRc.right -= 8;
                        DrawTextW(memDc, buf, -1, &tRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    }

                    SelectObject(memDc, oldPen);
                    SelectObject(memDc, oldBrush);
                }
                else if (cls == L"MSCTLS_TRACKBAR32")
                {
                    FillRect(memDc, &rc, st.gdi->windowBgBrush);

                    const int minVal = static_cast<int>(SendMessageW(hwnd, TBM_GETRANGEMIN, 0, 0));
                    const int maxVal = static_cast<int>(SendMessageW(hwnd, TBM_GETRANGEMAX, 0, 0));
                    const int curVal = static_cast<int>(SendMessageW(hwnd, TBM_GETPOS, 0, 0));

                    const int padX = 14;
                    const int trackLeft = padX;
                    const int trackRight = (std::max)(trackLeft + 1, w - padX);
                    const int trackY = h / 2;

                    RECT trackBg{ trackLeft, trackY - 3, trackRight, trackY + 3 };
                    FillRect(memDc, &trackBg, st.gdi->controlBgBrush);

                    float ratio = 0.0f;
                    if (maxVal > minVal)
                    {
                        ratio = static_cast<float>(curVal - minVal) / static_cast<float>(maxVal - minVal);
                        ratio = (std::max)(0.0f, (std::min)(1.0f, ratio));
                    }
                    const int thumbX = trackLeft + static_cast<int>(ratio * static_cast<float>(trackRight - trackLeft));

                    RECT activeRc{ trackLeft, trackY - 3, thumbX, trackY + 3 };
                    FillRect(memDc, &activeRc, st.gdi->accentBrush);

                    RECT thumbRc{ thumbX - 6, trackY - 10, thumbX + 6, trackY + 10 };
                    FillRect(memDc, &thumbRc, hovered ? st.gdi->controlHoverBrush : st.gdi->controlBgBrush);

                    HGDIOBJ oldPen = SelectObject(memDc, st.gdi->accentPen);
                    HGDIOBJ oldBrush = SelectObject(memDc, GetStockObject(NULL_BRUSH));
                    Rectangle(memDc, thumbRc.left, thumbRc.top, thumbRc.right, thumbRc.bottom);
                    SelectObject(memDc, oldPen);
                    SelectObject(memDc, oldBrush);
                }
                else if (cls == L"MSCTLS_PROGRESS32")
                {
                    FillRect(memDc, &rc, st.gdi->controlBgBrush);

                    const int minVal = static_cast<int>(SendMessageW(hwnd, PBM_GETRANGE, TRUE, 0));
                    const int maxVal = static_cast<int>(SendMessageW(hwnd, PBM_GETRANGE, FALSE, 0));
                    const int curVal = static_cast<int>(SendMessageW(hwnd, PBM_GETPOS, 0, 0));

                    float ratio = 0.0f;
                    if (maxVal > minVal)
                    {
                        ratio = static_cast<float>(curVal - minVal) / static_cast<float>(maxVal - minVal);
                        ratio = (std::max)(0.0f, (std::min)(1.0f, ratio));
                    }

                    const int fillW = static_cast<int>(ratio * static_cast<float>(w - 2));
                    if (fillW > 0)
                    {
                        RECT fillRc{ 1, 1, 1 + fillW, h - 1 };
                        FillRect(memDc, &fillRc, st.gdi->accentBrush);
                    }

                    HGDIOBJ oldPen = SelectObject(memDc, st.gdi->borderPen);
                    HGDIOBJ oldBrush = SelectObject(memDc, GetStockObject(NULL_BRUSH));
                    Rectangle(memDc, 0, 0, w, h);
                    SelectObject(memDc, oldPen);
                    SelectObject(memDc, oldBrush);
                }

                if (oldFont != nullptr)
                {
                    SelectObject(memDc, oldFont);
                }

                BitBlt(targetDc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);

                SelectObject(memDc, oldBmp);
                DeleteObject(memBmp);
                DeleteDC(memDc);
            }

            LRESULT CALLBACK DarkControlSubClassProc(
                HWND hwnd,
                UINT message,
                WPARAM wParam,
                LPARAM lParam,
                UINT_PTR,
                DWORD_PTR
            )
            {
                DarkThemeState st{};
                bool found = false;

                {
                    std::lock_guard<std::mutex> lock(g_DarkMutex);
                    std::unordered_map<HWND, DarkThemeState>::iterator it = g_ControlStates.find(hwnd);
                    if (it != g_ControlStates.end())
                    {
                        st = it->second;
                        found = true;
                    }
                }

                if (found && st.enabled)
                {
                    const std::wstring cls = GetWindowClassNameUpper(hwnd);
                    const bool customPainted =
                        (cls == L"BUTTON") ||
                        (cls == L"SYSTABCONTROL32") ||
                        (cls == L"MSCTLS_TRACKBAR32") ||
                        (cls == L"MSCTLS_PROGRESS32");

                    if (customPainted && message == WM_PAINT)
                    {
                        PAINTSTRUCT ps{};
                        HDC hdc = BeginPaint(hwnd, &ps);
                        RECT rc{};
                        GetClientRect(hwnd, &rc);

                        if (cls == L"SYSTABCONTROL32")
                        {
                            // Never paint over sibling controls placed on top of the tab body
                            const HWND parentHwnd = GetParent(hwnd);
                            for (HWND sib = GetWindow(parentHwnd, GW_CHILD); sib != nullptr; sib = GetWindow(sib, GW_HWNDNEXT))
                            {
                                if (sib == hwnd || !IsWindowVisible(sib))
                                    continue;

                                RECT sr{};
                                GetWindowRect(sib, &sr);
                                MapWindowPoints(nullptr, hwnd, reinterpret_cast<POINT*>(&sr), 2);
                                ExcludeClipRect(hdc, sr.left, sr.top, sr.right, sr.bottom);
                            }
                        }

                        PaintDoubleBuffered(hwnd, hdc, rc, st, cls);
                        EndPaint(hwnd, &ps);

                        if (cls == L"SYSTABCONTROL32")
                        {
                            RaiseVisibleSiblingControlsAboveTab(GetParent(hwnd));
                        }
                        return 0;
                    }
                    else if (customPainted && message == WM_PRINTCLIENT)
                    {
                        HDC hdc = reinterpret_cast<HDC>(wParam);
                        if (hdc != nullptr)
                        {
                            RECT rc{};
                            GetClientRect(hwnd, &rc);
                            PaintDoubleBuffered(hwnd, hdc, rc, st, cls);
                            return 0;
                        }
                    }
                    else if (customPainted && message == WM_ERASEBKGND)
                    {
                        return 1;
                    }
                    else if (
                        message == WM_MOUSEMOVE ||
                        message == WM_MOUSELEAVE ||
                        message == WM_LBUTTONDOWN ||
                        message == WM_LBUTTONUP ||
                        message == WM_CAPTURECHANGED ||
                        message == WM_SETFOCUS ||
                        message == WM_KILLFOCUS ||
                        message == WM_SETTEXT ||
                        message == WM_ENABLE ||
                        message == WM_KEYDOWN ||
                        message == WM_KEYUP ||
                        message == WM_MOUSEWHEEL ||
                        message == WM_HSCROLL ||
                        message == WM_VSCROLL ||
                        message == BM_SETCHECK ||
                        message == BM_SETSTATE ||
                        message == TCM_SETCURSEL ||
                        message == TBM_SETPOS ||
                        message == TBM_SETRANGE ||
                        message == TBM_SETRANGEMIN ||
                        message == TBM_SETRANGEMAX ||
                        message == PBM_SETPOS ||
                        message == PBM_SETRANGE
                        )
                    {
                        if (message == WM_MOUSEMOVE)
                        {
                            TRACKMOUSEEVENT tme{};
                            tme.cbSize = sizeof(TRACKMOUSEEVENT);
                            tme.dwFlags = TME_LEAVE;
                            tme.hwndTrack = hwnd;
                            TrackMouseEvent(&tme);
                        }

                        LRESULT res = DefSubclassProc(hwnd, message, wParam, lParam);

                        if (customPainted)
                        {
                            RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
                        }
                        if (cls == L"SYSTABCONTROL32" && message == TCM_SETCURSEL)
                        {
                            RaiseVisibleSiblingControlsAboveTab(GetParent(hwnd));
                        }
                        return res;
                    }
                }

                if (message == WM_NCDESTROY)
                {
                    std::lock_guard<std::mutex> lock(g_DarkMutex);
                    g_ControlStates.erase(hwnd);
                    RemoveWindowSubclass(hwnd, DarkControlSubClassProc, kSubclassId);
                }

                return DefSubclassProc(hwnd, message, wParam, lParam);
            }

            LRESULT CALLBACK DarkWindowSubClassProc(
                HWND hwnd,
                UINT message,
                WPARAM wParam,
                LPARAM lParam,
                UINT_PTR,
                DWORD_PTR
            )
            {
                DarkThemeState st{};
                bool found = false;

                {
                    std::lock_guard<std::mutex> lock(g_DarkMutex);
                    std::unordered_map<HWND, DarkThemeState>::iterator it = g_WindowStates.find(hwnd);
                    if (it != g_WindowStates.end())
                    {
                        st = it->second;
                        found = true;
                    }
                }

                if (found && st.enabled && st.gdi)
                {
                    if (message == WM_ERASEBKGND)
                    {
                        HDC hdc = reinterpret_cast<HDC>(wParam);
                        if (hdc != nullptr && st.gdi->windowBgBrush != nullptr)
                        {
                            RECT rect{};
                            GetClientRect(hwnd, &rect);
                            FillRect(hdc, &rect, st.gdi->windowBgBrush);
                            return 1;
                        }
                    }
                    else if (
                        message == WM_CTLCOLORSTATIC ||
                        message == WM_CTLCOLOREDIT ||
                        message == WM_CTLCOLORLISTBOX ||
                        message == WM_CTLCOLORBTN ||
                        message == WM_CTLCOLORDLG
                        )
                    {
                        HDC hdc = reinterpret_cast<HDC>(wParam);
                        if (hdc != nullptr)
                        {
                            SetBkMode(hdc, OPAQUE);
                            if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLORBTN)
                            {
                                SetTextColor(hdc, st.palette.text);
                                SetBkColor(hdc, st.palette.windowBg);
                                return reinterpret_cast<LRESULT>(st.gdi->windowBgBrush);
                            }
                            else
                            {
                                SetTextColor(hdc, st.palette.text);
                                SetBkColor(hdc, st.palette.controlBg);
                                return reinterpret_cast<LRESULT>(st.gdi->controlBgBrush);
                            }
                        }
                    }
                    else if (message == WM_SETTINGCHANGE)
                    {
                        ApplyImmersionAndMenuTheme(st.enabled);
                        ApplyDwmDarkTitleBar(hwnd, st.enabled);
                    }
                }

                if (message == WM_NCDESTROY)
                {
                    std::lock_guard<std::mutex> lock(g_DarkMutex);
                    g_WindowStates.erase(hwnd);
                    RemoveWindowSubclass(hwnd, DarkWindowSubClassProc, kSubclassId);
                }

                return DefSubclassProc(hwnd, message, wParam, lParam);
            }
        }

        struct DarkModeManager::Impl
        {
            bool enabled = true;
            DarkPalette palette{};
            std::vector<HWND> trackedWindows{};
            std::shared_ptr<GdiResources> gdi = std::make_shared<GdiResources>(DarkPalette{});
        };

        DarkModeManager::DarkModeManager()
            : m_Impl(new Impl())
        {
            ApplyImmersionAndMenuTheme(m_Impl->enabled);
        }

        DarkModeManager::~DarkModeManager()
        {
            if (m_Impl != nullptr)
            {
                std::vector<HWND> winsToDetach;
                {
                    std::lock_guard<std::mutex> lock(g_DarkMutex);
                    winsToDetach = m_Impl->trackedWindows;
                    for (HWND hwnd : winsToDetach)
                    {
                        g_WindowStates.erase(hwnd);
                    }
                    for (auto it = g_ControlStates.begin(); it != g_ControlStates.end(); )
                    {
                        if (!IsWindow(it->first))
                            it = g_ControlStates.erase(it);
                        else
                            ++it;
                    }
                }
                for (HWND hwnd : winsToDetach)
                {
                    if (hwnd != nullptr && IsWindow(hwnd))
                    {
                        RemoveWindowSubclass(hwnd, DarkWindowSubClassProc, kSubclassId);
                    }
                }
                delete m_Impl;
                m_Impl = nullptr;
            }
        }

        void DarkModeManager::SetEnabled(bool enabled)
        {
            if (m_Impl == nullptr)
                return;

            m_Impl->enabled = enabled;
            ApplyImmersionAndMenuTheme(enabled);

            {
                std::lock_guard<std::mutex> lock(g_DarkMutex);
                for (size_t i = 0; i < m_Impl->trackedWindows.size(); ++i)
                {
                    std::unordered_map<HWND, DarkThemeState>::iterator it =
                        g_WindowStates.find(m_Impl->trackedWindows[i]);
                    if (it != g_WindowStates.end())
                    {
                        it->second.enabled = enabled;
                    }
                }
                for (std::unordered_map<HWND, DarkThemeState>::iterator it =
                    g_ControlStates.begin(); it != g_ControlStates.end(); ++it)
                {
                    it->second.enabled = enabled;
                }
            }

            RefreshAll();
        }

        bool DarkModeManager::IsEnabled() const
        {
            return (m_Impl != nullptr) ? m_Impl->enabled : false;
        }

        void DarkModeManager::SetPalette(const DarkPalette& palette)
        {
            if (m_Impl == nullptr)
                return;

            m_Impl->palette = palette;
            m_Impl->gdi = std::make_shared<GdiResources>(palette);

            {
                std::lock_guard<std::mutex> lock(g_DarkMutex);
                for (size_t i = 0; i < m_Impl->trackedWindows.size(); ++i)
                {
                    std::unordered_map<HWND, DarkThemeState>::iterator it =
                        g_WindowStates.find(m_Impl->trackedWindows[i]);
                    if (it != g_WindowStates.end())
                    {
                        it->second.palette = palette;
                        it->second.gdi = m_Impl->gdi;
                    }
                }
                for (std::unordered_map<HWND, DarkThemeState>::iterator it =
                    g_ControlStates.begin(); it != g_ControlStates.end(); ++it)
                {
                    it->second.palette = palette;
                    it->second.gdi = m_Impl->gdi;
                }
            }

            RefreshAll();
        }

        const DarkPalette& DarkModeManager::GetPalette() const
        {
            static const DarkPalette kDefaultPalette{};
            return (m_Impl != nullptr) ? m_Impl->palette : kDefaultPalette;
        }

        bool DarkModeManager::AttachWindow(Window& window)
        {
            if (m_Impl == nullptr || !window.IsValid())
                return false;

            const HWND hwnd = window.GetHandle();

            {
                std::lock_guard<std::mutex> lock(g_DarkMutex);
                std::unordered_map<HWND, DarkThemeState>::iterator it = g_WindowStates.find(hwnd);
                if (it == g_WindowStates.end())
                {
                    if (!SetWindowSubclass(hwnd, DarkWindowSubClassProc, kSubclassId, 0))
                        return false;

                    DarkThemeState st{};
                    st.enabled = m_Impl->enabled;
                    st.palette = m_Impl->palette;
                    st.gdi = m_Impl->gdi;
                    g_WindowStates.insert(std::make_pair(hwnd, st));
                }
                else
                {
                    it->second.enabled = m_Impl->enabled;
                    it->second.palette = m_Impl->palette;
                    it->second.gdi = m_Impl->gdi;
                }

                if (std::find(m_Impl->trackedWindows.begin(), m_Impl->trackedWindows.end(), hwnd) ==
                    m_Impl->trackedWindows.end())
                {
                    m_Impl->trackedWindows.push_back(hwnd);
                }
            }

            ApplyToWindow(hwnd, true);

            EnumChildWindows(
                hwnd,
                [](HWND childHwnd, LPARAM lParam) -> BOOL
                {
                    auto* mgr = reinterpret_cast<DarkModeManager*>(lParam);
                    if (mgr != nullptr)
                    {
                        mgr->ApplyToControl(childHwnd, nullptr);
                    }
                    return TRUE;
                },
                reinterpret_cast<LPARAM>(this)
            );

            RaiseVisibleSiblingControlsAboveTab(hwnd);
            return true;
        }

        void DarkModeManager::DetachWindow(Window& window)
        {
            if (m_Impl == nullptr || !window.IsValid())
                return;

            const HWND hwnd = window.GetHandle();

            bool needRemove = false;
            {
                std::lock_guard<std::mutex> lock(g_DarkMutex);
                std::unordered_map<HWND, DarkThemeState>::iterator it = g_WindowStates.find(hwnd);
                if (it != g_WindowStates.end())
                {
                    needRemove = true;
                    g_WindowStates.erase(it);
                }

                std::vector<HWND>::iterator vecIt =
                    std::find(m_Impl->trackedWindows.begin(), m_Impl->trackedWindows.end(), hwnd);
                if (vecIt != m_Impl->trackedWindows.end())
                {
                    m_Impl->trackedWindows.erase(vecIt);
                }
            }
            if (needRemove && IsWindow(hwnd))
            {
                RemoveWindowSubclass(hwnd, DarkWindowSubClassProc, kSubclassId);
            }
        }

        void DarkModeManager::ApplyToWindow(HWND hwnd, bool isTopLevel)
        {
            if (m_Impl == nullptr || hwnd == nullptr || !IsWindow(hwnd))
                return;

            if (isTopLevel)
            {
                ApplyDwmDarkTitleBar(hwnd, m_Impl->enabled);
            }

            SetWindowTheme(hwnd, m_Impl->enabled ? L"DarkMode_Explorer" : nullptr, nullptr);
            RedrawWindow(hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
        }

        void DarkModeManager::ApplyToControl(HWND controlHwnd, const wchar_t* classNameHint)
        {
            if (m_Impl == nullptr || controlHwnd == nullptr || !IsWindow(controlHwnd))
                return;

            std::wstring cls = (classNameHint != nullptr)
                ? std::wstring(classNameHint)
                : GetWindowClassNameUpper(controlHwnd);

            for (size_t i = 0; i < cls.size(); ++i)
            {
                cls[i] = static_cast<wchar_t>(towupper(cls[i]));
            }

            const bool needsSubClass =
                (cls == L"BUTTON") ||
                (cls == L"SYSTABCONTROL32") ||
                (cls == L"MSCTLS_TRACKBAR32") ||
                (cls == L"MSCTLS_PROGRESS32");

            if (m_Impl->enabled)
            {
                if (needsSubClass)
                {
                    SetWindowTheme(controlHwnd, L"", L"");
                }
                else
                {
                    const wchar_t* themeName = (cls == L"COMBOBOX" || cls == L"LISTBOX") ? L"DarkMode_CFD" : L"DarkMode_Explorer";
                    SetWindowTheme(controlHwnd, themeName, nullptr);
                }
            }
            else
            {
                SetWindowTheme(controlHwnd, nullptr, nullptr);
            }

            if (needsSubClass)
            {
                std::lock_guard<std::mutex> lock(g_DarkMutex);
                std::unordered_map<HWND, DarkThemeState>::iterator it = g_ControlStates.find(controlHwnd);
                if (it == g_ControlStates.end())
                {
                    const bool subclassed = (SetWindowSubclass(controlHwnd, DarkControlSubClassProc, kSubclassId, 0) != FALSE);
                    if (subclassed)
                    {
                        DarkThemeState st{};
                        st.enabled = m_Impl->enabled;
                        st.palette = m_Impl->palette;
                        st.gdi = m_Impl->gdi;
                        g_ControlStates.insert(std::make_pair(controlHwnd, st));
                    }
                }
                else
                {
                    it->second.enabled = m_Impl->enabled;
                    it->second.palette = m_Impl->palette;
                    it->second.gdi = m_Impl->gdi;
                }
            }

            RedrawWindow(controlHwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW);
        }

        void DarkModeManager::ApplyToControl(Control& control)
        {
            if (!control.IsValid())
                return;

            ApplyToControl(control.GetHandle(), nullptr);
        }

        void DarkModeManager::RefreshAll()
        {
            if (m_Impl == nullptr)
                return;

            std::vector<HWND> windowsCopy;
            {
                std::lock_guard<std::mutex> lock(g_DarkMutex);
                windowsCopy = m_Impl->trackedWindows;
            }

            for (size_t i = 0; i < windowsCopy.size(); ++i)
            {
                HWND hwnd = windowsCopy[i];
                if (hwnd != nullptr && IsWindow(hwnd))
                {
                    ApplyToWindow(hwnd, true);
                    EnumChildWindows(
                        hwnd,
                        [](HWND childHwnd, LPARAM lParam) -> BOOL
                        {
                            auto* mgr = reinterpret_cast<DarkModeManager*>(lParam);
                            if (mgr != nullptr)
                            {
                                mgr->ApplyToControl(childHwnd, nullptr);
                            }
                            return TRUE;
                        },
                        reinterpret_cast<LPARAM>(this)
                    );
                    RaiseVisibleSiblingControlsAboveTab(hwnd);
                }
            }
        }
    }
}