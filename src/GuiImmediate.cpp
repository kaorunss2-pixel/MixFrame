#include "GuiImmediate.h"

#include <CommCtrl.h>
#include <algorithm>
#include <cstdio>
#include <cwchar>

#pragma comment(lib, "Comctl32.lib")
#pragma comment(lib, "Gdi32.lib")

namespace MixFrame
{
    namespace Gui
    {
        namespace Im
        {
            namespace
            {
                constexpr UINT_PTR kImSubclassId = 0x4D46494Du; // 'MFIM'

                uint64_t HashString(const std::wstring& s)
                {
                    uint64_t h = 14695981039346656037ull;
                    for (wchar_t c : s)
                    {
                        h ^= static_cast<uint64_t>(c);
                        h *= 1099511628211ull;
                    }
                    return (h == 0) ? 1ull : h;
                }
            }

            ImContext::ImContext() = default;

            ImContext::~ImContext()
            {
                Detach();
                ReleaseBackBuffer();
                if (m_OwnedFont != nullptr)
                {
                    DeleteObject(m_OwnedFont);
                    m_OwnedFont = nullptr;
                }
            }

            bool ImContext::Attach(Window& window)
            {
                if (!window.IsValid())
                    return false;
                return AttachHwnd(window.GetHandle());
            }

            bool ImContext::AttachHwnd(HWND hwnd)
            {
                if (hwnd == nullptr || !IsWindow(hwnd))
                    return false;
                if (m_Hwnd == hwnd && m_Subclassed)
                    return true;

                Detach();
                m_Hwnd = hwnd;
                m_Subclassed = (SetWindowSubclass(hwnd, SubClassProc, kImSubclassId, reinterpret_cast<DWORD_PTR>(this)) != FALSE);
                EnsureDefaultFont();
                m_Dirty = true;
                return m_Subclassed;
            }

            void ImContext::Detach()
            {
                if (m_Hwnd != nullptr && m_Subclassed)
                {
                    if (IsWindow(m_Hwnd))
                    {
                        RemoveWindowSubclass(m_Hwnd, SubClassProc, kImSubclassId);
                    }
                }
                m_Subclassed = false;
                m_Hwnd = nullptr;
            }

            void ImContext::SetTheme(const ImTheme& theme)
            {
                m_Theme = theme;
                m_Dirty = true;
            }

            void ImContext::SetFont(HFONT font)
            {
                m_Font = font;
                m_Dirty = true;
            }

            void ImContext::SetPadding(int padX, int padY, int itemSpacing)
            {
                m_PadX = (std::max)(0, padX);
                m_PadY = (std::max)(0, padY);
                m_ItemSpacing = (std::max)(0, itemSpacing);
            }

            void ImContext::RequestRepaint()
            {
                m_Dirty = true;
                if (m_Hwnd != nullptr && IsWindow(m_Hwnd))
                {
                    InvalidateRect(m_Hwnd, nullptr, FALSE);
                }
            }

            void ImContext::EnsureDefaultFont()
            {
                if (m_Font != nullptr || m_OwnedFont != nullptr)
                    return;

                NONCLIENTMETRICSW ncm{};
                ncm.cbSize = sizeof(ncm);
                if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
                {
                    m_OwnedFont = CreateFontIndirectW(&ncm.lfMessageFont);
                }
                if (m_OwnedFont == nullptr)
                {
                    m_OwnedFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
                }
            }

            void ImContext::EnsureBackBuffer(HDC targetDc, int w, int h)
            {
                if (m_MemDc != nullptr && m_BackBmp != nullptr && m_BackW == w && m_BackH == h)
                    return;

                ReleaseBackBuffer();
                m_MemDc = CreateCompatibleDC(targetDc);
                m_BackBmp = CreateCompatibleBitmap(targetDc, w, h);
                m_OldBmp = SelectObject(m_MemDc, m_BackBmp);
                m_BackW = w;
                m_BackH = h;
            }

            void ImContext::ReleaseBackBuffer()
            {
                if (m_MemDc != nullptr)
                {
                    if (m_OldBmp != nullptr)
                    {
                        SelectObject(m_MemDc, m_OldBmp);
                        m_OldBmp = nullptr;
                    }
                    DeleteDC(m_MemDc);
                    m_MemDc = nullptr;
                }
                if (m_BackBmp != nullptr)
                {
                    DeleteObject(m_BackBmp);
                    m_BackBmp = nullptr;
                }
                m_BackW = 0;
                m_BackH = 0;
            }

