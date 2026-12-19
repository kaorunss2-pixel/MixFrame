#pragma once

#include "Export.h"
#include "Window.h"

#include <Windows.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace MixFrame
{
    namespace Gui
    {
        namespace Im
        {
            struct ImTheme
            {
                COLORREF bg = RGB(24, 26, 31);
                COLORREF panelBg = RGB(31, 34, 41);
                COLORREF ctrlBg = RGB(42, 46, 56);
                COLORREF ctrlHover = RGB(56, 62, 76);
                COLORREF ctrlActive = RGB(68, 76, 94);
                COLORREF accent = RGB(66, 150, 250);
                COLORREF accentHover = RGB(92, 168, 255);
                COLORREF border = RGB(64, 70, 84);
                COLORREF text = RGB(236, 240, 246);
                COLORREF textMuted = RGB(154, 162, 178);
                COLORREF headerBg = RGB(38, 42, 52);

                static ImTheme Dark() { return ImTheme{}; }

                static ImTheme Light()
                {
                    ImTheme t{};
                    t.bg = RGB(242, 244, 248);
                    t.panelBg = RGB(255, 255, 255);
                    t.ctrlBg = RGB(228, 232, 240);
                    t.ctrlHover = RGB(212, 218, 228);
                    t.ctrlActive = RGB(196, 204, 218);
                    t.accent = RGB(34, 118, 230);
                    t.accentHover = RGB(54, 138, 248);
                    t.border = RGB(178, 186, 200);
                    t.text = RGB(24, 28, 36);
                    t.textMuted = RGB(104, 112, 128);
                    t.headerBg = RGB(230, 234, 242);
                    return t;
                }
            };

            struct ImDrawRect
            {
                int x = 0;
                int y = 0;
                int w = 0;
                int h = 0;
            };

            class MIXFRAME_API ImContext
            {
            public:
                ImContext();
                ~ImContext();

                ImContext(const ImContext&) = delete;
                ImContext& operator=(const ImContext&) = delete;

                // Attach / detach subclass hook on a MixFrame::Window (or raw HWND)
                bool Attach(Window& window);
                bool AttachHwnd(HWND hwnd);
                void Detach();

                // Theme & Font
                void SetTheme(const ImTheme& theme);
                const ImTheme& GetTheme() const { return m_Theme; }
                void SetFont(HFONT font);
                void SetPadding(int padX, int padY, int itemSpacing);

                // Frame lifecycle (call inside OnRender / OnUpdate / WM_PAINT)
                // Returns false if target window is invalid or minimized.
                bool Begin();
                void End();

                // Call if you want to trigger immediate repaint after external state change
                void RequestRepaint();

                // Current client dimensions
                int GetWidth() const { return m_Width; }
                int GetHeight() const { return m_Height; }

                // Layout helpers
                void SetCursor(int x, int y);
                void SameLine(int spacing = -1);
                void Spacing(int pixels = 6);
                void Separator();
                void Indent(int pixels = 16);
                void Unindent(int pixels = 16);
                void SetNextItemWidth(int width);
                ImDrawRect GetLastItemRect() const { return m_LastItem; }

                // Panel / section
                void BeginPanel(const std::wstring& title, int x, int y, int w, int h);
                void EndPanel();
                bool CollapsingHeader(const std::wstring& id, const std::wstring& label, bool defaultOpen = true);

                // Widgets (return true when clicked / changed this frame)
                void Text(const std::wstring& text);
                void TextMuted(const std::wstring& text);
                void Header(const std::wstring& text);
                bool Button(const std::wstring& id, const std::wstring& label, int width = 0, int height = 28);
                bool Checkbox(const std::wstring& id, const std::wstring& label, bool& value);
                bool RadioButton(const std::wstring& id, const std::wstring& label, int& value, int optionValue);
                bool SliderFloat(const std::wstring& id, const std::wstring& label, float& value, float minVal, float maxVal, const wchar_t* format = L"%.2f");
                bool SliderInt(const std::wstring& id, const std::wstring& label, int& value, int minVal, int maxVal);
                void ProgressBar(const std::wstring& label, float fraction, int height = 20);
                bool ComboBox(const std::wstring& id, const std::wstring& label, int& selectedIndex, const std::vector<std::wstring>& items);
                bool InputText(const std::wstring& id, const std::wstring& label, std::wstring& value, size_t maxLength = 256);
                bool ColorEdit3(const std::wstring& id, const std::wstring& label, uint8_t& r, uint8_t& g, uint8_t& b);

            private:
                static LRESULT CALLBACK SubClassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR idSubclass, DWORD_PTR refData);
                LRESULT HandleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

                void EnsureBackBuffer(HDC targetDc, int w, int h);
                void ReleaseBackBuffer();
                void EnsureDefaultFont();
                uint64_t MakeId(const std::wstring& str) const;
                bool PointInRect(int px, int py, const ImDrawRect& r) const;
                bool PointInClip(int px, int py) const;
                ImDrawRect AllocItem(int w, int h);
                int DefaultItemWidth() const;

                void DrawFilledRect(const ImDrawRect& r, COLORREF fill, COLORREF border = 0xFFFFFFFF);
                void DrawTextStr(const std::wstring& text, const ImDrawRect& r, COLORREF color, UINT flags);
                void FlushOverlayCombo();

            private:
                HWND m_Hwnd = nullptr;
                bool m_Subclassed = false;
                ImTheme m_Theme{};
                HFONT m_Font = nullptr;
                HFONT m_OwnedFont = nullptr;

                // Back-buffer
                HDC m_MemDc = nullptr;
                HBITMAP m_BackBmp = nullptr;
                HGDIOBJ m_OldBmp = nullptr;
                int m_Width = 0;
                int m_Height = 0;
                int m_BackW = 0;
                int m_BackH = 0;

                // Raw input state (accumulated by subclass proc between frames)
                int m_RawMouseX = -1000;
                int m_RawMouseY = -1000;
                bool m_RawMouseDown = false;
                bool m_RawPressedThisFrame = false;
                bool m_RawReleasedThisFrame = false;
                float m_RawWheelDelta = 0.0f;
                std::vector<wchar_t> m_RawChars{};
                bool m_RawBackspace = false;
                bool m_RawEnter = false;
                bool m_RawEscape = false;

                // Snapshot for current frame
                int m_MouseX = -1000;
                int m_MouseY = -1000;
                bool m_MouseDown = false;
                bool m_MousePressed = false;
                bool m_MouseReleased = false;
                float m_WheelDelta = 0.0f;
                std::vector<wchar_t> m_Chars{};
                bool m_Backspace = false;
                bool m_Enter = false;
                bool m_Escape = false;

                // Interaction IDs
                uint64_t m_HotId = 0;
                uint64_t m_ActiveId = 0;
                uint64_t m_FocusTextId = 0;
                uint64_t m_OpenComboId = 0;
                std::unordered_map<uint64_t, bool> m_CollapseState{};

                // Pending overlay combo popup
                struct ComboOverlay
                {
                    bool active = false;
                    uint64_t id = 0;
                    ImDrawRect anchor{};
                    std::vector<std::wstring> items{};
                    int* targetIndex = nullptr;
                    int selectedCopy = 0;
                } m_ComboOverlay{};
                uint64_t m_PendingComboSelectId = 0;
                int m_PendingComboSelectIndex = -1;

                // Layout cursor
                int m_PadX = 12;
                int m_PadY = 12;
                int m_ItemSpacing = 8;
                int m_CursorX = 12;
                int m_CursorY = 12;
                int m_Indent = 0;
                int m_ContentLeft = 12;
                int m_ContentWidth = 300;
                int m_NextWidth = 0;
                int m_ScrollY = 0;
                int m_MaxContentY = 0;
                bool m_SameLineNext = false;
                bool m_InFrame = false;
                ImDrawRect m_LastItem{};
                ImDrawRect m_ClipRect{};
                bool m_InPanel = false;
                int m_SavedContentLeft = 12;
                int m_SavedContentWidth = 300;
                int m_SavedCursorX = 12;
                int m_SavedCursorY = 12;
                ImDrawRect m_SavedClipRect{};
                bool m_Dirty = true;
            };
        }
    }
}