            LRESULT CALLBACK ImContext::SubClassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR refData)
            {
                auto* self = reinterpret_cast<ImContext*>(refData);
                if (self != nullptr)
                {
                    return self->HandleMessage(hwnd, msg, wParam, lParam);
                }
                return DefSubclassProc(hwnd, msg, wParam, lParam);
            }

            LRESULT ImContext::HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
            {
                switch (msg)
                {
                case WM_ERASEBKGND:
                    // Always double-buffered: prevent white background flicker
                    return 1;

                case WM_MOUSEMOVE:
                    m_RawMouseX = static_cast<short>(LOWORD(lParam));
                    m_RawMouseY = static_cast<short>(HIWORD(lParam));
                    m_Dirty = true;
                    break;

                case WM_LBUTTONDOWN:
                    m_RawMouseX = static_cast<short>(LOWORD(lParam));
                    m_RawMouseY = static_cast<short>(HIWORD(lParam));
                    if (!m_RawMouseDown)
                        m_RawPressedThisFrame = true;
                    m_RawMouseDown = true;
                    SetFocus(hwnd);
                    SetCapture(hwnd);
                    m_Dirty = true;
                    break;

                case WM_LBUTTONUP:
                    m_RawMouseX = static_cast<short>(LOWORD(lParam));
                    m_RawMouseY = static_cast<short>(HIWORD(lParam));
                    if (m_RawMouseDown)
                        m_RawReleasedThisFrame = true;
                    m_RawMouseDown = false;
                    if (GetCapture() == hwnd)
                        ReleaseCapture();
                    m_Dirty = true;
                    break;

                case WM_KILLFOCUS:
                    m_RawMouseDown = false;
                    m_RawPressedThisFrame = false;
                    m_RawReleasedThisFrame = false;
                    m_FocusTextId = 0;
                    m_Dirty = true;
                    break;

                case WM_MOUSEWHEEL:
                {
                    const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
                    m_RawWheelDelta += static_cast<float>(delta) / static_cast<float>(WHEEL_DELTA);
                    m_Dirty = true;
                    break;
                }

                case WM_CHAR:
                {
                    const wchar_t ch = static_cast<wchar_t>(wParam);
                    if (ch >= 0x20 && ch != 0x7F)
                    {
                        m_RawChars.push_back(ch);
                        m_Dirty = true;
                    }
                    break;
                }

                case WM_KEYDOWN:
                    if (wParam == VK_BACK) { m_RawBackspace = true; m_Dirty = true; }
                    else if (wParam == VK_RETURN) { m_RawEnter = true; m_Dirty = true; }
                    else if (wParam == VK_ESCAPE) { m_RawEscape = true; m_Dirty = true; }
                    break;

                case WM_SIZE:
                    m_Dirty = true;
                    break;

                case WM_NCDESTROY:
                    m_Subclassed = false;
                    m_Hwnd = nullptr;
                    RemoveWindowSubclass(hwnd, SubClassProc, kImSubclassId);
                    break;

                default:
                    break;
                }

                return DefSubclassProc(hwnd, msg, wParam, lParam);
            }

            uint64_t ImContext::MakeId(const std::wstring& str) const
            {
                return HashString(str);
            }

            bool ImContext::PointInRect(int px, int py, const ImDrawRect& r) const
            {
                return px >= r.x && px < (r.x + r.w) && py >= r.y && py < (r.y + r.h);
            }

            bool ImContext::PointInClip(int px, int py) const
            {
                return PointInRect(px, py, m_ClipRect);
            }

            int ImContext::DefaultItemWidth() const
            {
                return (m_NextWidth > 0) ? m_NextWidth : (std::max)(80, m_ContentWidth - m_Indent);
            }

            ImDrawRect ImContext::AllocItem(int w, int h)
            {
                ImDrawRect r{};
                if (m_SameLineNext)
                {
                    r.x = m_LastItem.x + m_LastItem.w + m_ItemSpacing;
                    r.y = m_LastItem.y;
                    m_SameLineNext = false;
                }
                else
                {
                    r.x = m_ContentLeft + m_Indent;
                    r.y = m_CursorY;
                }
                r.w = (std::max)(1, w);
                r.h = (std::max)(1, h);

                m_LastItem = r;
                const int nextY = r.y + r.h + m_ItemSpacing;
                if (nextY > m_CursorY) m_CursorY = nextY;
                if (nextY + m_ScrollY > m_MaxContentY) m_MaxContentY = nextY + m_ScrollY;
                m_NextWidth = 0;
                return r;
            }

            void ImContext::DrawFilledRect(const ImDrawRect& r, COLORREF fill, COLORREF border)
            {
                if (!m_MemDc || r.w <= 0 || r.h <= 0) return;
                HBRUSH br = CreateSolidBrush(fill);
                RECT rc{ r.x, r.y, r.x + r.w, r.y + r.h };
                FillRect(m_MemDc, &rc, br);
                DeleteObject(br);

                if (border != 0xFFFFFFFF)
                {
                    HPEN pen = CreatePen(PS_SOLID, 1, border);
                    HGDIOBJ oldPen = SelectObject(m_MemDc, pen);
                    HGDIOBJ oldBr = SelectObject(m_MemDc, GetStockObject(NULL_BRUSH));
                    Rectangle(m_MemDc, rc.left, rc.top, rc.right, rc.bottom);
                    SelectObject(m_MemDc, oldPen);
                    SelectObject(m_MemDc, oldBr);
                    DeleteObject(pen);
                }
            }

            void ImContext::DrawTextStr(const std::wstring& text, const ImDrawRect& r, COLORREF color, UINT flags)
            {
                if (!m_MemDc || text.empty()) return;
                SetBkMode(m_MemDc, TRANSPARENT);
                SetTextColor(m_MemDc, color);
                RECT rc{ r.x, r.y, r.x + r.w, r.y + r.h };
                DrawTextW(m_MemDc, text.c_str(), static_cast<int>(text.size()), &rc, flags);
            }

            bool ImContext::Begin()
            {
                if (m_Hwnd == nullptr || !IsWindow(m_Hwnd) || IsIconic(m_Hwnd))
                    return false;

                RECT rc{};
                if (!GetClientRect(m_Hwnd, &rc))
                    return false;

                const int w = rc.right - rc.left;
                const int h = rc.bottom - rc.top;
                if (w <= 0 || h <= 0)
                    return false;

                HDC winDc = GetDC(m_Hwnd);
                if (!winDc) return false;
                EnsureBackBuffer(winDc, w, h);
                ReleaseDC(m_Hwnd, winDc);

                m_Width = w;
                m_Height = h;

                // Snapshot latched input once per frame so fast clicks never drop
                m_MouseX = m_RawMouseX;
                m_MouseY = m_RawMouseY;
                m_MouseDown = m_RawMouseDown;
                m_MousePressed = m_RawPressedThisFrame;
                m_MouseReleased = m_RawReleasedThisFrame;
                m_WheelDelta = m_RawWheelDelta;
                m_Chars = m_RawChars;
                m_Backspace = m_RawBackspace;
                m_Enter = m_RawEnter;
                m_Escape = m_RawEscape;

                m_RawPressedThisFrame = false;
                m_RawReleasedThisFrame = false;
                m_RawWheelDelta = 0.0f;
                m_RawChars.clear();
                m_RawBackspace = false;
                m_RawEnter = false;
                m_RawEscape = false;

                if (m_Escape)
                {
                    m_OpenComboId = 0;
                    m_FocusTextId = 0;
                }

                // Smooth mouse-wheel scroll when not interacting with a popup
                if (m_WheelDelta != 0.0f && m_OpenComboId == 0)
                {
                    m_ScrollY -= static_cast<int>(m_WheelDelta * 36.0f);
                    const int maxScroll = (std::max)(0, m_MaxContentY - h + m_PadY);
                    m_ScrollY = (std::max)(0, (std::min)(maxScroll, m_ScrollY));
                }

                m_HotId = 0;
                m_ComboOverlay = ComboOverlay{};

                EnsureDefaultFont();
                HFONT activeFont = (m_Font != nullptr) ? m_Font : m_OwnedFont;
                if (activeFont != nullptr)
                {
                    SelectObject(m_MemDc, activeFont);
                }

                // Clear background
                DrawFilledRect({ 0, 0, w, h }, m_Theme.bg);

                m_ContentLeft = m_PadX;
                m_ContentWidth = (std::max)(100, w - m_PadX * 2);
                m_CursorX = m_ContentLeft;
                m_CursorY = m_PadY - m_ScrollY;
                m_Indent = 0;
                m_NextWidth = 0;
                m_SameLineNext = false;
                m_MaxContentY = 0;
                m_InPanel = false;
                m_ClipRect = { 0, 0, w, h };
                m_InFrame = true;
                return true;
            }

            void ImContext::End()
            {
                if (!m_InFrame || m_Hwnd == nullptr || !IsWindow(m_Hwnd))
                    return;

                // Render active ComboBox dropdown on top of everything
                FlushOverlayCombo();

                // Click outside open combo closes it
                if (m_MousePressed && m_OpenComboId != 0 && !m_ComboOverlay.active)
                {
                    m_OpenComboId = 0;
                }

                if (m_MouseReleased)
                {
                    m_ActiveId = 0;
                }

                // Scrollbar indicator if content overflows
                if (m_MaxContentY > m_Height && m_Height > 20)
                {
                    const int trackH = m_Height - 8;
                    const float ratio = static_cast<float>(m_Height) / static_cast<float>(m_MaxContentY);
                    const int thumbH = (std::max)(24, static_cast<int>(trackH * ratio));
                    const int maxScroll = (std::max)(1, m_MaxContentY - m_Height);
                    const int thumbY = 4 + static_cast<int>((static_cast<float>(m_ScrollY) / maxScroll) * (trackH - thumbH));
                    DrawFilledRect({ m_Width - 8, 4, 4, trackH }, m_Theme.ctrlBg);
                    DrawFilledRect({ m_Width - 8, thumbY, 4, thumbH }, m_Theme.border);
                }

                HDC winDc = GetDC(m_Hwnd);
                if (winDc)
                {
                    BitBlt(winDc, 0, 0, m_Width, m_Height, m_MemDc, 0, 0, SRCCOPY);
                    ReleaseDC(m_Hwnd, winDc);
                }

                m_InFrame = false;
                m_Dirty = false;
            }

            void ImContext::FlushOverlayCombo()
            {
                if (!m_ComboOverlay.active || m_ComboOverlay.items.empty())
                    return;

                const int itemH = 24;
                const int popupH = static_cast<int>(m_ComboOverlay.items.size()) * itemH + 2;
                int popupY = m_ComboOverlay.anchor.y + m_ComboOverlay.anchor.h + 1;
                if (popupY + popupH > m_Height - 4 && m_ComboOverlay.anchor.y > popupH)
                {
                    popupY = m_ComboOverlay.anchor.y - popupH - 1;
                }
                const ImDrawRect popupRc{ m_ComboOverlay.anchor.x, popupY, m_ComboOverlay.anchor.w, popupH };
                DrawFilledRect(popupRc, m_Theme.panelBg, m_Theme.accent);

                bool clickedInside = false;
                for (size_t i = 0; i < m_ComboOverlay.items.size(); ++i)
                {
                    const ImDrawRect row{
                        popupRc.x + 1,
                        popupRc.y + 1 + static_cast<int>(i) * itemH,
                        popupRc.w - 2,
                        itemH
                    };
                    const bool hovered = PointInRect(m_MouseX, m_MouseY, row);
                    const bool selected = (static_cast<int>(i) == m_ComboOverlay.selectedCopy);
                    if (hovered || selected)
                    {
                        DrawFilledRect(row, hovered ? m_Theme.accent : m_Theme.ctrlActive);
                    }
                    DrawTextStr(
                        m_ComboOverlay.items[i],
                        { row.x + 8, row.y, row.w - 12, row.h },
                        hovered ? RGB(255, 255, 255) : m_Theme.text,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS
                    );

                    if (hovered && m_MousePressed)
                    {
                        m_PendingComboSelectId = m_ComboOverlay.id;
                        m_PendingComboSelectIndex = static_cast<int>(i);
                        m_OpenComboId = 0;
                        clickedInside = true;
                    }
                }

                if (m_MousePressed && !clickedInside && !PointInRect(m_MouseX, m_MouseY, m_ComboOverlay.anchor))
                {
                    m_OpenComboId = 0;
                }
            }

            void ImContext::SetCursor(int x, int y)
            {
                m_CursorX = x;
                m_CursorY = y;
                m_SameLineNext = false;
            }

            void ImContext::SameLine(int spacing)
            {
                m_SameLineNext = true;
                if (spacing >= 0)
                {
                    m_LastItem.w += (spacing - m_ItemSpacing);
                }
            }

            void ImContext::Spacing(int pixels)
            {
                m_CursorY += pixels;
                m_SameLineNext = false;
            }

            void ImContext::Separator()
            {
                m_SameLineNext = false;
                const int y = m_CursorY + 3;
                DrawFilledRect({ m_ContentLeft, y, m_ContentWidth, 1 }, m_Theme.border);
                m_CursorY += 9;
            }

            void ImContext::Indent(int pixels) { m_Indent += pixels; }
            void ImContext::Unindent(int pixels) { m_Indent = (std::max)(0, m_Indent - pixels); }
            void ImContext::SetNextItemWidth(int width) { m_NextWidth = width; }

            void ImContext::BeginPanel(const std::wstring& title, int x, int y, int w, int h)
            {
                m_SavedContentLeft = m_ContentLeft;
                m_SavedContentWidth = m_ContentWidth;
                m_SavedCursorX = m_CursorX;
                m_SavedCursorY = m_CursorY;
                m_SavedClipRect = m_ClipRect;
                m_InPanel = true;

                DrawFilledRect({ x, y, w, h }, m_Theme.panelBg, m_Theme.border);
                int topY = y + 8;
                if (!title.empty())
                {
                    DrawFilledRect({ x + 1, y + 1, w - 2, 26 }, m_Theme.headerBg);
                    DrawTextStr(title, { x + 10, y + 1, w - 20, 26 }, m_Theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                    topY = y + 34;
                }
                m_ContentLeft = x + 10;
                m_ContentWidth = (std::max)(40, w - 20);
                m_CursorY = topY;
                m_ClipRect = { x, y, w, h };
            }

            void ImContext::EndPanel()
            {
                if (!m_InPanel) return;
                m_ContentLeft = m_SavedContentLeft;
                m_ContentWidth = m_SavedContentWidth;
                m_CursorX = m_SavedCursorX;
                m_CursorY = m_SavedCursorY;
                m_ClipRect = m_SavedClipRect;
                m_InPanel = false;
            }

            bool ImContext::CollapsingHeader(const std::wstring& id, const std::wstring& label, bool defaultOpen)
            {
                const uint64_t wid = MakeId(id);
                if (m_CollapseState.find(wid) == m_CollapseState.end())
                    m_CollapseState[wid] = defaultOpen;

                bool& open = m_CollapseState[wid];
                const ImDrawRect r = AllocItem(DefaultItemWidth(), 26);
                const bool hovered = (m_OpenComboId == 0) && PointInClip(m_MouseX, m_MouseY) && PointInRect(m_MouseX, m_MouseY, r);
                if (hovered) m_HotId = wid;
                if (hovered && m_MousePressed)
                {
                    open = !open;
                }

                DrawFilledRect(r, hovered ? m_Theme.ctrlHover : m_Theme.headerBg, m_Theme.border);
                const std::wstring prefix = open ? L"▼  " : L"▶  ";
                DrawTextStr(prefix + label, { r.x + 8, r.y, r.w - 16, r.h }, m_Theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                return open;
            }

            void ImContext::Text(const std::wstring& text)
            {
                const ImDrawRect r = AllocItem(DefaultItemWidth(), 20);
                DrawTextStr(text, r, m_Theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            void ImContext::TextMuted(const std::wstring& text)
            {
                const ImDrawRect r = AllocItem(DefaultItemWidth(), 18);
                DrawTextStr(text, r, m_Theme.textMuted, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            void ImContext::Header(const std::wstring& text)
            {
                const ImDrawRect r = AllocItem(DefaultItemWidth(), 24);
                DrawTextStr(text, r, m_Theme.accent, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                DrawFilledRect({ r.x, r.y + r.h - 2, r.w, 1 }, m_Theme.border);
            }

            bool ImContext::Button(const std::wstring& id, const std::wstring& label, int width, int height)
            {
                const uint64_t wid = MakeId(id);
                const int w = (width > 0) ? width : DefaultItemWidth();
                const ImDrawRect r = AllocItem(w, height);
                const bool canHit = (m_OpenComboId == 0) && PointInClip(m_MouseX, m_MouseY);
                const bool hovered = canHit && PointInRect(m_MouseX, m_MouseY, r);
                if (hovered) m_HotId = wid;

                bool clicked = false;
                if (hovered && m_MousePressed)
                {
                    m_ActiveId = wid;
                    m_FocusTextId = 0;
                    clicked = true;
                }

                const bool pressed = (m_ActiveId == wid && m_MouseDown);
                COLORREF bg = pressed ? m_Theme.ctrlActive : (hovered ? m_Theme.ctrlHover : m_Theme.ctrlBg);
                COLORREF bd = (hovered || pressed) ? m_Theme.accent : m_Theme.border;
                DrawFilledRect(r, bg, bd);
                DrawTextStr(label, r, m_Theme.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                return clicked;
            }

            bool ImContext::Checkbox(const std::wstring& id, const std::wstring& label, bool& value)
            {
                const uint64_t wid = MakeId(id);
                const ImDrawRect r = AllocItem(DefaultItemWidth(), 24);
                const bool canHit = (m_OpenComboId == 0) && PointInClip(m_MouseX, m_MouseY);
                const bool hovered = canHit && PointInRect(m_MouseX, m_MouseY, r);
                if (hovered) m_HotId = wid;

                bool changed = false;
                if (hovered && m_MousePressed)
                {
                    value = !value;
                    m_FocusTextId = 0;
                    changed = true;
                }

                const int boxSz = 16;
                const ImDrawRect box{ r.x + 1, r.y + (r.h - boxSz) / 2, boxSz, boxSz };
                DrawFilledRect(box, hovered ? m_Theme.ctrlHover : m_Theme.ctrlBg, value ? m_Theme.accent : m_Theme.border);

                if (value && m_MemDc)
                {
                    HPEN pen = CreatePen(PS_SOLID, 2, m_Theme.accent);
                    HGDIOBJ oldPen = SelectObject(m_MemDc, pen);
                    MoveToEx(m_MemDc, box.x + 3, box.y + 8, nullptr);
                    LineTo(m_MemDc, box.x + 6, box.y + boxSz - 4);
                    LineTo(m_MemDc, box.x + boxSz - 3, box.y + 4);
                    SelectObject(m_MemDc, oldPen);
                    DeleteObject(pen);
                }

                DrawTextStr(label, { box.x + box.w + 8, r.y, r.w - box.w - 10, r.h }, m_Theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                return changed;
            }

            bool ImContext::RadioButton(const std::wstring& id, const std::wstring& label, int& value, int optionValue)
            {
                const uint64_t wid = MakeId(id);
                const ImDrawRect r = AllocItem(DefaultItemWidth(), 24);
                const bool canHit = (m_OpenComboId == 0) && PointInClip(m_MouseX, m_MouseY);
                const bool hovered = canHit && PointInRect(m_MouseX, m_MouseY, r);
                if (hovered) m_HotId = wid;

                bool changed = false;
                if (hovered && m_MousePressed && value != optionValue)
                {
                    value = optionValue;
                    changed = true;
                }

                const int sz = 16;
                const int cx = r.x + 1;
                const int cy = r.y + (r.h - sz) / 2;
                const bool active = (value == optionValue);

                if (m_MemDc)
                {
                    HPEN pen = CreatePen(PS_SOLID, 1, active ? m_Theme.accent : m_Theme.border);
                    HBRUSH br = CreateSolidBrush(hovered ? m_Theme.ctrlHover : m_Theme.ctrlBg);
                    HGDIOBJ oldPen = SelectObject(m_MemDc, pen);
                    HGDIOBJ oldBr = SelectObject(m_MemDc, br);
                    Ellipse(m_MemDc, cx, cy, cx + sz, cy + sz);
                    if (active)
                    {
                        HBRUSH dotBr = CreateSolidBrush(m_Theme.accent);
                        SelectObject(m_MemDc, dotBr);
                        Ellipse(m_MemDc, cx + 4, cy + 4, cx + sz - 4, cy + sz - 4);
                        SelectObject(m_MemDc, br);
                        DeleteObject(dotBr);
                    }
                    SelectObject(m_MemDc, oldPen);
                    SelectObject(m_MemDc, oldBr);
                    DeleteObject(pen);
                    DeleteObject(br);
                }

                DrawTextStr(label, { cx + sz + 8, r.y, r.w - sz - 10, r.h }, m_Theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                return changed;
            }

            bool ImContext::SliderFloat(const std::wstring& id, const std::wstring& label, float& value, float minVal, float maxVal, const wchar_t* format)
            {
                const uint64_t wid = MakeId(id);
                const int w = DefaultItemWidth();
                const ImDrawRect r = AllocItem(w, 24);
                const bool canHit = (m_OpenComboId == 0) && PointInClip(m_MouseX, m_MouseY);
                const bool hovered = canHit && PointInRect(m_MouseX, m_MouseY, r);
                if (hovered) m_HotId = wid;

                if (hovered && m_MousePressed)
                {
                    m_ActiveId = wid;
                    m_FocusTextId = 0;
                }

                bool changed = false;
                if (m_ActiveId == wid && m_MouseDown && maxVal > minVal)
                {
                    float t = static_cast<float>(m_MouseX - r.x) / static_cast<float>((std::max)(1, r.w));
                    t = (std::max)(0.0f, (std::min)(1.0f, t));
                    const float next = minVal + (maxVal - minVal) * t;
                    if (next != value)
                    {
                        value = next;
                        changed = true;
                    }
                }

                float frac = (maxVal > minVal) ? (value - minVal) / (maxVal - minVal) : 0.0f;
                frac = (std::max)(0.0f, (std::min)(1.0f, frac));

                DrawFilledRect(r, hovered ? m_Theme.ctrlHover : m_Theme.ctrlBg, (m_ActiveId == wid || hovered) ? m_Theme.accent : m_Theme.border);
                const int fillW = static_cast<int>(frac * static_cast<float>(r.w - 2));
                if (fillW > 0)
                {
                    DrawFilledRect({ r.x + 1, r.y + 1, fillW, r.h - 2 }, (m_ActiveId == wid) ? m_Theme.accentHover : m_Theme.accent);
                }

                wchar_t valBuf[64]{};
                swprintf_s(valBuf, format ? format : L"%.2f", value);
                std::wstring caption = label.empty() ? std::wstring(valBuf) : (label + L": " + valBuf);
                DrawTextStr(caption, r, m_Theme.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                return changed;
            }

            bool ImContext::SliderInt(const std::wstring& id, const std::wstring& label, int& value, int minVal, int maxVal)
            {
                float fv = static_cast<float>(value);
                if (SliderFloat(id, label, fv, static_cast<float>(minVal), static_cast<float>(maxVal), L"%.0f"))
                {
                    const int iv = static_cast<int>(fv + (fv >= 0.0f ? 0.5f : -0.5f));
                    if (iv != value)
                    {
                        value = iv;
                        return true;
                    }
                }
                return false;
            }

            void ImContext::ProgressBar(const std::wstring& label, float fraction, int height)
            {
                fraction = (std::max)(0.0f, (std::min)(1.0f, fraction));
                const ImDrawRect r = AllocItem(DefaultItemWidth(), height);
                DrawFilledRect(r, m_Theme.ctrlBg, m_Theme.border);
                const int fillW = static_cast<int>(fraction * static_cast<float>(r.w - 2));
                if (fillW > 0)
                {
                    DrawFilledRect({ r.x + 1, r.y + 1, fillW, r.h - 2 }, m_Theme.accent);
                }
                if (!label.empty())
                {
                    DrawTextStr(label, r, m_Theme.text, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
            }

            bool ImContext::ComboBox(const std::wstring& id, const std::wstring& label, int& selectedIndex, const std::vector<std::wstring>& items)
            {
                const uint64_t wid = MakeId(id);
                bool changed = false;

                if (m_PendingComboSelectId == wid && m_PendingComboSelectIndex >= 0 &&
                    m_PendingComboSelectIndex < static_cast<int>(items.size()))
                {
                    if (selectedIndex != m_PendingComboSelectIndex)
                    {
                        selectedIndex = m_PendingComboSelectIndex;
                        changed = true;
                    }
                    m_PendingComboSelectId = 0;
                    m_PendingComboSelectIndex = -1;
                }

                if (!label.empty())
                {
                    const ImDrawRect lblRc = AllocItem(DefaultItemWidth(), 16);
                    DrawTextStr(label, lblRc, m_Theme.textMuted, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                    m_CursorY -= (m_ItemSpacing - 2);
                }

                const ImDrawRect r = AllocItem(DefaultItemWidth(), 26);
                const bool isOpen = (m_OpenComboId == wid);
                const bool canHit = (m_OpenComboId == 0 || isOpen) && PointInClip(m_MouseX, m_MouseY);
                const bool hovered = canHit && PointInRect(m_MouseX, m_MouseY, r);
                if (hovered) m_HotId = wid;

                if (hovered && m_MousePressed)
                {
                    m_OpenComboId = isOpen ? 0 : wid;
                    m_FocusTextId = 0;
                }

                DrawFilledRect(r, hovered ? m_Theme.ctrlHover : m_Theme.ctrlBg, (isOpen || hovered) ? m_Theme.accent : m_Theme.border);
                const std::wstring curText = (!items.empty() && selectedIndex >= 0 && selectedIndex < static_cast<int>(items.size()))
                    ? items[selectedIndex] : L"";
                DrawTextStr(curText, { r.x + 8, r.y, r.w - 28, r.h }, m_Theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                DrawTextStr(isOpen ? L"▲" : L"▼", { r.x + r.w - 22, r.y, 18, r.h }, m_Theme.textMuted, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

                if (m_OpenComboId == wid)
                {
                    m_ComboOverlay.active = true;
                    m_ComboOverlay.id = wid;
                    m_ComboOverlay.anchor = r;
                    m_ComboOverlay.items = items;
                    m_ComboOverlay.selectedCopy = selectedIndex;
                }
                return changed;
            }

            bool ImContext::InputText(const std::wstring& id, const std::wstring& label, std::wstring& value, size_t maxLength)
            {
                const uint64_t wid = MakeId(id);
                if (!label.empty())
                {
                    const ImDrawRect lblRc = AllocItem(DefaultItemWidth(), 16);
                    DrawTextStr(label, lblRc, m_Theme.textMuted, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                    m_CursorY -= (m_ItemSpacing - 2);
                }

                const ImDrawRect r = AllocItem(DefaultItemWidth(), 26);
                const bool canHit = (m_OpenComboId == 0) && PointInClip(m_MouseX, m_MouseY);
                const bool hovered = canHit && PointInRect(m_MouseX, m_MouseY, r);
                if (hovered) m_HotId = wid;

                if (hovered && m_MousePressed)
                {
                    m_FocusTextId = wid;
                }
                else if (m_MousePressed && m_FocusTextId == wid && !hovered)
                {
                    m_FocusTextId = 0;
                }

                bool changed = false;
                const bool focused = (m_FocusTextId == wid);
                if (focused)
                {
                    if (m_Backspace && !value.empty())
                    {
                        value.pop_back();
                        changed = true;
                    }
                    for (wchar_t ch : m_Chars)
                    {
                        if (value.size() < maxLength)
                        {
                            value.push_back(ch);
                            changed = true;
                        }
                    }
                    if (m_Enter)
                    {
                        m_FocusTextId = 0;
                    }
                }

                DrawFilledRect(r, focused ? m_Theme.panelBg : (hovered ? m_Theme.ctrlHover : m_Theme.ctrlBg), focused ? m_Theme.accent : m_Theme.border);
                const std::wstring display = focused && ((GetTickCount64() / 500) % 2 == 0) ? (value + L"|") : value;
                DrawTextStr(display, { r.x + 8, r.y, r.w - 14, r.h }, m_Theme.text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                return changed;
            }

            bool ImContext::ColorEdit3(const std::wstring& id, const std::wstring& label, uint8_t& r, uint8_t& g, uint8_t& b)
            {
                bool changed = false;
                const int totalW = DefaultItemWidth();
                const int swatchW = 28;
                const int sliderW = (std::max)(80, totalW - swatchW - 8);

                if (!label.empty())
                {
                    const ImDrawRect lblRc = AllocItem(totalW, 16);
                    DrawTextStr(label, lblRc, m_Theme.textMuted, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                    m_CursorY -= (m_ItemSpacing - 2);
                }

                const int baseY = m_CursorY;
                const int baseX = m_ContentLeft + m_Indent;
                DrawFilledRect({ baseX + sliderW + 8, baseY, swatchW, 78 }, RGB(r, g, b), m_Theme.border);

                int ir = static_cast<int>(r), ig = static_cast<int>(g), ib = static_cast<int>(b);
                SetNextItemWidth(sliderW);
                if (SliderInt(id + L"_R", L"R", ir, 0, 255)) { r = static_cast<uint8_t>(ir); changed = true; }
                m_CursorY -= (m_ItemSpacing - 3);
                SetNextItemWidth(sliderW);
                if (SliderInt(id + L"_G", L"G", ig, 0, 255)) { g = static_cast<uint8_t>(ig); changed = true; }
                m_CursorY -= (m_ItemSpacing - 3);
                SetNextItemWidth(sliderW);
                if (SliderInt(id + L"_B", L"B", ib, 0, 255)) { b = static_cast<uint8_t>(ib); changed = true; }
                return changed;
            }
        }
    }
}
